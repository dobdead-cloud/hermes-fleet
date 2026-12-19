#!/usr/bin/env python3
import os
from PIL import Image

_HERE = os.path.dirname(os.path.abspath(__file__))
GEN_DIR = os.path.normpath(os.path.join(_HERE, '..'))            # visual/v3/gen
REPO_ROOT = os.path.normpath(os.path.join(_HERE, '..', '..', '..', '..'))
WORK = os.environ.get('WAH_GEN_WORK', os.path.expanduser('~/.cache/wahagotchi_gen'))
ROOT = REPO_ROOT
GEN = ROOT + '/visual/v3/gen'
FIN = WORK + '/polza_anim/final'
OUT = ROOT + '/assets/v3'
RANKS = ['scout', 'devastator', 'stormtrooper', 'tactical', 'sergeant', 'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
STATES = ['calm', 'repair', 'pray', 'thirst', 'rage', 'wounded', 'apothecary', 'chalice']
BG = ['bg_bridge', 'bg_drop_bay', 'bg_forge', 'bg_chapel', 'bg_cogitator', 'bg_space_hulk',
      'bg_title', 'bg_radar', 'bg_results', 'bg_memorial', 'bg_apothecary', 'bg_chalice']

def rgb565(c):
    r, g, b = c[0] >> 3, c[1] >> 2, c[2] >> 3
    return (r << 11) | (g << 5) | b

def pack(path):
    im = Image.open(path).convert('RGBA')
    w, h = im.size
    rgb = Image.new('RGB', (w, h), (0, 0, 0))
    rgb.paste(im.convert('RGB'), (0, 0), im.split()[-1])
    q = rgb.quantize(colors=15, method=Image.MEDIANCUT, dither=Image.NONE)
    pal = q.getpalette()[:45] or []
    colors = [(pal[i * 3], pal[i * 3 + 1], pal[i * 3 + 2]) for i in range(min(15, len(pal) // 3))]
    pidx = q.load()
    ap = im.split()[-1].load()
    pix = bytearray((w + 1) // 2 * h)
    pal_index = {}
    used_colors = [(0, 0, 0)] * 15
    idx_next = {}
    # compact palette: only used quantized colors; index 0 = transparent
    used = []
    mapping = {}
    for y in range(h):
        for x in range(w):
            if ap[x, y] < 128:
                continue
            ci = pidx[x, y]
            if ci not in mapping:
                if len(used) >= 15:
                    # find nearest used
                    col = colors[ci] if ci < len(colors) else (0, 0, 0)
                    best = min(range(len(used)), key=lambda k: sum((used_colors[k][j] - col[j]) ** 2 for j in range(3)))
                    mapping[ci] = best + 1
                else:
                    used.append(ci); mapping[ci] = len(used)
                    used_colors[len(used) - 1] = colors[ci] if ci < len(colors) else (0, 0, 0)
    # fill bytes
    for y in range(h):
        for x in range(w):
            if ap[x, y] < 128:
                idx = 0
            else:
                idx = mapping[pidx[x, y]]
            if x % 2 == 0:
                pix[y * ((w + 1) // 2) + x // 2] = (idx << 4) & 0xF0
            else:
                pix[y * ((w + 1) // 2) + x // 2] |= idx & 0x0F
    # final palette 16
    palette = [(0, 0, 0)] * 16
    for i, ci in enumerate(used):
        palette[i + 1] = used_colors[i]
    return w, h, palette, bytes(pix)

def carr(name, data, per=16):
    lines = []
    for i in range(0, len(data), per):
        lines.append(','.join('0x%02X' % b for b in data[i:i + per]) + ',')
    return 'static const uint8_t %s[%d] = {\n%s\n};\n' % (name, len(data), '\n'.join(lines))

def palarr(name, pal):
    return 'static const uint16_t %s[16] = {%s};\n' % (name, ', '.join('0x%04X' % rgb565(c) for c in pal))

sprites = []
for r in RANKS:
    for s in STATES:
        sprites.append((f'{r}_{s}', f'{GEN}/sprites/{r}_{s}.png'))
anim = [(f'{r}_{s}_f2', f'{FIN}/{r}_{s}_f2.png') for r in RANKS for s in STATES]
bgs = [(n, f'{GEN}/bg/{n}.png') for n in BG]

defs = []
ents = {'sprites': [], 'anim': [], 'bg': []}
for kind, items in (('sprites', sprites), ('anim', anim), ('bg', bgs)):
    for i, (name, path) in enumerate(items):
        w, h, pal, pix = pack(path)
        pname = f'PAL_gen_{kind}_{i}'
        xname = f'PIX_gen_{kind}_{i}'
        defs.append(palarr(pname, pal)); defs.append(carr(xname, pix))
        ents[kind].append((name, w, h, pname, xname))
        print(kind, name, w, h, 'bytes', len(pix), flush=True)

with open(OUT + '/assets_v3_gen_data.h', 'w') as f:
    f.write('''#ifndef WAH_ASSETS_V3_GEN_DATA_H
#define WAH_ASSETS_V3_GEN_DATA_H

#include <stdint.h>
#include "assets_v3_data.h"

/* T-0066: сгенерированный графический пак (Polza.ai): 72 спрайта (9 рангов x 8 состояний),
 * 72 кадра анимации f2, 12 фонов 240x240. Упаковано tools_gen_pack.py. Руками не править. */
#define WAH_V3_GEN_SPRITES_COUNT 72
#define WAH_V3_GEN_SPRITE_RANKS 9
#define WAH_V3_GEN_SPRITE_STATES 8
#define WAH_V3_GEN_ANIM_COUNT 72
#define WAH_V3_GEN_BG_COUNT 12

enum {
    WAH_V3_GEN_BG_BRIDGE = 0,
    WAH_V3_GEN_BG_DROP_BAY = 1,
    WAH_V3_GEN_BG_FORGE = 2,
    WAH_V3_GEN_BG_CHAPEL = 3,
    WAH_V3_GEN_BG_COGITATOR = 4,
    WAH_V3_GEN_BG_SPACE_HULK = 5,
    WAH_V3_GEN_BG_TITLE = 6,
    WAH_V3_GEN_BG_RADAR = 7,
    WAH_V3_GEN_BG_RESULTS = 8,
    WAH_V3_GEN_BG_MEMORIAL = 9,
    WAH_V3_GEN_BG_APOTHECARY = 10,
    WAH_V3_GEN_BG_CHALICE = 11
};

extern const WahV3Image wah_v3_gen_sprites[72];
extern const char *const wah_v3_gen_sprites_names[72];
extern const WahV3Image wah_v3_gen_anim[72];
extern const char *const wah_v3_gen_anim_names[72];
extern const WahV3Image wah_v3_gen_bg[12];
extern const char *const wah_v3_gen_bg_names[12];

#endif /* WAH_ASSETS_V3_GEN_DATA_H */
''')

with open(OUT + '/assets_v3_gen_data.c', 'w') as f:
    f.write('#include "assets_v3_gen_data.h"\n\n')
    f.write('\n'.join(defs))
    f.write('\n')
    for kind, arrname, namesname, count in (('sprites', 'wah_v3_gen_sprites', 'wah_v3_gen_sprites_names', 72),
                                             ('anim', 'wah_v3_gen_anim', 'wah_v3_gen_anim_names', 72),
                                             ('bg', 'wah_v3_gen_bg', 'wah_v3_gen_bg_names', 12)):
        f.write('const WahV3Image %s[%d] = {\n' % (arrname, count))
        for name, w, h, pname, xname in ents[kind]:
            f.write('    { %d, %d, 0, %s, %s },\n' % (w, h, pname, xname))
        f.write('};\n\n')
        f.write('const char *const %s[%d] = {\n' % (namesname, count))
        for name, *_ in ents[kind]:
            f.write('    "%s",\n' % name)
        f.write('};\n\n')
print('WROTE', OUT + '/assets_v3_gen_data.c')
