"""Unit tests of tools/uart/protocol.py (same golden packet as tests/test_packet.c)."""
import unittest

import protocol as p

GOLDEN_HELLO = bytes([0xA5, 0x5A, 0x01, 0x09, 0x00, 0x01]) + b'cb120163' + bytes([0x62, 0xD5])


class ProtocolTest(unittest.TestCase):
    def test_crc(self):
        self.assertEqual(p.crc16(b'123456789'), 0x29B1)

    def test_golden_hello(self):
        self.assertEqual(p.encode(p.HELLO, bytes([1]) + b'cb120163'), GOLDEN_HELLO)
        hello = p.parse_hello(GOLDEN_HELLO[5:-2])
        self.assertEqual(hello, {'mode': 1, 'model': 'cb120163'})

    def test_decoder_text_and_split(self):
        d = p.Decoder()
        stream = b'model self-test: 0 mismatches\r\n' + GOLDEN_HELLO + b'recognition: 5 us\r\n'
        got = []
        for i in range(0, len(stream), 3):               # arrives in small pieces
            got += d.feed(stream[i:i + 3])
        self.assertEqual(got, [(p.HELLO, GOLDEN_HELLO[5:-2])])
        self.assertEqual(d.take_text_lines(), ['model self-test: 0 mismatches', 'recognition: 5 us'])

    def test_corrupted_is_skipped(self):
        d = p.Decoder()
        bad = bytearray(GOLDEN_HELLO)
        bad[7] ^= 1
        self.assertEqual(d.feed(bytes(bad) + GOLDEN_HELLO), [(p.HELLO, GOLDEN_HELLO[5:-2])])
        self.assertEqual(d.errors, 1)

    def test_image_and_result(self):
        pkt = p.image_packet(3, p.MASK_DIGITS, bytes(range(256)) * 3 + bytes(16))
        self.assertEqual(len(pkt), 2 + 3 + 787 + 2)
        (ptype, payload), = p.Decoder().feed(pkt)
        self.assertEqual(ptype, p.IMAGE)
        self.assertEqual(payload[:3], bytes([3, 0xFF, 0x03]))
        with self.assertRaises(ValueError):
            p.image_packet(0, 0, b'\0' * 10)
        res = p.parse_result(bytes([3, 1, 7, 96]) + bytes([0x81] + [5] * 14))
        self.assertEqual(res['cls'], 7)
        self.assertEqual(res['logits'][0], -127)


if __name__ == '__main__':
    unittest.main()
