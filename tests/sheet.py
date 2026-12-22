#!/usr/bin/env python3
"""all screens of the last host run on one sheet: sheet.py OUT.png [scale] [ms ...]"""
import sys, re
from pathlib import Path
from PIL import Image
d = Path(__file__).resolve().parent.parent / "build/dinghy/build/host"
want = set(sys.argv[3:])
f = sorted(d.glob("dinghy-*.png"), key=lambda p: int(re.search(r"-(\d+)", p.stem)[1]))
f = [p for p in f if not want or re.search(r"-(\d+)", p.stem)[1] in want]
z = int(float(sys.argv[2]) * 240) if len(sys.argv) > 2 else 240
n = min(4 if z < 400 else 3, len(f))
s = Image.new("RGB", (n * (z + 8), -(-len(f) // n) * (z + 8)), "#666")
for i, p in enumerate(f): s.paste(Image.open(p).resize((240, 240), Image.NEAREST).resize((z, z), Image.NEAREST), (i % n * (z + 8) + 4, i // n * (z + 8) + 4))
s.save(sys.argv[1])
