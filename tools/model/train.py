"""
Train the handwriting recognizer and export it for the firmware.

    make model            (runs this script in .venv)

Model: 784 -> 32 (ReLU) -> 15 logits (digits 0-9, + - x / =), trained with Keras and
quantized with the TFLite converter (full int8). The int8 model is evaluated with the
TFLite *reference* kernels (BUILTIN_REF), which the firmware's kernel reproduces
bit for bit (checked by the host test 'mlp').

Data:
  digits     MNIST (+ one augmented copy: rotation, stroke thickness)
  operators  HASYv2 handwriting (+ - x /), '=' made of two handwritten '-',
             synthetic strokes rendered by the firmware's own preprocessing,
             kit samples from data/collected (if any)
Held out for evaluation: the MNIST test set, HASYv2 writers not used for training,
an independent synthetic set, 20 % of the kit samples.

Outputs (committed): firmware/src/core/model_weights.{c,h}, tests/data/model_vectors.bin,
tools/model/MODEL_REPORT.md.  Work files: data/model/.
"""
import hashlib
import math
import os
import pathlib
import struct
import sys
import time

os.environ.setdefault('TF_CPP_MIN_LOG_LEVEL', '2')
os.environ.setdefault('TF_ENABLE_ONEDNN_OPTS', '0')

import numpy as np
from PIL import Image, ImageFilter
import tensorflow as tf

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import datasets as ds   # noqa: E402
import synth            # noqa: E402

ROOT = ds.ROOT
WORK = ds.DATA / 'model'
OUT_H = ROOT / 'firmware' / 'src' / 'core' / 'model_weights.h'
OUT_C = ROOT / 'firmware' / 'src' / 'core' / 'model_weights.c'
OUT_VEC = ROOT / 'tests' / 'data' / 'model_vectors.bin'
OUT_REPORT = ROOT / 'tools' / 'model' / 'MODEL_REPORT.md'

SEED = 1234
HIDDEN = 32
NUM_CLASSES = len(ds.CLASSES)
OPS = ['+', '-', 'x', '/', '=']
OPS_PER_CLASS = 4000        # training samples per operator class (real + synthetic)
SYNTH_TRAIN = 2200
SYNTH_TEST = 300
HASY_TEST_SHARE = 0.2
COLLECTED_REPEAT = 5        # kit samples are few but exactly in-domain
N_VECTORS = 120


def log(*a):
    print(*a, flush=True)


# ------------------------------------------------------------------ image helpers
def to_pil(ink):
    return Image.fromarray(np.clip(np.asarray(ink) * 255.0, 0, 255).astype(np.uint8))


def from_pil(img):
    return np.asarray(img, np.float32) / 255.0


def shear(img, sh):
    w, h = img.size
    extra = int(math.ceil(abs(sh) * h))
    c = -abs(sh) * h if sh > 0 else 0.0
    return img.transform((w + extra, h), Image.AFFINE, (1, sh, c, 0, 1, 0), resample=Image.BILINEAR)


def thicken(img, size):
    return img.filter(ImageFilter.MaxFilter(size)) if size > 1 else img


def variant_from_ink(ink, rng, base_size, augment):
    """HASY-style ink (float HxW) -> MNIST-format uint8 28x28, optionally augmented."""
    img = to_pil(ink).resize((ink.shape[1] * 4, ink.shape[0] * 4), Image.BILINEAR)
    size = base_size + (2 * int(rng.integers(-1, 2)) if augment else 0)
    img = thicken(img, max(1, size))
    if augment:
        img = img.rotate(rng.uniform(-12, 12), resample=Image.BILINEAR, expand=True)
        img = shear(img, rng.uniform(-0.15, 0.15))
        w, h = img.size
        img = img.resize((max(1, int(w * rng.uniform(0.85, 1.15))), max(1, int(h * rng.uniform(0.85, 1.15)))),
                         Image.BILINEAR)
    return ds.mnist_normalize(from_pil(img))


def mnist_variant(img28, rng):
    img = Image.fromarray(img28).resize((84, 84), Image.BILINEAR)
    k = int(rng.integers(-1, 2))
    if k > 0:
        img = img.filter(ImageFilter.MaxFilter(5))
    elif k < 0:
        img = img.filter(ImageFilter.MinFilter(3))
    img = img.rotate(rng.uniform(-10, 10), resample=Image.BILINEAR, expand=True)
    out = ds.mnist_normalize(from_pil(img))
    return out if out is not None else img28


def crop_ink(ink):
    ys, xs = np.nonzero(ink > 0.08)
    return ink[ys.min():ys.max() + 1, xs.min():xs.max() + 1]


def equals_from_minus(a, b, rng):
    """Two handwritten '-' (HASY ink) stacked into an '='."""
    a, b = crop_ink(a), crop_ink(b)
    target_w = a.shape[1] * rng.uniform(0.85, 1.15)
    scale = target_w / b.shape[1]
    b_img = to_pil(b).resize((max(1, int(b.shape[1] * scale)), max(1, int(b.shape[0] * scale))), Image.BILINEAR)
    b = from_pil(b_img)
    gap = int(round(a.shape[1] * rng.uniform(0.25, 0.5)))
    dx = int(round(a.shape[1] * rng.uniform(-0.1, 0.1)))
    w = max(a.shape[1], b.shape[1] + abs(dx)) + 2
    h = a.shape[0] + gap + b.shape[0] + 2
    out = np.zeros((h, w), np.float32)
    out[1:1 + a.shape[0], 1:1 + a.shape[1]] = a
    x0 = 1 + max(0, dx)
    y0 = 1 + a.shape[0] + gap
    out[y0:y0 + b.shape[0], x0:x0 + b.shape[1]] = np.maximum(out[y0:y0 + b.shape[0], x0:x0 + b.shape[1]], b)
    return out


# ------------------------------------------------------------------ data
def build_data():
    rng = np.random.default_rng(SEED)
    xtr_m, ytr_m, xte_m, yte_m = ds.load_mnist()
    log(f'MNIST: {len(xtr_m)} train, {len(xte_m)} test')

    mnist_w = float(np.median([ds.stroke_width(x) for x in xtr_m[rng.choice(len(xtr_m), 3000, replace=False)]]))

    # synthetic kit-like writing: also tells whether the firmware pen width matches MNIST
    synth_train, synth_test = {}, {}
    for i, cls in enumerate(OPS):
        synth_train[cls] = synth.generate(cls, SYNTH_TRAIN, SEED + 100 + i)
        synth_test[cls] = synth.generate(cls, SYNTH_TEST, SEED + 200 + i)
    synth_w = float(np.median([ds.stroke_width(x) for c in OPS for x in synth_test[c][:100]]))

    # HASY operators, split by writer
    hasy = ds.load_hasy_raw()
    users = sorted({u for v in hasy.values() for u, _ in v})
    test_users = {u for u in users if int(hashlib.md5(u.encode()).hexdigest(), 16) % 100 < HASY_TEST_SHARE * 100}

    # thickness that makes HASY strokes as wide as MNIST strokes
    probe = [ink for v in hasy.values() for _, ink in v[:60]]
    best = None
    for size in (1, 3, 5, 7, 9, 11, 13):
        w = float(np.median([ds.stroke_width(x) for x in
                             (variant_from_ink(ink, rng, size, False) for ink in probe) if x is not None]))
        if best is None or abs(w - mnist_w) < abs(best[1] - mnist_w):
            best = (size, w)
    hasy_size, hasy_w = best
    log(f'stroke width (median px): MNIST {mnist_w:.2f}, kit/synthetic {synth_w:.2f}, '
        f'HASY with MaxFilter({hasy_size}) {hasy_w:.2f}')

    minus_train = [ink for u, ink in hasy['-'] if u not in test_users]
    minus_test = [ink for u, ink in hasy['-'] if u in test_users]

    ops_train, ops_test_hasy, counts = {}, {}, {}
    for cls in OPS:
        real_tr, real_te = [], []
        if cls == '=':
            for _ in range(1200):
                a, b = rng.choice(len(minus_train), 2)
                real_tr.append(variant_from_ink(equals_from_minus(minus_train[a], minus_train[b], rng), rng, hasy_size, True))
            for _ in range(200):
                a, b = rng.choice(len(minus_test), 2)
                real_te.append(variant_from_ink(equals_from_minus(minus_test[a], minus_test[b], rng), rng, hasy_size, False))
        else:
            tr = [ink for u, ink in hasy[cls] if u not in test_users]
            te = [ink for u, ink in hasy[cls] if u in test_users]
            n_real = OPS_PER_CLASS - SYNTH_TRAIN
            for k in range(n_real):
                real_tr.append(variant_from_ink(tr[k % len(tr)], rng, hasy_size, k >= len(tr)))
            real_te = [variant_from_ink(ink, rng, hasy_size, False) for ink in te]
        real_tr = [x for x in real_tr if x is not None]
        real_te = [x for x in real_te if x is not None]
        ops_train[cls] = np.concatenate([np.stack(real_tr), synth_train[cls]])
        ops_test_hasy[cls] = np.stack(real_te) if real_te else np.zeros((0, 28, 28), np.uint8)
        counts[cls] = (len(hasy.get(cls, [])) if cls != '=' else len(hasy['-']), len(real_tr),
                       len(synth_train[cls]), len(real_te), len(synth_test[cls]))

    # kit samples
    xc, yc = ds.load_collected()
    order = rng.permutation(len(xc))
    xc, yc = xc[order], yc[order]
    is_test = np.zeros(len(xc), bool)
    for c in range(NUM_CLASSES):
        idx = np.nonzero(yc == c)[0]
        is_test[idx[:len(idx) // 5]] = True
    log(f'kit samples: {len(xc)} ({int(is_test.sum())} held out)')

    # MNIST + augmented copy
    aug = np.stack([mnist_variant(x, rng) for x in xtr_m])
    x_parts = [xtr_m, aug] + [ops_train[c] for c in OPS] + [np.repeat(xc[~is_test], COLLECTED_REPEAT, axis=0)]
    y_parts = [ytr_m, ytr_m] + [np.full(len(ops_train[c]), ds.CLASSES.index(c)) for c in OPS] + \
              [np.repeat(yc[~is_test], COLLECTED_REPEAT)]
    x = np.concatenate(x_parts).astype(np.uint8)
    y = np.concatenate(y_parts).astype(np.int64)
    perm = rng.permutation(len(x))
    x, y = x[perm], y[perm]

    tests = {
        'MNIST test': (xte_m, yte_m),
        'HASY operators (unseen writers)': (np.concatenate([ops_test_hasy[c] for c in OPS]),
                                            np.concatenate([np.full(len(ops_test_hasy[c]), ds.CLASSES.index(c)) for c in OPS])),
        'synthetic operators (independent)': (np.concatenate([synth_test[c] for c in OPS]),
                                              np.concatenate([np.full(len(synth_test[c]), ds.CLASSES.index(c)) for c in OPS])),
    }
    if is_test.any():
        tests['kit samples'] = (xc[is_test], yc[is_test])
    writers = {cls: len({u for u, _ in hasy['-' if cls == '=' else cls]}) for cls in OPS}
    info = {'mnist_w': mnist_w, 'synth_w': synth_w, 'hasy_size': hasy_size, 'hasy_w': hasy_w,
            'counts': counts, 'n_train': len(x), 'kit': (len(xc), int(is_test.sum())),
            'hasy_users': (len(users), len(test_users)), 'writers': writers}
    return x, y, tests, info


# ------------------------------------------------------------------ quantization helpers
def quantize_multiplier(m):
    """TFLite QuantizeMultiplier: m = q * 2^(shift - 31), q in [2^30, 2^31)."""
    if m == 0.0:
        return 0, 0
    frac, shift = math.frexp(m)
    q = int(math.floor(frac * (1 << 31) + 0.5))
    if q == (1 << 31):
        q //= 2
        shift += 1
    if shift < -31:
        return 0, 0
    return q, shift


def interpreter(tfl):
    it = tf.lite.Interpreter(model_content=tfl,
                             experimental_op_resolver_type=tf.lite.experimental.OpResolverType.BUILTIN_REF,
                             experimental_preserve_all_tensors=True)
    it.allocate_tensors()
    return it


def run_int8(tfl, pixels, want_hidden=False):
    """pixels: uint8 (N, 784). Returns int8 logits (and hidden) from the reference kernels."""
    it = interpreter(tfl)
    inp = it.get_input_details()[0]
    out = it.get_output_details()[0]
    fcs = [op for op in it._get_ops_details() if op['op_name'] == 'FULLY_CONNECTED']
    hid_idx = fcs[0]['outputs'][0]
    logits, hidden = [], []
    for row in pixels:
        it.set_tensor(inp['index'], (row.astype(np.int16) - 128).astype(np.int8)[None, :])
        it.invoke()
        logits.append(it.get_tensor(out['index'])[0].copy())
        if want_hidden:
            hidden.append(it.get_tensor(hid_idx)[0].copy())
    return (np.array(logits), np.array(hidden)) if want_hidden else np.array(logits)


def extract(tfl):
    it = interpreter(tfl)
    det = {d['index']: d for d in it.get_tensor_details()}
    fcs = [op for op in it._get_ops_details() if op['op_name'] == 'FULLY_CONNECTED']
    others = [op['op_name'] for op in it._get_ops_details() if op['op_name'] != 'FULLY_CONNECTED']
    if len(fcs) != 2 or others:
        raise SystemExit(f'unexpected graph: {[op["op_name"] for op in it._get_ops_details()]}')

    def qp(idx):
        q = det[idx]['quantization_parameters']
        return np.asarray(q['scales'], np.float32), np.asarray(q['zero_points'], np.int64)

    layers = []
    for n, op in enumerate(fcs):
        i_idx, w_idx, b_idx = op['inputs'][:3]
        o_idx = op['outputs'][0]
        in_s, in_zp = qp(i_idx)
        w_s, w_zp = qp(w_idx)
        out_s, out_zp = qp(o_idx)
        w = it.get_tensor(w_idx).astype(np.int8)
        b = it.get_tensor(b_idx).astype(np.int32)
        if np.any(w_zp != 0):
            raise SystemExit('weights are not symmetric')
        outs = w.shape[0]
        w_scales = np.broadcast_to(w_s, (outs,))
        mult = [quantize_multiplier(float(np.float64(in_s[0]) * np.float64(ws) / np.float64(out_s[0])))
                for ws in w_scales]
        act_min = max(-128, int(out_zp[0])) if n == 0 else -128      # layer 1 has the fused ReLU
        layers.append({'w': w, 'b': b, 'in_s': float(in_s[0]), 'in_zp': int(in_zp[0]),
                       'out_s': float(out_s[0]), 'out_zp': int(out_zp[0]),
                       'mult': np.array([m for m, _ in mult], np.int64), 'shift': np.array([s for _, s in mult], np.int64),
                       'act_min': act_min, 'act_max': 127, 'per_channel': len(w_s) > 1})
    return layers


# ------------------------------------------------------------------ export
def c_array(ctype, name, values, per_line=16, fmt='{:d}'):
    vals = [fmt.format(int(v)) for v in values]
    lines = [f'const {ctype} {name}[{len(vals)}] PROGMEM = {{']
    for i in range(0, len(vals), per_line):
        lines.append('    ' + ', '.join(vals[i:i + per_line]) + ',')
    lines.append('};')
    return '\n'.join(lines)


DIGIT_MASK = np.array([c < 10 for c in range(NUM_CLASSES)])
ALL_MASK = np.ones(NUM_CLASSES, bool)


def exp_table(scale):
    """Q15 table of exp(-d * scale) for d = 0, 1, ... until it rounds to 0 (at most
    255 entries, so the uint8 difference test in the firmware is meaningful). mlp_classify()
    sums these instead of calling exp()."""
    t = []
    for d in range(255):
        v = int(np.floor(32768.0 * np.exp(-d * scale) + 0.5))
        if v == 0:
            break
        t.append(v)
    return np.array(t, np.int64)


def masked_permille(logits, table, mask):
    """Exactly mlp_classify() of the firmware: the best allowed class (first one on
    ties) and its softmax confidence in permille, from the Q15 table, in integers."""
    l = np.where(mask[None, :], logits.astype(np.int64), -(1 << 20))
    best = np.argmax(l, axis=1)
    d = l.max(axis=1, keepdims=True) - l
    use = mask[None, :] & (d < len(table))
    s = np.where(use, table[np.minimum(d, len(table) - 1)], 0).sum(axis=1)
    return best, (32768 * 1000 + s // 2) // s


def choose_threshold(tfl, table, x_val, y_val):
    """Confidence (permille) below which the kit asks for the character again ('?'):
    the 3rd percentile of the confidence of correct answers on the validation set,
    i.e. 97 % of correct answers pass. Digits use the problem-mode mask (0-9),
    operators the full mask. Computed like the firmware (masked_permille)."""
    pixels = np.round(x_val * 255).astype(np.uint8)
    logits = run_int8(tfl, pixels)
    pred_d, pm_d = masked_permille(logits, table, DIGIT_MASK)
    pred_a, pm_a = masked_permille(logits, table, ALL_MASK)
    digit = y_val < 10
    pred = np.where(digit, pred_d, pred_a)
    pm = np.where(digit, pm_d, pm_a)
    ok = pred == y_val
    t = int(np.floor(np.percentile(pm[ok], 3)))
    stats = {'threshold': t, 'n': len(y_val), 'errors': int((~ok).sum()),
             'correct_rejected': float((pm[ok] < t).mean()),
             'errors_rejected': float((pm[~ok] < t).mean()) if (~ok).any() else 0.0}
    return t, stats


def export_c(layers, model_id, min_permille, table):
    l1, l2 = layers
    if abs(l1['in_s'] - 1 / 255) > 1e-7 or l1['in_zp'] != -128:
        raise SystemExit(f'input quantization is not pixel - 128 (scale {l1["in_s"]}, zp {l1["in_zp"]})')
    if l2['in_zp'] != l1['out_zp'] or abs(l2['in_s'] - l1['out_s']) > 1e-12:
        raise SystemExit('layer 2 input does not match layer 1 output')
    h = f"""/*
 * model_weights.h - GENERATED by tools/model/train.py, do not edit.
 * int8 MLP {l1['w'].shape[1]} -> {HIDDEN} (ReLU) -> {NUM_CLASSES}, TFLite full-integer quantization.
 * Classes: 0-9, '+', '-', 'x', '/', '='.
 */
#ifndef MODEL_WEIGHTS_H
#define MODEL_WEIGHTS_H

#include <stdint.h>
#include "compat.h"

#define MODEL_ID          "{model_id}"
#define MODEL_INPUTS      {l1['w'].shape[1]}
#define MODEL_HIDDEN      {HIDDEN}
#define MODEL_CLASSES     {NUM_CLASSES}

/* input: int8 = pixel - 128 (scale 1/255, zero point -128) */
#define MODEL_IN_OFFSET   128

/* layer 1 output / layer 2 input */
#define MODEL_H_ZP        ({l1['out_zp']})
#define MODEL_H_MIN       ({l1['act_min']})
#define MODEL_H_MAX       ({l1['act_max']})

/* layer 2 output (logits) */
#define MODEL_OUT_ZP      ({l2['out_zp']})
#define MODEL_OUT_SCALE   {l2['out_s']:.9e}f

/* softmax confidence (permille) below which the character is asked again ('?');
   chosen on the validation set (see tools/model/MODEL_REPORT.md) */
#define MODEL_MIN_PERMILLE {min_permille}

/* exp(-d * MODEL_OUT_SCALE) in Q15 for d = 0..MODEL_EXP_LEN-1 (0 beyond) */
#define MODEL_EXP_LEN     {len(table)}
extern const uint16_t model_exp_q15[MODEL_EXP_LEN];

extern const int8_t  model_w1[MODEL_INPUTS * MODEL_HIDDEN];   /* [input][hidden] */
extern const int32_t model_b1[MODEL_HIDDEN];
extern const int32_t model_m1[MODEL_HIDDEN];                  /* output multiplier per channel */
extern const int8_t  model_s1[MODEL_HIDDEN];                  /* output shift per channel */
extern const int8_t  model_w2[MODEL_CLASSES * MODEL_HIDDEN];  /* [class][hidden] */
extern const int32_t model_b2[MODEL_CLASSES];
extern const int32_t model_m2[MODEL_CLASSES];
extern const int8_t  model_s2[MODEL_CLASSES];

#endif
"""
    w1t = l1['w'].T.reshape(-1)          # [input][hidden]: sequential reads per input pixel
    parts = ['/* model_weights.c - GENERATED by tools/model/train.py, do not edit. */',
             '#include "model_weights.h"', '',
             c_array('int8_t', 'model_w1', w1t, 32), c_array('int32_t', 'model_b1', l1['b'], 8),
             c_array('int32_t', 'model_m1', l1['mult'], 6), c_array('int8_t', 'model_s1', l1['shift'], 16),
             c_array('int8_t', 'model_w2', l2['w'].reshape(-1), 32), c_array('int32_t', 'model_b2', l2['b'], 8),
             c_array('int32_t', 'model_m2', l2['mult'], 6), c_array('int8_t', 'model_s2', l2['shift'], 16),
             c_array('uint16_t', 'model_exp_q15', table, 12), '']
    OUT_H.write_text(h, encoding='utf-8', newline='\n')
    OUT_C.write_text('\n'.join(parts), encoding='utf-8', newline='\n')


N_SELFTEST = 6
OUT_SELFTEST_C = ROOT / 'firmware' / 'src' / 'core' / 'model_selftest.c'
OUT_SELFTEST_H = ROOT / 'firmware' / 'src' / 'core' / 'model_selftest.h'


def export_selftest(tfl, xs):
    """A few reference vectors built into the firmware: the kit checks at boot that
    its kernel gives the same logits as the TFLite reference implementation."""
    pixels = xs.reshape(len(xs), -1).astype(np.uint8)
    logits = run_int8(tfl, pixels)
    h = f"""/* model_selftest.h - GENERATED by tools/model/train.py, do not edit. */
#ifndef MODEL_SELFTEST_H
#define MODEL_SELFTEST_H

#include <stdint.h>
#include "compat.h"
#include "model_weights.h"

#define MODEL_SELFTEST_N {len(xs)}

extern const uint8_t model_selftest_pixels[MODEL_SELFTEST_N][MODEL_INPUTS];
extern const int8_t  model_selftest_logits[MODEL_SELFTEST_N][MODEL_CLASSES];

#endif
"""
    lines = ['/* model_selftest.c - GENERATED by tools/model/train.py, do not edit.',
             ' * Logits computed by the TFLite reference kernels for the same images. */',
             '#include "model_selftest.h"', '',
             'const uint8_t model_selftest_pixels[MODEL_SELFTEST_N][MODEL_INPUTS] PROGMEM = {']
    for p in pixels:
        lines.append('    {' + ', '.join(str(int(v)) for v in p) + '},')
    lines += ['};', '', 'const int8_t model_selftest_logits[MODEL_SELFTEST_N][MODEL_CLASSES] PROGMEM = {']
    for lg in logits:
        lines.append('    {' + ', '.join(str(int(v)) for v in lg) + '},')
    lines += ['};', '']
    OUT_SELFTEST_H.write_text(h, encoding='utf-8', newline='\n')
    OUT_SELFTEST_C.write_text('\n'.join(lines), encoding='utf-8', newline='\n')


def export_vectors(tfl, xs, ys):
    pixels = xs.reshape(len(xs), -1)
    logits, hidden = run_int8(tfl, pixels, want_hidden=True)
    OUT_VEC.parent.mkdir(parents=True, exist_ok=True)
    with open(OUT_VEC, 'wb') as f:
        f.write(b'MVEC' + struct.pack('<4H', len(xs), pixels.shape[1], HIDDEN, NUM_CLASSES))
        for p, y, hdn, lg in zip(pixels, ys, hidden, logits):
            f.write(struct.pack('<B', int(y)) + p.astype(np.uint8).tobytes()
                    + hdn.astype(np.int8).tobytes() + lg.astype(np.int8).tobytes())


# ------------------------------------------------------------------ main
def accuracy_table(name, y, pred):
    rows = []
    for c in sorted(set(y.tolist())):
        m = y == c
        rows.append((ds.CLASS_NAMES[c], int(m.sum()), float((pred[m] == c).mean())))
    return rows


def main():
    t0 = time.time()
    WORK.mkdir(parents=True, exist_ok=True)
    tf.keras.utils.set_random_seed(SEED)
    tf.config.experimental.enable_op_determinism()

    x, y, tests, info = build_data()
    xf = x.reshape(len(x), -1).astype(np.float32) / 255.0
    n_val = len(xf) // 20
    x_val, y_val, x_tr, y_tr = xf[:n_val], y[:n_val], xf[n_val:], y[n_val:]
    counts = np.bincount(y_tr, minlength=NUM_CLASSES)
    class_weight = {c: float(len(y_tr) / (NUM_CLASSES * counts[c])) for c in range(NUM_CLASSES)}
    log(f'training on {len(x_tr)} images, validating on {len(x_val)}')

    model = tf.keras.Sequential([
        tf.keras.layers.Input((784,)),
        tf.keras.layers.Dense(HIDDEN, activation='relu'),
        tf.keras.layers.Dense(NUM_CLASSES),
    ])
    model.compile(optimizer=tf.keras.optimizers.Adam(1e-3),
                  loss=tf.keras.losses.SparseCategoricalCrossentropy(from_logits=True), metrics=['accuracy'])
    hist = model.fit(x_tr, y_tr, validation_data=(x_val, y_val), epochs=40, batch_size=128,
                     class_weight=class_weight, verbose=2,
                     callbacks=[tf.keras.callbacks.EarlyStopping(monitor='val_loss', patience=4,
                                                                 restore_best_weights=True)])
    model.save(WORK / 'model.keras')

    rng = np.random.default_rng(SEED)

    def representative():
        for i in rng.choice(len(x_tr), 2000, replace=False):
            yield [x_tr[i:i + 1]]
        yield [np.zeros((1, 784), np.float32)]
        yield [np.ones((1, 784), np.float32)]

    conv = tf.lite.TFLiteConverter.from_keras_model(model)
    conv.optimizations = [tf.lite.Optimize.DEFAULT]
    conv.representative_dataset = representative
    conv.target_spec.supported_ops = [tf.lite.OpsSet.TFLITE_BUILTINS_INT8]
    conv.inference_input_type = tf.int8
    conv.inference_output_type = tf.int8
    tfl = conv.convert()
    (WORK / 'model_int8.tflite').write_bytes(tfl)
    model_id = hashlib.sha256(tfl).hexdigest()[:8]

    layers = extract(tfl)
    table = exp_table(layers[1]['out_s'])
    min_permille, thr = choose_threshold(tfl, table, x_val, y_val)
    log(f'confidence threshold {min_permille} permille: rejects {thr["correct_rejected"]:.1%} of correct answers '
        f'and {thr["errors_rejected"]:.1%} of the {thr["errors"]} errors (validation set)')
    export_c(layers, model_id, min_permille, table)

    results = {}
    for name, (xs, ys) in tests.items():
        flat = xs.reshape(len(xs), -1)
        pf = np.argmax(model.predict(flat.astype(np.float32) / 255.0, verbose=0), axis=1)
        pq = np.argmax(run_int8(tfl, flat), axis=1)
        digits_only = ys < 10
        pq_masked = pq.copy()
        if digits_only.all():       # problem mode: only digits are allowed
            pq_masked = np.argmax(run_int8(tfl, flat)[:, :10], axis=1)
        results[name] = {'n': len(ys), 'float': float((pf == ys).mean()), 'int8': float((pq == ys).mean()),
                         'int8_masked': float((pq_masked == ys).mean()), 'per_class': accuracy_table(name, ys, pq)}
        log(f'{name:36s} n={len(ys):5d}  float {results[name]["float"]:.4f}  int8 {results[name]["int8"]:.4f}')

    # test vectors: digits and operators, bit-exact reference for the firmware kernel
    vx, vy = [], []
    for name, (xs, ys) in tests.items():
        k = 70 if name == 'MNIST test' else 25
        sel = np.random.default_rng(SEED + 7).choice(len(xs), min(k, len(xs)), replace=False)
        vx.append(xs[sel]); vy.append(ys[sel])
    vx, vy = np.concatenate(vx)[:N_VECTORS], np.concatenate(vy)[:N_VECTORS]
    export_vectors(tfl, vx, vy)
    # on-kit self-test: digits and operators from the same reference set
    pick = list(np.nonzero(vy < 10)[0][:N_SELFTEST // 2]) + list(np.nonzero(vy >= 10)[0][:N_SELFTEST - N_SELFTEST // 2])
    export_selftest(tfl, vx[pick])

    write_report(info, results, layers, hist, model_id, thr, time.time() - t0)
    log(f'done in {time.time() - t0:.0f} s, model {model_id}')


def write_report(info, results, layers, hist, model_id, thr, secs):
    l1, l2 = layers
    lines = [
        '# Recognizer model report',
        '',
        f'Generated by `tools/model/train.py` (model `{model_id}`, {secs:.0f} s). Do not edit by hand.',
        '',
        '## Model',
        '',
        f'- MLP 784 -> {HIDDEN} (ReLU) -> {NUM_CLASSES} logits, TFLite full-integer quantization',
        f'- Parameters: {l1["w"].size + l2["w"].size} int8 weights + {len(l1["b"]) + len(l2["b"])} int32 biases '
        f'= {l1["w"].size + l2["w"].size + 4 * (len(l1["b"]) + len(l2["b"]))} bytes '
        f'(+ {8 * (len(l1["b"]) + len(l2["b"]))} bytes multipliers/shifts) in flash',
        f'- Weight scales: {"per channel" if l1["per_channel"] else "per tensor"}; '
        f'hidden zero point {l1["out_zp"]}, output scale {l2["out_s"]:.6g}, output zero point {l2["out_zp"]}',
        f'- Training stopped after {len(hist.history["loss"])} epochs '
        f'(validation accuracy {max(hist.history["val_accuracy"]):.4f})',
        '',
        '## Data',
        '',
        f'- Training images: {info["n_train"]} (MNIST 60000 + one augmented copy, operators below, kit samples x{COLLECTED_REPEAT})',
        f'- Stroke width (median, px at 28x28): MNIST {info["mnist_w"]:.2f}, kit preprocessing {info["synth_w"]:.2f}, '
        f'HASYv2 after thickening (MaxFilter {info["hasy_size"]}) {info["hasy_w"]:.2f}',
        f'- HASYv2 writers: {info["hasy_users"][0]}, of which {info["hasy_users"][1]} are held out for testing',
        f'- Kit samples (data/collected): {info["kit"][0]}, held out {info["kit"][1]}',
        '',
        '| Operator | HASYv2 originals (writers) | training (HASY-based) | training (synthetic) | test (HASY, unseen writers) | test (synthetic) |',
        '|---|---|---|---|---|---|',
    ]
    for cls in OPS:
        o, rt, st, rte, ste = info['counts'][cls]
        name = ds.CLASS_NAMES[ds.CLASSES.index(cls)]
        src = f'{o} (\'-\' pairs, {info["writers"][cls]})' if cls == '=' else f'{o} ({info["writers"][cls]})'
        lines.append(f'| {name} | {src} | {rt} | {st} | {rte} | {ste} |')
    few = [ds.CLASS_NAMES[ds.CLASSES.index(c)] for c in OPS if info['writers'][c] < 20]
    if few:
        lines += ['', f'Limitation: HASYv2 has fewer than 20 writers for {", ".join(few)}, so accuracy on real '
                      'handwriting of these symbols is only weakly established (small, low-diversity test set). '
                      'Collect kit samples of them with the data collection mode and retrain (`make model`).']
    lines += ['', '## Accuracy', '', '| Test set | samples | float | int8 (kit) |', '|---|---|---|---|']
    for name, r in results.items():
        lines.append(f'| {name} | {r["n"]} | {r["float"]:.2%} | {r["int8"]:.2%} |')
    mn = results['MNIST test']
    lines += ['', f'Problem mode only accepts digits (outputs 0-9): MNIST int8 accuracy with that mask '
                  f'{mn["int8_masked"]:.2%}.', '',
              '## Re-entry threshold', '',
              f'`MODEL_MIN_PERMILLE = {thr["threshold"]}` (confidence {thr["threshold"] / 10:.1f} %): a character whose confidence is lower is shown as '
              f'\'?\' and has to be written again. On the {thr["n"]} validation images this rejects '
              f'{thr["correct_rejected"]:.1%} of the correct answers and {thr["errors_rejected"]:.1%} '
              f'of the {thr["errors"]} wrong ones.', '',
              '### Per class (int8)', '']
    for name, r in results.items():
        lines += [f'**{name}**: ' + ', '.join(f'{c} {a:.1%} ({n})' for c, n, a in r['per_class']), '']
    lines += ['## Sources', '',
              '- MNIST: Y. LeCun, C. Cortes, C. Burges; mirrors used by torchvision (MD5 verified).',
              '- HASYv2: M. Thoma, "The HASYv2 dataset", arXiv:1701.08380, doi:10.5281/zenodo.259444, ODbL 1.0.',
              '- TensorFlow / TFLite 2.15.1 (Apache 2.0): training, quantization and the reference kernels '
              'the firmware reproduces.', '']
    OUT_REPORT.write_text('\n'.join(lines), encoding='utf-8', newline='\n')


if __name__ == '__main__':
    main()
