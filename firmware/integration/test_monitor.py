from pathlib import Path
import struct
import unittest
from monitor import Parser, crc8


def empty(t):
    b = struct.pack('<BBH8x', 170, 85, t)
    return b+bytes([crc8(b)])


class Test(unittest.TestCase):
    def test_live_captures(self):
        for name, count in [('empty',248),('pieces',244),('after',241)]:
            p = Parser()
            data = Path(name+'.bin').read_bytes()
            frames = [f for byte in data for f in p.feed(bytes([byte]))]
            self.assertEqual(len(frames), count)
            self.assertEqual(p.stats['empty'], 248 if name=='empty' else 0)
            self.assertEqual(p.stats['crc_errors'],0)
            self.assertFalse(p.buf)

    def test_resync(self):
        p = Parser()
        self.assertEqual(empty(0xa36c),bytes.fromhex('AA 55 6C A3 00 00 00 00 00 00 00 00 FF'))
        bad = bytearray(empty(1))
        bad[-1] ^= 1
        f = p.feed(b'noise'+empty(65535)+bad+empty(5))
        self.assertEqual([a['ms'] for a in f],[65535,65541])
        self.assertEqual(p.stats['crc_errors'],1)

    def test_candidate(self):
        b = Path('aa56.bin').read_bytes()
        p = Parser()
        f = [a for i in range(0,len(b),7) for a in p.feed(b[i:i+7])]
        self.assertEqual([len(a['targets']) for a in f],[0,1,32,32])
        self.assertTrue(f[0]['first'] and f[0]['white'])
        self.assertEqual(f[1]['targets'][0],dict(x=20,y=40,camp=0,cls=7,det=90,classification=75))
        self.assertEqual(f[2]['targets'][1]['cls'],6)
        self.assertEqual(f[2]['targets'][2]['classification'],255)
        self.assertEqual((f[3]['ms'],f[3]['infer_ms'],f[3]['detected']),(70033,21,33))
        self.assertFalse(f[2]['truncated'])
        self.assertTrue(f[3]['truncated'])
        bad=bytearray(b[:18])
        bad[-1]^=1
        self.assertEqual(len(p.feed(bad+b)),4)
        self.assertEqual(p.stats['crc_errors'],1)
        bad[15]=33
        self.assertEqual(len(p.feed(bad+empty(100))),1)
        self.assertEqual(p.stats['invalid_header'],1)


if __name__=='__main__':
    unittest.main()
