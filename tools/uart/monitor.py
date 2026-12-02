"""
Show what the kit sends on UART0: text log lines and a one-line summary of each
packet. Reconnects when the USB cable is unplugged and plugged in again.

    python tools/uart/monitor.py --port COM8 [--log build/kit_log.txt] [--minutes 30]

UART select switch at AVR. Stop with Ctrl+C.
"""
import argparse
import pathlib
import sys
import time

import serial

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import protocol as p    # noqa: E402

NAMES = {p.HELLO: 'HELLO', p.SAMPLE: 'SAMPLE', p.IMAGE: 'IMAGE', p.RESULT: 'RESULT'}


def describe(ptype, payload):
    if ptype == p.HELLO:
        h = p.parse_hello(payload)
        return f'HELLO mode {h["mode"]} model {h["model"]}'
    if ptype == p.SAMPLE:
        ink = sum(1 for b in payload[1:] if b)
        return f'SAMPLE label {payload[0]} ({ink} inked pixels)'
    if ptype == p.RESULT:
        r = p.parse_result(payload)
        return f'RESULT seq {r["seq"]} class {r["cls"]} {r["prob"]}% status {r["status"]}'
    return f'packet type {ptype} ({len(payload)} bytes)'


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--port', default='COM8')
    ap.add_argument('--baud', type=int, default=38400)
    ap.add_argument('--log')
    ap.add_argument('--minutes', type=float, default=0, help='stop after this long (0 = until Ctrl+C)')
    args = ap.parse_args()

    log = open(args.log, 'a', encoding='utf-8') if args.log else None
    end = time.time() + args.minutes * 60 if args.minutes else None

    def emit(line):
        stamp = time.strftime('%H:%M:%S')
        print(f'{stamp} {line}', flush=True)
        if log:
            log.write(f'{stamp} {line}\n')
            log.flush()

    try:
        while end is None or time.time() < end:
            try:
                with serial.Serial(args.port, args.baud, timeout=0.2) as port:
                    emit(f'[connected to {args.port}]')
                    dec = p.Decoder()
                    while end is None or time.time() < end:
                        for ptype, payload in dec.feed(port.read(512)):
                            emit(describe(ptype, payload))
                        for text in dec.take_text_lines():
                            emit(f'kit> {text}')
            except serial.SerialException:
                time.sleep(0.5)                     # unplugged: wait for the port to come back
    except KeyboardInterrupt:
        pass
    finally:
        if log:
            log.close()


if __name__ == '__main__':
    main()
