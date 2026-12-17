#pragma once

#include <cstdint>
#include <cstring>
#include <vector>
#include <string>

namespace chess {

constexpr uint8_t FRAME_HEAD_0 = 0xAA;
constexpr uint8_t FRAME_HEAD_1 = 0x55;
constexpr size_t MAX_REPORT_TARGETS = 6;

enum class SlotStatus : uint8_t {
    Empty = 0,
    OwnPiece = 1,
    EnemyPiece = 2,
};

enum class PieceClass : uint8_t {
    Unknown = 0,
    General = 1, // 帅/将 (10分)
    Chariot = 2, // 车 (5分)
    Horse = 3,   // 马 (3分)
    Cannon = 4,  // 炮 (3分)
    Minor = 5,   // 相/仕/兵 (1~2分)
    AdvisorElephant = 6,
    Pawn = 7,
};

inline uint8_t piece_class_to_score(PieceClass cls) {
    switch (cls) {
        case PieceClass::General: return 10;
        case PieceClass::Chariot: return 5;
        case PieceClass::Horse:   return 3;
        case PieceClass::Cannon:  return 3;
        case PieceClass::AdvisorElephant: return 2;
        case PieceClass::Pawn:
        case PieceClass::Minor:   return 1;
        default:                  return 2;
    }
}

inline uint8_t pack_camp_cls(uint8_t camp, PieceClass cls) {
    return static_cast<uint8_t>(((camp & 0x0F) << 4) | (static_cast<uint8_t>(cls) & 0x0F));
}

#pragma pack(push, 1)
struct TargetWire {
    int16_t x_mm;
    int16_t y_mm;
    uint8_t camp_cls;
    uint8_t conf_pct;
};

struct VisionPacketHeader {
    uint8_t head0;
    uint8_t head1;
    uint16_t seq_ms;
    uint8_t slot_status;
    uint8_t slot_cls;
    uint8_t enemy_flag;
    int16_t enemy_x_mm;
    int16_t enemy_y_mm;
    uint8_t target_cnt;
};
#pragma pack(pop)

inline uint8_t calc_crc8(const uint8_t* data, size_t len) {
    uint8_t crc = 0x00;
    for (size_t i = 0; i < len; ++i) {
        crc ^= data[i];
        for (int b = 0; b < 8; ++b) {
            if (crc & 0x80) {
                crc = static_cast<uint8_t>((crc << 1) ^ 0x07);
            } else {
                crc = static_cast<uint8_t>(crc << 1);
            }
        }
    }
    return crc;
}

inline std::vector<uint8_t> encode_vision_packet(
    uint16_t seq_ms,
    SlotStatus slot_status,
    PieceClass slot_cls,
    bool enemy_seen,
    int16_t enemy_x_mm,
    int16_t enemy_y_mm,
    const std::vector<TargetWire>& targets) {

    const size_t n = targets.size() > MAX_REPORT_TARGETS ? MAX_REPORT_TARGETS : targets.size();
    VisionPacketHeader hdr{};
    hdr.head0 = FRAME_HEAD_0;
    hdr.head1 = FRAME_HEAD_1;
    hdr.seq_ms = seq_ms;
    hdr.slot_status = static_cast<uint8_t>(slot_status);
    hdr.slot_cls = static_cast<uint8_t>(slot_cls);
    hdr.enemy_flag = enemy_seen ? 1 : 0;
    hdr.enemy_x_mm = enemy_x_mm;
    hdr.enemy_y_mm = enemy_y_mm;
    hdr.target_cnt = static_cast<uint8_t>(n);

    const size_t payload_bytes = sizeof(VisionPacketHeader) + n * sizeof(TargetWire);
    std::vector<uint8_t> buf(payload_bytes + 1);
    std::memcpy(buf.data(), &hdr, sizeof(VisionPacketHeader));
    if (n > 0) {
        std::memcpy(buf.data() + sizeof(VisionPacketHeader), targets.data(), n * sizeof(TargetWire));
    }
    buf[payload_bytes] = calc_crc8(buf.data(), payload_bytes);
    return buf;
}

class UartSender {
public:
    UartSender() = default;
    ~UartSender();

    bool open(const std::string& dev_path, int baudrate);
    void close();
    bool send(const uint8_t* data, size_t len);

private:
    int fd_ = -1;
};

} // namespace chess
