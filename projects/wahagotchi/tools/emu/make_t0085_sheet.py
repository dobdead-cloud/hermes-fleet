from PIL import Image
import glob, os
files = sorted(glob.glob('build/emu_shots_t0085/*t0085_*.bmp'))
imgs = [Image.open(f).convert('RGB') for f in files]
w, h = imgs[0].size
scale = 3
pad = 8
sheet = Image.new('RGB', (w * scale * len(imgs) + pad * (len(imgs) - 1), h * scale), (0, 0, 0))
for i, im in enumerate(imgs):
    sheet.paste(im.resize((w * scale, h * scale), Image.NEAREST), (i * (w * scale + pad), 0))
os.makedirs('visual/t0085', exist_ok=True)
sheet.save('visual/t0085/loadout_sheet.png')
Image.open(files[0]).convert('RGB').resize((720, 720), Image.NEAREST).save('/tmp/scout.png')
Image.open(files[4]).convert('RGB').resize((720, 720), Image.NEAREST).save('/tmp/dc.png')
print(sheet.size)
