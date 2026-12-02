"""
Datasets for the recognizer (all stored under data/, which git ignores).

- MNIST digits: official mirrors used by torchvision, verified by MD5.
- HASYv2 (Thoma 2017, ODbL 1.0, doi:10.5281/zenodo.259444): handwritten '+', '-',
  '\\times', '\\div'. Only the needed PNGs are extracted from the archive.
- Kit samples collected over UART (Phase 11): data/collected/<label>/*.png, already
  preprocessed by the firmware, so they are used as they are.

Images are uint8 28x28, 0 = background, 255 = ink (the MNIST convention).
"""
import csv
import gzip
import hashlib
import io
import pathlib
import tarfile
import urllib.request

import numpy as np
from PIL import Image

ROOT = pathlib.Path(__file__).resolve().parents[2]
DATA = ROOT / 'data'

CLASSES = ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '-', 'x', '/', '=']
CLASS_NAMES = ['0', '1', '2', '3', '4', '5', '6', '7', '8', '9', '+', '−', '×', '÷', '=']

# ---------------------------------------------------------------- MNIST
MNIST_MIRRORS = ['https://ossci-datasets.s3.amazonaws.com/mnist/',
                 'https://storage.googleapis.com/cvdf-datasets/mnist/']
MNIST_FILES = {
    'train-images-idx3-ubyte.gz': 'f68b3c2dcbeaaa9fbdd348bbdeb94873',
    'train-labels-idx1-ubyte.gz': 'd53e105ee54ea40749a09fcbcd1e9432',
    't10k-images-idx3-ubyte.gz': '9fb629c4189551a2d022fa330f9573f3',
    't10k-labels-idx1-ubyte.gz': 'ec29112dd5afa0611ce80d1b7f02629c',
}


def _download(urls, dest, md5=None, sha256=None):
    dest.parent.mkdir(parents=True, exist_ok=True)
    if not dest.exists():
        last = None
        for url in urls:
            try:
                print(f'downloading {url}')
                urllib.request.urlretrieve(url, dest)
                break
            except OSError as e:
                last = e
        else:
            raise SystemExit(f'cannot download {dest.name}: {last}')
    data = dest.read_bytes()
    if md5 and hashlib.md5(data).hexdigest() != md5:
        raise SystemExit(f'{dest}: MD5 mismatch')
    if sha256 and hashlib.sha256(data).hexdigest() != sha256:
        raise SystemExit(f'{dest}: SHA-256 mismatch')
    return dest


def _idx(path):
    with gzip.open(path, 'rb') as f:
        data = f.read()
    ndim = data[3]
    dims = [int.from_bytes(data[4 + 4 * i:8 + 4 * i], 'big') for i in range(ndim)]
    return np.frombuffer(data, dtype=np.uint8, offset=4 + 4 * ndim).reshape(dims)


def load_mnist():
    d = DATA / 'mnist'
    paths = {n: _download([m + n for m in MNIST_MIRRORS], d / n, md5=h) for n, h in MNIST_FILES.items()}
    return (_idx(paths['train-images-idx3-ubyte.gz']), _idx(paths['train-labels-idx1-ubyte.gz']),
            _idx(paths['t10k-images-idx3-ubyte.gz']), _idx(paths['t10k-labels-idx1-ubyte.gz']))


# ---------------------------------------------------------------- HASYv2
HASY_URL = 'https://zenodo.org/records/259444/files/HASYv2.tar.bz2?download=1'
HASY_SHA256 = '7c3ffe709e8c2b83f6ab7d8afc79f7b5f46421657981b1752d22a0ed0052aa2d'
HASY_LATEX = {'+': '+', '-': '-', 'x': '\\times', '/': '\\div'}


def load_hasy_raw():
    """Returns {class: [(user_id, ink float32 HxW in [0,1]), ...]} for the operators HASY has."""
    d = DATA / 'hasy'
    archive = _download([HASY_URL], d / 'HASYv2.tar.bz2', sha256=HASY_SHA256)
    cache = d / 'operators.npz'
    if cache.exists():
        z = np.load(cache, allow_pickle=False)
        out = {}
        for cls in HASY_LATEX:
            imgs, users = z[f'img_{cls}'], z[f'user_{cls}']
            out[cls] = list(zip(users.tolist(), imgs.astype(np.float32) / 255.0))
        return out

    want = {latex: cls for cls, latex in HASY_LATEX.items()}
    out = {cls: [] for cls in HASY_LATEX}
    with tarfile.open(archive, 'r:bz2') as tar:
        labels = tar.extractfile('hasy-data-labels.csv').read().decode('utf-8')
        pick = {}
        for row in csv.DictReader(io.StringIO(labels)):
            if row['latex'] in want:
                pick[row['path']] = (want[row['latex']], row['user_id'])
        for member in tar:
            if member.name in pick:
                cls, user = pick[member.name]
                img = Image.open(io.BytesIO(tar.extractfile(member).read())).convert('L')
                ink = 1.0 - np.asarray(img, dtype=np.float32) / 255.0      # black ink on white
                out[cls].append((user, ink))
    np.savez_compressed(cache, **{f'img_{c}': np.stack([(i * 255).astype(np.uint8) for _, i in v])
                                  for c, v in out.items()},
                        **{f'user_{c}': np.array([u for u, _ in v]) for c, v in out.items()})
    return out


# ---------------------------------------------------------------- kit samples
def load_collected():
    """Kit-preprocessed samples saved by tools/uart/collect.py."""
    d = DATA / 'collected'
    xs, ys = [], []
    if d.exists():
        for ci, cls in enumerate(CLASSES):
            for p in sorted((d / _dirname(cls)).glob('*.png')):
                xs.append(np.asarray(Image.open(p).convert('L'), dtype=np.uint8))
                ys.append(ci)
    if not xs:
        return np.zeros((0, 28, 28), np.uint8), np.zeros((0,), np.int64)
    return np.stack(xs), np.array(ys)


def _dirname(cls):
    return {'+': 'plus', '-': 'minus', 'x': 'times', '/': 'divide', '=': 'equals'}.get(cls, cls)


def class_dirname(index):
    return _dirname(CLASSES[index])


# ---------------------------------------------------------------- normalization
def mnist_normalize(ink):
    """Same steps as firmware/src/core/preprocess.c, for images instead of strokes:
    crop the ink, scale to fit 20x20 keeping the aspect ratio (anti-aliased), then
    put the centre of mass at the centre of 28x28. ink: float HxW in [0,1]."""
    ys, xs = np.nonzero(ink > 0.08)
    if len(xs) == 0:
        return None
    crop = ink[ys.min():ys.max() + 1, xs.min():xs.max() + 1]
    h, w = crop.shape
    s = 20.0 / max(h, w)
    nw, nh = max(1, int(round(w * s))), max(1, int(round(h * s)))
    small = Image.fromarray(np.clip(crop * 255, 0, 255).astype(np.uint8)).resize((nw, nh), Image.LANCZOS)
    box = np.zeros((20, 20), np.float32)
    ox, oy = (20 - nw) // 2, (20 - nh) // 2
    box[oy:oy + nh, ox:ox + nw] = np.asarray(small, np.float32)
    total = box.sum()
    if total <= 0:
        return None
    cy = (box.sum(axis=1) * (np.arange(20) + 0.5)).sum() / total
    cx = (box.sum(axis=0) * (np.arange(20) + 0.5)).sum() / total
    px = int(np.clip(np.floor(14.5 - cx), 0, 8))
    py = int(np.clip(np.floor(14.5 - cy), 0, 8))
    out = np.zeros((28, 28), np.float32)
    out[py:py + 20, px:px + 20] = box
    return np.clip(np.round(out), 0, 255).astype(np.uint8)


def stroke_width(img):
    """Mean stroke width estimate of a uint8 28x28 image: 2 * area / perimeter."""
    on = img >= 128
    area = on.sum()
    if area == 0:
        return 0.0
    pad = np.pad(on, 1)
    inner = pad[1:-1, 1:-1] & pad[:-2, 1:-1] & pad[2:, 1:-1] & pad[1:-1, :-2] & pad[1:-1, 2:]
    perimeter = (on & ~inner).sum()
    return 2.0 * area / max(perimeter, 1)
