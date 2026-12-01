"""Convert every .ppm in a directory to .png (2x nearest-neighbour, easier to inspect)."""
import pathlib
import sys

from PIL import Image

for ppm in sorted(pathlib.Path(sys.argv[1]).glob('*.ppm')):
    img = Image.open(ppm)
    img.resize((img.width * 2, img.height * 2), Image.NEAREST).save(ppm.with_suffix('.png'))
