#!/usr/bin/env python3
import json
import os
from PIL import Image
_HERE = os.path.dirname(os.path.abspath(__file__))
GEN_DIR = os.path.normpath(os.path.join(_HERE, '..'))            # visual/v3/gen
REPO_ROOT = os.path.normpath(os.path.join(_HERE, '..', '..', '..', '..'))
WORK = os.environ.get('WAH_GEN_WORK', os.path.expanduser('~/.cache/wahagotchi_gen'))
GEN = GEN_DIR
DIM = (80, 150, 68)
ranks = ['devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator']
states = ['calm', 'repair', 'pray', 'wounded']
# (в исходном скрипте здесь читался holes_report.json из scratch; он не используется)
total = 0
for rank in ranks:
    for st in states:
        p = f'{GEN}/sprites/{rank}_{st}.png'
        im = Image.open(p).convert('RGBA'); w, h = im.size; px = im.load()
        filled = 0
        # find all transparent interior holes by flood fill, fill those inside eye band
        seen = [[False]*w for _ in range(h)]
        from collections import deque
        for y in range(h):
            for x in range(w):
                if px[x, y][3] == 0 and not seen[y][x]:
                    comp = []; dq = deque([(x, y)]); seen[y][x] = True; border = False
                    while dq:
                        cx, cy = dq.popleft(); comp.append((cx, cy))
                        if cx in (0, w-1) or cy in (0, h-1): border = True
                        for dx, dy in ((1,0),(-1,0),(0,1),(0,-1)):
                            nx, ny = cx+dx, cy+dy
                            if 0 <= nx < w and 0 <= ny < h and not seen[ny][nx] and px[nx, ny][3] == 0:
                                seen[ny][nx] = True; dq.append((nx, ny))
                    if border: continue
                    xs = [q[0] for q in comp]; ys = [q[1] for q in comp]
                    if len(comp) <= 8 and 39 <= min(xs) and max(xs) <= 56 and 17 <= min(ys) and max(ys) <= 40:
                        for (qx, qy) in comp:
                            px[qx, qy] = (DIM[0], DIM[1], DIM[2], 255); filled += 1
        if filled:
            im.save(p); total += filled
        print(rank, st, 'filled', filled)
print('total lens px restored', total)
