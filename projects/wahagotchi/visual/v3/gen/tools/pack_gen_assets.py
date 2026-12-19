#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Упаковка gen-артпака «Вахагочи» в assets/v3/assets_v3_gen_data.{c,h} (T-0070).

Формат WahV3GenImage (цвета не режем):
  * 72 спрайта (9 рангов x 8 состояний) и 72 кадра анимации f2 — 8bpp
    palette-indexed: палитра из фактических непрозрачных цветов PNG
    (alpha >= 128), индекс 0 — прозрачный, цвета RGB565; пиксели — w*h байт
    индексов. Если уникальных цветов больше 255 — явная ошибка (никакого
    молчаливого квантования).
  * 12 фонов 240x240 — 16bpp RGB565 raw little-endian (w*h*2 байт), без
    палитры: palette=NULL, palette_len=0, transparent=0xFF.

Источники: visual/v3/gen/sprites/*.png, visual/v3/gen/bg/*.png,
кадры f2 — WORK/polza_anim/final/*_f2.png (WORK = env WAH_GEN_WORK,
по умолчанию ~/.cache/wahagotchi_gen). Если PNG-кадров f2 в WORK нет,
кадры берутся из прежнего assets_v3_gen_data.c (4bpp) без новых потерь:
палитра и индексы переносятся 1:1 в 8bpp (состав цветов тот же, что уже
отгружен в паке). PNG-мастера скрипт не меняет.
"""
import os
import re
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
MAX_PALETTE = 255   # индексы 1..255; 0 — прозрачный


def rgb565(c):
    r, g, b = c[0] >> 3, c[1] >> 2, c[2] >> 3
    return (r << 11) | (g << 5) | b


def pack_indexed(path):
    """PNG RGBA -> (w, h, palette_rgb565, pixels 8bpp). Без квантования."""
    im = Image.open(path).convert('RGBA')
    w, h = im.size
    src = im.load()
    cmap = {}
    colors = []
    pix = bytearray(w * h)
    for y in range(h):
        row = y * w
        for x in range(w):
            r, g, b, a = src[x, y]
            if a < 128:
                continue                      # индекс 0 — прозрачный
            col = (r, g, b)
            idx = cmap.get(col)
            if idx is None:
                if len(colors) >= MAX_PALETTE:
                    raise SystemExit('ошибка упаковщика: %s — больше %d уникальных цветов, '
                                     'квантование запрещено (T-0070)' % (path, MAX_PALETTE))
                colors.append(col)
                idx = len(colors)
                cmap[col] = idx
            pix[row + x] = idx
    if not colors:
        raise SystemExit('ошибка упаковщика: %s — нет непрозрачных пикселей' % path)
    palette = [rgb565((0, 0, 0))] + [rgb565(c) for c in colors]
    return w, h, palette, bytes(pix)


def pack_rgb565(path):
    """PNG RGB -> (w, h, pixels raw RGB565 little-endian, w*h*2 байт)."""
    im = Image.open(path).convert('RGB')
    w, h = im.size
    src = im.load()
    data = bytearray(w * h * 2)
    o = 0
    for y in range(h):
        for x in range(w):
            c = rgb565(src[x, y])
            data[o] = c & 0xFF
            data[o + 1] = (c >> 8) & 0xFF
            o += 2
    return w, h, bytes(data)


def load_old_anim_from_c(cpath):
    """Кадры f2 из прежнего assets_v3_gen_data.c (4bpp WahV3Image) -> 8bpp.

    Палитра и индексы переносятся 1:1: состав цветов тот же, что уже в паке;
    палитра уплотняется до реально использованных цветов (индекс 0 — прозрачный).
    """
    if not os.path.isfile(cpath):
        return None
    text = open(cpath, encoding='utf-8').read()
    if 'const WahV3Image wah_v3_gen_anim[' not in text:
        return None
    pals = {}
    for m in re.finditer(r'static const uint16_t PAL_gen_anim_(\d+)\[(\d+)\]\s*=\s*\{([^}]*)\};', text):
        pals[int(m.group(1))] = [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', m.group(3))]
    pixs = {}
    for m in re.finditer(r'static const uint8_t PIX_gen_anim_(\d+)\[(\d+)\]\s*=\s*\{(.*?)\};', text, re.S):
        body = m.group(3).replace('0x', '').replace('X', '')
        body = re.sub(r'[^0-9A-Fa-f]', '', body)
        pixs[int(m.group(1))] = bytes.fromhex(body)
    m = re.search(r'const WahV3Image wah_v3_gen_anim\[(\d+)\]\s*=\s*\{(.*?)\n\};', text, re.S)
    if not m:
        return None
    count = int(m.group(1))
    out = []
    for em in re.finditer(r'\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*PAL_gen_anim_(\d+)\s*,\s*PIX_gen_anim_(\d+)\s*\}', m.group(2)):
        w, h = int(em.group(1)), int(em.group(2))
        idxn = int(em.group(4))
        pal = pals.get(idxn)
        raw = pixs.get(idxn)
        if pal is None or raw is None:
            return None
        stride = (w + 1) // 2
        pix = bytearray(w * h)
        remap = {0: 0}
        newpal = [0]
        for y in range(h):
            for x in range(w):
                b = raw[y * stride + (x >> 1)]
                old = (b & 0x0F) if (x & 1) else (b >> 4)
                if old == 0:
                    continue
                new = remap.get(old)
                if new is None:
                    new = len(newpal)
                    remap[old] = new
                    newpal.append(pal[old] if old < len(pal) else 0)
                pix[y * w + x] = new
        out.append((w, h, newpal, bytes(pix)))
    if len(out) != count:
        return None
    return out


def c_bytes(name, data, per=16):
    lines = []
    for i in range(0, len(data), per):
        lines.append(','.join('0x%02X' % b for b in data[i:i + per]) + ',')
    return 'static const uint8_t %s[%d] = {\n%s\n};\n' % (name, len(data), '\n'.join(lines))


def c_pal(name, pal):
    return 'static const uint16_t %s[%d] = {%s};\n' % (
        name, len(pal), ', '.join('0x%04X' % v for v in pal))


sprites = []
for r in RANKS:
    for s in STATES:
        sprites.append((f'{r}_{s}', f'{GEN}/sprites/{r}_{s}.png'))
anim = [(f'{r}_{s}_f2', f'{FIN}/{r}_{s}_f2.png') for r in RANKS for s in STATES]
bgs = [(n, f'{GEN}/bg/{n}.png') for n in BG]
cpath = OUT + '/assets_v3_gen_data.c'

defs = []
ents = {'sprites': [], 'anim': [], 'bg': []}
for i, (name, path) in enumerate(sprites):
    w, h, pal, pix = pack_indexed(path)
    pname = f'PAL_gen_sprites_{i}'
    xname = f'PIX_gen_sprites_{i}'
    defs.append(c_pal(pname, pal))
    defs.append(c_bytes(xname, pix))
    ents['sprites'].append((name, w, h, 8, 0, len(pal), pname, xname))
    print('sprites', name, w, h, 'colors', len(pal) - 1, 'bytes', len(pix), flush=True)

fin_missing = [p for _n, p in anim if not os.path.isfile(p)]
if not fin_missing:
    anim_src = 'png'
    for i, (name, path) in enumerate(anim):
        w, h, pal, pix = pack_indexed(path)
        pname = f'PAL_gen_anim_{i}'
        xname = f'PIX_gen_anim_{i}'
        defs.append(c_pal(pname, pal))
        defs.append(c_bytes(xname, pix))
        ents['anim'].append((name, w, h, 8, 0, len(pal), pname, xname))
        print('anim', name, w, h, 'colors', len(pal) - 1, 'bytes', len(pix), flush=True)
else:
    old = load_old_anim_from_c(cpath)
    if old is None:
        raise SystemExit('ошибка упаковщика: нет PNG-кадров f2 в %s (%d шт.) и не читается '
                         'прежний %s' % (FIN, len(fin_missing), cpath))
    anim_src = 'old_c_4bpp'
    print('ВНИМАНИЕ: PNG-кадров f2 нет в %s (%d шт.) — кадры распакованы из прежнего 4bpp пака'
          % (FIN, len(fin_missing)), flush=True)
    for i, (name, _path) in enumerate(anim):
        w, h, pal, pix = old[i]
        pname = f'PAL_gen_anim_{i}'
        xname = f'PIX_gen_anim_{i}'
        defs.append(c_pal(pname, pal))
        defs.append(c_bytes(xname, pix))
        ents['anim'].append((name, w, h, 8, 0, len(pal), pname, xname))
        print('anim', name, w, h, 'colors', len(pal) - 1, 'bytes', len(pix), '(old 4bpp -> 8bpp)', flush=True)

for i, (name, path) in enumerate(bgs):
    w, h, pix = pack_rgb565(path)
    xname = f'PIX_gen_bg_{i}'
    defs.append(c_bytes(xname, pix))
    ents['bg'].append((name, w, h, 16, 0xFF, 0, 'NULL', xname))
    print('bg', name, w, h, 'bytes', len(pix), flush=True)

hdr = '''#ifndef WAH_ASSETS_V3_GEN_DATA_H
#define WAH_ASSETS_V3_GEN_DATA_H

#include <stdint.h>
#include "assets_v3_data.h"

/* T-0066/T-0070: сгенерированный графический пак (Polza.ai): 72 спрайта (9 рангов x 8 состояний),
 * 72 кадра анимации f2, 12 фонов 240x240. Упаковано visual/v3/gen/tools/pack_gen_assets.py.
 * Руками не править.
 *
 * WahV3GenImage (T-0070, цвета не режем):
 *   bpp == 8  — palette-indexed: pixels = w*h байт индексов, palette = palette_len
 *               цветов RGB565, transparent — индекс прозрачного цвета (0);
 *               палитра собрана из фактических цветов PNG, без квантования.
 *   bpp == 16 — raw RGB565 little-endian: pixels = w*h*2 байт, palette = NULL,
 *               palette_len = 0, transparent = 0xFF. */
#define WAH_V3_GEN_SPRITES_COUNT 72
#define WAH_V3_GEN_SPRITE_RANKS 9
#define WAH_V3_GEN_SPRITE_STATES 8
#define WAH_V3_GEN_ANIM_COUNT 72
#define WAH_V3_GEN_BG_COUNT 12

typedef struct {
    uint16_t w;
    uint16_t h;
    uint8_t bpp;             /* 8 — палитровый, 16 — raw RGB565 little-endian */
    uint8_t transparent;     /* индекс прозрачного цвета (8bpp), 0xFF — нет */
    uint16_t palette_len;    /* число цветов палитры (8bpp), 0 — палитры нет */
    const uint16_t *palette;
    const uint8_t *pixels;
} WahV3GenImage;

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

extern const WahV3GenImage wah_v3_gen_sprites[72];
extern const char *const wah_v3_gen_sprites_names[72];
extern const WahV3GenImage wah_v3_gen_anim[72];
extern const char *const wah_v3_gen_anim_names[72];
extern const WahV3GenImage wah_v3_gen_bg[12];
extern const char *const wah_v3_gen_bg_names[12];

#endif /* WAH_ASSETS_V3_GEN_DATA_H */
'''

with open(OUT + '/assets_v3_gen_data.h', 'w') as f:
    f.write(hdr)

with open(cpath, 'w') as f:
    f.write('#include "assets_v3_gen_data.h"\n\n')
    f.write('/* T-0070: спрайты/кадры — 8bpp (палитра из цветов PNG), фоны — 16bpp RGB565 LE. */\n\n')
    f.write('\n'.join(defs))
    f.write('\n')
    for kind, arrname, namesname, count in (('sprites', 'wah_v3_gen_sprites', 'wah_v3_gen_sprites_names', 72),
                                             ('anim', 'wah_v3_gen_anim', 'wah_v3_gen_anim_names', 72),
                                             ('bg', 'wah_v3_gen_bg', 'wah_v3_gen_bg_names', 12)):
        f.write('const WahV3GenImage %s[%d] = {\n' % (arrname, count))
        for name, w, h, bpp, transp, plen, pname, xname in ents[kind]:
            f.write('    { %d, %d, %d, %d, %d, %s, %s },\n'
                    % (w, h, bpp, transp, plen, pname, xname))
        f.write('};\n\n')
        f.write('const char *const %s[%d] = {\n' % (namesname, count))
        for name, *_ in ents[kind]:
            f.write('    "%s",\n' % name)
        f.write('};\n\n')
print('anim source:', anim_src)
print('WROTE', cpath)
