"""T-0135: контактный лист «Счётчик разделов [A] N/6 [C]» (x3 NEAREST).

Вход: build/emu_shots_t0135/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0135/t0135_sheet.png + одиночные png в visual/t0135/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0135'
OUT = 'visual/t0135'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

items = [
    ('*_t0135_menu_bridge.bmp', 'Меню (верх): «[A] 1/6 [C]» жёлтым в рамке'),
    ('*_t0135_menu_sortie.bmp', 'Раздел 2/6 ВЫСАДКА: «[A] 2/6 [C]» в рамке'),
    ('*_t0135_sortie_list.bmp', 'Подэкран «ВЫСАДКА › ВЫБОР»: счётчика нет'),
    ('*_t0135_dossier.bmp', 'Подэкран «МОСТИК › ДОСЬЕ»: счётчика нет'),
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
    name = 't0135_' + os.path.basename(f).split('t0135_', 1)[1].replace('.bmp', '.png')
    big.save(os.path.join(PNG, name))
    found += 1
sheet.save(os.path.join(OUT, 't0135_sheet.png'))
print('ok:', os.path.join(OUT, 't0135_sheet.png'), sheet.size, 'frames:', found)
