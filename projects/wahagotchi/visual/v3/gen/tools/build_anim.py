#!/usr/bin/env python3
"""Hybrid frame builder for all 54 sprites: base frame1 + AI-effect layer + light motion + shared 16-colour palette."""
import json, os
from collections import Counter, deque
from PIL import Image

_HERE = os.path.dirname(os.path.abspath(__file__))
GEN_DIR = os.path.normpath(os.path.join(_HERE, '..'))            # visual/v3/gen
REPO_ROOT = os.path.normpath(os.path.join(_HERE, '..', '..', '..', '..'))
WORK = os.environ.get('WAH_GEN_WORK', os.path.expanduser('~/.cache/wahagotchi_gen'))
GEN = GEN_DIR
OUT = WORK + '/polza_anim'
RAW = OUT + '/frames/raw'
FIN = OUT + '/final'
os.makedirs(FIN, exist_ok=True)
RANKS = ['scout', 'devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
STATES = ['calm', 'repair', 'pray', 'thirst', 'rage', 'wounded']
DREADS = {'dread_furioso', 'dread_librarian'}
LENS_RANKS = {'devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator'}
LENS_STATES = {'calm', 'repair', 'pray', 'wounded'}
DIM = (80, 150, 68)
BRIGHT = (175, 255, 140)

def lum(c): return 0.3 * c[0] + 0.6 * c[1] + 0.1 * c[2]

def align_ai(path):
    im = Image.open(path).convert('RGB'); W, H = im.size
    s = W / 768.0
    y0 = round(64 * s); y1 = round(64 * s + 896 * s)
    im = im.crop((0, y0, W, y1)).resize((96, 112), Image.NEAREST).convert('RGBA')
    px = im.load()
    for y in range(112):
        for x in range(96):
            r, g, b, a = px[x, y]
            if g > 100 and g - r > 50 and g - b > 50:
                px[x, y] = (0, 0, 0, 0)
    return im

def find_lens(im):
    px = im.load(); out = []
    for y in range(8, 44):
        for x in range(30, 66):
            r, g, b, a = px[x, y]
            if a and abs(r - DIM[0]) < 25 and abs(g - DIM[1]) < 25 and abs(b - DIM[2]) < 25:
                out.append((x, y))
    return out

def glow_lens(im, lens):
    out = im.copy(); px = out.load(); lset = set(lens)
    for (x, y) in lens:
        px[x, y] = (BRIGHT[0], BRIGHT[1], BRIGHT[2], 255)
    for y in range(6, 48):
        for x in range(28, 68):
            if (x, y) in lset: continue
            if not lens: continue
            d = min(max(abs(x - lx), abs(y - ly)) for lx, ly in lens)
            if d > 2: continue
            r, g, b, a = px[x, y]
            if a == 0: continue
            k = 0.45 if d == 1 else 0.18
            px[x, y] = (int(r + (150 - r) * k * 0.55 + 90 * k * 0.3), min(255, int(g + (255 - g) * k)), int(b + (110 - b) * k), a)
    return out

def breathe(f, cut=64):
    out = f.copy()
    out.paste((0, 0, 0, 0), (0, 0, 96, cut))
    upper = f.crop((0, 0, 96, cut))
    sh = Image.new('RGBA', (96, cut), (0, 0, 0, 0))
    sh.paste(upper.crop((0, 1, 96, cut)), (0, 0))
    sh.paste(upper.crop((0, cut - 1, 96, cut)), (0, cut - 1))
    out.paste(sh, (0, 0), sh)
    return out

def shift_x(f, dx):
    out = Image.new('RGBA', (96, 112), (0, 0, 0, 0))
    out.paste(f, (dx, 0))
    return out

def draw_blood(px, cx, top, trail=0):
    """Draw a big blood drop (5x7) centered at cx, top row = top; optional 1px trail above."""
    DROP = ['..#..', '..#..', '.###.', '#####', '#####', '.###.', '..#..']
    CORE = (196, 22, 34); HI = (255, 130, 110); DARK = (92, 8, 14)
    for i in range(trail):
        y = top - 1 - i
        if 0 <= cx < 96 and 0 <= y < 112: px[cx, y] = (DARK[0], DARK[1], DARK[2], 255)
    for dy, row in enumerate(DROP):
        for dx, ch in enumerate(row):
            if ch != '#': continue
            x, y = cx - 2 + dx, top + dy
            if 0 <= x < 96 and 0 <= y < 112:
                if dy in (3, 4) and dx in (1, 2): col = HI if dx == 1 else CORE
                elif dy <= 1 or (dy == 2 and dx in (1, 3)) or dy == 6: col = DARK
                else: col = CORE
                px[x, y] = (col[0], col[1], col[2], 255)

def manual_thirst(rank, f):
    px = f.load()
    if rank == 'scout':
        # longer stream from the mouth down the chin and chest
        for (x, y) in [(47, 23), (47, 24), (47, 25), (48, 25), (48, 26), (47, 27), (48, 28), (48, 29), (48, 30), (48, 31), (49, 32)]:
            px[x, y] = (120, 14, 20, 255)
        for (x, y) in [(47, 30), (48, 33)]:
            px[x, y] = (196, 22, 34, 255)
        # bright red eyes
        for (x, y) in [(43, 18), (44, 18), (51, 18), (52, 18)]:
            px[x, y] = (255, 90, 80, 255)
        draw_blood(px, 18, 70, trail=3)
        draw_blood(px, 88, 58, trail=2)
        draw_blood(px, 87, 79, trail=2)
        draw_blood(px, 14, 84, trail=2)
        draw_blood(px, 82, 88, trail=2)
    elif rank == 'sanguinary':
        for (x, y) in [(45, 31), (45, 32), (45, 33), (44, 34), (46, 34), (45, 35), (45, 36), (45, 37), (46, 38), (45, 39), (44, 40)]:
            px[x, y] = (120, 14, 20, 255)
        for (x, y) in [(46, 36), (45, 40), (44, 42)]:
            px[x, y] = (196, 22, 34, 255)
        draw_blood(px, 45, 43, trail=2)
        draw_blood(px, 7, 66, trail=2)
        draw_blood(px, 86, 84, trail=2)
        draw_blood(px, 76, 92, trail=2)
        draw_blood(px, 89, 97, trail=2)
        draw_blood(px, 5, 76, trail=2)
        draw_blood(px, 92, 90, trail=2)
    return f

def build(rank, state):
    f1 = Image.open(f'{GEN}/sprites/{rank}_{state}.png').convert('RGBA')
    lens = find_lens(f1) if (rank in LENS_RANKS and state in LENS_STATES) else []
    f1 = f1.copy()
    aipath = f'{RAW}/{rank}_{state}.png'
    stats = {'lens': len(lens)}
    f2 = f1.copy()
    if (state != 'calm' or rank in DREADS) and os.path.exists(aipath):
        ai = align_ai(aipath)
        p1, p2, po = f1.load(), ai.load(), f2.load()
        taken_out = taken_in = 0
        for y in range(112):
            for x in range(96):
                c1 = p1[x, y]; c2 = p2[x, y]
                if c2[3] == 0: continue
                changed = (abs(c1[0] - c2[0]) + abs(c1[1] - c2[1]) + abs(c1[2] - c2[2])) > 45
                if c1[3] == 0:
                    # new pixel outside silhouette -> accept bright or reddish effect colors
                    bright = lum(c2) > 110
                    reddish = c2[0] > c2[1] + 25 and c2[0] > c2[2] + 20 and c2[0] > 80
                    if bright or reddish:
                        po[x, y] = c2; taken_out += 1
                elif changed:
                    if lum(c2) > lum(c1) + 45:
                        po[x, y] = c2; taken_in += 1
        stats['out'] = taken_out; stats['in'] = taken_in
    # manual lens glow for frames (base has DIM lens)
    if lens:
        f2 = glow_lens(f2, lens)
    if state == 'thirst' and rank in ('scout', 'sanguinary'):
        f2 = manual_thirst(rank, f2)
    # motion
    if state in ('calm', 'pray', 'wounded') and rank not in DREADS:
        f2 = breathe(f2)
    elif state == 'calm' and rank in DREADS:
        pass
    elif state == 'rage':
        f2 = shift_x(f2, -1)
    # keep frame1 exactly as the accepted sprite; map only frame2 onto frame1's palette + up to 4 new effect colours
    base_cols = [col for col, n in Counter(f1.convert('RGB').getdata()).most_common()]
    bset = set(base_cols)
    extra = Counter()
    p2all = f2.load()
    for y in range(112):
        for x in range(96):
            c = p2all[x, y]
            if c[3] and c[:3] not in bset:
                extra[c[:3]] += 1
    palette = base_cols + [c for c, n in extra.most_common(4)]
    pset = list(palette)
    def mapcol(c):
        if not c[3]: return (0, 0, 0, 0)
        if c[:3] in bset: return c
        best = min(pset, key=lambda q: (q[0]-c[0])**2 + (q[1]-c[1])**2 + (q[2]-c[2])**2)
        return (best[0], best[1], best[2], c[3])
    q1 = f1
    q2 = Image.new('RGBA', (96, 112))
    p2 = q2.load()
    for y in range(112):
        for x in range(96):
            p2[x, y] = mapcol(p2all[x, y])
    q1.save(f'{FIN}/{rank}_{state}_f1.png'); q2.save(f'{FIN}/{rank}_{state}_f2.png')
    frames = []
    for im in (q1, q2):
        bg = Image.new('RGB', (96, 112), (10, 12, 10)); bg.paste(im, (0, 0), im)
        frames.append(bg.resize((288, 336), Image.NEAREST).convert('P', palette=Image.ADAPTIVE, colors=48))
    frames[0].save(f'{FIN}/{rank}_{state}.gif', save_all=True, append_images=frames[1:], duration=700, loop=0)
    return stats

if __name__ == '__main__':
    report = {}
    for rank in RANKS:
        for state in STATES:
            st = build(rank, state)
            report[f'{rank}_{state}'] = st
            print(rank, state, st, flush=True)
    json.dump(report, open(FIN + '/report.json', 'w'), indent=1)
