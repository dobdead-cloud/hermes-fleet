from PIL import Image

shots = 'build/emu_shots_t0106'
names = ['163_t0106_bridge_wounded_l5', '164_t0106_bridge_levelup',
         '165_t0106_brief_hp_ar', '166_t0106_mission_levelup']
imgs = [Image.open(f'{shots}/{n}.bmp').convert('RGB') for n in names]
sc = 3
W, H = imgs[0].size
cols = 2
rows = 2
sheet = Image.new('RGB', (cols * W * sc, rows * H * sc), (0, 0, 0))
for idx, im in enumerate(imgs):
    r, c = divmod(idx, cols)
    sheet.paste(im.resize((W * sc, H * sc), Image.NEAREST), (c * W * sc, r * H * sc))
sheet.save('visual/t0106/t0106_sheet.png')
print('ok')
