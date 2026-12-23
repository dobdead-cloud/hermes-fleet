from PIL import Image

shots = 'build/emu_shots_t0103'
names = ['176_t0103_repair_timer', '177_t0103_bridge_busy',
         '179_t0103_bridge_repair_busy', '178_t0103_sortie_busy']
for n in ['175_t0103_repair_choice'] + names:
    Image.open(f'{shots}/{n}.bmp').convert('RGB').save(
        f'visual/t0103/{n.split("_", 1)[1]}.png')
imgs = [Image.open(f'{shots}/{n}.bmp').convert('RGB') for n in names]
sc = 3
W, H = imgs[0].size
sheet = Image.new('RGB', (2 * W * sc, 2 * H * sc), (0, 0, 0))
for idx, im in enumerate(imgs):
    r, c = divmod(idx, 2)
    sheet.paste(im.resize((W * sc, H * sc), Image.NEAREST), (c * W * sc, r * H * sc))
sheet.save('visual/t0103/t0103_addon_sheet.png')
print('ok')
