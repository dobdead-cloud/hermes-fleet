"""T-0125: контактный лист «Навигация: миссии в ВЫСАДКЕ, имена миссий» (x3 NEAREST).

Вход: build/emu_shots_t0125/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0125/t0125_sheet.png + одиночные png в visual/t0125/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0125'
OUT = 'visual/t0125'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

items = [
    ('*_t0125_menu.bmp', 'Меню: 7 страниц (МОСТИК 1/7, с Мостика миссии закрыты)'),
    ('*_t0125_sortie.bmp', 'ВЫСАДКА: список — МИССИИ / ЗАЧИСТКА / ПОИСК'),
    ('*_t0125_mission_list.bmp', 'ВЫСАДКА → МИССИИ: 6 миссий по именам, замки'),
    ('*_t0125_brief.bmp', 'БРИФИНГ: «МИССИЯ 1 — СЛЕДЫ В ТРЮМЕ» (без id карты)'),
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
    f = files[-1]  # последний (блок Z19) — чистое состояние
    im = Image.open(f).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, cols)
    sheet.paste(big, (c * W * SC, r * H * SC))
    big.save(os.path.join(PNG, 't0125_' + os.path.basename(f).split('t0125_', 1)[1].replace('.bmp', '.png')))
    found += 1
sheet.save(os.path.join(OUT, 't0125_sheet.png'))
print('ok:', os.path.join(OUT, 't0125_sheet.png'), sheet.size, 'frames:', found)
