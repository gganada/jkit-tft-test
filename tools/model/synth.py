"""
Synthetic handwriting for the operators + - x / = .

Strokes are generated like a pen on the kit's canvas would produce them (jittered,
slightly bowed lines, small dots for the division sign, random stroke order and
direction) and rendered by build/tools/render_strokes.exe, which is the firmware's
own preprocessing compiled for the PC. The images are therefore exactly what the
kit feeds the network for such writing.
"""
import math
import pathlib
import subprocess
import tempfile

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
RENDER = ROOT / 'build' / 'tools' / 'render_strokes.exe'

CANVAS_W, CANVAS_H = 296, 112


def _line(p0, p1, rng, step=4.0, noise=0.9, bow=0.0):
    p0, p1 = np.asarray(p0, float), np.asarray(p1, float)
    d = p1 - p0
    length = float(np.hypot(*d)) or 1.0
    n = max(2, int(length / step))
    t = np.linspace(0.0, 1.0, n)
    pts = p0 + d * t[:, None]
    normal = np.array([-d[1], d[0]]) / length
    pts += normal * (bow * length * 4 * t * (1 - t))[:, None]
    pts += rng.normal(0.0, noise, pts.shape)
    if rng.random() < 0.5:
        pts = pts[::-1]
    return pts


def _dot(c, rng):
    r = rng.uniform(0.0, 2.5)
    k = int(rng.integers(1, 6))
    a0 = rng.uniform(0, 2 * math.pi)
    return np.array([[c[0] + r * math.cos(a0 + 2.2 * i), c[1] + r * math.sin(a0 + 2.2 * i)] for i in range(k)])


def _seg(center, angle, length, offset=(0.0, 0.0)):
    u = np.array([math.cos(angle), math.sin(angle)])
    c = np.asarray(center, float) + np.asarray(offset, float)
    return c - u * length / 2, c + u * length / 2


def strokes_for(cls, rng):
    size = rng.uniform(40, 100)
    slant = math.radians(rng.normal(0, 4))
    c = (rng.uniform(70, CANVAS_W - 70), rng.uniform(42, CANVAS_H - 42))
    bow = lambda: rng.normal(0, 0.04)
    out = []
    if cls == '-':
        out.append(_line(*_seg(c, slant, size * rng.uniform(0.6, 1.1)), rng, bow=bow()))
    elif cls == '+':
        l1 = size * rng.uniform(0.6, 1.0)
        l2 = l1 * rng.uniform(0.8, 1.25)
        off = rng.uniform(-0.15, 0.15, 2) * l1
        out.append(_line(*_seg(c, slant, l1), rng, bow=bow()))
        out.append(_line(*_seg(c, slant + math.pi / 2 + math.radians(rng.normal(0, 5)), l2, off), rng, bow=bow()))
    elif cls == 'x':
        l1 = size * rng.uniform(0.6, 1.0)
        l2 = l1 * rng.uniform(0.85, 1.15)
        off = rng.uniform(-0.12, 0.12, 2) * l1
        a = math.radians(45 + rng.normal(0, 9))
        b = math.radians(135 + rng.normal(0, 9))
        out.append(_line(*_seg(c, a, l1), rng, bow=bow()))
        out.append(_line(*_seg(c, b, l2, off), rng, bow=bow()))
    elif cls == '/':                                     # division sign
        l1 = size * rng.uniform(0.6, 1.0)
        out.append(_line(*_seg(c, slant, l1), rng, bow=bow()))
        for sgn in (-1, 1):
            d = l1 * rng.uniform(0.22, 0.5)
            dx = l1 * rng.uniform(-0.12, 0.12)
            out.append(_dot((c[0] + dx, c[1] + sgn * d), rng))
    elif cls == '=':
        l1 = size * rng.uniform(0.6, 1.05)
        l2 = l1 * rng.uniform(0.85, 1.15)
        gap = l1 * rng.uniform(0.25, 0.5)
        dx = l1 * rng.uniform(-0.1, 0.1)
        out.append(_line(*_seg((c[0], c[1] - gap / 2), slant, l1), rng, bow=bow()))
        out.append(_line(*_seg((c[0] + dx, c[1] + gap / 2), slant + math.radians(rng.normal(0, 3)), l2), rng, bow=bow()))
    else:
        raise ValueError(cls)
    if rng.random() < 0.5:
        out = out[::-1]
    return out


def _fmt(strokes):
    parts = []
    for pts in strokes:
        pts = np.clip(np.round(pts), [2, 2], [CANVAS_W - 3, CANVAS_H - 3]).astype(int)
        parts.append(' '.join(f'{x},{y}' for x, y in pts))
    return ' | '.join(parts)


def render(lines):
    if not RENDER.exists():
        raise SystemExit(f'{RENDER} missing: run "make tools"')
    with tempfile.TemporaryDirectory() as tmp:
        out = pathlib.Path(tmp) / 'images.bin'
        subprocess.run([str(RENDER), str(out)], input=('\n'.join(lines) + '\n').encode(), check=True)
        imgs = np.frombuffer(out.read_bytes(), dtype=np.uint8).reshape(-1, 28, 28)
    if len(imgs) != len(lines):
        raise SystemExit('render_strokes returned the wrong number of images')
    return imgs


def generate(cls, n, seed):
    rng = np.random.default_rng(seed)
    imgs = render([_fmt(strokes_for(cls, rng)) for _ in range(n)])
    keep = imgs.reshape(len(imgs), -1).max(axis=1) > 0
    return imgs[keep]


def render_strokes(list_of_strokes):
    """Renders explicit stroke lists (used for width checks)."""
    return render([_fmt(s) for s in list_of_strokes])
