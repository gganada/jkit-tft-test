"""
Receive handwriting samples from the kit's data collection mode and store them
for training (proposal: 키트가 전처리한 28x28 이미지를 UART로 PC에 보내 학습 데이터로 쓴다).

    python tools/uart/collect.py --port COM8

Kit: 도구 > 데이터 수집, UART select switch at AVR. Each sample arrives already
preprocessed by the firmware and is saved as data/collected/<label>/<time>-<n>.png;
`make model` includes these samples automatically. Stop with Ctrl+C.
"""
import argparse
import collections
import pathlib
import sys
import time

import numpy as np
import serial
from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent / 'model'))
import protocol as p    # noqa: E402
import datasets as ds   # noqa: E402


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--port', default='COM8')
    ap.add_argument('--baud', type=int, default=38400)
    ap.add_argument('--out', default=str(ds.DATA / 'collected'))
    args = ap.parse_args()

    out = pathlib.Path(args.out)
    counts = collections.Counter()
    dec = p.Decoder()
    print(f'listening on {args.port} (Ctrl+C to stop)')
    with serial.Serial(args.port, args.baud, timeout=0.2) as port:
        try:
            while True:
                for ptype, payload in dec.feed(port.read(4096)):
                    if ptype == p.HELLO:
                        h = p.parse_hello(payload)
                        mode = 'data collection' if h['mode'] == p.HELLO_COLLECT else f'mode {h["mode"]}'
                        print(f'kit: {mode}, model {h["model"]}')
                    elif ptype == p.SAMPLE and len(payload) == 1 + p.PIXELS:
                        label = payload[0]
                        if label >= len(ds.CLASSES):
                            print(f'ignored sample with label {label}')
                            continue
                        img = np.frombuffer(payload[1:], np.uint8).reshape(28, 28)
                        d = out / ds.class_dirname(label)
                        d.mkdir(parents=True, exist_ok=True)
                        counts[label] += 1
                        name = time.strftime('%Y%m%d-%H%M%S') + f'-{counts[label]:04d}.png'
                        Image.fromarray(img).save(d / name)
                        print(f'{ds.CLASS_NAMES[label]}: {counts[label]} new ({d / name})')
                for line in dec.take_text_lines():
                    print(f'kit> {line}')
        except KeyboardInterrupt:
            pass
    total = sum(counts.values())
    print(f'\n{total} samples saved: ' + ', '.join(f'{ds.CLASS_NAMES[k]} {v}' for k, v in sorted(counts.items())))
    if dec.errors:
        print(f'{dec.errors} damaged packets were skipped')


if __name__ == '__main__':
    main()
