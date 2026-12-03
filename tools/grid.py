"""Puts frame shots (game/shots/*.bmp) side by side in scratch/grid.png: python tools/grid.py [first] [count] [cols]"""
import sys
from pathlib import Path
from PIL import Image
root = Path(__file__).resolve().parent.parent
shots = sorted((root / 'game' / 'shots').glob('*.bmp'))
first = int(sys.argv[1]) if len(sys.argv) > 1 else 0
count = int(sys.argv[2]) if len(sys.argv) > 2 else 4
cols = int(sys.argv[3]) if len(sys.argv) > 3 else 2
shots = shots[first:first + count]
w, h = 480, 360
rows = (len(shots) + cols - 1) // cols
grid = Image.new('RGB', (w * cols, h * rows))
for i, f in enumerate(shots):
    im = Image.open(f)
    grid.paste(im.resize((w, int(w * im.height / im.width))), ((i % cols) * w, (i // cols) * h))
grid.save(root / 'scratch' / 'grid.png')
print(' '.join(f.stem for f in shots))
