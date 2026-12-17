#include "ai_pipeline.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <fstream>

#ifndef K230_HOST_MOCK
#include <nncase/runtime/interpreter.h>
#include <nncase/runtime/runtime_op_utility.h>
#include <nncase/functional/ai2d/ai2d_builder.h>
using namespace nncase;
using namespace nncase::runtime;
using namespace nncase::runtime::k230;
using namespace nncase::F::k230;
#endif

namespace chess {

namespace {
// 阶段 2 ResNet-18 14 细类输出 -> (5 档 PieceClass, 阵营 0=红 / 1=白字black)
// 严格对应训练顺序:
//   0:black-advisor, 1:black-cannon, 2:black-chariot, 3:black-elephant, 4:black-horse, 5:black-king, 6:black-pawn,
//   7:red-advisor,   8:red-cannon,   9:red-chariot,  10:red-elephant,  11:red-horse,  12:red-king,  13:red-pawn
constexpr std::array<PieceClass, 14> kFineToCoarse = {
    PieceClass::Minor,   PieceClass::Cannon, PieceClass::Chariot, PieceClass::Minor,
    PieceClass::Horse,   PieceClass::General, PieceClass::Minor,
    PieceClass::Minor,   PieceClass::Cannon, PieceClass::Chariot, PieceClass::Minor,
    PieceClass::Horse,   PieceClass::General, PieceClass::Minor,
};
constexpr std::array<int, 14> kFineToCamp = {
    1, 1, 1, 1, 1, 1, 1,
    0, 0, 0, 0, 0, 0, 0,
};
} // namespace

struct TwoStageAiPipeline::Impl {
#ifndef K230_HOST_MOCK
    interpreter det_interp;
    interpreter cls_interp;
    runtime_tensor det_in_tensor;
    runtime_tensor cls_in_tensor;
    std::unique_ptr<ai2d_builder> det_ai2d;
#endif
};

TwoStageAiPipeline::TwoStageAiPipeline(const AppConfig& cfg)
    : cfg_(cfg), impl_(std::make_unique<Impl>()) {}

TwoStageAiPipeline::~TwoStageAiPipeline() = default;

bool TwoStageAiPipeline::init() {
    lb_crop_y_ = static_cast<int>(cfg_.cam_height * cfg_.top_crop_ratio);
    const int src_w = cfg_.cam_width;
    const int src_h = cfg_.cam_height - lb_crop_y_;
    lb_scale_ = std::min(static_cast<float>(cfg_.det_in_w) / src_w,
                         static_cast<float>(cfg_.det_in_h) / src_h);
    const int new_w = static_cast<int>(src_w * lb_scale_);
    const int new_h = static_cast<int>(src_h * lb_scale_);
    lb_pad_left_ = (cfg_.det_in_w - new_w) / 2;
    lb_pad_top_ = (cfg_.det_in_h - new_h) / 2;
    const int pad_right = cfg_.det_in_w - new_w - lb_pad_left_;
    const int pad_bottom = cfg_.det_in_h - new_h - lb_pad_top_;

#ifdef K230_HOST_MOCK
    (void)pad_right;
    (void)pad_bottom;
    std::printf("[AI][MOCK] Loaded det=%s (%dx%d letterbox) & cls=%s (%dx%d fine14)\n",
                cfg_.det_kmodel.c_str(), cfg_.det_in_w, cfg_.det_in_h,
                cfg_.cls_kmodel.c_str(), cfg_.cls_in_size, cfg_.cls_in_size);
    initialized_ = true;
    return true;
#else
    std::ifstream ifs_det(cfg_.det_kmodel, std::ios::binary);
    if (!ifs_det.is_open()) {
        std::fprintf(stderr, "[AI] Cannot open det_kmodel: %s\n", cfg_.det_kmodel.c_str());
        return false;
    }
    impl_->det_interp.load_model(ifs_det).expect("load det_kmodel failed");
    impl_->det_in_tensor = host_runtime_tensor::create(
        dt_uint8, {1, 3, static_cast<size_t>(cfg_.det_in_h), static_cast<size_t>(cfg_.det_in_w)},
        hrt::pool_shared).expect("create det_in_tensor failed");

    std::ifstream ifs_cls(cfg_.cls_kmodel, std::ios::binary);
    if (!ifs_cls.is_open()) {
        std::fprintf(stderr, "[AI] Cannot open cls_kmodel: %s\n", cfg_.cls_kmodel.c_str());
        return false;
    }
    impl_->cls_interp.load_model(ifs_cls).expect("load cls_kmodel failed");
    impl_->cls_in_tensor = host_runtime_tensor::create(
        dt_uint8, {1, 3, static_cast<size_t>(cfg_.cls_in_size), static_cast<size_t>(cfg_.cls_in_size)},
        hrt::pool_shared).expect("create cls_in_tensor failed");

    // 预构建阶段 1 硬件 AI2D：等比缩放 + 灰128 Letterbox (与 vtools/py2kmodel.py 100% 一致!)
    dims_t in_shape{1, 3, static_cast<size_t>(cfg_.cam_height), static_cast<size_t>(cfg_.cam_width)};
    dims_t out_shape{1, 3, static_cast<size_t>(cfg_.det_in_h), static_cast<size_t>(cfg_.det_in_w)};

    ai2d_datatype_t dtype{ai2d_format::NCHW_FMT, ai2d_format::NCHW_FMT, typecode_t::dt_uint8, typecode_t::dt_uint8};
    ai2d_crop_param_t crop_p{lb_crop_y_ > 0, 0, lb_crop_y_, src_w, src_h};
    ai2d_shift_param_t shift_p{false, 0};
    ai2d_pad_param_t pad_p{
        (lb_pad_top_ + pad_bottom + lb_pad_left_ + pad_right) > 0,
        {{0, 0}, {0, 0}, {lb_pad_top_, pad_bottom}, {lb_pad_left_, pad_right}},
        ai2d_pad_mode::constant,
        {128, 128, 128}
    };
    ai2d_resize_param_t resize_p{true, ai2d_interp_method::tf_bilinear, ai2d_interp_mode::half_pixel};
    ai2d_affine_param_t affine_p{false, ai2d_interp_method::cv2_bilinear, 0, 0, 127, 1, {0.5f, 0.1f, 0.0f, 0.1f, 0.5f, 0.0f}};

    impl_->det_ai2d = std::make_unique<ai2d_builder>(
        in_shape, out_shape, dtype, crop_p, shift_p, pad_p, resize_p, affine_p);
    impl_->det_ai2d->build_schedule().expect("build det_ai2d schedule failed");

    initialized_ = true;
    std::printf("[AI] Loaded two-stage kmodels OK (det=%dx%d letterbox pad=[%d,%d], cls=%dx%d fine14)\n",
                cfg_.det_in_w, cfg_.det_in_h, lb_pad_left_, lb_pad_top_, cfg_.cls_in_size, cfg_.cls_in_size);
    return true;
#endif
}

RectI TwoStageAiPipeline::make_padded_square_roi(const DetBox& b, int img_w, int img_h) const {
    const float cx = 0.5f * (b.x1 + b.x2);
    const float cy = 0.5f * (b.y1 + b.y2);
    const int max_side = std::min(img_w, img_h);
    // K230 AI2D hardware panics if left-padding is used with crop width <= 32.
    // Keep every Stage-2 ROI an in-bounds square >= 34 px so AI2D needs no padding.
    const float side = std::max(b.x2 - b.x1, b.y2 - b.y1) * cfg_.cls_pad_ratio;
    const int s = std::clamp(static_cast<int>(std::lround(side)), std::min(34, max_side), max_side);
    const int x = std::clamp(static_cast<int>(std::lround(cx - 0.5f * s)), 0, std::max(0, img_w - s));
    const int y = std::clamp(static_cast<int>(std::lround(cy - 0.5f * s)), 0, std::max(0, img_h - s));
    return RectI{x, y, s, s};
}

bool TwoStageAiPipeline::run_stage1_detect(const RawFrame& frame, std::vector<DetBox>& boxes,
                                         float& ai2d_ms, float& run_ms) {
    boxes.clear();
#ifdef K230_HOST_MOCK
    (void)frame;
    ai2d_ms = 0.0f;
    run_ms = 0.0f;
    boxes.push_back(DetBox{560, 420, 650, 505, 0.92f, cfg_.own_camp});
    boxes.push_back(DetBox{740, 340, 820, 415, 0.87f, cfg_.own_camp});
    boxes.push_back(DetBox{320, 380, 400, 455, 0.81f, 1 - cfg_.own_camp});
    return true;
#else
    dims_t in_shape{1, 3, static_cast<size_t>(frame.height), static_cast<size_t>(frame.width)};
    auto raw_res = host_runtime_tensor::create(
        dt_uint8, in_shape, {reinterpret_cast<gsl::byte*>(frame.virt_addr), frame.byte_size},
        false, hrt::pool_shared, frame.phys_addr);
    if (!raw_res.is_ok()) {
        std::fprintf(stderr, "[AI] det wrap raw_tensor failed\n");
        return false;
    }
    auto raw_tensor = raw_res.unwrap();

    const auto ai2d_start = std::chrono::steady_clock::now();
    if (!impl_->det_ai2d->invoke(raw_tensor, impl_->det_in_tensor).is_ok()) {
        std::fprintf(stderr, "[AI] det_ai2d invoke failed\n");
        return false;
    }
    ai2d_ms = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - ai2d_start).count();
    if (!impl_->det_interp.input_tensor(0, impl_->det_in_tensor).is_ok()) {
        std::fprintf(stderr, "[AI] set det input failed\n");
        return false;
    }
    const auto run_start = std::chrono::steady_clock::now();
    if (!impl_->det_interp.run().is_ok()) {
        std::fprintf(stderr, "[AI] det_interp run failed\n");
        return false;
    }
    run_ms = std::chrono::duration<float, std::milli>(
        std::chrono::steady_clock::now() - run_start).count();

    // YOLOv8n 输出 [1, 4+num_cls, num_anchors]
    auto out_res = impl_->det_interp.output_tensor(0);
    if (!out_res.is_ok()) {
        std::fprintf(stderr, "[AI] get det output failed\n");
        return false;
    }
    auto out_tensor = out_res.unwrap();
    auto shape = out_tensor.shape();
    if (shape.size() != 3 || shape[1] <= 4 || shape[2] == 0) {
        std::fprintf(stderr, "[AI] unexpected det output rank=%zu\n", shape.size());
        return false;
    }
    auto map_res = hrt::map(out_tensor, map_read);
    if (!map_res.is_ok()) {
        std::fprintf(stderr, "[AI] map det output failed\n");
        return false;
    }
    auto& map = map_res.unwrap();
    const float* data = reinterpret_cast<const float*>(map.buffer().data());
    const int num_channels = static_cast<int>(shape[1]);
    const int num_anchors = static_cast<int>(shape[2]);
    const int num_classes = num_channels - 4;

    const float inv_scale = 1.0f / std::max(1e-6f, lb_scale_);

    std::vector<DetBox> raw_boxes;
    raw_boxes.reserve(64);
    for (int i = 0; i < num_anchors; ++i) {
        float best_score = 0.0f;
        int best_cls = -1;
        for (int c = 0; c < num_classes; ++c) {
            float sc = data[(4 + c) * num_anchors + i];
            if (sc > best_score) {
                best_score = sc;
                best_cls = c;
            }
        }
        if (best_score < cfg_.det_conf_thresh) continue;

        // 逆 Letterbox 映射回 1280x720 原图像素坐标
        const float cx = (data[0 * num_anchors + i] - lb_pad_left_) * inv_scale;
        const float cy = (data[1 * num_anchors + i] - lb_pad_top_) * inv_scale + lb_crop_y_;
        const float bw = data[2 * num_anchors + i] * inv_scale;
        const float bh = data[3 * num_anchors + i] * inv_scale;

        DetBox b{};
        b.x1 = std::clamp(cx - 0.5f * bw, 0.0f, static_cast<float>(frame.width - 1));
        b.y1 = std::clamp(cy - 0.5f * bh, 0.0f, static_cast<float>(frame.height - 1));
        b.x2 = std::clamp(cx + 0.5f * bw, 0.0f, static_cast<float>(frame.width - 1));
        b.y2 = std::clamp(cy + 0.5f * bh, 0.0f, static_cast<float>(frame.height - 1));
        b.score = best_score;
        b.class_id = best_cls;
        raw_boxes.push_back(b);
    }

    // 限制进入 NMS 的最大候选数，防止强反光/噪点触发 O(N^2) 尖峰延迟
    constexpr size_t kMaxRawBoxes = 128;
    if (raw_boxes.size() > kMaxRawBoxes) {
        std::nth_element(raw_boxes.begin(), raw_boxes.begin() + kMaxRawBoxes, raw_boxes.end(),
                         [](const DetBox& a, const DetBox& b) { return a.score > b.score; });
        raw_boxes.resize(kMaxRawBoxes);
    }

    boxes = run_nms(raw_boxes, cfg_.det_nms_iou);
    return true;
#endif
}

bool TwoStageAiPipeline::run_stage2_classify(const RawFrame& frame, const RectI& crop_rect,
                                             int expected_camp,
                                             PieceClass& out_cls, float& out_conf) {
#ifdef K230_HOST_MOCK
    (void)frame;
    (void)expected_camp;
    out_cls = (crop_rect.x < 650) ? PieceClass::General : PieceClass::Chariot;
    out_conf = 0.96f;
    return true;
#else
    dims_t in_shape{1, 3, static_cast<size_t>(frame.height), static_cast<size_t>(frame.width)};
    dims_t out_shape{1, 3, static_cast<size_t>(cfg_.cls_in_size), static_cast<size_t>(cfg_.cls_in_size)};

    auto raw_res = host_runtime_tensor::create(
        dt_uint8, in_shape, {reinterpret_cast<gsl::byte*>(frame.virt_addr), frame.byte_size},
        false, hrt::pool_shared, frame.phys_addr);
    if (!raw_res.is_ok()) {
        std::fprintf(stderr, "[AI] cls wrap raw_tensor failed\n");
        out_cls = PieceClass::Unknown;
        out_conf = 0.0f;
        return false;
    }
    auto raw_tensor = raw_res.unwrap();

    // Defensive guard against K230 AI2D hardware panic (left padding with width <= 32).
    if (crop_rect.w <= 32 || crop_rect.h <= 32 ||
        crop_rect.x < 0 || crop_rect.y < 0 ||
        crop_rect.x + crop_rect.w > frame.width ||
        crop_rect.y + crop_rect.h > frame.height) {
        out_cls = PieceClass::Unknown;
        out_conf = 0.0f;
        return false;
    }

    const int sq = std::max(crop_rect.w, crop_rect.h);
    const int pad_l = (sq - crop_rect.w) / 2;
    const int pad_r = sq - crop_rect.w - pad_l;
    const int pad_t = (sq - crop_rect.h) / 2;
    const int pad_b = sq - crop_rect.h - pad_t;

    ai2d_datatype_t dtype{ai2d_format::NCHW_FMT, ai2d_format::NCHW_FMT, typecode_t::dt_uint8, typecode_t::dt_uint8};
    ai2d_crop_param_t crop_p{true, crop_rect.x, crop_rect.y, crop_rect.w, crop_rect.h};
    ai2d_shift_param_t shift_p{false, 0};
    ai2d_pad_param_t pad_p{
        (pad_l + pad_r + pad_t + pad_b) > 0,
        {{0, 0}, {0, 0}, {pad_t, pad_b}, {pad_l, pad_r}},
        ai2d_pad_mode::constant,
        {0, 0, 0}
    };
    ai2d_resize_param_t resize_p{true, ai2d_interp_method::tf_bilinear, ai2d_interp_mode::half_pixel};
    ai2d_affine_param_t affine_p{false, ai2d_interp_method::cv2_bilinear, 0, 0, 127, 1, {0.5f, 0.1f, 0.0f, 0.1f, 0.5f, 0.0f}};

    ai2d_builder cls_ai2d(in_shape, out_shape, dtype, crop_p, shift_p, pad_p, resize_p, affine_p);
    if (!cls_ai2d.build_schedule().is_ok() ||
        !cls_ai2d.invoke(raw_tensor, impl_->cls_in_tensor).is_ok() ||
        !impl_->cls_interp.input_tensor(0, impl_->cls_in_tensor).is_ok() ||
        !impl_->cls_interp.run().is_ok()) {
        std::fprintf(stderr, "[AI] stage2 cls invoke/run failed (roi=%d,%d,%d,%d)\n",
                     crop_rect.x, crop_rect.y, crop_rect.w, crop_rect.h);
        out_cls = PieceClass::Unknown;
        out_conf = 0.0f;
        return false;
    }

    auto out_res = impl_->cls_interp.output_tensor(0);
    if (!out_res.is_ok()) {
        out_cls = PieceClass::Unknown;
        out_conf = 0.0f;
        return false;
    }
    auto out_tensor = out_res.unwrap();
    auto cls_shape = out_tensor.shape();
    if (cls_shape.size() < 2 || cls_shape[1] == 0) {
        out_cls = PieceClass::Unknown;
        out_conf = 0.0f;
        return false;
    }
    auto map_res = hrt::map(out_tensor, map_read);
    if (!map_res.is_ok()) {
        out_cls = PieceClass::Unknown;
        out_conf = 0.0f;
        return false;
    }
    auto& map = map_res.unwrap();
    const float* logits = reinterpret_cast<const float*>(map.buffer().data());
    const int n_cls = static_cast<int>(cls_shape[1]);

    // Softmax
    float max_v = logits[0];
    for (int i = 1; i < n_cls; ++i) max_v = std::max(max_v, logits[i]);
    std::vector<float> probs(static_cast<size_t>(n_cls), 0.0f);
    float sum_e = 0.0f;
    for (int i = 0; i < n_cls; ++i) {
        probs[i] = std::exp(logits[i] - max_v);
        sum_e += probs[i];
    }
    if (sum_e > 1e-6f) {
        for (float& p : probs) p /= sum_e;
    }

    if (n_cls == 14) {
        // v2.0 核心逻辑：14 细类概率按阶段1已知阵营聚合成 5 档 (General/Chariot/Horse/Cannon/Minor)
        std::array<float, 6> coarse_p{0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
        float camp_mass = 0.0f;
        for (int i = 0; i < 14; ++i) {
            if (expected_camp >= 0 && kFineToCamp[i] != expected_camp) continue;
            coarse_p[static_cast<size_t>(kFineToCoarse[i])] += probs[i];
            camp_mass += probs[i];
        }
        if (camp_mass > 1e-6f) {
            for (int c = 1; c <= 5; ++c) coarse_p[c] /= camp_mass;
        }
        int best_c = 1;
        for (int c = 2; c <= 5; ++c) {
            if (coarse_p[c] > coarse_p[best_c]) best_c = c;
        }
        out_conf = coarse_p[best_c];
        if (out_conf < cfg_.cls_conf_thresh) {
            out_cls = PieceClass::Unknown;
            return false;
        }
        out_cls = static_cast<PieceClass>(best_c);
        // AA56 distinguishes two-point pieces from pawns only if confident.
        if (cfg_.uart_protocol == "aa56" && out_cls == PieceClass::Minor &&
            expected_camp >= 0 && camp_mass > 1e-6f) {
            const int base = expected_camp == 0 ? 7 : 0;
            const float ae = (probs[base] + probs[base + 3]) / camp_mass;
            const float pawn = probs[base + 6] / camp_mass;
            if (std::max(ae, pawn) >= cfg_.cls_conf_thresh) {
                out_cls = ae > pawn ? PieceClass::AdvisorElephant : PieceClass::Pawn;
                out_conf = std::max(ae, pawn);
            }
        }
        return true;
    }

    // 兼容旧 5 类输出模型
    int best_i = 0;
    for (int i = 1; i < n_cls; ++i) {
        if (probs[i] > probs[best_i]) best_i = i;
    }
    out_conf = probs[best_i];
    if (out_conf < cfg_.cls_conf_thresh) {
        out_cls = PieceClass::Unknown;
        return false;
    }
    out_cls = static_cast<PieceClass>(best_i + 1);
    return true;
#endif
}

bool TwoStageAiPipeline::run_frame(const RawFrame& frame, PieceClassCache& cache, InferenceResult& out) {
    if (!initialized_) return false;
    auto t0 = std::chrono::steady_clock::now();

    out = InferenceResult{};
    out.timestamp_ms = frame.timestamp_ms;
    cache.begin_frame();

    std::vector<DetBox> boxes;
    if (!run_stage1_detect(frame, boxes, out.detector_ai2d_ms, out.detector_run_ms)) return false;

    for (const auto& b : boxes) {
        const double u = 0.5 * (b.x1 + b.x2);
        const double v = b.y2;

        if (b.class_id == 2) {
            int16_t ex = 0, ey = 0;
            if (project_pixel_to_ground(cfg_.H, u, v, ex, ey)) {
                out.enemy_seen = true;
                out.enemy_x_mm = ex;
                out.enemy_y_mm = ey;
            }
            continue;
        }

        const double cy = 0.5 * (b.y1 + b.y2);
        if (cfg_.enable_slot_check &&
            u >= cfg_.slot_roi.x && u <= cfg_.slot_roi.x + cfg_.slot_roi.w &&
            cy >= cfg_.slot_roi.y && cy <= cfg_.slot_roi.y + cfg_.slot_roi.h) {
            if (b.class_id == cfg_.own_camp) {
                out.slot_status = SlotStatus::OwnPiece;
                PieceClass s_cls = PieceClass::Unknown;
                float s_conf = 0.0f;
                if (run_stage2_classify(frame, make_padded_square_roi(b, frame.width, frame.height),
                                        b.class_id, s_cls, s_conf)) {
                    out.slot_cls = s_cls;
                    out.stage2_calls++;
                }
            } else {
                out.slot_status = SlotStatus::EnemyPiece;
                out.slot_cls = PieceClass::Unknown;
            }
            continue;
        }

        int16_t gx = 0, gy = 0;
        if (!project_pixel_to_ground(cfg_.H, u, v, gx, gy)) continue;

        GroundPiece gp{};
        gp.x_mm = gx;
        gp.y_mm = gy;
        gp.camp = static_cast<uint8_t>(b.class_id);
        gp.conf = b.score;
        gp.box = b;
        out.pieces.push_back(gp);
    }

    std::sort(out.pieces.begin(), out.pieces.end(), [](const GroundPiece& a, const GroundPiece& b) {
        const int da = a.x_mm * a.x_mm + a.y_mm * a.y_mm;
        const int db = b.x_mm * b.x_mm + b.y_mm * b.y_mm;
        return da < db;
    });

    int cls_budget = cfg_.max_cls_per_frame;
    for (auto& gp : out.pieces) {
        if (gp.camp != static_cast<uint8_t>(cfg_.own_camp)) continue;

        // 距离/清晰度门控：720p 下 32px，360p 下 22px（避免把太小太糊的远棋放大进二阶段反复失败）
        const float min_side = std::min(gp.box.x2 - gp.box.x1, gp.box.y2 - gp.box.y1);
        const float min_side_thresh = std::max(22.0f, 32.0f * (static_cast<float>(frame.height) / 720.0f));
        if (min_side < min_side_thresh) continue;

        PieceClass cached_cls = PieceClass::Unknown;
        float cached_conf = 0.0f;
        if (cache.query_confirmed(gp.x_mm, gp.y_mm, gp.camp, frame.timestamp_ms,
                                  cached_cls, cached_conf, /*allow_reverify=*/cls_budget > 0 || cfg_.uart_protocol == "aa56")) {
            gp.cls = cached_cls;
            gp.cls_conf = cached_conf;
            gp.conf = std::min(gp.conf, cached_conf);
            continue;
        }

        // 刚拒识过的棋子进入冷却期，避免每帧死循环占用二阶段预算并拖慢帧率
        if (cache.is_in_cooldown(gp.x_mm, gp.y_mm, gp.camp, frame.timestamp_ms)) {
            continue;
        }

        if (cls_budget <= 0) continue;
        PieceClass cls_out = PieceClass::Unknown;
        float cls_conf = 0.0f;
        RectI roi = make_padded_square_roi(gp.box, frame.width, frame.height);
        if (run_stage2_classify(frame, roi, static_cast<int>(gp.camp), cls_out, cls_conf)) {
            gp.cls = cls_out;
            gp.cls_conf = cls_conf;
            gp.conf = std::min(gp.conf, cls_conf);
            cache.update(gp.x_mm, gp.y_mm, gp.camp, cls_out, cls_conf, frame.timestamp_ms);
        } else {
            cache.record_failure(gp.x_mm, gp.y_mm, gp.camp, frame.timestamp_ms);
        }
        out.stage2_calls++;
        cls_budget--;
    }

    if (cfg_.probe_stage2 && out.stage2_calls == 0) {
        const int side = std::min({96, frame.width, frame.height});
        const RectI center{(frame.width - side) / 2, (frame.height - side) / 2, side, side};
        PieceClass cls = PieceClass::Unknown;
        float confidence = 0;
        run_stage2_classify(frame, center, cfg_.own_camp, cls, confidence);
        out.stage2_probe_ran = true;
    }
    if (cfg_.preview_fps > 0) out.preview_boxes = std::move(boxes);
    auto t1 = std::chrono::steady_clock::now();
    out.infer_ms = std::chrono::duration<float, std::milli>(t1 - t0).count();
    return true;
}

} // namespace chess
