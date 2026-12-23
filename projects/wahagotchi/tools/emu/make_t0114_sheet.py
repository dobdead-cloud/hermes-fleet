"""T-0114: контактный лист «волна м1 / волна м6» (x3 NEAREST).

Вход: build/emu_shots_t0114/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0114/t0114_sheet.png (2 кадра) и одиночные png.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0114'
OUT = 'visual/t0114'
SC = 3
W = H = 240

items = [
    ('t0114_wave_m1', 'волна миссии 1 (tut3): 5–6 генокрадов'),
    ('t0114_wave_m6', 'волна миссии 6 (cm5): 5–11 генокрадов'),
]

os.makedirs(OUT, exist_ok=True)
cols = 2
rows = 1
sheet = Image.new('RGB', (cols * W * SC, rows * H * SC), (0, 0, 0))
for idx, (tag, _) in enumerate(items):
    hits = sorted(glob.glob(os.path.join(SRC, '*_%s.bmp' % tag)))
    if not hits:
        raise SystemExit('no shot for %s' % tag)
    im = Image.open(hits[0]).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, cols)
    sheet.paste(big, (c * W * SC, r * H * SC))
    big.save(os.path.join(OUT, tag + '.png'))
sheet.save(os.path.join(OUT, 't0114_sheet.png'))
print('ok:', os.path.join(OUT, 't0114_sheet.png'), sheet.size)
