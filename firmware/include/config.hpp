#pragma once

#include <array>
#include <cstdint>
#include <fstream>
#include <sstream>
#include <string>
#include <algorithm>
#include <cctype>
#include <cstdio>

namespace chess {

struct RectI {
    int x = 0;
    int y = 0;
    int w = 0;
    int h = 0;
};

struct AppConfig {
    // [system]
    // 运行模式：
    //   0 = 无模型硬件自检 + 60fps测速 + 串口发测试包 + 保存少量标定样张 (当前没训模型直接用!)
    //   1 = 无模型真车数据集自动采集模式 (按间隔连拍 BMP 到 dump_dir)
    //   2 = 正式比赛二阶段 AI 推理模式 (需 /sdcard/det.kmodel 与 /sdcard/cls.kmodel)
    int run_mode = 0;
    // 0 = 红方(甲队), 1 = 白方(乙队)
    int own_camp = 0;
    bool print_fps = true;

    // [dump] 无模型自检 / 采集数据集存图配置
    std::string dump_dir = "/sdcard/calib_imgs";
    int dump_interval_ms = 1000;
    int dump_max_count = 5;

    // [camera]
    int sensor_type = 0;         // 0=GC2093_1280x720_60FPS, 1=OV5647_1280x720_60FPS
    int cam_width = 1280;
    int cam_height = 720;
    int cam_fps = 60;
    int preview_fps = 0;
    std::string preview_output = "hdmi";
    bool probe_stage2 = false;
    int exposure_us = 6000;      // 锁定短曝光 <= 8000 us 防止高速拖影
    float analog_gain = 4.0f;
    float top_crop_ratio = 0.0f; // v2.0 与 Letterbox 384x384 对齐，默认不裁顶(0.0)；如微调裁顶模型可改 0.25

    // [models]
    std::string det_kmodel = "/sdcard/det.kmodel";
    std::string cls_kmodel = "/sdcard/cls.kmodel";
    int det_in_w = 384;
    int det_in_h = 384;
    int cls_in_size = 96;
    float det_conf_thresh = 0.45f;
    float det_nms_iou = 0.45f;
    float cls_conf_thresh = 0.55f;
    float cls_pad_ratio = 1.12f; // 阶段2抠图外扩 12% 正方形，与 ResNet-18 训练 100% 对齐
    int max_cls_per_frame = 3;   // 每帧最多送入阶段2的未知棋子数

    // [slot] 画面底部 U 型限位槽固定俯视复核区域（基于 cam_width x cam_height 像素坐标）
    RectI slot_roi{520, 560, 240, 160};
    bool enable_slot_check = true;

    // [homography] 图像像素 (u, v) -> 车体地面坐标 (x_mm前正, y_mm左正) 的 3x3 单应性矩阵
    std::array<double, 9> H = {
        1.0, 0.0, 0.0,
        0.0, 1.0, 0.0,
        0.0, 0.0, 1.0
    };

    // [uart] K230 -> 树莓派通信串口
    std::string uart_dev = "/dev/uart2";
    int uart_baud = 921600;
    std::string uart_protocol = "aa55";
};

inline std::string trim_str(const std::string& s) {
    size_t b = 0;
    while (b < s.size() && std::isspace(static_cast<unsigned char>(s[b]))) ++b;
    size_t e = s.size();
    while (e > b && std::isspace(static_cast<unsigned char>(s[e - 1]))) --e;
    return s.substr(b, e - b);
}

inline bool parse_homography(const std::string& val, std::array<double, 9>& out) {
    std::string cleaned = val;
    for (char& c : cleaned) {
        if (c == ',' || c == ';') c = ' ';
    }
    std::istringstream iss(cleaned);
    std::array<double, 9> tmp{};
    for (int i = 0; i < 9; ++i) {
        if (!(iss >> tmp[i])) return false;
    }
    out = tmp;
    return true;
}

inline bool parse_rect(const std::string& val, RectI& out) {
    std::string cleaned = val;
    for (char& c : cleaned) {
        if (c == ',' || c == ';') c = ' ';
    }
    std::istringstream iss(cleaned);
    RectI tmp{};
    if (!(iss >> tmp.x >> tmp.y >> tmp.w >> tmp.h)) return false;
    out = tmp;
    return true;
}

inline bool load_config_file(const std::string& path, AppConfig& cfg) {
    std::ifstream ifs(path);
    if (!ifs.is_open()) {
        std::fprintf(stderr, "[Config] Cannot open %s, using defaults.\n", path.c_str());
        return false;
    }

    std::string line;
    std::string section;
    while (std::getline(ifs, line)) {
        auto hash_pos = line.find('#');
        if (hash_pos != std::string::npos) line = line.substr(0, hash_pos);
        line = trim_str(line);
        if (line.empty()) continue;

        if (line.front() == '[' && line.back() == ']') {
            section = trim_str(line.substr(1, line.size() - 2));
            continue;
        }

        auto eq = line.find('=');
        if (eq == std::string::npos) continue;
        std::string key = trim_str(line.substr(0, eq));
        std::string val = trim_str(line.substr(eq + 1));

        try {
            if (section == "system") {
                if (key == "run_mode") cfg.run_mode = std::stoi(val);
                else if (key == "own_camp") cfg.own_camp = std::stoi(val);
                else if (key == "print_fps") cfg.print_fps = (val == "1" || val == "true");
            } else if (section == "dump") {
                if (key == "dump_dir") cfg.dump_dir = val;
                else if (key == "dump_interval_ms") cfg.dump_interval_ms = std::stoi(val);
                else if (key == "dump_max_count") cfg.dump_max_count = std::stoi(val);
            } else if (section == "camera") {
                if (key == "sensor_type") cfg.sensor_type = std::stoi(val);
                else if (key == "cam_width") cfg.cam_width = std::stoi(val);
                else if (key == "cam_height") cfg.cam_height = std::stoi(val);
                else if (key == "fps") cfg.cam_fps = std::stoi(val);
                else if (key == "exposure_us") cfg.exposure_us = std::stoi(val);
                else if (key == "analog_gain") cfg.analog_gain = std::stof(val);
                else if (key == "top_crop_ratio") cfg.top_crop_ratio = std::stof(val);
            } else if (section == "preview") {
                if (key == "fps") cfg.preview_fps = std::stoi(val);
                else if (key == "output") cfg.preview_output = val;
            } else if (section == "models") {
                if (key == "det_kmodel") cfg.det_kmodel = val;
                else if (key == "cls_kmodel") cfg.cls_kmodel = val;
                else if (key == "det_in_w") cfg.det_in_w = std::stoi(val);
                else if (key == "det_in_h") cfg.det_in_h = std::stoi(val);
                else if (key == "cls_in_size") cfg.cls_in_size = std::stoi(val);
                else if (key == "det_conf_thresh") cfg.det_conf_thresh = std::stof(val);
                else if (key == "det_nms_iou") cfg.det_nms_iou = std::stof(val);
                else if (key == "cls_conf_thresh") cfg.cls_conf_thresh = std::stof(val);
                else if (key == "cls_pad_ratio") cfg.cls_pad_ratio = std::stof(val);
                else if (key == "max_cls_per_frame") cfg.max_cls_per_frame = std::stoi(val);
            } else if (section == "slot") {
                if (key == "slot_roi") parse_rect(val, cfg.slot_roi);
                else if (key == "enable_slot_check") cfg.enable_slot_check = (val == "1" || val == "true");
            } else if (section == "homography") {
                if (key == "H") parse_homography(val, cfg.H);
            } else if (section == "uart") {
                if (key == "uart_protocol") cfg.uart_protocol = val;
                else if (key == "uart_dev") cfg.uart_dev = val;
                else if (key == "uart_baud") cfg.uart_baud = std::stoi(val);
            }
        } catch (...) {
            std::fprintf(stderr, "[Config] Warning: invalid value for [%s] %s = %s\n",
                         section.c_str(), key.c_str(), val.c_str());
        }
    }
    return true;
}

} // namespace chess
