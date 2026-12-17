#include "camera_capture.hpp"
#include "debug_preview.hpp"
#include "k230_board_cfg.hpp"
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <thread>

#ifndef K230_HOST_MOCK
#include "mpi_sys_api.h"
#include "mpi_vb_api.h"
#include "mpi_vicap_api.h"
#endif

namespace chess {

static uint32_t monotonic_ms() {
    using namespace std::chrono;
    return static_cast<uint32_t>(
        duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count());
}

CameraCapture::CameraCapture(const AppConfig& cfg) : cfg_(cfg) {}

CameraCapture::~CameraCapture() {
    deinit();
}

bool CameraCapture::init(DebugPreview* display) {
#ifdef K230_HOST_MOCK
    (void)display;
    std::printf("[Camera][MOCK] Initialized %dx%d @ %d FPS (exp=%d us)\n",
                cfg_.cam_width, cfg_.cam_height, cfg_.cam_fps, cfg_.exposure_us);
    initialized_ = true;
    return true;
#else
    k_vb_config vb_cfg{};
    vb_cfg.max_pool_cnt = 64;

    if (kd_mpi_vb_set_config(&vb_cfg) != 0 || kd_mpi_vb_init() != 0) {
        std::fprintf(stderr, "[Camera] kd_mpi_vb_init failed!\n");
        return false;
    }
    vb_initialized_ = true;

    k_vicap_sensor_type sensor = (cfg_.sensor_type == 0)
        ? CHESS_SENSOR_GC2093_ENUM
        : CHESS_SENSOR_OV5647_ENUM;

    k_vicap_sensor_info sensor_info{};
    if (kd_mpi_vicap_get_sensor_info(sensor, &sensor_info) != 0) {
        std::fprintf(stderr, "[Camera] Failed to get sensor info for type=%d\n", cfg_.sensor_type);
        return false;
    }

    k_vicap_dev_attr dev_attr{};
    dev_attr.acq_win.width = sensor_info.width;
    dev_attr.acq_win.height = sensor_info.height;
    dev_attr.mode = VICAP_WORK_ONLINE_MODE;
    dev_attr.pipe_ctrl.data = 0xFFFFFFFF;
    dev_attr.pipe_ctrl.bits.ae_enable = cfg_.exposure_us <= 0;
    dev_attr.pipe_ctrl.bits.af_enable = 0;
    dev_attr.pipe_ctrl.bits.ahdr_enable = 0;
    dev_attr.pipe_ctrl.bits.dnr3_enable = 0;
    dev_attr.sensor_info = sensor_info;
    dev_attr.buffer_pool_id = VB_INVALID_POOLID;

    if (kd_mpi_vicap_set_dev_attr(CHESS_VICAP_DEV_ID, dev_attr) != 0) {
        std::fprintf(stderr, "[Camera] set_dev_attr failed!\n");
        return false;
    }

    k_vicap_chn_attr chn_attr{};
    chn_attr.out_win.width = cfg_.cam_width;
    chn_attr.out_win.height = cfg_.cam_height;
    chn_attr.crop_win = dev_attr.acq_win;
    chn_attr.scale_win = chn_attr.out_win;
    chn_attr.crop_enable = K_FALSE;
    chn_attr.scale_enable = (cfg_.cam_width != static_cast<int>(sensor_info.width) ||
                             cfg_.cam_height != static_cast<int>(sensor_info.height))
                                ? K_TRUE
                                : K_FALSE;
    chn_attr.chn_enable = K_TRUE;
    chn_attr.pix_format = PIXEL_FORMAT_RGB_888_PLANAR;
    chn_attr.buffer_num = 4;
    chn_attr.buffer_size = static_cast<k_u32>(cfg_.cam_width) * cfg_.cam_height * 3;
    chn_attr.buffer_pool_id = VB_INVALID_POOLID;
    chn_attr.fps = cfg_.cam_fps > 0 && cfg_.cam_fps < sensor_info.fps ? cfg_.cam_fps : 0;

    if (kd_mpi_vicap_set_chn_attr(CHESS_VICAP_DEV_ID, CHESS_VICAP_CHN_ID, chn_attr) != 0) {
        std::fprintf(stderr, "[Camera] set_chn_attr failed!\n");
        return false;
    }

    if (cfg_.preview_fps > 0) {
        auto preview = chn_attr;
        const int pv_w = std::min(cfg_.cam_width, 640);
        const int pv_h = std::min(cfg_.cam_height, 360);
        preview.out_win.width = pv_w;
        preview.out_win.height = pv_h;
        preview.scale_win = preview.out_win;
        preview.pix_format = PIXEL_FORMAT_YUV_SEMIPLANAR_420;
        preview.scale_enable = K_TRUE;
        preview.buffer_size = (static_cast<k_u32>(pv_w) * pv_h * 3 / 2 + 4095u) & ~4095u;
        preview.alignment = 12;
        preview.fps = cfg_.preview_fps;
        if (kd_mpi_vicap_set_chn_attr(CHESS_VICAP_DEV_ID, CHESS_PREVIEW_CHN_ID, preview) != 0) {
            std::fprintf(stderr, "[Camera] Preview channel configuration failed\n");
            return false;
        }
    }

    if (kd_mpi_vicap_set_database_parse_mode(CHESS_VICAP_DEV_ID, VICAP_DATABASE_PARSE_XML_JSON) != 0 ||
        kd_mpi_vicap_init(CHESS_VICAP_DEV_ID) != 0) {
        std::fprintf(stderr, "[Camera] VICAP init failed!\n");
        return false;
    }
    vicap_initialized_ = true;
    if (display && !display->start(cfg_))
        std::fprintf(stderr, "[Preview] Display unavailable; continuing without display\n");
    if (kd_mpi_vicap_start_stream(CHESS_VICAP_DEV_ID) != 0) {
        std::fprintf(stderr, "[Camera] vicap start_stream failed!\n");
        return false;
    }

    if (cfg_.exposure_us > 0) {
        k_sensor_intg_time exposure{};
        exposure.intg_time[0] = static_cast<float>(cfg_.exposure_us) / 1e6f;
        k_sensor_gain gain{};
        gain.gain[0] = cfg_.analog_gain;
        const auto exposure_result = kd_mpi_vicap_intg_time_set(CHESS_VICAP_DEV_ID, exposure);
        const auto gain_result = kd_mpi_vicap_again_set(CHESS_VICAP_DEV_ID, gain);
        if (exposure_result != 0 || gain_result != 0) {
            std::fprintf(stderr, "[Camera] Manual exposure/gain failed (%d, %d)\n",
                         exposure_result, gain_result);
        }
    }

    initialized_ = true;
    std::printf("[Camera] VICAP %dx%d @ %d FPS started (exp=%d us, gain=%.1f)\n",
                cfg_.cam_width, cfg_.cam_height, cfg_.cam_fps, cfg_.exposure_us, cfg_.analog_gain);
    return true;
#endif
}

void CameraCapture::deinit() {
#ifndef K230_HOST_MOCK
    if (initialized_) kd_mpi_vicap_stop_stream(CHESS_VICAP_DEV_ID);
    if (vicap_initialized_) kd_mpi_vicap_deinit(CHESS_VICAP_DEV_ID);
    if (vb_initialized_) kd_mpi_vb_exit();
    vicap_initialized_ = false;
    vb_initialized_ = false;
#endif
    initialized_ = false;
}

bool CameraCapture::grab_frame(RawFrame& frame, int timeout_ms) {
    if (!initialized_) return false;
#ifdef K230_HOST_MOCK
    (void)timeout_ms;
    std::this_thread::sleep_for(std::chrono::milliseconds(1000 / std::max(1, cfg_.cam_fps)));
    frame.timestamp_ms = monotonic_ms();
    frame.width = cfg_.cam_width;
    frame.height = cfg_.cam_height;
    frame.byte_size = 0;
    frame.vicap_pool_handle = static_cast<int>(++mock_seq_);
    return true;
#else
    auto& vf_info = frame.vicap_frame;
    if (kd_mpi_vicap_dump_frame(CHESS_VICAP_DEV_ID, CHESS_VICAP_CHN_ID,
                                VICAP_DUMP_YUV, &vf_info, timeout_ms) != 0) {
        return false;
    }
    frame.timestamp_ms = monotonic_ms();
    frame.width = static_cast<int>(vf_info.v_frame.width);
    frame.height = static_cast<int>(vf_info.v_frame.height);
    frame.phys_addr = vf_info.v_frame.phys_addr[0];
    static bool logged_layout = false;
    if (!logged_layout) {
        logged_layout = true;
        const auto p0 = vf_info.v_frame.phys_addr[0];
        const auto p1 = vf_info.v_frame.phys_addr[1];
        const auto p2 = vf_info.v_frame.phys_addr[2];
        std::printf("[Camera] chn0 frame %dx%d fmt=%d stride=(%u,%u,%u) phys=(0x%llx,0x%llx,0x%llx) diff=(%lld,%lld) plane=%u\n",
                    frame.width, frame.height, static_cast<int>(vf_info.v_frame.pixel_format),
                    vf_info.v_frame.stride[0], vf_info.v_frame.stride[1], vf_info.v_frame.stride[2],
                    static_cast<unsigned long long>(p0), static_cast<unsigned long long>(p1),
                    static_cast<unsigned long long>(p2),
                    static_cast<long long>(p1 - p0), static_cast<long long>(p2 - p1),
                    static_cast<unsigned>(frame.width * frame.height));
        std::fflush(stdout);
    }
    frame.byte_size = static_cast<size_t>(frame.width) * frame.height * 3;
    frame.virt_addr = static_cast<uint8_t*>(
        kd_mpi_sys_mmap(frame.phys_addr, frame.byte_size));
    if (!frame.virt_addr) {
        release_frame(frame);
        return false;
    }
    frame.vicap_pool_handle = static_cast<int>(vf_info.pool_id);
    return true;
#endif
}

void CameraCapture::release_frame(RawFrame& frame) {
#ifndef K230_HOST_MOCK
    if (frame.virt_addr) {
        kd_mpi_sys_munmap(frame.virt_addr, frame.byte_size);
        frame.virt_addr = nullptr;
    }
    if (frame.phys_addr != 0) {
        kd_mpi_vicap_dump_release(CHESS_VICAP_DEV_ID, CHESS_VICAP_CHN_ID, &frame.vicap_frame);
        frame.phys_addr = 0;
    }
#else
    (void)frame;
#endif
}

} // namespace chess
