"""
Send 28x28 images to the kit's UART input mode and check its answers
(proposal: fallback demo; "the kit's results match the PC reference").

    python tools/uart/send_image.py --port COM8                    reference vectors, bit-exact check
    python tools/uart/send_image.py --port COM8 --source mnist -n 200

Kit: 도구 > UART 입력, UART select switch at AVR.

--source vectors  tests/data/model_vectors.bin: images with the logits of the TFLite
                  reference kernels; every kit answer must match them exactly
--source mnist    MNIST test images (data/mnist): accuracy of the kit on them
"""
import argparse
import pathlib
import struct
import sys
import time

import numpy as np
import serial

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
sys.path.insert(0, str(HERE))
import protocol as p    # noqa: E402


def load_vectors():
    data = (ROOT / 'tests' / 'data' / 'model_vectors.bin').read_bytes()
    magic, n, inputs, hidden, classes = struct.unpack_from('<4s4H', data)
    if magic != b'MVEC' or inputs != p.PIXELS or classes != p.CLASSES:
        sys.exit('unexpected vector file')
    rec = 1 + inputs + hidden + classes
    out = []
    for i in range(n):
        o = 12 + i * rec
        label = data[o]
        pixels = data[o + 1:o + 1 + inputs]
        logits = list(struct.unpack_from(f'<{classes}b', data, o + 1 + inputs + hidden))
        out.append((label, pixels, logits))
    return out


def load_mnist(count):
    sys.path.insert(0, str(HERE.parent / 'model'))
    import datasets as ds
    _, _, x, y = ds.load_mnist()
    idx = np.random.default_rng(0).choice(len(x), count, replace=False)
    return [(int(y[i]), x[i].tobytes(), None) for i in idx]


def wait_packet(port, dec, want, seq=None, timeout=3.0):
    end = time.time() + timeout
    while time.time() < end:
        for ptype, payload in dec.feed(port.read(256)):
            if ptype == want and (seq is None or payload[0] == seq):
                return payload
        dec.take_text_lines()
    return None


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--port', default='COM8')
    ap.add_argument('--baud', type=int, default=38400)
    ap.add_argument('--source', choices=['vectors', 'mnist'], default='vectors')
    ap.add_argument('-n', '--count', type=int, default=0, help='number of images (default: all vectors / 100 MNIST)')
    ap.add_argument('--mask', choices=['all', 'digits'], default='all')
    args = ap.parse_args()

    items = load_vectors() if args.source == 'vectors' else load_mnist(args.count or 100)
    if args.count:
        items = items[:args.count]
    mask = p.MASK_ALL if args.mask == 'all' else p.MASK_DIGITS

    dec = p.Decoder()
    with serial.Serial(args.port, args.baud, timeout=0.05) as port:
        hello = wait_packet(port, dec, p.HELLO, timeout=1.0)
        if hello:
            h = p.parse_hello(hello)
            print(f'kit: model {h["model"]}, mode {h["mode"]}')
        else:
            print('no HELLO seen (enter 도구 > UART 입력 before or after starting; continuing)')
        exact = correct = answered = 0
        rtt = []
        for i, (label, pixels, ref) in enumerate(items):
            seq = i & 0xFF
            t0 = time.time()
            port.write(p.image_packet(seq, mask, pixels))
            res = wait_packet(port, dec, p.RESULT, seq)
            if res is None:
                print(f'image {i}: no answer (is the kit in UART input mode?)')
                continue
            rtt.append(time.time() - t0)
            r = p.parse_result(res)
            answered += 1
            correct += r['cls'] == label
            if ref is not None:
                if r['logits'] == ref:
                    exact += 1
                else:
                    print(f'image {i}: logits differ\n  kit {r["logits"]}\n  ref {ref}')
        print(f'{answered}/{len(items)} answered, accuracy {correct}/{answered}'
              + (f', bit-exact {exact}/{answered}' if args.source == 'vectors' else '')
              + (f', round trip {1000 * sum(rtt) / len(rtt):.0f} ms' if rtt else ''))
        if args.source == 'vectors' and exact != answered:
            sys.exit(1)


if __name__ == '__main__':
    main()
