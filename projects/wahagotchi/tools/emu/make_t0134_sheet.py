"""T-0134: контактный лист «радар: крестик и огонь только по цели в луче» (x3 NEAREST).

Вход: build/emu_shots_t0134/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0134/t0134_sheet.png + одиночные png в visual/t0134/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0134'
OUT = 'visual/t0134'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

os.makedirs(PNG, exist_ok=True)
real_items = [
    ('*_t0134_crosshair_in_beam.bmp', 'Крестик на дальней цели В ЛУЧЕ; ближняя (ring 1) вне луча — красный круг, без крестика'),
    ('*_t0134_target_out_beam.bmp', 'Луч ушёл (200°) — крестика нет ни на одной цели, выстрел холостой'),
    ('*_t0134_melee_red_circle.bmp', 'T-0134 доп. 24.12: ближняя (ring 1) в луче — красный круг (мили-цель), крестика нет'),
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

sheet_path = os.path.join(OUT, 't0134_sheet.png')
sheet.save(sheet_path)
print('sheet', sheet_path, 'items', found)
