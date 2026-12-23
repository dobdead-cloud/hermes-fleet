"""T-0113: контактный лист «бриф / плашки целей / HUD / засада» (x3 NEAREST).

Вход: build/emu_shots_t0113/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0113/t0113_sheet.png (5 кадров + пустая ячейка) и одиночные png.
"""
import os
from PIL import Image

SRC = 'build/emu_shots_t0113'
OUT = 'visual/t0113'
SC = 3
W = H = 240

items = [
    ('201_t0113_brief.bmp', 'бриф cmp01: ПРОВЕРИТЬ/ВКЛЮЧИТЬ/ОТКЛЮЧИТЬ с именами'),
    ('202_t0113_plaque_lore.bmp', 'плашка tut3: ВЫХОД ОТКРЫТ / келья пуста'),
    ('203_t0113_plaque_cmp01.bmp', 'плашка cmp01: РЕЛИКВАРИЙ / результат'),
    ('204_t0113_hud_goal.bmp', 'HUD: ЦЕЛИ k/N + краткое имя точки'),
    ('205_t0113_ambush.bmp', 'засада: окно [B] 0.8 с, укус 1.4 с'),
]

os.makedirs(OUT, exist_ok=True)
cols = 3
rows = 2
sheet = Image.new('RGB', (cols * W * SC, rows * H * SC), (0, 0, 0))
for idx, (fn, _) in enumerate(items):
    im = Image.open(os.path.join(SRC, fn)).convert('RGB')
    big = im.resize((W * SC, H * SC), Image.NEAREST)
    r, c = divmod(idx, cols)
    sheet.paste(big, (c * W * SC, r * H * SC))
    big.save(os.path.join(OUT, fn.split('_', 1)[1].replace('.bmp', '.png')))
sheet.save(os.path.join(OUT, 't0113_sheet.png'))
print('ok:', os.path.join(OUT, 't0113_sheet.png'), sheet.size)
