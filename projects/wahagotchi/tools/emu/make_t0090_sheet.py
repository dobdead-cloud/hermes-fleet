#!/usr/bin/env python3
"""T-0090: контактный лист и отдельные скрины экрана СБОР (реликвия вправо,
эффект в рамку под характеристиками)."""
from PIL import Image
import glob
import os

files = sorted(glob.glob('build/emu_shots_t0090/*t0090_*.bmp'))
imgs = [Image.open(f).convert('RGB') for f in files]
w, h = imgs[0].size
scale = 3
pad = 8
cols = 2
rows = (len(imgs) + cols - 1) // cols
cw, ch = w * scale, h * scale
os.makedirs('visual/t0090', exist_ok=True)
sheet = Image.new('RGB', (cw * cols + pad * (cols - 1), ch * rows + pad * (rows - 1)),
                  (0, 0, 0))
for i, im in enumerate(imgs):
    r, c = divmod(i, cols)
    sheet.paste(im.resize((cw, ch), Image.NEAREST), (c * (cw + pad), r * (ch + pad)))
sheet.save('visual/t0090/loadout_sheet.png')
for f in files:
    name = os.path.basename(f).replace('.bmp', '').split('_', 1)[1]
    Image.open(f).convert('RGB').resize((720, 720), Image.NEAREST).save(
        'visual/t0090/%s.png' % name)
print('sheet', sheet.size, 'files', len(files))
