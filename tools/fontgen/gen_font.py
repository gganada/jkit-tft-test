"""
Generate the firmware's 2 bpp anti-aliased bitmap fonts from NanumGothic (SIL OFL 1.1).

    make fonts          regenerate firmware/src/core/font_data.c (+ previews in data/fonts)
    make fonts-check    fail if font_data.c is out of date (part of make test)

Character sets: printable ASCII and the typographic symbols below, plus every
non-ASCII character that appears inside a string literal in firmware/src/app,
so UI text never hits a missing glyph. The TTF files are downloaded from the
official Google Fonts repository and verified by SHA-256. U+2212 (minus sign) is
not in NanumGothic and is derived from the bar of its '+'.
"""
import argparse
import hashlib
import pathlib
import re
import sys
import urllib.request

from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

ROOT = pathlib.Path(__file__).resolve().parents[2]
FONT_DIR = ROOT / 'data' / 'fonts'
APP_DIR = ROOT / 'firmware' / 'src' / 'app'
OUT = ROOT / 'firmware' / 'src' / 'core' / 'font_data.c'

BASE_URL = 'https://github.com/google/fonts/raw/main/ofl/nanumgothic/'
TTF = {
    'Regular': ('NanumGothic-Regular.ttf', '76f45ef4a6bcff344c837c95a7dcc26e017e38b5846d5ae0cdcb5b86be2e2d31'),
    'Bold':    ('NanumGothic-Bold.ttf',    'f96298f9fb18e364d2370f4c3ce948ac67a2b61af992d7234bc15c42b033c674'),
}

ASCII = ''.join(chr(c) for c in range(0x20, 0x7F))
SYMBOLS = '−×÷·'                  # minus, times, divide, middle dot
BIG = '0123456789+−×÷=?/: -.'           # problem/answer/calculator line

# (C name, weight, pixel size, character set; None = text set)
FONTS = [
    ('font_12', 'Regular', 12, None),
    ('font_16', 'Regular', 16, None),
    ('font_16b', 'Bold', 16, None),
    ('font_32b', 'Bold', 32, BIG),
]


def fetch_fonts():
    FONT_DIR.mkdir(parents=True, exist_ok=True)
    paths = {}
    for weight, (name, sha) in TTF.items():
        path = FONT_DIR / name
        if not path.exists():
            print(f'downloading {name}')
            urllib.request.urlretrieve(BASE_URL + name, path)
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        if digest != sha:
            sys.exit(f'{name}: SHA-256 mismatch ({digest})')
        paths[weight] = path
    return paths


STRING_RE = re.compile(r'"((?:[^"\\\n]|\\.)*)"')


def app_text_chars():
    chars = set()
    for path in sorted(APP_DIR.glob('*.[ch]')):
        for literal in STRING_RE.findall(path.read_text(encoding='utf-8')):
            chars.update(ch for ch in literal if ord(ch) > 0x7E)
    return chars


def quantize(v):
    return (v * 3 + 127) // 255


def render_glyph(font, ch, ascent):
    size = font.size
    pad = size
    img = Image.new('L', (size * 3, size * 3), 0)
    ImageDraw.Draw(img).text((pad, pad + ascent), ch, font=font, fill=255, anchor='ls')
    adv = int(round(font.getlength(ch)))
    box = img.getbbox()
    if box is None:
        return {'w': 0, 'h': 0, 'xoff': 0, 'yoff': 0, 'adv': adv, 'rows': []}
    l, t, r, b = box
    rows = [[quantize(img.getpixel((x, y))) for x in range(l, r)] for y in range(t, b)]
    # trim rows/columns that quantized to zero
    while rows and not any(rows[0]):
        rows.pop(0); t += 1
    while rows and not any(rows[-1]):
        rows.pop()
    if not rows:
        return {'w': 0, 'h': 0, 'xoff': 0, 'yoff': 0, 'adv': adv, 'rows': []}
    while not any(row[0] for row in rows):
        rows = [row[1:] for row in rows]; l += 1
    while not any(row[-1] for row in rows):
        rows = [row[:-1] for row in rows]
    return {'w': len(rows[0]), 'h': len(rows), 'xoff': l - pad, 'yoff': t - pad, 'adv': adv, 'rows': rows}


def pack(rows):
    out = []
    for row in rows:
        for i in range(0, len(row), 4):
            chunk = (row[i:i + 4] + [0, 0, 0])[:4]
            out.append((chunk[0] << 6) | (chunk[1] << 4) | (chunk[2] << 2) | chunk[3])
    return out


MINUS = 0x2212


def synth_minus(plus):
    """U+2212 is not in NanumGothic: keep only the horizontal bar of '+'."""
    rows = plus['rows']
    width = len(rows[0])
    bar = [y for y, row in enumerate(rows) if sum(1 for v in row if v) > width * 0.6]
    rows = [row[:] if y in bar else [0] * width for y, row in enumerate(rows)]
    top, bottom = bar[0], bar[-1] + 1
    return dict(plus, rows=rows[top:bottom], h=bottom - top, yoff=plus['yoff'] + top)


def build_font(name, path, px, chars):
    font = ImageFont.truetype(str(path), px)
    cmap = TTFont(str(path))['cmap'].getBestCmap()
    ascent, descent = font.getmetrics()
    glyphs, bits = [], []
    for ch in sorted(set(chars), key=ord):
        if ord(ch) == MINUS and MINUS not in cmap:
            g = synth_minus(render_glyph(font, '+', ascent))
        elif ord(ch) in cmap:
            g = render_glyph(font, ch, ascent)
        else:
            sys.exit(f'{name}: glyph for U+{ord(ch):04X} {ch!r} is missing in {path.name}')
        for key, lo, hi in (('w', 0, 255), ('h', 0, 255), ('adv', 0, 255), ('xoff', -128, 127), ('yoff', -128, 127)):
            if not lo <= g[key] <= hi:
                sys.exit(f'{name}: {ch!r} {key}={g[key]} out of range')
        g['cp'] = ord(ch)
        g['offset'] = len(bits)
        bits.extend(pack(g['rows']))
        glyphs.append(g)
    if len(bits) > 0xFFFF:
        sys.exit(f'{name}: bitmap too large')
    return {'name': name, 'glyphs': glyphs, 'bits': bits, 'height': ascent + descent, 'ascent': ascent}


def emit_c(fonts):
    lines = [
        '/*',
        ' * font_data.c - GENERATED by tools/fontgen/gen_font.py, do not edit.',
        ' * Glyphs rendered from NanumGothic, Copyright (c) 2010 NHN Corporation,',
        ' * licensed under the SIL Open Font License 1.1 (data/fonts/OFL.txt).',
        ' */',
        '#include "font.h"',
        '#include "compat.h"',
        '',
    ]
    for f in fonts:
        n = f['name']
        lines.append(f'static const uint8_t {n}_bits[] PROGMEM = {{')
        b = f['bits']
        for i in range(0, len(b), 16):
            lines.append('    ' + ', '.join(f'0x{v:02X}' for v in b[i:i + 16]) + ',')
        lines.append('};')
        lines.append(f'static const glyph_t {n}_glyphs[] PROGMEM = {{')
        for g in f['glyphs']:
            cmt = chr(g['cp']) if g['cp'] != 0x5C else 'backslash'
            lines.append(f"    {{ 0x{g['cp']:04X}, {g['w']:2d}, {g['h']:2d}, {g['xoff']:3d}, {g['yoff']:3d}, "
                         f"{g['adv']:2d}, {g['offset']:5d} }},  /* {cmt} */")
        lines.append('};')
        lines.append(f"const font_t {n} = {{ {n}_glyphs, {n}_bits, {len(f['glyphs'])}, {len(f['bits'])}, "
                     f"{f['height']}, {f['ascent']} }};")
        lines.append('')
    return '\n'.join(lines)


def preview(fonts):
    for f in fonts:
        cols = 32
        cell = f['height'] + 4
        rows = (len(f['glyphs']) + cols - 1) // cols
        img = Image.new('L', (cols * cell, rows * cell), 255)
        for i, g in enumerate(f['glyphs']):
            ox, oy = (i % cols) * cell + 2, (i // cols) * cell + 2
            for y, row in enumerate(g['rows']):
                for x, v in enumerate(row):
                    px, py = ox + g['xoff'] + x, oy + g['yoff'] + y
                    if 0 <= px < img.width and 0 <= py < img.height:
                        img.putpixel((px, py), 255 - v * 85)
        img = img.resize((img.width * 2, img.height * 2), Image.NEAREST)
        out = FONT_DIR / f"preview_{f['name']}.png"
        img.save(out)
        print(f'preview: {out}')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--check', action='store_true')
    ap.add_argument('--preview', action='store_true')
    args = ap.parse_args()

    paths = fetch_fonts()
    text = ASCII + SYMBOLS + ''.join(sorted(app_text_chars()))
    fonts = [build_font(n, paths[w], px, cs if cs is not None else text) for n, w, px, cs in FONTS]
    src = emit_c(fonts) + '\n'

    if args.check:
        current = OUT.read_text(encoding='utf-8') if OUT.exists() else ''
        if current != src:
            sys.exit('font_data.c is out of date: run python tools/fontgen/gen_font.py')
        print('font_data.c is up to date')
    else:
        OUT.write_text(src, encoding='utf-8', newline='\n')
        for f in fonts:
            print(f"{f['name']}: {len(f['glyphs'])} glyphs, {len(f['bits'])} bytes, height {f['height']}")
    if args.preview:
        preview(fonts)


if __name__ == '__main__':
    main()
