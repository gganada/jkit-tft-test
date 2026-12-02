"""
Kit <-> PC packets on UART0 (same format as firmware/src/core/packet.h).

    A5 5A | type | length (u16 LE) | payload | CRC-16/CCITT-FALSE (u16 LE)

The CRC covers type, length and payload. Text log lines from the kit share the
line; they never contain 0xA5, so the decoder skips them.
"""
import struct

SYNC = b'\xA5\x5A'
HELLO, SAMPLE, IMAGE, RESULT = 0x01, 0x02, 0x03, 0x04
HELLO_COLLECT, HELLO_UART_INPUT = 1, 2
PIXELS = 784
CLASSES = 15
MASK_DIGITS, MASK_ALL = 0x03FF, 0x7FFF


def crc16(data, crc=0xFFFF):
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            crc = ((crc << 1) ^ 0x1021) & 0xFFFF if crc & 0x8000 else (crc << 1) & 0xFFFF
    return crc


def encode(ptype, payload):
    body = struct.pack('<BH', ptype, len(payload)) + bytes(payload)
    return SYNC + body + struct.pack('<H', crc16(body))


def image_packet(seq, mask, pixels):
    pixels = bytes(pixels)
    if len(pixels) != PIXELS:
        raise ValueError('image must have 784 pixels')
    return encode(IMAGE, struct.pack('<BH', seq & 0xFF, mask) + pixels)


class Decoder:
    """Feed bytes, get (type, payload) tuples. Text outside packets is collected in .text."""

    def __init__(self, max_len=4096):
        self.max_len = max_len
        self.buf = bytearray()
        self.text = bytearray()
        self.errors = 0

    def feed(self, data):
        self.buf += data
        out = []
        while True:
            i = self.buf.find(SYNC)
            if i < 0:
                keep = 1 if self.buf.endswith(SYNC[:1]) else 0
                self.text += self.buf[:len(self.buf) - keep]
                del self.buf[:len(self.buf) - keep]
                return out
            self.text += self.buf[:i]
            del self.buf[:i]
            if len(self.buf) < 5:
                return out
            ptype, length = struct.unpack_from('<BH', self.buf, 2)
            if length > self.max_len:
                self.errors += 1
                del self.buf[:2]
                continue
            total = 2 + 3 + length + 2
            if len(self.buf) < total:
                return out
            body = bytes(self.buf[2:5 + length])
            (rx,) = struct.unpack_from('<H', self.buf, 5 + length)
            if rx == crc16(body):
                out.append((ptype, body[3:]))
                del self.buf[:total]
            else:
                self.errors += 1
                del self.buf[:2]

    def take_text_lines(self):
        lines = self.text.decode('ascii', 'replace').splitlines(keepends=True)
        complete = [l.rstrip('\r\n') for l in lines if l.endswith('\n')]
        rest = lines[-1] if lines and not lines[-1].endswith('\n') else ''
        self.text = bytearray(rest.encode('ascii', 'replace'))
        return complete


def parse_result(payload):
    seq, status, cls, prob = struct.unpack_from('<BBBB', payload)
    logits = list(struct.unpack_from('<15b', payload, 4))
    return {'seq': seq, 'status': status, 'cls': cls, 'prob': prob, 'logits': logits}


def parse_hello(payload):
    return {'mode': payload[0], 'model': payload[1:9].decode('ascii', 'replace')}
