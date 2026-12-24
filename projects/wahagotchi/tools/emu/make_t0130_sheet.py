"""T-0130: контактный лист «Навигация: раздел/внутри + Досье» (x3 NEAREST).

Вход: build/emu_shots_t0130/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0130/t0130_sheet.png + одиночные png в visual/t0130/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0130'
OUT = 'visual/t0130'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

items = [
    ('*_t0130_menu_bridge.bmp', 'Меню: 6 разделов, «РАЗДЕЛ 1/6 · МОСТИК», «A/C — РАЗДЕЛЫ»'),
    ('*_t0130_menu_sortie.bmp', 'Раздел ВЫСАДКА: «РАЗДЕЛ 2/6 · ВЫСАДКА»'),
    ('*_t0130_sortie_list_crumbs.bmp', 'Подэкран: крошки «ВЫСАДКА › ВЫБОР», рамка, подсказка подэкрана'),
    ('*_t0130_mission_list_crumbs.bmp', 'Подэкран: крошки «ВЫСАДКА › МИССИИ»'),
    ('*_t0130_brief_crumbs.bmp', 'Подэкран: крошки «ВЫСАДКА › БРИФИНГ»'),
    ('*_t0130_dossier_sub.bmp', 'Досье с Мостика [B]: крошки «МОСТИК › ДОСЬЕ»'),
    ('*_t0130_dossier_back_bridge.bmp', 'Из Досье назад (долгое B) — Мостик'),
    ('*_t0130_curtain.bmp', 'Шторка перехода при входе в подэкран'),
]

os.makedirs(PNG, exist_ok=True)
cols = 4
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
    name = 't0130_' + os.path.basename(f).split('t0130_', 1)[1].replace('.bmp', '.png')
    big.save(os.path.join(PNG, name))
    found += 1
sheet.save(os.path.join(OUT, 't0130_sheet.png'))
print('ok:', os.path.join(OUT, 't0130_sheet.png'), sheet.size, 'frames:', found)
