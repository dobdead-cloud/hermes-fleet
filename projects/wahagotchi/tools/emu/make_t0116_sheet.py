"""T-0116: контактный лист «экран выбора Апотекариона / Ремонта» (x3 NEAREST).

Вход: build/emu_shots_t0116/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0116/t0116_sheet.png + одиночные png кадров.
"""
import os
from PIL import Image

SRC = 'build/emu_shots_t0116'
OUT = 'visual/t0116'
SC = 3
W = H = 240

items = [
    ('209_t0116_apoth_choice.bmp', 'Апотекарион: 90 HP (9 мин), цена 19 рекв.'),
    ('210_t0116_repair_choice.bmp', 'Ремонт: 20 AR (2 мин), цена 12 рекв.'),
]

os.makedirs(OUT, exist_ok=True)
cols = 2
rows = 1
sheet = Image.new('RGB', (cols * W * SC, rows * H * SC), (0, 0, 0))
for idx, (fn, _) in enumerate(items):
    im = Image.open(os.path.join(SRC, fn)).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, cols)
    sheet.paste(big, (c * W * SC, r * H * SC))
    big.save(os.path.join(OUT, fn.split('_', 1)[1].replace('.bmp', '.png')))
sheet.save(os.path.join(OUT, 't0116_sheet.png'))
print('ok:', os.path.join(OUT, 't0116_sheet.png'), sheet.size)
