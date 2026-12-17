"""Read-only K230 monitor. Pi 5 UART3 RX GPIO9 (pin 21) <- K230 IO11 (pin 5), common GND."""
import argparse
import binascii
from collections import Counter
import json
import re
import struct
import time


def crc8(data):
    crc = 0
    for b in data:
        crc ^= b
        for _ in range(8):
            crc = ((crc << 1) ^ (7 if crc & 128 else 0)) & 255
    return crc


class Parser:
    def __init__(self):
        self.buf = bytearray()
        self.stats = Counter()
        self.last = None
        self.extended = 0

    def feed(self, chunk):
        self.buf.extend(chunk)
        result = []
        b = self.buf
        while b:
            match = re.search(rb'\xaa[\x55\x56]', b)
            if not match:
                keep = int(b[-1] == 0xaa)
                del b[:len(b)-keep]
                break
            del b[:match.start()]
            new = b[1] == 0x56
            hdr = 16 if new else 12
            if len(b) < hdr:
                break
            n = b[hdr-1]
            if (new and (b[2] != 1 or b[3] & 0xf0 or n > 32 or n > b[14]
                         or bool(b[3] & 2) != (b[14] > n))) or (not new and n > 6):
                self.stats['invalid_header'] += 1
                del b[0]
                continue
            size = 18 + 8*n if new else 13 + 6*n
            if len(b) < size:
                break
            ok = (binascii.crc_hqx(b[:size-2], 0xffff) == int.from_bytes(b[size-2:size], 'little')
                  if new else crc8(b[:size-1]) == b[size-1])
            if not ok:
                self.stats['crc_errors'] += 1
                del b[0]
                continue
            if new:
                flags, seq, ms, infer, count = struct.unpack_from('<BIIHB', b, 3)
                frame = dict(protocol='AA56', unit='MM' if flags & 1 else 'PX',
                             truncated=bool(flags & 2), white=bool(flags & 4),
                             first=bool(flags & 8), seq=seq, ms=ms, infer_ms=infer, detected=count)
                self.last = None
                self.stats['truncated'] += int(frame['truncated'])
            else:
                ms = int.from_bytes(b[2:4], 'little')
                self.extended = ms if self.last is None else self.extended + ((ms-self.last) & 65535)
                self.last = ms
                frame = dict(protocol='AA55', unit='PX', ms=self.extended, ms16=ms,
                             truncated=None, at_limit=n == 6)
                self.stats['at_limit'] += int(n == 6)
            targets = []
            for i in range(n):
                if new:
                    x, y, camp, cls, det, conf = struct.unpack_from('<hhBBBB', b, 16+8*i)
                    t = dict(x=x, y=y, camp=camp, cls=cls, det=det, classification=conf)
                else:
                    x, y, code, conf = struct.unpack_from('<hhBB', b, 12+6*i)
                    t = dict(x=x, y=y, camp=code >> 4, cls=code & 15, combined=conf)
                targets.append(t)
            frame['targets'] = targets
            self.stats['frames'] += 1
            self.stats['empty'] += int(n == 0)
            result.append(frame)
            del b[:size]
        return result


def main():
    ap = argparse.ArgumentParser()
    mode = ap.add_mutually_exclusive_group(required=True)
    mode.add_argument('--port')
    mode.add_argument('--replay')
    ap.add_argument('--baud', type=int, default=921600)
    ap.add_argument('--record', help='new raw byte log, never overwrite')
    args = ap.parse_args()
    p = Parser()
    if args.replay:
        with open(args.replay, 'rb') as src:
            while chunk := src.read(73):
                frames = p.feed(chunk)
                if frames:
                    latest = frames[-1]
        if p.stats['frames']:
            print(json.dumps(latest))
        print(dict(p.stats), 'pending', len(p.buf))
        return
    import serial
    from contextlib import ExitStack
    with ExitStack() as stack:
        port = stack.enter_context(serial.Serial(args.port, args.baud, timeout=.01))
        log = stack.enter_context(open(args.record, 'xb')) if args.record else None
        deadline = time.monotonic() + .1
        latest = None
        try:
            while True:
                chunk = port.read(min(4096, port.in_waiting or 1))
                rx_ns = time.monotonic_ns()
                if chunk and log:
                    log.write(chunk)
                frames = p.feed(chunk)
                if frames:
                    latest = dict(frames[-1], rx_monotonic_ns=rx_ns)
                if time.monotonic() >= deadline:
                    print(json.dumps(dict(latest=latest, stats=p.stats)), flush=True)
                    latest = None
                    deadline = time.monotonic() + .1
        except KeyboardInterrupt:
            print(dict(p.stats))


if __name__ == '__main__':
    main()
