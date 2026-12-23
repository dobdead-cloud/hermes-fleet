from PIL import Image

shots = 'build/emu_shots_t0105'
names = ['155_t0105_briefing', '156_t0105_hud_goals', '157_t0105_goal_point',
         '158_t0105_goal_done', '159_t0105_hud_exit_open',
         '160_t0105_plaque_osmotreno', '161_t0105_goal_terminal',
         '162_t0105_plaque_terminal']
imgs = [Image.open(f'{shots}/{n}.bmp').convert('RGB') for n in names]
sc = 2
W, H = imgs[0].size
cols = 4
rows = 2
sheet = Image.new('RGB', (cols * W * sc, rows * H * sc), (0, 0, 0))
for idx, im in enumerate(imgs):
    r, c = divmod(idx, cols)
    sheet.paste(im.resize((W * sc, H * sc), Image.NEAREST), (c * W * sc, r * H * sc))
sheet.save('visual/t0105/t0105_sheet.png')

cs = Image.new('RGB', (2 * W * 3, H * 3), (0, 0, 0))
for i, n in enumerate(['157_t0105_goal_point', '161_t0105_goal_terminal']):
    im = Image.open(f'{shots}/{n}.bmp').convert('RGB').resize((W * 3, H * 3), Image.NEAREST)
    cs.paste(im, (i * W * 3, 0))
cs.save('visual/t0105/t0105_goal_crops.png')
print('ok')
