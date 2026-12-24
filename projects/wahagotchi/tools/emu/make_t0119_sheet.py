"""T-0119: контактный лист «Чаша и Молитва после T-0117» (x3 NEAREST).

Вход: build/emu_shots_t0119/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0119/t0119_sheet.png + одиночные png в visual/t0119/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0119'
OUT = 'visual/t0119'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

items = [
    ('*_t0119_prayer_card_6h.bmp', 'Карточка Молитвы: 6 Ч'),
    ('*_t0119_prayer_card_12h.bmp', 'Карточка Молитвы: 12 Ч'),
    ('*_t0119_prayer_12h_timer.bmp', 'Таймер 12 ч: ОСТАЛОСЬ 12:00:00'),
    ('*_t0119_prayer_done_toast.bmp', 'Готово: тост «ЖАЖДА В НОЛЬ, ЯРОСТЬ -12»'),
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
    im = Image.open(files[0]).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, cols)
    sheet.paste(big, (c * W * SC, r * H * SC))
    big.save(os.path.join(PNG, os.path.basename(files[0]).split('_', 1)[1].replace('.bmp', '.png')))
    found += 1
sheet.save(os.path.join(OUT, 't0119_sheet.png'))
print('ok:', os.path.join(OUT, 't0119_sheet.png'), sheet.size, 'frames:', found)
