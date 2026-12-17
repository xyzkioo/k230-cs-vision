#!/usr/bin/env python3
"""
树莓派端 K230 视觉二进制 UART 协议接收与解析模块 (921600 bps)
接线（3.3V TTL 直连 + 共地）：
  K230 UART TX -> 树莓派 GPIO15 (RXD, Pin 10)
  K230 UART RX -> 树莓派 GPIO14 (TXD, Pin 8)
  K230 GND     -> 树莓派 GND    (Pin 6)
"""

import argparse
import struct
import time
from dataclasses import dataclass, field
from typing import List

FRAME_HEAD = b"\xAA\x55"
HDR_FMT = "<BBHBBBhhB"
HDR_SIZE = struct.calcsize(HDR_FMT)
TGT_FMT = "<hhBB"
TGT_SIZE = struct.calcsize(TGT_FMT)
MAX_TARGETS = 6

CLS_NAMES = {
    0: "未知(2分)",
    1: "帅/将(10分)",
    2: "车(5分)",
    3: "马(3分)",
    4: "炮(3分)",
    5: "小棋(1-2分)",
}

SLOT_NAMES = {
    0: "空槽",
    1: "己方棋就位",
    2: "【警报】误入敌棋->立即反转滚轮吐出!",
}


def calc_crc8(data: bytes) -> int:
    crc = 0x00
    for byte in data:
        crc ^= byte
        for _ in range(8):
            if crc & 0x80:
                crc = ((crc << 1) ^ 0x07) & 0xFF
            else:
                crc = (crc << 1) & 0xFF
    return crc


@dataclass
class TargetInfo:
    x_mm: int
    y_mm: int
    camp: int
    cls_id: int
    conf_pct: int


@dataclass
class VisionFrame:
    seq_ms: int
    slot_status: int
    slot_cls: int
    enemy_seen: bool
    enemy_x_mm: int
    enemy_y_mm: int
    targets: List[TargetInfo] = field(default_factory=list)


class K230PacketParser:
    def __init__(self) -> None:
        self._buf = bytearray()
        self.crc_errors = 0

    def feed(self, chunk: bytes) -> List[VisionFrame]:
        self._buf.extend(chunk)
        frames: List[VisionFrame] = []

        while True:
            idx = self._buf.find(FRAME_HEAD)
            if idx < 0:
                if len(self._buf) > 1:
                    del self._buf[:-1]
                break
            if idx > 0:
                del self._buf[:idx]

            if len(self._buf) < HDR_SIZE:
                break

            _, _, seq_ms, slot_st, slot_cls, enemy_flag, ex, ey, cnt = struct.unpack_from(HDR_FMT, self._buf, 0)
            if cnt > MAX_TARGETS:
                del self._buf[:1]
                continue

            total_len = HDR_SIZE + cnt * TGT_SIZE + 1
            if len(self._buf) < total_len:
                break

            raw_pkt = bytes(self._buf[:total_len])
            if calc_crc8(raw_pkt[:-1]) != raw_pkt[-1]:
                self.crc_errors += 1
                del self._buf[:2]
                continue

            targets: List[TargetInfo] = []
            offset = HDR_SIZE
            for _ in range(cnt):
                tx, ty, camp_cls, conf = struct.unpack_from(TGT_FMT, raw_pkt, offset)
                offset += TGT_SIZE
                targets.append(TargetInfo(
                    x_mm=tx,
                    y_mm=ty,
                    camp=(camp_cls >> 4) & 0x0F,
                    cls_id=camp_cls & 0x0F,
                    conf_pct=conf,
                ))

            frames.append(VisionFrame(
                seq_ms=seq_ms,
                slot_status=slot_st,
                slot_cls=slot_cls,
                enemy_seen=bool(enemy_flag),
                enemy_x_mm=ex,
                enemy_y_mm=ey,
                targets=targets,
            ))
            del self._buf[:total_len]

        return frames


def main() -> None:
    parser = argparse.ArgumentParser(description="树莓派 K230 视觉串口接收测试")
    parser.add_argument("--port", default="/dev/serial0", help="树莓派串口设备")
    parser.add_argument("--baud", type=int, default=921600, help="波特率")
    args = parser.parse_args()

    import serial

    ser = serial.Serial(args.port, args.baud, timeout=0.02)
    rx = K230PacketParser()
    cnt = 0
    t0 = time.monotonic()

    print(f"[RPi] Listening on {args.port} @ {args.baud} bps ...")
    try:
        while True:
            data = ser.read(256)
            if not data:
                continue
            for frame in rx.feed(data):
                cnt += 1
                now = time.monotonic()
                if now - t0 >= 0.5:
                    fps = cnt / (now - t0)
                    t_str = ", ".join(
                        f"{'红' if t.camp == 0 else '白'}{CLS_NAMES.get(t.cls_id, '?')}({t.x_mm},{t.y_mm}mm)"
                        for t in frame.targets[:3]
                    )
                    print(f"[RPi] RX={fps:5.1f}Hz | 槽={SLOT_NAMES.get(frame.slot_status)} | CRCerr={rx.crc_errors} | Top3: {t_str}")
                    cnt = 0
                    t0 = now
    except KeyboardInterrupt:
        pass
    finally:
        ser.close()


if __name__ == "__main__":
    main()
