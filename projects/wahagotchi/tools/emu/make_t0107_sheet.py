from PIL import Image

shots = 'build/emu_shots_t0107'
names = ['94_t0107_wave_plaque', '186_t0107_bolter_fire',
         '181_t0107_map_icons', '187_t0107_death_mission']
spr = ['182_t0107_sprite', '183_t0107_sprite', '184_t0107_sprite', '185_t0107_sprite']
imgs = [Image.open(f'{shots}/{n}.bmp').convert('RGB') for n in names]
sp = [Image.open(f'{shots}/{n}.bmp').convert('RGB') for n in spr]
sc = 3
W, H = imgs[0].size
# 2x2 кадры + нижняя полоса из 4 кропов спрайта (30x30 -> x8)
crop = 30
cs = 8
bottom_h = crop * cs
sheet = Image.new('RGB', (2 * W * sc, 2 * H * sc + bottom_h), (0, 0, 0))
for idx, im in enumerate(imgs):
    r, c = divmod(idx, 2)
    sheet.paste(im.resize((W * sc, H * sc), Image.NEAREST), (c * W * sc, r * H * sc))
for idx, im in enumerate(sp):
    # боец стоит на тайле (4,4): центр (72,72) при cam=0
    b = im.crop((72 - crop // 2, 72 - crop // 2, 72 + crop // 2, 72 + crop // 2))
    x = idx * (sheet.width // 4)
    sheet.paste(b.resize((crop * cs, crop * cs), Image.NEAREST),
                (x, 2 * H * sc))
sheet.save('visual/t0107/t0107_sheet.png')
print('ok', sheet.size)
