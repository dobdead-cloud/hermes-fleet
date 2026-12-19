#!/usr/bin/env python3
import json, os, glob
from PIL import Image, ImageEnhance

_HERE = os.path.dirname(os.path.abspath(__file__))
GEN_DIR = os.path.normpath(os.path.join(_HERE, '..'))            # visual/v3/gen
REPO_ROOT = os.path.normpath(os.path.join(_HERE, '..', '..', '..', '..'))
WORK = os.environ.get('WAH_GEN_WORK', os.path.expanduser('~/.cache/wahagotchi_gen'))
ROOT = WORK
BATCH = ROOT + '/polza_batch/raw'
PILOT = ROOT + '/polza_pilot'
GEN = GEN_DIR
os.makedirs(f'{GEN}/sprites', exist_ok=True)
os.makedirs(f'{GEN}/bg', exist_ok=True)

RANKS = ['scout', 'devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
STATES = ['calm', 'repair', 'pray', 'thirst', 'rage', 'wounded']

def key_green(im):
    im = im.convert('RGBA'); px = im.load(); w, h = im.size
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if g > 100 and g - r > 50 and g - b > 50:
                px[x, y] = (0, 0, 0, 0)
    return im

def post(path, out):
    im = key_green(Image.open(path))
    bb = im.split()[-1].getbbox()
    if bb: im = im.crop(bb)
    w, h = im.size
    s = min(92.0 / w, 102.0 / h)
    nw, nh = max(1, round(w * s)), max(1, round(h * s))
    im = im.resize((nw, nh), Image.NEAREST)
    canvas = Image.new('RGBA', (96, 112), (0, 0, 0, 0))
    x = round(48 - nw / 2); y = 111 - nh
    x = max(0, min(96 - nw, x)); y = max(0, min(112 - nh, y))
    canvas.paste(im, (x, y), im)
    rgb = canvas.convert('RGB')
    q = rgb.quantize(colors=16, method=Image.MEDIANCUT, dither=Image.NONE).convert('RGBA')
    q.putalpha(canvas.split()[-1])
    q.save(out)
    return out

def src_for(rank, state):
    if rank == 'scout':
        if state == 'calm': return f'{GEN}/ref/scout_ref.jpg'
        if state in ('pray', 'thirst', 'rage'): return f'{PILOT}/scout_{state}_raw.png'
        return f'{BATCH}/scout_{state}.png'
    if state == 'calm':
        if rank == 'devastator': return f'{GEN}/ref/devastator_ref.jpg'
        return f'{BATCH}/base_{rank}.png'
    return f'{BATCH}/{rank}_{state}.png'

missing = []
for rank in RANKS:
    for state in STATES:
        sp = src_for(rank, state)
        if not os.path.exists(sp):
            missing.append((rank, state, sp)); continue
        post(sp, f'{GEN}/sprites/{rank}_{state}.png')
print('missing', missing)

# backgrounds
for name in ['bg_drop_bay', 'bg_forge', 'bg_chapel', 'bg_cogitator', 'bg_space_hulk']:
    sp = f'{BATCH}/{name}.png'
    if not os.path.exists(sp):
        print('missing bg', name); continue
    im = Image.open(sp).convert('RGB').resize((240, 240), Image.NEAREST)
    im = ImageEnhance.Brightness(im).enhance(0.65)
    im.save(f'{GEN}/bg/{name}.png')
# bridge from pilot already processed
im = Image.open(f'{GEN}/pilot/bg_bridge.png').convert('RGB')
im.save(f'{GEN}/bg/bg_bridge.png')

# contact sheets: sprites 2x grid 6 cols x 9 rows
pad = 6; sc = 2
tw, th = 96 * sc, 112 * sc
sheet = Image.new('RGB', (6 * tw + 7 * pad, len(RANKS) * th + (len(RANKS) + 1) * pad), (18, 20, 22))
for r, rank in enumerate(RANKS):
    for c, state in enumerate(STATES):
        p = f'{GEN}/sprites/{rank}_{state}.png'
        if not os.path.exists(p): continue
        im = Image.open(p).resize((tw, th), Image.NEAREST)
        bg = Image.new('RGB', (tw, th), (10, 12, 10)); bg.paste(im, (0, 0), im)
        sheet.paste(bg, (pad + c * (tw + pad), pad + r * (th + pad)))
sheet.save(f'{GEN}/contact_sprites.png')
print('sprites sheet', sheet.size)

# bg contact 3x2 at 240
names = ['bg_bridge', 'bg_drop_bay', 'bg_forge', 'bg_chapel', 'bg_cogitator', 'bg_space_hulk']
bgp = f'{GEN}/bg'; bgp2 = f'{GEN}'
sheet = Image.new('RGB', (3 * 240 + 4 * 8, 2 * 240 + 3 * 8), (18, 20, 22))
for i, n in enumerate(names):
    im = Image.open(f'{bgp}/{n}.png')
    sheet.paste(im, (8 + (i % 3) * 248, 8 + (i // 3) * 248))
sheet.save(f'{GEN}/contact_bg.png')
print('bg sheet', sheet.size)

# manifest
import time
man = {'generated_at': time.strftime('%Y-%m-%dT%H:%M:%SZ', time.gmtime()), 'project': 'wahagotchi v3', 'pilot': {}, 'batch': {}}
cost = 0.0
for p in sorted(glob.glob(PILOT + '/**/*.json', recursive=True) + glob.glob(BATCH + '/*.json')):
    try:
        d = json.load(open(p))
    except Exception:
        continue
    u = d.get('usage') or {}
    c = float(u.get('cost_rub', 0) or 0)
    cost += c
    name = os.path.basename(p)[:-5]
    man['batch'][name] = {'model': d.get('model'), 'status': d.get('status'), 'cost_rub': c, 'id': d.get('id')}
man['total_cost_rub_in_json'] = round(cost, 2)
json.dump(man, open(f'{GEN}/manifest.json', 'w'), ensure_ascii=False, indent=1)
print('manifest, cost from jsons', round(cost, 2))
