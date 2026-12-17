#!/usr/bin/env python3
"""Build and verify a K230 OTA v1 kdimage containing rtt + rtapp."""

import argparse
import hashlib
import struct
import zlib
from pathlib import Path

KDIMG_HDR_MAGIC = 0x27CB8F93
KDIMG_PART_MAGIC = 0x91DF6DA4
KDIMG_HDR_SIZE = 512
KDIMG_PART_ENTRY_SIZE = 256
KDIMG_CONTENT_START_OFF = 64 * 1024
KD_ALIGN = 4096


def roundup(value: int, align: int) -> int:
    return (value + align - 1) // align * align


def verify_k230_fw_blob(name: str, blob: bytes) -> None:
    if len(blob) < 532 + 64:
        raise ValueError(f"{name}: blob too small ({len(blob)} bytes)")
    magic, length, crypto = struct.unpack("<III", blob[:12])
    if magic != 0x3033324B:
        raise ValueError(f"{name}: bad firmware magic 0x{magic:08x}")
    if crypto != 0:
        raise ValueError(f"{name}: unexpected crypto_type {crypto}")
    if 528 + length != len(blob):
        raise ValueError(f"{name}: length mismatch 528+{length} != {len(blob)}")
    sig = blob[12:44]
    calc = hashlib.sha256(blob[528:]).digest()
    if sig != calc:
        raise ValueError(f"{name}: inner firmware SHA-256 mismatch")
    uimage_magic = struct.unpack(">I", blob[532:536])[0]
    if uimage_magic != 0x27051956:
        raise ValueError(f"{name}: bad uImage magic 0x{uimage_magic:08x}")


def pack_part(name: str, part_offset: int, part_max_size: int, content_off: int, data: bytes) -> bytes:
    sha = hashlib.sha256(data).digest()
    raw = struct.pack(
        "<IIIIIIQII32s32s",
        KDIMG_PART_MAGIC,
        part_offset,
        roundup(len(data), KD_ALIGN),
        0,
        part_max_size,
        0,
        0,
        content_off,
        len(data),
        sha,
        name.encode("ascii")[:31].ljust(32, b"\x00"),
    )
    assert len(raw) <= KDIMG_PART_ENTRY_SIZE
    return raw.ljust(KDIMG_PART_ENTRY_SIZE, b"\x00")


def pack_hdr(part_tbl_num: int, part_tbl_crc32: int, crc32_val: int = 0) -> bytes:
    raw = struct.pack(
        "<IIIIII32s32s64s",
        KDIMG_HDR_MAGIC,
        crc32_val,
        0,
        2,
        part_tbl_num,
        part_tbl_crc32,
        b"vision-autostart-ota".ljust(32, b"\x00"),
        b"k230".ljust(32, b"\x00"),
        b"RtSmart-K230_01Studio".ljust(64, b"\x00"),
    )
    return raw.ljust(KDIMG_HDR_SIZE, b"\x00")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--rtt", type=Path, required=True)
    parser.add_argument("--rtapp", type=Path, required=True)
    parser.add_argument("--out", type=Path, required=True)
    args = parser.parse_args()

    rtt_data = args.rtt.read_bytes()
    rtapp_data = args.rtapp.read_bytes()
    verify_k230_fw_blob("rtt", rtt_data)
    verify_k230_fw_blob("rtapp", rtapp_data)

    rtt_off = KDIMG_CONTENT_START_OFF
    rtapp_off = roundup(rtt_off + len(rtt_data), KD_ALIGN)
    total_size = rtapp_off + len(rtapp_data)

    part_table = (
        pack_part("rtt", 10 * 1024 * 1024, 20 * 1024 * 1024, rtt_off, rtt_data)
        + pack_part("rtapp", 30 * 1024 * 1024, 30 * 1024 * 1024, rtapp_off, rtapp_data)
    )
    tbl_crc = zlib.crc32(part_table) & 0xFFFFFFFF

    hdr_zero = pack_hdr(2, tbl_crc, 0)
    hdr_crc = zlib.crc32(hdr_zero) & 0xFFFFFFFF
    hdr = pack_hdr(2, tbl_crc, hdr_crc)

    out = bytearray(total_size)
    out[0:KDIMG_HDR_SIZE] = hdr
    out[KDIMG_HDR_SIZE:KDIMG_HDR_SIZE + len(part_table)] = part_table
    out[rtt_off:rtt_off + len(rtt_data)] = rtt_data
    out[rtapp_off:rtapp_off + len(rtapp_data)] = rtapp_data

    # Self-verify using ota.c's exact checks
    v_hdr = bytearray(out[:KDIMG_HDR_SIZE])
    v_magic, v_hcrc, _, _, v_num, v_tcrc = struct.unpack("<IIIIII", v_hdr[:24])
    assert v_magic == KDIMG_HDR_MAGIC
    assert v_num == 2
    v_hdr[4:8] = b"\x00\x00\x00\x00"
    assert (zlib.crc32(v_hdr) & 0xFFFFFFFF) == v_hcrc
    v_tbl = bytes(out[KDIMG_HDR_SIZE:KDIMG_HDR_SIZE + v_num * KDIMG_PART_ENTRY_SIZE])
    assert (zlib.crc32(v_tbl) & 0xFFFFFFFF) == v_tcrc
    for idx, expected_blob in enumerate((rtt_data, rtapp_data)):
        entry = v_tbl[idx * KDIMG_PART_ENTRY_SIZE:(idx + 1) * KDIMG_PART_ENTRY_SIZE]
        pmagic, _, _, _, _, _, _, coff, csize, csha, cname = struct.unpack("<IIIIIIQII32s32s", entry[:104])
        assert pmagic == KDIMG_PART_MAGIC
        chunk = bytes(out[coff:coff + csize])
        assert chunk == expected_blob
        assert hashlib.sha256(chunk).digest() == csha
        part_label = cname.split(b"\x00", 1)[0].decode()
        print(f"verified part[{idx}] name={part_label} off=0x{coff:x} size={csize} sha256={csha.hex()[:16]}...")

    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_bytes(out)
    print(f"wrote {args.out} ({len(out)} bytes, sha256={hashlib.sha256(out).hexdigest()})")


if __name__ == "__main__":
    main()
