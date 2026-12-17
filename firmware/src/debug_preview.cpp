#include "debug_preview.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <string_view>
#include <thread>

#ifndef K230_HOST_MOCK
#include "k230_board_cfg.hpp"
#include "mpi_connector_api.h"
#include "mpi_sys_api.h"
#include "mpi_vb_api.h"
#include "mpi_vo_api.h"
#endif

namespace chess {

#ifndef K230_HOST_MOCK
namespace {

// Five rows of three bits per character for the debug overlay.
constexpr std::string_view HudCharacters = "0123456789.FPSNTXUMGHRCA-";
constexpr std::array<uint16_t, HudCharacters.size()> HudGlyphs{
    075557, 026227, 071747, 071717, 055711, 074717, 074757, 071222,
    075757, 075717, 000002, 074644, 075744, 074717, 075555, 072222,
    055255, 055557, 057555, 074557, 055755, 075765, 074447, 025755, 000700,
};

void draw_text(uint32_t* pixels, int width, int height, int x, int y,
               std::string_view text, int scale, uint32_t color) {
    for (char character : text) {
        const auto index = HudCharacters.find(character);
        if (index != std::string_view::npos) {
            const auto glyph = HudGlyphs[index];
            for (int row = 0; row < 5; ++row) {
                for (int col = 0; col < 3; ++col) {
                    if (!(glyph & (1u << ((4 - row) * 3 + 2 - col)))) continue;
                    const int left = std::clamp(x + col * scale, 0, width);
                    const int right = std::clamp(x + (col + 1) * scale, 0, width);
                    const int bottom = std::min(y + (row + 1) * scale, height);
                    for (int line = std::max(0, y + row * scale); line < bottom; ++line)
                        std::fill(pixels + line * width + left, pixels + line * width + right, color);
                }
            }
        }
        x += 4 * scale;
    }
}

} // namespace
#endif

struct DebugPreview::Impl {
#ifndef K230_HOST_MOCK
    struct Overlay {
        uint32_t timestamp_ms = 0;
        std::vector<DetBox> boxes;
        std::vector<GroundPiece> classified;
        int stage2 = 0;
        bool probe = false;
    };

    struct Buffer {
        k_vb_blk_handle block = VB_INVALID_HANDLE;
        uint32_t* pixels = nullptr;
        k_video_frame_info frame{};
    };

    static constexpr auto Video = K_VO_LAYER_VIDEO0;
    static constexpr auto Osd = K_VO_LAYER_OSD0;
    k_mpp_chn source{K_ID_VI, CHESS_VICAP_DEV_ID, CHESS_PREVIEW_CHN_ID};
    k_mpp_chn destination{K_ID_VO, K_VO_DISPLAY_DEV_ID, Video};
    int connector = -1;
    int pool = -1;
    bool panel_initialized = false;
    bool vo_configured = false;
    bool video_enabled = false;
    bool osd_enabled = false;
    bool bound = false;
    int src_width = 0;
    int src_height = 0;
    int width = 0;
    int height = 0;
    unsigned bytes = 0;
    std::array<Buffer, 3> buffers{};
    LatestSlot<Overlay> latest;
    std::atomic<bool> running{true};
    std::atomic<unsigned> fps_tenths{0};
    std::atomic<unsigned> uart_packets{0};
    std::thread worker;

    ~Impl() {
        running.store(false);
        if (worker.joinable()) worker.join();
        if (bound) kd_mpi_sys_unbind(&source, &destination);
        if (osd_enabled) kd_mpi_vo_disable_layer(Osd);
        if (video_enabled) kd_mpi_vo_disable_layer(Video);
        if (vo_configured) kd_mpi_vo_clr_dev_attr();
        if (panel_initialized) kd_mpi_connector_deinit(connector);
        if (connector >= 0) kd_mpi_connector_close(connector);
        for (const auto& buffer : buffers) {
            if (buffer.pixels) kd_mpi_sys_munmap(buffer.pixels, bytes);
            if (buffer.block != VB_INVALID_HANDLE) kd_mpi_vb_release_block(buffer.block);
        }
        if (pool >= 0) kd_mpi_vb_destory_pool(pool);
    }

    bool setup(const AppConfig& cfg) {
        src_width = cfg.cam_width;
        src_height = cfg.cam_height;
        width = std::min(cfg.cam_width, 640);
        height = std::min(cfg.cam_height, 360);
        bytes = width * height * sizeof(uint32_t);
        k_connector_type type = 0;
        if (cfg.preview_output == "virtual") type = VIRTUAL_DISPLAY_DEVICE;
        else if (cfg.preview_output == "hdmi") type = LT9611_1280_720_HDMI_V1;
        else if (cfg.preview_output == "hdmi_vesa") type = LT9611_1280_720_HDMI_V4;
        else if (cfg.preview_output == "hdmi_auto") type = LT9611_HDMI_AUTO;
        else if (cfg.preview_output == "lcd" || cfg.preview_output == "st7701" ||
                 cfg.preview_output == "st7701_480x800") type = ST7701_480_800_DSI_V1;
        else if (cfg.preview_output == "st7701_480x854") type = ST7701_480_854_DSI_V1;
        else if (cfg.preview_output == "st7701_480x640") type = ST7701_480_640_DSI_V1;
        else if (cfg.preview_output == "hx8399") type = HX8399_1080_1920_DSI_V1;
        k_connector_info info{};
        if (!type || kd_mpi_get_connector_info(type, &info) != 0) {
            std::fprintf(stderr, "[Preview] Unsupported or missing connector '%s' (type=%u)\n",
                         cfg.preview_output.c_str(), static_cast<unsigned>(type));
            return false;
        }
        if (type == VIRTUAL_DISPLAY_DEVICE) {
            info.timing.hactive = width;
            info.timing.vactive = height;
            info.timing.pclk_khz = 30;
        }
        const bool portrait_panel = (type != VIRTUAL_DISPLAY_DEVICE) &&
                                    (info.timing.hactive < info.timing.vactive) &&
                                    (width > height);
        connector = kd_mpi_connector_open(info.connector_name);
        if (connector < 0 || kd_mpi_connector_init(connector, info) != 0) {
            std::fprintf(stderr, "[Preview] connector open/init failed (%s)\n", info.connector_name);
            return false;
        }
        panel_initialized = true;
        if (kd_mpi_connector_power_set(connector, K_TRUE) != 0) {
            std::fprintf(stderr, "[Preview] connector power_set failed\n");
            return false;
        }
        k_vo_dev_attr device{};
        device.dev_rot_flg = portrait_panel ? GDMA_ROTATE_DEGREE_90 : GDMA_ROTATE_NONE;
        if (kd_mpi_vo_set_dev_attr(&device) != 0) {
            std::fprintf(stderr, "[Preview] vo_set_dev_attr failed (rot=%d)\n",
                         static_cast<int>(device.dev_rot_flg));
            return false;
        }
        vo_configured = true;

        k_vo_size resolution{};
        if (kd_mpi_vo_get_resolution(&resolution) != 0 ||
            resolution.width < static_cast<unsigned>(width) ||
            resolution.height < static_cast<unsigned>(height)) {
            std::fprintf(stderr, "[Preview] vo resolution %ux%u too small for %dx%d\n",
                         resolution.width, resolution.height, width, height);
            return false;
        }
        k_vo_layer_attr layer{};
        layer.img_size = {static_cast<unsigned>(width), static_cast<unsigned>(height)};
        layer.position = {((resolution.width - width) / 2) & ~1u, ((resolution.height - height) / 2) & ~1u};
        layer.global_alpha = 255;
        layer.rot_buf_nr = portrait_panel ? 3 : 0;
        layer.layer_id = Video;
        layer.pixel_format = PIXEL_FORMAT_YUV_SEMIPLANAR_420;
        if (kd_mpi_vo_set_layer_attr(Video, &layer) != 0 || kd_mpi_vo_enable_layer(Video) != 0) {
            std::fprintf(stderr, "[Preview] enable Video layer failed\n");
            return false;
        }
        video_enabled = true;
        layer.layer_id = Osd;
        layer.pixel_format = PIXEL_FORMAT_ARGB_8888;
        if (kd_mpi_vo_set_layer_attr(Osd, &layer) != 0 || kd_mpi_vo_enable_layer(Osd) != 0) {
            std::fprintf(stderr, "[Preview] enable OSD layer failed\n");
            return false;
        }
        osd_enabled = true;
        std::printf("[Preview] Panel %s (%ux%u, rot90=%d) pos=(%u,%u)\n",
                    info.connector_name, resolution.width, resolution.height,
                    portrait_panel ? 1 : 0, layer.position.x, layer.position.y);

        pool = kd_mpi_vb_create_pool_ex((bytes + 4095u) & ~4095u, buffers.size(), VB_REMAP_MODE_NOCACHE);
        if (pool < 0) return false;
        for (auto& buffer : buffers) {
            buffer.block = kd_mpi_vb_get_block(pool, bytes, nullptr);
            if (buffer.block == VB_INVALID_HANDLE) return false;
            const auto phys = kd_mpi_vb_handle_to_phyaddr(buffer.block);
            buffer.pixels = static_cast<uint32_t*>(kd_mpi_sys_mmap(phys, bytes));
            if (!buffer.pixels) return false;
            buffer.frame.pool_id = pool;
            buffer.frame.mod_id = K_ID_VO;
            buffer.frame.v_frame.width = width;
            buffer.frame.v_frame.height = height;
            buffer.frame.v_frame.pixel_format = PIXEL_FORMAT_ARGB_8888;
            buffer.frame.v_frame.stride[0] = width * sizeof(uint32_t);
            buffer.frame.v_frame.phys_addr[0] = phys;
        }

        if (kd_mpi_sys_bind(&source, &destination) != 0) return false;
        bound = true;
        worker = std::thread([this, fps = cfg.preview_fps] { render(fps); });
        return true;
    }

    void render(int fps) {
        using namespace std::chrono;
        const auto period = milliseconds(1000 / fps);
        const auto now_ms = [] {
            return static_cast<uint32_t>(duration_cast<milliseconds>(
                steady_clock::now().time_since_epoch()).count());
        };
        Overlay overlay;
        unsigned submitted = 0;
        bool reported_hud = false;
        while (running.load()) {
            const auto start = steady_clock::now();
            // Read and clear asynchronously. An old result never stays drawn indefinitely.
            latest.try_pop(overlay);
            auto free = std::find_if(buffers.begin(), buffers.end(), [](const Buffer& buffer) {
                return kd_mpi_vo_wait_frame_release(Osd, &buffer.frame, 0) == 0;
            });
            if (free != buffers.end()) {
                std::fill_n(free->pixels, width * height, 0u);
                const bool fresh = now_ms() - overlay.timestamp_ms <= 100;
                if (fresh) {
                    const float sx = static_cast<float>(width) / std::max(1, src_width);
                    const float sy = static_cast<float>(height) / std::max(1, src_height);
                    for (const auto& box : overlay.boxes) {
                        const int x0 = std::clamp(static_cast<int>(box.x1 * sx), 0, width - 1);
                        const int x1 = std::clamp(static_cast<int>(box.x2 * sx), 0, width - 1);
                        const int y0 = std::clamp(static_cast<int>(box.y1 * sy), 0, height - 1);
                        const int y1 = std::clamp(static_cast<int>(box.y2 * sy), 0, height - 1);
                        if (x1 <= x0 || y1 <= y0) continue;
                        const uint32_t color = box.class_id == 0 ? 0xffff5040u : 0xff70e0ffu;
                        std::fill(free->pixels + y0 * width + x0, free->pixels + y0 * width + x1 + 1, color);
                        std::fill(free->pixels + y1 * width + x0, free->pixels + y1 * width + x1 + 1, color);
                        for (int y = y0; y <= y1; ++y) {
                            free->pixels[y * width + x0] = color;
                            free->pixels[y * width + x1] = color;
                        }
                    }
                    constexpr std::string_view classes = "-GRHCMAP";
                    for (const auto& piece : overlay.classified) {
                        const auto label = classes.substr(static_cast<unsigned>(piece.cls), 1);
                        const int x = std::clamp(static_cast<int>(piece.box.x1 * sx), 0, width - 1);
                        const int y = std::max(30, static_cast<int>(piece.box.y1 * sy) - 12);
                        draw_text(free->pixels, width, height, x, y, label, 2, 0xffffff60u);
                    }
                }
                const unsigned measured = fps_tenths.load(std::memory_order_relaxed);
                char hud[64];
                std::snprintf(hud, sizeof(hud), "FPS %u.%u  N %u  S2 %d%s  TX %u",
                              measured / 10, measured % 10,
                              fresh ? static_cast<unsigned>(overlay.boxes.size()) : 0,
                              fresh ? overlay.stage2 : 0, fresh && overlay.probe ? " P" : "",
                              uart_packets.load(std::memory_order_relaxed));
                for (int y = 4; y < std::min(height, 27); ++y)
                    std::fill_n(free->pixels + y * width, std::min(width, static_cast<int>(std::char_traits<char>::length(hud) * 12 + 16)), 0xb020232au);
                draw_text(free->pixels, width, height, 8, 8, hud, 3, 0xfff7fbffu);
                if (kd_mpi_vo_insert_frame(Osd, &free->frame) == 0) {
                    ++submitted;
                    if (!reported_hud && measured) {
                        std::printf("[Preview] HUD submitted: %s\n", hud);
                        reported_hud = true;
                    }
                }
            }
            std::this_thread::sleep_until(start + period);
        }
        std::printf("[Preview] OSD frames submitted: %u\n", submitted);
    }
#endif
};

DebugPreview::DebugPreview() = default;
DebugPreview::~DebugPreview() = default;

bool DebugPreview::start(const AppConfig& cfg) {
#ifndef K230_HOST_MOCK
    auto preview = std::make_unique<Impl>();
    if (!preview->setup(cfg)) return false;
    impl_ = std::move(preview);
    std::printf("[Preview] VICAP channel %d -> %s, %dx%d; OSD at %d FPS\n",
                CHESS_PREVIEW_CHN_ID, cfg.preview_output.c_str(), cfg.cam_width, cfg.cam_height, cfg.preview_fps);
    return true;
#else
    (void)cfg;
    return false;
#endif
}

void DebugPreview::submit(InferenceResult& result) {
#ifndef K230_HOST_MOCK
    if (!impl_) return;
    Impl::Overlay overlay{result.timestamp_ms, std::move(result.preview_boxes), {},
                          result.stage2_calls, result.stage2_probe_ran};
    for (const auto& piece : result.pieces)
        if (piece.cls != PieceClass::Unknown) overlay.classified.push_back(piece);
    impl_->latest.try_push(std::move(overlay));
#else
    (void)result;
#endif
}

void DebugPreview::update_stats(float fps, unsigned uart_packets) {
#ifndef K230_HOST_MOCK
    if (!impl_) return;
    impl_->fps_tenths.store(static_cast<unsigned>(fps * 10 + 0.5f), std::memory_order_relaxed);
    impl_->uart_packets.store(uart_packets, std::memory_order_relaxed);
#else
    (void)fps;
    (void)uart_packets;
#endif
}

void DebugPreview::stop() { impl_.reset(); }

} // namespace chess
