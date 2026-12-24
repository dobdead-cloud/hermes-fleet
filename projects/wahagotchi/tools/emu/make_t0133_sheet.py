"""T-0133: контактный лист «радар: трассер выстрела + затухание 1300 мс» (x3 NEAREST).

Вход: build/emu_shots_t0133/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0133/t0133_sheet.png + одиночные png в visual/t0133/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0133'
OUT = 'visual/t0133'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

os.makedirs(PNG, exist_ok=True)
real_items = [
    ('*_t0133_tracer_flight.bmp', 'Трассер выстрела в полёте (от центра к цели)'),
    ('*_t0133_tracer_gone.bmp', 'Через 200 мс — трассер погас'),
    ('*_t0133_dim_4000.bmp', 'Цель на 4.0 с уже тусклая (50%) — затухание −28%'),
]

cols = 3
rows = 1
sheet = Image.new('RGB', (cols * W * SC, rows * H * SC), (0, 0, 0))
found = 0
for idx, (pat, _label) in enumerate(real_items):
    files = sorted(glob.glob(os.path.join(SRC, pat)))
    if not files:
        print('MISSING', pat)
        continue
    im = Image.open(files[0]).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    x = (idx % cols) * W * SC
    y = (idx // cols) * H * SC
    sheet.paste(big, (x, y))
    out_png = os.path.join(PNG, os.path.basename(files[0]).replace('.bmp', '.png'))
    big.save(out_png)
    print('ok', out_png)
    found += 1

sheet_path = os.path.join(OUT, 't0133_sheet.png')
sheet.save(sheet_path)
print('sheet', sheet_path, 'items', found)
