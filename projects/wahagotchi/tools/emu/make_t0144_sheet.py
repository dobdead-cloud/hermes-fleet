"""T-0144: контактный лист ручной стрельбы (ползунок прицела).

Вход: /tmp/t0144shots (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0144/t0144_sheet.png + png/.
"""
import glob
import os
from PIL import Image

SRC = '/tmp/t0144shots'
OUT = 'visual/t0144'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

os.makedirs(PNG, exist_ok=True)

items = [
    ('*_t0084_manual_aim.bmp', 'ИДЕАЛ: ползунок в центре (белый бегунок)'),
    ('*_t0084_overheat.bmp', 'ПЕРЕГРЕВ после [B] на heat 99'),
    ('*_t0084_cooling.bmp', 'ОХЛАДИТЬ: [B] молчит'),
    ('*_t0084_crit.bmp', 'LOS чист: [B] по ИДЕАЛУ, крит x1.5'),
]

tiles = []
for pat, cap in items:
    fs = sorted(glob.glob(os.path.join(SRC, pat)))
    if not fs:
        raise SystemExit('нет файла: ' + pat)
    im = Image.open(fs[0]).convert('RGB').resize((W * SC, H * SC), Image.NEAREST)
    name = os.path.splitext(os.path.basename(fs[0]))[0]
    im.save(os.path.join(PNG, os.path.basename(name) + '.png'))
    tiles.append((im, cap))

cols = 2
rows = (len(tiles) + cols - 1) // cols
sheet = Image.new('RGB', (cols * W * SC, rows * H * SC), (0, 0, 0))
for i, (im, cap) in enumerate(tiles):
    sheet.paste(im, ((i % cols) * W * SC, (i // cols) * H * SC))
sheet.save(os.path.join(OUT, 't0144_sheet.png'))
print('ok', os.path.join(OUT, 't0144_sheet.png'), sheet.size)
