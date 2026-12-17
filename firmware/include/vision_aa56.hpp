#pragma once
#include "piece_tracker.hpp"

namespace chess {
constexpr size_t AA56_MAX = 32;

inline uint16_t ccitt_false(const uint8_t *data, size_t len) {
    uint16_t crc = 0xffff;
    for (size_t i = 0; i < len; ++i) {
        crc ^= uint16_t(data[i]) << 8;
        for (int b = 0; b < 8; ++b)
            crc = uint16_t((crc << 1) ^ ((crc & 0x8000) ? 0x1021 : 0));
    }
    return crc;
}

// Protocol v1 of AA56. Only PX is commissioned. Never label uncalibrated data as MM.
inline std::vector<uint8_t> encode_aa56_px(uint32_t seq, uint32_t ms, float infer_ms,
                                           bool white, bool first,
                                           const std::vector<GroundPiece>& pieces) {
    const size_t n = std::min(AA56_MAX, pieces.size());
    const uint8_t flags = (pieces.size() > n ? 2 : 0) | (white ? 4 : 0) | (first ? 8 : 0);
    std::vector<uint8_t> buf{0xaa, 0x56, 1, flags};
    buf.reserve(18 + 8*n);
    auto u16 = [&](uint16_t x) {
        buf.push_back(uint8_t(x));
        buf.push_back(uint8_t(x >> 8));
    };
    auto u32 = [&](uint32_t x) { u16(uint16_t(x)); u16(uint16_t(x >> 16)); };
    auto pct = [](float x) {
        return uint8_t(std::isfinite(x) ? std::lround(std::clamp(x, 0.f, 1.f)*100) : 255);
    };
    u32(seq);
    u32(ms);
    u16(uint16_t(std::lround(std::clamp(infer_ms, 0.f, 65535.f))));
    buf.push_back(uint8_t(std::min<size_t>(255, pieces.size())));
    buf.push_back(uint8_t(n));
    for (size_t i = 0; i < n; ++i) {
        const auto& p = pieces[i];
        u16(uint16_t(std::lround((p.box.x1 + p.box.x2) * .5f)));
        u16(uint16_t(std::lround(p.box.y2)));
        buf.push_back(p.camp <= 1 ? p.camp : 255);
        buf.push_back(uint8_t(p.cls));
        buf.push_back(pct(p.box.score));
        buf.push_back(p.cls == PieceClass::Unknown ? 255 : pct(p.cls_conf));
    }
    u16(ccitt_false(buf.data(), buf.size()));
    return buf;
}
} // namespace chess
