"""Convert every .ppm/.pgm in a directory to .png (2x nearest-neighbour, easier to inspect)."""
import pathlib
import sys

from PIL import Image

for ppm in sorted(list(pathlib.Path(sys.argv[1]).glob('*.ppm')) + list(pathlib.Path(sys.argv[1]).glob('*.pgm'))):
    img = Image.open(ppm)
    img.resize((img.width * 2, img.height * 2), Image.NEAREST).save(ppm.with_suffix('.png'))
