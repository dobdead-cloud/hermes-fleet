"""T-0132: контактный лист «УСКОРЕНИЕ ×5» (x3 NEAREST).

Вход: build/emu_shots_t0132/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0132/t0132_sheet.png + одиночные png в visual/t0132/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0132'
OUT = 'visual/t0132'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

os.makedirs(PNG, exist_ok=True)
real_items = [
    ('*_t0132_bridge_x5.bmp', 'Мостик: маркер [X5] в шапке'),
    ('*_t0132_cogitator_x5.bmp', 'Когитатор: УСКОРЕНИЕ: X5 / XP X5 · ЛЕЧЕНИЯ И ПАТРУЛИ /5'),
    ('*_cogitator_x5.bmp', 'Когитатор: тост «УСКОРЕНИЕ: X5» (блок A)'),
    ('*_bridge_x5.bmp', 'Мостик: маркер [X5] мигает (блок A)'),
]

cols = 2
rows = 2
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

sheet_path = os.path.join(OUT, 't0132_sheet.png')
sheet.save(sheet_path)
print('sheet', sheet_path, 'items', found)
