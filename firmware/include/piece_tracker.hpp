#pragma once

#include <array>
#include <cmath>
#include <cstdint>
#include <vector>
#include <algorithm>
#include "uart_protocol.hpp"

namespace chess {

struct DetBox {
    float x1 = 0.0f;
    float y1 = 0.0f;
    float x2 = 0.0f;
    float y2 = 0.0f;
    float score = 0.0f;
    int class_id = 0; // 0=红棋, 1=白棋, 2=敌车(可选)
};

struct GroundPiece {
    int16_t x_mm = 0;
    int16_t y_mm = 0;
    uint8_t camp = 0;
    PieceClass cls = PieceClass::Unknown;
    float conf = 0.0f;
    DetBox box{};
    float cls_conf = 0.0f;
};

inline bool project_pixel_to_ground(const std::array<double, 9>& H,
                                    double u, double v,
                                    int16_t& x_mm, int16_t& y_mm) {
    const double w = H[6] * u + H[7] * v + H[8];
    if (std::fabs(w) < 1e-6) return false;
    const double gx = (H[0] * u + H[1] * v + H[2]) / w;
    const double gy = (H[3] * u + H[4] * v + H[5]) / w;
    if (gx < -3500.0 || gx > 3500.0 || gy < -3500.0 || gy > 3500.0) return false;
    x_mm = static_cast<int16_t>(std::lround(gx));
    y_mm = static_cast<int16_t>(std::lround(gy));
    return true;
}

class PieceClassCache {
public:
    struct Entry {
        int16_t x_mm = 0;
        int16_t y_mm = 0;
        uint8_t camp = 0;
        PieceClass cls = PieceClass::Unknown;
        float conf = 0.0f;
        uint32_t last_seen_ms = 0;
        uint32_t confirmed_at_ms = 0;
        uint32_t last_failed_ms = 0;
        uint32_t last_frame_seq = 0;
        int hits = 0;
        bool has_failed = false;
    };

    PieceClassCache(int match_radius_mm = 45, uint32_t ttl_ms = 220,
                    uint32_t reverify_ms = 3000, uint32_t fail_cooldown_ms = 400)
        : match_radius_sq_(match_radius_mm * match_radius_mm),
          ttl_ms_(ttl_ms),
          reverify_ms_(reverify_ms),
          fail_cooldown_ms_(fail_cooldown_ms) {}

    void begin_frame() {
        ++frame_seq_;
        if (frame_seq_ == 0) frame_seq_ = 1;
    }

    bool query_confirmed(int16_t x_mm, int16_t y_mm, uint8_t camp, uint32_t now_ms,
                         PieceClass& out_cls, float& out_conf, bool allow_reverify = true) {
        prune(now_ms);
        Entry* best = find_closest(x_mm, y_mm, camp, /*require_unclaimed=*/true);
        if (!best) return false;
        if (best->cls == PieceClass::Unknown || best->hits < 2) return false;
        if (allow_reverify && reverify_ms_ > 0 && (now_ms - best->confirmed_at_ms) >= reverify_ms_) {
            return false;
        }
        best->x_mm = x_mm;
        best->y_mm = y_mm;
        best->last_seen_ms = now_ms;
        best->last_frame_seq = frame_seq_;
        out_cls = best->cls;
        out_conf = best->conf;
        return true;
    }

    bool is_in_cooldown(int16_t x_mm, int16_t y_mm, uint8_t camp, uint32_t now_ms) {
        prune(now_ms);
        Entry* best = find_closest(x_mm, y_mm, camp, /*require_unclaimed=*/true);
        if (!best || !best->has_failed) return false;
        if ((now_ms - best->last_failed_ms) >= fail_cooldown_ms_) return false;
        best->x_mm = x_mm;
        best->y_mm = y_mm;
        best->last_seen_ms = now_ms;
        best->last_frame_seq = frame_seq_;
        return true;
    }

    void record_failure(int16_t x_mm, int16_t y_mm, uint8_t camp, uint32_t now_ms) {
        prune(now_ms);
        Entry* best = find_closest(x_mm, y_mm, camp, /*require_unclaimed=*/true);
        if (best) {
            best->x_mm = x_mm;
            best->y_mm = y_mm;
            best->last_seen_ms = now_ms;
            best->last_failed_ms = now_ms;
            best->last_frame_seq = frame_seq_;
            best->has_failed = true;
            return;
        }
        Entry ne{};
        ne.x_mm = x_mm;
        ne.y_mm = y_mm;
        ne.camp = camp;
        ne.cls = PieceClass::Unknown;
        ne.conf = 0.0f;
        ne.last_seen_ms = now_ms;
        ne.last_failed_ms = now_ms;
        ne.last_frame_seq = frame_seq_;
        ne.hits = 0;
        ne.has_failed = true;
        entries_.push_back(ne);
    }

    void update(int16_t x_mm, int16_t y_mm, uint8_t camp, PieceClass cls, float conf, uint32_t now_ms) {
        prune(now_ms);
        Entry* best = find_closest(x_mm, y_mm, camp, /*require_unclaimed=*/true);
        if (best) {
            best->x_mm = x_mm;
            best->y_mm = y_mm;
            best->last_seen_ms = now_ms;
            best->last_frame_seq = frame_seq_;
            best->has_failed = false;
            if (best->cls == cls) {
                best->hits = std::min(best->hits + 1, 10);
                best->conf = 0.5f * best->conf + 0.5f * conf;
                if (best->hits >= 2) best->confirmed_at_ms = now_ms;
            } else if (conf > best->conf || best->hits <= 1 ||
                       (reverify_ms_ > 0 && (now_ms - best->confirmed_at_ms) >= reverify_ms_)) {
                best->cls = cls;
                best->conf = conf;
                best->hits = 1;
                best->confirmed_at_ms = 0;
            }
            return;
        }
        Entry ne{};
        ne.x_mm = x_mm;
        ne.y_mm = y_mm;
        ne.camp = camp;
        ne.cls = cls;
        ne.conf = conf;
        ne.last_seen_ms = now_ms;
        ne.confirmed_at_ms = 0;
        ne.last_frame_seq = frame_seq_;
        ne.hits = 1;
        ne.has_failed = false;
        entries_.push_back(ne);
    }

    size_t size() const { return entries_.size(); }

private:
    Entry* find_closest(int16_t x_mm, int16_t y_mm, uint8_t camp, bool require_unclaimed) {
        Entry* best = nullptr;
        int best_dist_sq = match_radius_sq_ + 1;
        for (auto& e : entries_) {
            if (e.camp != camp) continue;
            if (require_unclaimed && e.last_frame_seq == frame_seq_) continue;
            const int dx = static_cast<int>(e.x_mm) - static_cast<int>(x_mm);
            const int dy = static_cast<int>(e.y_mm) - static_cast<int>(y_mm);
            const int dist_sq = dx * dx + dy * dy;
            if (dist_sq <= match_radius_sq_ && dist_sq < best_dist_sq) {
                best_dist_sq = dist_sq;
                best = &e;
            }
        }
        return best;
    }

    void prune(uint32_t now_ms) {
        entries_.erase(
            std::remove_if(entries_.begin(), entries_.end(),
                           [&](const Entry& e) { return (now_ms - e.last_seen_ms) > ttl_ms_; }),
            entries_.end());
    }

    int match_radius_sq_;
    uint32_t ttl_ms_;
    uint32_t reverify_ms_;
    uint32_t fail_cooldown_ms_;
    uint32_t frame_seq_ = 1;
    std::vector<Entry> entries_;
};

inline float calc_iou(const DetBox& a, const DetBox& b) {
    const float xx1 = std::max(a.x1, b.x1);
    const float yy1 = std::max(a.y1, b.y1);
    const float xx2 = std::min(a.x2, b.x2);
    const float yy2 = std::min(a.y2, b.y2);
    const float w = std::max(0.0f, xx2 - xx1);
    const float h = std::max(0.0f, yy2 - yy1);
    const float inter = w * h;
    const float area_a = std::max(0.0f, a.x2 - a.x1) * std::max(0.0f, a.y2 - a.y1);
    const float area_b = std::max(0.0f, b.x2 - b.x1) * std::max(0.0f, b.y2 - b.y1);
    const float denom = area_a + area_b - inter;
    return denom > 1e-6f ? (inter / denom) : 0.0f;
}

inline std::vector<DetBox> run_nms(std::vector<DetBox>& boxes, float iou_thresh) {
    std::sort(boxes.begin(), boxes.end(),
              [](const DetBox& a, const DetBox& b) { return a.score > b.score; });
    std::vector<DetBox> kept;
    std::vector<bool> suppressed(boxes.size(), false);
    for (size_t i = 0; i < boxes.size(); ++i) {
        if (suppressed[i]) continue;
        kept.push_back(boxes[i]);
        for (size_t j = i + 1; j < boxes.size(); ++j) {
            if (suppressed[j]) continue;
            if (boxes[i].class_id == boxes[j].class_id && calc_iou(boxes[i], boxes[j]) > iou_thresh) {
                suppressed[j] = true;
            }
        }
    }
    return kept;
}

} // namespace chess
