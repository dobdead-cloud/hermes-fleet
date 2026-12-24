"""T-0131: контактный лист «Отзыв автономного патруля» (x3 NEAREST).

Вход: build/emu_shots_t0131/ (BMP из `wahagotchi_emu --selftest --shots DIR`).
Выход: visual/t0131/t0131_sheet.png + одиночные png в visual/t0131/png/.
"""
import glob
import os
from PIL import Image

SRC = 'build/emu_shots_t0131'
OUT = 'visual/t0131'
PNG = os.path.join(OUT, 'png')
SC = 3
W = H = 240

items = [
    ('*_t0131_patrol_away.bmp', 'Экран активного патруля: «ДОЛГО [B] — ОТОЗВАТЬ»'),
    ('*_t0131_confirm.bmp', 'Подтверждение: «ОТОЗВАТЬ? [B] ДА / [C] НЕТ»'),
    ('*_t0131_result_cancel.bmp', 'Сводка отзыва: «ТЯЖЁЛОЕ РАНЕНИЕ — ЭВАКУИРОВАН», 0 наград'),
    ('*_t0131_bridge_patrol.bmp', 'Логово (Мостик): «ДОЛГО [C] — ОТОЗВАТЬ»'),
    ('*_t0131_list_recall.bmp', 'Список ВЫСАДКИ: активное задание «[B] ОТОЗВАТЬ»'),
]

os.makedirs(PNG, exist_ok=True)
cols = 2
rows = 3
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
    name = 't0131_' + os.path.basename(f).split('t0131_', 1)[1].replace('.bmp', '.png')
    big.save(os.path.join(PNG, name))
    found += 1
sheet.save(os.path.join(OUT, 't0131_sheet.png'))
print('ok:', os.path.join(OUT, 't0131_sheet.png'), sheet.size, 'frames:', found)
