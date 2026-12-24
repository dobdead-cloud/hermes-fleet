"""T-0118: контактный лист «Досье — сводка баффов от реликвий» (x3 NEAREST).

Вход: build/emu_shots_t0118/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0118/t0118_sheet.png + одиночные png в visual/t0118/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0118'
OUT = 'visual/t0118'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

items = [
    ('*_t0118_dossier_relics_top.bmp', 'С реликвиями: РЕЛИКВИИ: 6, 1-4/6'),
    ('*_t0118_dossier_relics_all.bmp', 'Все 40: РЕЛИКВИИ: 40, 1-4/38'),
    ('*_t0118_dossier_relics_scroll.bmp', 'Скролл [C] ×3: 4-7/38'),
    ('*_t0118_dossier_relics_bottom.bmp', 'Скролл в конец: 35-38/38'),
    ('*_t0118_dossier_death_company.bmp', 'Рота Смерти: тот же блок'),
    ('*_t0118_dossier_dreadnought.bmp', 'Дредноут: тот же блок'),
    ('*_t0118_dossier_no_relics.bmp', 'Без реликвий: РЕЛИКВИЙ НЕТ'),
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
    im = Image.open(files[0]).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, cols)
    sheet.paste(big, (c * W * SC, r * H * SC))
    big.save(os.path.join(PNG, os.path.basename(files[0]).split('_', 1)[1].replace('.bmp', '.png')))
    found += 1
sheet.save(os.path.join(OUT, 't0118_sheet.png'))
print('ok:', os.path.join(OUT, 't0118_sheet.png'), sheet.size, 'frames:', found)
