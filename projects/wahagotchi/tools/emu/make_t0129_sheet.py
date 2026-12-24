"""T-0129: контактный лист «Радар: крестик на ближнем, приоритет урона, описание» (x3 NEAREST).

Вход: build/emu_shots_t0129/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0129/t0129_sheet.png + одиночные png в visual/t0129/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0129'
OUT = 'visual/t0129'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

items = [
    ('*_t0129_radar_help.bmp', 'Описание РАДАРА: 9 строк, «как играть»'),
    ('*_t0129_crosshair_melee_beam.bmp', 'Крестик на ближнем (ring 1) вне луча; дальний в луче цел'),
    ('*_t0129_crosshair_beam_next.bmp', 'Ближний убит — крестик перешёл на дальнего в луче'),
    ('*_t0129_two_melee_nearest.bmp', 'Два ближних вне луча — крестик на ближайшем (ring 2)'),
]

os.makedirs(PNG, exist_ok=True)
cols = 2
rows = 2
sheet = Image.new('RGB', (cols * W * SC, rows * H * SC), (0, 0, 0))
found = 0
for idx, (pat, _) in enumerate(items):
    files = sorted(glob.glob(os.path.join(SRC, pat)))
    if not files:
        print('MISS:', pat)
        continue
    f = files[-1]
    im = Image.open(f).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, cols)
    sheet.paste(big, (c * W * SC, r * H * SC))
    big.save(os.path.join(PNG, 't0129_' + os.path.basename(f).split('t0129_', 1)[1].replace('.bmp', '.png')))
    found += 1
sheet.save(os.path.join(OUT, 't0129_sheet.png'))
print('ok:', os.path.join(OUT, 't0129_sheet.png'), sheet.size, 'frames:', found)
