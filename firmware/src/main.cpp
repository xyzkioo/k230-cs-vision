#include <atomic>
#include <chrono>
#include <csignal>
#include <cstdio>
#include <filesystem>
#include <memory>
#include <string_view>
#include <thread>
#include <algorithm>
#include <cmath>

#include "config.hpp"
#include "camera_capture.hpp"
#include "ai_pipeline.hpp"
#include "debug_preview.hpp"
#include "uart_protocol.hpp"
#include "piece_tracker.hpp"
#include "image_dump.hpp"
#include "vision_aa56.hpp"

using namespace chess;

namespace {
std::atomic<bool> g_running{true};
constexpr auto kBenchmarkDuration = std::chrono::seconds(16);

struct BenchmarkWindow {
    float seconds;
    int frames;
    float infer_ms;
    float ai2d_ms;
    float detector_ms;
};

void signal_handler(int) {
    g_running.store(false);
}

const char* run_mode_name(int mode) {
    switch (mode) {
        case 0: return "SELFTEST (无模型: 60fps采图+串口心跳联调+标定样张)";
        case 1: return "DATASET  (无模型: 真车视角自动连拍数据集)";
        case 2: return "INFER    (正式比赛: 3线程二阶段AI推理)";
        default: return "UNKNOWN";
    }
}

void ensure_dir(const std::string& dir) {
    std::error_code ec;
    std::filesystem::create_directories(dir, ec);
}

int run_bringup_or_dataset(const AppConfig& cfg, CameraCapture& cam, UartSender& uart) {
    if (cfg.dump_max_count > 0) {
        ensure_dir(cfg.dump_dir);
    }

    int fps_cnt = 0;
    int saved_cnt = 0;
    uint32_t last_dump_ms = 0;
    auto last_stat = std::chrono::steady_clock::now();
#ifdef K230_HOST_MOCK
    const auto start_tp = last_stat;
#endif

    std::printf("[Bringup] Running mode=%d. DumpDir=%s (interval=%dms, max=%d)\n",
                cfg.run_mode, cfg.dump_dir.c_str(), cfg.dump_interval_ms, cfg.dump_max_count);

    while (g_running.load()) {
        RawFrame f{};
        if (!cam.grab_frame(f, 100)) continue;

        if (cfg.dump_max_count > 0 && saved_cnt < cfg.dump_max_count &&
            (last_dump_ms == 0 || (f.timestamp_ms - last_dump_ms) >= static_cast<uint32_t>(cfg.dump_interval_ms))) {
            if (f.virt_addr != nullptr) {
                char fname[256];
                std::snprintf(fname, sizeof(fname), "%s/frame_%04d.bmp", cfg.dump_dir.c_str(), saved_cnt);
                if (save_rgbp888_as_bmp(fname, f.virt_addr, f.width, f.height)) {
                    saved_cnt++;
                    last_dump_ms = f.timestamp_ms;
                    std::printf("[Dump] Saved %s (%d/%d)\n", fname, saved_cnt, cfg.dump_max_count);
                }
            } else {
                saved_cnt++;
                last_dump_ms = f.timestamp_ms;
            }
        }

        const uint32_t ts_ms = f.timestamp_ms;
        cam.release_frame(f);

        if (cfg.run_mode == 0) {
            std::vector<TargetWire> test_targets;
            TargetWire t1{};
            t1.x_mm = 650;
            t1.y_mm = static_cast<int16_t>(std::lround(120.0 * std::sin(ts_ms * 0.003)));
            t1.camp_cls = pack_camp_cls(static_cast<uint8_t>(cfg.own_camp), PieceClass::General);
            t1.conf_pct = 99;
            test_targets.push_back(t1);

            auto pkt = encode_vision_packet(
                static_cast<uint16_t>(ts_ms & 0xFFFF),
                SlotStatus::Empty,
                PieceClass::Unknown,
                false, 0, 0,
                test_targets);
            uart.send(pkt.data(), pkt.size());
        }

        if (cfg.run_mode == 1 && cfg.dump_max_count > 0 && saved_cnt >= cfg.dump_max_count) {
            std::printf("[Dataset] Done! Captured all %d frames into %s\n", saved_cnt, cfg.dump_dir.c_str());
            break;
        }

        fps_cnt++;
        auto now = std::chrono::steady_clock::now();
        float elapsed = std::chrono::duration<float>(now - last_stat).count();
        if (cfg.print_fps && elapsed >= 1.0f) {
            std::printf("[Bringup] Camera FPS=%.1f | SavedBMP=%d/%d | UART=%s\n",
                        fps_cnt / elapsed, saved_cnt, cfg.dump_max_count,
                        cfg.run_mode == 0 ? "TX_ACTIVE" : "IDLE");
            fps_cnt = 0;
            last_stat = now;
        }

#ifdef K230_HOST_MOCK
        if (std::chrono::duration<float>(now - start_tp).count() >= 1.2f) {
            break;
        }
#endif
    }
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    std::signal(SIGINT, signal_handler);
    std::signal(SIGTERM, signal_handler);

    const bool record_benchmark = argc == 4 && std::string_view(argv[2]) == "--log";
    const bool probe_stage2 = argc == 3 && std::string_view(argv[2]) == "--probe-stage2";
    if (argc > 2 && !record_benchmark && !probe_stage2) {
        std::fprintf(stderr, "Usage: %s [config.txt [--log new-log.csv | --probe-stage2]]\n", argv[0]);
        return 2;
    }
    std::unique_ptr<std::FILE, decltype(&std::fclose)> benchmark_log(nullptr, std::fclose);
    if (record_benchmark) {
        benchmark_log.reset(std::fopen(argv[3], "wx"));
        if (!benchmark_log) {
            std::perror(argv[3]);
            return 2;
        }
    }
    const std::string cfg_path = (argc >= 2) ? argv[1] : "/sdcard/config.txt";
    AppConfig cfg{};
    const bool config_loaded = load_config_file(cfg_path, cfg);
    cfg.probe_stage2 = probe_stage2;
    const bool aa56 = cfg.uart_protocol == "aa56";
    if ((!aa56 && cfg.uart_protocol != "aa55") ||
        (aa56 && (cfg.run_mode != 2 || cfg.enable_slot_check || cfg.H != AppConfig{}.H ||
                  (cfg.own_camp != 0 && cfg.own_camp != 1)))) {
        std::fputs("[UART] Select aa55 or aa56 (mode 2, slot off, identity H, camp 0/1)\n", stderr);
        return 2;
    }
    if (cfg.preview_fps < 0 || cfg.preview_fps > 15 ||
        (cfg.preview_fps && (cfg.run_mode != 2 || cfg.cam_width <= 0 ||
         cfg.cam_height <= 0 || cfg.cam_width % 16 || cfg.cam_height % 2))) {
        std::fprintf(stderr, "[Preview] Use run_mode=2, FPS 0–15, width multiple of 16 and even height\n");
        return 2;
    }
    if (record_benchmark) {
#ifdef K230_HOST_MOCK
        std::fputs("# backend=host_mock\n", benchmark_log.get());
#endif
        if (!config_loaded) {
            std::fputs("# failed: cannot read configuration\n", benchmark_log.get());
            return 2;
        }
        std::fprintf(benchmark_log.get(), "# input=%dx%d camera=%dx%d config=%s\n",
                     cfg.det_in_w, cfg.det_in_h, cfg.cam_width, cfg.cam_height, cfg_path.c_str());
        if (cfg.run_mode != 2) {
            std::fputs("# failed: benchmark mode requires run_mode=2\n", benchmark_log.get());
            return 2;
        }
        if (std::fflush(benchmark_log.get()) != 0) {
            std::perror(argv[3]);
            return 2;
        }
    }

    std::printf("=========================================================\n");
    std::printf(" 01Studio K230 RT-Smart Chess Vision (v2.0)\n");
    std::printf(" Mode   : %d - %s\n", cfg.run_mode, run_mode_name(cfg.run_mode));
    if (aa56) std::puts("[UART] AA56 v1 PX max_targets=32 CRC16/CCITT-FALSE");
    std::printf(" Config : %s | Camp=%s | %dx%d@%dfps | Exp=%dus\n",
                cfg_path.c_str(), cfg.own_camp == 0 ? "RED" : "WHITE",
                cfg.cam_width, cfg.cam_height, cfg.cam_fps, cfg.exposure_us);
    std::printf("=========================================================\n");

    CameraCapture cam(cfg);
    DebugPreview preview;
    if (!cam.init(cfg.preview_fps ? &preview : nullptr)) {
        if (benchmark_log) std::fputs("# failed: camera init\n", benchmark_log.get());
        std::fprintf(stderr, "[Main] Camera init failed! Check sensor_type in config.txt & k230_board_cfg.hpp\n");
        return -1;
    }

    UartSender uart;
    if (!record_benchmark && cfg.uart_baud > 0 && !uart.open(cfg.uart_dev, cfg.uart_baud)) {
        std::fprintf(stderr, "[Main] Warning: UART open failed (%s), continuing headless.\n",
                     cfg.uart_dev.c_str());
    }

    if (cfg.run_mode == 0 || cfg.run_mode == 1) {
        int rc = run_bringup_or_dataset(cfg, cam, uart);
        uart.close();
        cam.deinit();
        std::printf("[Main] Clean exit (rc=%d).\n", rc);
        return rc;
    }

    TwoStageAiPipeline ai(cfg);
    if (!ai.init()) {
        if (benchmark_log) std::fputs("# failed: AI pipeline init\n", benchmark_log.get());
        std::fprintf(stderr, "[Main] AI pipeline init failed! Make sure det.kmodel & cls.kmodel exist,\n");
        std::fprintf(stderr, "       or set run_mode = 0 in /sdcard/config.txt for no-model bringup.\n");
        preview.stop();
        uart.close();
        cam.deinit();
        return -2;
    }

    LatestSlot<RawFrame> frame_slot;
    LatestSlot<InferenceResult> result_slot;
    std::vector<BenchmarkWindow> benchmark_windows;
    if (benchmark_log) benchmark_windows.reserve(kBenchmarkDuration.count());

    std::thread th_capture([&]() {
        while (g_running.load()) {
            RawFrame f{};
            if (!cam.grab_frame(f, 100)) continue;
            if (!g_running.load()) {
                cam.release_frame(f);
                break;
            }
            RawFrame dropped{};
            if (frame_slot.push_and_return_dropped(std::move(f), dropped)) {
                cam.release_frame(dropped);
            }
        }
        frame_slot.wake_all();
    });

    std::thread th_infer([&]() {
        PieceClassCache cache(/*match_radius_mm=*/45, /*ttl_ms=*/220);
        while (g_running.load()) {
            RawFrame f{};
            if (!frame_slot.wait_pop(f, g_running)) break;

            InferenceResult res{};
            bool ok = ai.run_frame(f, cache, res);
            cam.release_frame(f);

            if (ok) {
                preview.submit(res);
                result_slot.push(std::move(res));
            }
        }
        result_slot.wake_all();
    });

    std::thread th_comm([&]() {
        int fps_cnt = 0;
        unsigned uart_packets = 0;
        uint32_t seq = 0;
        bool first = true;
        auto last_tx = std::chrono::steady_clock::now();
        unsigned stage2_calls = 0;
        unsigned probe_calls = 0;
        float sum_infer_ms = 0.0f;
        float sum_ai2d_ms = 0.0f;
        float sum_detector_ms = 0.0f;
        auto last_stat = std::chrono::steady_clock::now();

        while (g_running.load()) {
            InferenceResult res{};
            if (!result_slot.wait_pop(res, g_running)) break;

            std::sort(res.pieces.begin(), res.pieces.end(), [&](const GroundPiece& a, const GroundPiece& b) {
                const bool a_own = (a.camp == static_cast<uint8_t>(cfg.own_camp));
                const bool b_own = (b.camp == static_cast<uint8_t>(cfg.own_camp));
                if (a_own != b_own) return a_own;
                const float da = std::hypot(static_cast<float>(a.x_mm), static_cast<float>(a.y_mm)) + 150.0f;
                const float db = std::hypot(static_cast<float>(b.x_mm), static_cast<float>(b.y_mm)) + 150.0f;
                const float pa = static_cast<float>(piece_class_to_score(a.cls)) / da;
                const float pb = static_cast<float>(piece_class_to_score(b.cls)) / db;
                return pa > pb;
            });

            const size_t sent_count = std::min(res.pieces.size(), aa56 ? AA56_MAX : MAX_REPORT_TARGETS);
            const auto tx_time = std::chrono::steady_clock::now();
            if (!aa56 || cfg.uart_baud != 230400 || first ||
                tx_time - last_tx >= std::chrono::milliseconds(100)) {
                std::vector<uint8_t> pkt;
                if (aa56) {
                    pkt = encode_aa56_px(seq, res.timestamp_ms, res.infer_ms,
                                         cfg.own_camp == 1, first, res.pieces);
                } else {
                    std::vector<TargetWire> wire_targets;
                    wire_targets.reserve(MAX_REPORT_TARGETS);
                    for (const auto& gp : res.pieces) {
                        if (wire_targets.size() >= MAX_REPORT_TARGETS) break;
                        TargetWire tw{};
                        tw.x_mm = gp.x_mm;
                        tw.y_mm = gp.y_mm;
                        tw.camp_cls = pack_camp_cls(gp.camp, gp.cls);
                        tw.conf_pct = static_cast<uint8_t>(std::clamp(static_cast<int>(gp.conf * 100.0f), 0, 100));
                        wire_targets.push_back(tw);
                    }

                    pkt = encode_vision_packet(
                        static_cast<uint16_t>(res.timestamp_ms & 0xFFFF),
                        res.slot_status,
                        res.slot_cls,
                        res.enemy_seen,
                        res.enemy_x_mm,
                        res.enemy_y_mm,
                        wire_targets);
                }
                ++seq;
                if (uart.send(pkt.data(), pkt.size())) {
                    // Bounded startup trace for replay without a UART receiver.
                    if (aa56 && (first || seq == 101 || seq == 251)) {
                        constexpr char digits[] = "0123456789ABCDEF";
                        std::string hex;
                        hex.reserve(2 * pkt.size());
                        for (uint8_t byte : pkt) {
                            hex += digits[byte >> 4];
                            hex += digits[byte & 15];
                        }
                        std::printf("[AA56-TX] %s\n", hex.c_str());
                    }
                    ++uart_packets;
                    first = false;
                    last_tx = tx_time;
                }
            }
            stage2_calls += res.stage2_calls;
            probe_calls += res.stage2_probe_ran;

            fps_cnt++;
            sum_infer_ms += res.infer_ms;
            sum_ai2d_ms += res.detector_ai2d_ms;
            sum_detector_ms += res.detector_run_ms;
            auto now = std::chrono::steady_clock::now();
            float elapsed = std::chrono::duration<float>(now - last_stat).count();
            if (elapsed >= 1.0f && (benchmark_log || cfg.print_fps || cfg.preview_fps || probe_stage2)) {
                const float mean_infer = sum_infer_ms / fps_cnt;
                preview.update_stats(fps_cnt / elapsed, uart_packets);
                if (benchmark_log) {
                    benchmark_windows.push_back({elapsed, fps_cnt, mean_infer,
                                                 sum_ai2d_ms / fps_cnt, sum_detector_ms / fps_cnt});
                } else {
                    std::printf("[Vision] FPS=%.1f | AvgInfer=%.2f ms | Targets=%zu | Slot=%d | Stage2Calls=%u | Probe=%u | UART_TX=%u\n",
                                fps_cnt / elapsed, mean_infer, sent_count,
                                static_cast<int>(res.slot_status), stage2_calls, probe_calls, uart_packets);
                }
                fps_cnt = 0;
                uart_packets = 0;
                stage2_calls = 0;
                probe_calls = 0;
                sum_infer_ms = 0.0f;
                sum_ai2d_ms = 0.0f;
                sum_detector_ms = 0.0f;
                last_stat = now;
            }
        }
    });

    if (benchmark_log) {
        const auto deadline = std::chrono::steady_clock::now() + kBenchmarkDuration;
        while (g_running.load() && std::chrono::steady_clock::now() < deadline) {
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        g_running.store(false);
    }
#ifdef K230_HOST_MOCK
    else {
        std::this_thread::sleep_for(std::chrono::milliseconds(1500));
        g_running.store(false);
    }
#endif
    if (!g_running.load()) {
        frame_slot.wake_all();
        result_slot.wake_all();
    }

    th_capture.join();
    th_infer.join();
    th_comm.join();
    preview.stop();

    RawFrame pending{};
    if (frame_slot.wait_pop(pending, g_running)) cam.release_frame(pending);
    uart.close();
    cam.deinit();
    if (benchmark_log) {
        std::fputs("elapsed_s,frames,fps,infer_ms,ai2d_ms,detector_run_ms\n", benchmark_log.get());
        for (const auto& window : benchmark_windows) {
            std::fprintf(benchmark_log.get(), "%.6f,%d,%.4f,%.4f,%.4f,%.4f\n",
                         window.seconds, window.frames, window.frames / window.seconds,
                         window.infer_ms, window.ai2d_ms, window.detector_ms);
        }
        std::fputs(benchmark_windows.empty() ? "# failed: no samples\n" : "# samples_written\n",
                   benchmark_log.get());
        const bool write_failed = std::ferror(benchmark_log.get()) != 0;
        const int close_status = std::fclose(benchmark_log.release());
        return !write_failed && close_status == 0 && !benchmark_windows.empty() ? 0 : 3;
    }
    std::printf("[Main] Clean exit.\n");
    return 0;
}
