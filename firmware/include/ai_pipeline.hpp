#pragma once

#include <memory>
#include <vector>
#include "config.hpp"
#include "camera_capture.hpp"
#include "piece_tracker.hpp"

namespace chess {

struct InferenceResult {
    uint32_t timestamp_ms = 0;
    std::vector<GroundPiece> pieces;
    std::vector<DetBox> preview_boxes;
    bool enemy_seen = false;
    int16_t enemy_x_mm = 0;
    int16_t enemy_y_mm = 0;
    SlotStatus slot_status = SlotStatus::Empty;
    PieceClass slot_cls = PieceClass::Unknown;
    float infer_ms = 0.0f;
    float detector_ai2d_ms = 0.0f;
    float detector_run_ms = 0.0f;
    int stage2_calls = 0;
    bool stage2_probe_ran = false;
};

class TwoStageAiPipeline {
public:
    explicit TwoStageAiPipeline(const AppConfig& cfg);
    ~TwoStageAiPipeline();

    bool init();
    bool run_frame(const RawFrame& frame, PieceClassCache& cache, InferenceResult& out);

private:
    bool run_stage1_detect(const RawFrame& frame, std::vector<DetBox>& boxes,
                           float& ai2d_ms, float& run_ms);
    // expected_camp: 0=红方, 1=白字方(black), -1=不限阵营
    // 自动兼容 14 细类 ResNet-18 (阵营条件聚合成 5 档分值) 与 旧 5 类模型
    bool run_stage2_classify(const RawFrame& frame, const RectI& crop_rect,
                             int expected_camp,
                             PieceClass& out_cls, float& out_conf);

    RectI make_padded_square_roi(const DetBox& b, int img_w, int img_h) const;

    AppConfig cfg_;
    bool initialized_ = false;
    // 缓存阶段 1 Letterbox 映射参数，供检测框坐标逆变换使用
    float lb_scale_ = 1.0f;
    int lb_pad_left_ = 0;
    int lb_pad_top_ = 0;
    int lb_crop_y_ = 0;

    struct Impl;
    std::unique_ptr<Impl> impl_;
};

} // namespace chess
