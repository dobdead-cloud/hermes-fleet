#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""QA-скрипт gen-артпака «Вахагочи» (T-0068 → T-0070).

Проверяет visual/v3/gen (PNG-исходники) и assets/v3/assets_v3_gen_data.{c,h}
(упакованные данные WahV3GenImage, которые уходят в эмулятор/прошивку):

  * 72 спрайта sprites/{rank}_{state}.png: 9 рангов x 8 состояний
    (calm, repair, pray, thirst, rage, wounded, apothecary, chalice),
    96x112 RGBA, непустые, нижняя граница bbox на y=110, центр bbox x=48 (+-1).
    Лимита 16 цветов НЕТ (T-0070: «цвета не режем»);
  * 12 фонов bg/bg_*.png: 240x240, без alpha-мусора (RGB или alpha=255);
  * C-массивы WahV3GenImage: макросы 72/9/8/72/12; имена и порядок совпадают;
    18 новых состояний (apothecary, chalice) в спрайтах и кадрах;
  * спрайты и кадры анимации: bpp=8, transparent=0, palette_len = число
    уникальных непрозрачных цветов PNG + 1; палитра C (RGB565) без потерь
    совпадает с палитрой PNG (набор цветов равен, пиксель в пиксель);
    длина pixels == w*h, все индексы < palette_len;
    (кадры f2: если задан --anim DIR с PNG-кадрами — сверка такая же;
     иначе структурные проверки, см. ниже);
  * фоны: bpp=16, transparent=0xFF, palette=NULL, palette_len=0,
    длина pixels == w*h*2, каждый пиксель RGB565 (little-endian) равен
    (r>>3, g>>2, b>>3) исходного PNG;
  * ledger.json (если есть): итоги 72/72/12, сумма этапов == итогу.

Код возврата: 0 — ошибок нет (PASS), 1 — есть ошибки (FAIL).
Только stdlib (zlib/struct/re/json): PIL не требуется.

Использование:
    python tools/art/check_gen_assets.py [--gen DIR] [--assets DIR]
        [--anim DIR] [--ledger FILE] [--quiet] [--selftest]
"""
import argparse
import json
import os
import re
import struct
import sys
import tempfile
import zlib

RANKS = ['scout', 'devastator', 'stormtrooper', 'tactical', 'sergeant',
         'terminator', 'sanguinary', 'dread_furioso', 'dread_librarian']
STATES = ['calm', 'repair', 'pray', 'thirst', 'rage', 'wounded',
          'apothecary', 'chalice']
NEW_STATES = ['apothecary', 'chalice']
BG_NAMES = ['bg_bridge', 'bg_drop_bay', 'bg_forge', 'bg_chapel', 'bg_cogitator',
            'bg_space_hulk', 'bg_title', 'bg_radar', 'bg_results',
            'bg_memorial', 'bg_apothecary', 'bg_chalice']
SPRITE_W, SPRITE_H = 96, 112
BG_W, BG_H = 240, 240
ANCHOR_X = 48
ANCHOR_Y = 110          # нижняя строка bbox (y=110 при высоте 112)
CENTER_TOL = 1.0        # центр bbox x=48 +-1 px
MAX_PALETTE_LEN = 256   # индекс 0 прозрачный + до 255 непрозрачных цветов

EXPECTED_SPRITE_NAMES = ['%s_%s' % (r, s) for r in RANKS for s in STATES]
EXPECTED_ANIM_NAMES = ['%s_%s_f2' % (r, s) for r in RANKS for s in STATES]


def rgb565(c):
    return ((c[0] >> 3) << 11) | ((c[1] >> 2) << 5) | (c[2] >> 3)


# --------------------------------------------------------------------------
# minimal PNG decoder (stdlib only)
# --------------------------------------------------------------------------
def png_read(path):
    """Вернуть dict: w, h, bit_depth, color_type, rows (bytes), palette."""
    data = open(path, 'rb').read()
    if data[:8] != b'\x89PNG\r\n\x1a\n':
        raise ValueError('not a PNG')
    pos = 8
    idat = []
    palette = None
    trns = None
    info = {}
    while pos + 8 <= len(data):
        ln = struct.unpack('>I', data[pos:pos + 4])[0]
        typ = data[pos + 4:pos + 8]
        chunk = data[pos + 8:pos + 8 + ln]
        pos += 12 + ln
        if typ == b'IHDR':
            info['w'], info['h'], info['bit_depth'], info['color_type'], \
                _comp, _filt, info['interlace'] = struct.unpack('>IIBBBBB', chunk)
        elif typ == b'PLTE':
            palette = chunk
        elif typ == b'tRNS':
            trns = chunk
        elif typ == b'IDAT':
            idat.append(chunk)
        elif typ == b'IEND':
            break
    if not info:
        raise ValueError('no IHDR')
    if info['interlace'] != 0:
        raise ValueError('interlaced PNG not supported')
    ct = info['color_type']
    bd = info['bit_depth']
    ch = {0: 1, 2: 3, 3: 1, 4: 2, 6: 4}.get(ct)
    if ch is None:
        raise ValueError('unsupported color type %d' % ct)
    if ct == 3 and bd != 8:
        raise ValueError('palette PNG bit depth %d not supported' % bd)
    raw = zlib.decompress(b''.join(idat))
    w, h = info['w'], info['h']
    bpp = max(1, ch * bd // 8)
    stride = (w * ch * bd + 7) // 8
    rows = []
    prev = bytearray(stride)
    p = 0
    for _y in range(h):
        f = raw[p]
        p += 1
        line = bytearray(raw[p:p + stride])
        p += stride
        if f == 0:
            pass
        elif f == 1:
            for i in range(bpp, stride):
                line[i] = (line[i] + line[i - bpp]) & 0xFF
        elif f == 2:
            for i in range(stride):
                line[i] = (line[i] + prev[i]) & 0xFF
        elif f == 3:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                line[i] = (line[i] + ((a + prev[i]) >> 1)) & 0xFF
        elif f == 4:
            for i in range(stride):
                a = line[i - bpp] if i >= bpp else 0
                b = prev[i]
                c = prev[i - bpp] if i >= bpp else 0
                pa = abs(b - c)
                pb = abs(a - c)
                pc = abs(a + b - 2 * c)
                pr = a if (pa <= pb and pa <= pc) else (b if pb <= pc else c)
                line[i] = (line[i] + pr) & 0xFF
        else:
            raise ValueError('bad PNG filter %d' % f)
        rows.append(bytes(line))
        prev = line
    return {'w': w, 'h': h, 'bit_depth': bd, 'color_type': ct,
            'rows': rows, 'palette': palette, 'trns': trns}


def png_rgba_rows(img):
    """Итератор (x, y, r, g, b, a) по всем пикселям (8-bit, non-interlaced)."""
    ct, bd = img['color_type'], img['bit_depth']
    w = img['w']
    for y, row in enumerate(img['rows']):
        if ct == 6 and bd == 8:
            for x in range(w):
                o = x * 4
                yield x, y, row[o], row[o + 1], row[o + 2], row[o + 3]
        elif ct == 2 and bd == 8:
            for x in range(w):
                o = x * 3
                yield x, y, row[o], row[o + 1], row[o + 2], 255
        elif ct == 2 and bd == 16:
            for x in range(w):
                o = x * 6
                yield x, y, row[o], row[o + 2], row[o + 4], 255
        elif ct == 6 and bd == 16:
            for x in range(w):
                o = x * 8
                yield x, y, row[o], row[o + 2], row[o + 4], row[o + 6]
        elif ct == 3:
            pal = img['palette'] or b''
            trns = img['trns'] or b''
            for x in range(w):
                idx = row[x]
                if idx * 3 + 2 < len(pal):
                    r, g, b = pal[idx * 3], pal[idx * 3 + 1], pal[idx * 3 + 2]
                else:
                    r = g = b = 0
                a = trns[idx] if idx < len(trns) else 255
                yield x, y, r, g, b, a
        else:
            raise ValueError('unsupported PNG layout ct=%d bd=%d' % (ct, bd))


def png_write(path, w, h, color_type, rows):
    """Мини-писатель PNG (8-bit) для --selftest."""
    ch = {2: 3, 6: 4}[color_type]

    def chunk(typ, data):
        return (struct.pack('>I', len(data)) + typ + data +
                struct.pack('>I', zlib.crc32(typ + data) & 0xFFFFFFFF))
    raw = b''.join(b'\x00' + r for r in rows)
    out = b'\x89PNG\r\n\x1a\n'
    out += chunk(b'IHDR', struct.pack('>IIBBBBB', w, h, 8, color_type, 0, 0, 0))
    out += chunk(b'IDAT', zlib.compress(raw, 6))
    out += chunk(b'IEND', b'')
    with open(path, 'wb') as f:
        f.write(out)
    return ch


# --------------------------------------------------------------------------
# checks: PNG-исходники
# --------------------------------------------------------------------------
def check_png_art(gen_dir):
    errors, warnings, info = [], [], {}
    sp_dir = os.path.join(gen_dir, 'sprites')
    bg_dir = os.path.join(gen_dir, 'bg')
    expected_sp = set('%s.png' % n for n in EXPECTED_SPRITE_NAMES)
    expected_bg = set('%s.png' % n for n in BG_NAMES)

    if not os.path.isdir(sp_dir):
        errors.append('нет каталога %s' % sp_dir)
        present_sp = set()
    else:
        present_sp = set(f for f in os.listdir(sp_dir) if f.lower().endswith('.png'))
    if not os.path.isdir(bg_dir):
        errors.append('нет каталога %s' % bg_dir)
        present_bg = set()
    else:
        present_bg = set(f for f in os.listdir(bg_dir) if f.lower().endswith('.png'))

    # --- sprites
    sp_min_px, sp_max_colors, sp_min_colors = 10 ** 9, 0, 10 ** 9
    sp_semi = 0
    sp_ok = 0
    for name in EXPECTED_SPRITE_NAMES:
        fn = name + '.png'
        path = os.path.join(sp_dir, fn)
        if fn not in present_sp:
            errors.append('спрайт отсутствует: sprites/%s' % fn)
            continue
        try:
            img = png_read(path)
        except Exception as e:
            errors.append('спрайт %s: не читается PNG (%s)' % (fn, e))
            continue
        if img['color_type'] != 6 or img['bit_depth'] != 8:
            errors.append('спрайт %s: не 8-bit RGBA (color_type=%d, bit_depth=%d)'
                          % (fn, img['color_type'], img['bit_depth']))
            continue
        if (img['w'], img['h']) != (SPRITE_W, SPRITE_H):
            errors.append('спрайт %s: размер %dx%d, ожидалось %dx%d'
                          % (fn, img['w'], img['h'], SPRITE_W, SPRITE_H))
            continue
        minx, maxx, miny, maxy = SPRITE_W, -1, SPRITE_H, -1
        opaque_px = 0
        colors = set()
        semi = 0
        for x, y, r, g, b, a in png_rgba_rows(img):
            if a == 0:
                continue
            if a < 255:
                semi += 1
            opaque_px += 1
            colors.add((r, g, b))
            if x < minx:
                minx = x
            if x > maxx:
                maxx = x
            if y < miny:
                miny = y
            if y > maxy:
                maxy = y
        if opaque_px == 0:
            errors.append('спрайт %s: пустой (нет непрозрачных пикселей)' % fn)
            continue
        if semi:
            sp_semi += 1
            warnings.append('спрайт %s: %d полупрозрачных пикселей (0<a<255)' % (fn, semi))
        if maxy != ANCHOR_Y:
            errors.append('спрайт %s: нижняя граница bbox y=%d, ожидалось %d'
                          % (fn, maxy, ANCHOR_Y))
        cx = (minx + maxx) / 2.0
        if abs(cx - ANCHOR_X) > CENTER_TOL:
            errors.append('спрайт %s: центр bbox x=%.1f (bbox x %d..%d), ожидалось %d+-%.0f'
                          % (fn, cx, minx, maxx, ANCHOR_X, CENTER_TOL))
        ncol = len(colors)
        sp_min_px = min(sp_min_px, opaque_px)
        sp_max_colors = max(sp_max_colors, ncol)
        sp_min_colors = min(sp_min_colors, ncol)
        if ncol > 255:
            errors.append('спрайт %s: %d уникальных непрозрачных цветов (>255) — '
                          'не влезает в 8bpp палитру' % (fn, ncol))
        sp_ok += 1

    extra_sp = sorted(present_sp - expected_sp)
    if extra_sp:
        warnings.append('лишние файлы в sprites/: %s' % ', '.join(extra_sp))
    info['sprites'] = {'checked': sp_ok, 'expected': len(EXPECTED_SPRITE_NAMES),
                       'min_opaque_px': sp_min_px if sp_ok else 0,
                       'max_png_colors': sp_max_colors,
                       'min_png_colors': sp_min_colors if sp_ok else 0,
                       'semi_transparent': sp_semi}

    # --- backgrounds
    bg_ok = 0
    bg_max_colors, bg_min_colors = 0, 10 ** 9
    for name in BG_NAMES:
        fn = name + '.png'
        path = os.path.join(bg_dir, fn)
        if fn not in present_bg:
            errors.append('фон отсутствует: bg/%s' % fn)
            continue
        try:
            img = png_read(path)
        except Exception as e:
            errors.append('фон %s: не читается PNG (%s)' % (fn, e))
            continue
        if (img['w'], img['h']) != (BG_W, BG_H):
            errors.append('фон %s: размер %dx%d, ожидалось %dx%d'
                          % (fn, img['w'], img['h'], BG_W, BG_H))
            continue
        if img['color_type'] not in (2, 6):
            errors.append('фон %s: неожиданный color_type=%d' % (fn, img['color_type']))
            continue
        colors = set()
        bad_alpha = 0
        semi = 0
        transparent = 0
        for x, y, r, g, b, a in png_rgba_rows(img):
            if a != 255:
                bad_alpha += 1
                if a == 0:
                    transparent += 1
                else:
                    semi += 1
                continue
            colors.add((r, g, b))
        if bad_alpha:
            errors.append('фон %s: alpha-мусор — %d пикселей не 255 (%d прозрачных, %d полупрозрачных)'
                          % (fn, bad_alpha, transparent, semi))
        ncol = len(colors)
        bg_max_colors = max(bg_max_colors, ncol)
        bg_min_colors = min(bg_min_colors, ncol)
        bg_ok += 1

    extra_bg = sorted(present_bg - expected_bg)
    if extra_bg:
        warnings.append('лишние файлы в bg/: %s' % ', '.join(extra_bg))
    info['backgrounds'] = {'checked': bg_ok, 'expected': len(BG_NAMES),
                           'max_png_colors': bg_max_colors,
                           'min_png_colors': bg_min_colors if bg_ok else 0}
    return errors, warnings, info


# --------------------------------------------------------------------------
# checks: C-массивы WahV3GenImage
# --------------------------------------------------------------------------
def _parse_c_arrays(assets_dir):
    """Разобрать assets_v3_gen_data.c/.h: макросы, PAL/PIX, WahV3GenImage, имена."""
    hpath = os.path.join(assets_dir, 'assets_v3_gen_data.h')
    cpath = os.path.join(assets_dir, 'assets_v3_gen_data.c')
    out = {'errors': [], 'macros': {}, 'pal': {}, 'pal_lens': {}, 'pix': {},
           'pix_lens': {}, 'images': {}, 'names': {}, 'enum_bg': {}}
    if not os.path.isfile(hpath):
        out['errors'].append('нет %s' % hpath)
    if not os.path.isfile(cpath):
        out['errors'].append('нет %s' % cpath)
    if out['errors']:
        return out
    htext = open(hpath, encoding='utf-8').read()
    ctext = open(cpath, encoding='utf-8').read()
    out['hdr_has_type'] = bool(re.search(r'\}\s*WahV3GenImage\s*;', htext))
    for m in re.finditer(r'#define\s+(WAH_V3_GEN_\w+)\s+(\d+)', htext):
        out['macros'][m.group(1)] = int(m.group(2))
    for m in re.finditer(r'(WAH_V3_GEN_BG_\w+)\s*=\s*(\d+)', htext):
        out['enum_bg'][m.group(1)] = int(m.group(2))
    for m in re.finditer(r'static const uint16_t (PAL_\w+)\[(\d+)\]\s*=\s*\{([^}]*)\};', ctext):
        vals = [int(v, 16) for v in re.findall(r'0x[0-9A-Fa-f]+', m.group(3))]
        out['pal'][m.group(1)] = vals
        out['pal_lens'][m.group(1)] = int(m.group(2))
    for m in re.finditer(r'static const uint8_t (PIX_\w+)\[(\d+)\]\s*=\s*\{(.*?)\};', ctext, re.S):
        body = m.group(3).replace('0x', '').replace('0X', '')
        body = re.sub(r'[^0-9A-Fa-f]', '', body)
        try:
            raw = bytes.fromhex(body)
        except ValueError:
            raw = b''
        out['pix'][m.group(1)] = raw
        out['pix_lens'][m.group(1)] = int(m.group(2))
    for m in re.finditer(r'const WahV3GenImage (wah_v3_gen_\w+)\[(\d+)\]\s*=\s*\{(.*?)\n\};',
                         ctext, re.S):
        entries = []
        for em in re.finditer(
                r'\{\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,\s*(\w+)\s*,\s*(\w+)\s*\}',
                m.group(3)):
            entries.append({'w': int(em.group(1)), 'h': int(em.group(2)),
                            'bpp': int(em.group(3)), 'transparent': int(em.group(4)),
                            'palette_len': int(em.group(5)),
                            'pal': em.group(6), 'pix': em.group(7)})
        out['images'][m.group(1)] = {'declared': int(m.group(2)), 'entries': entries}
    for m in re.finditer(r'const char \*const (wah_v3_gen_\w+_names)\[(\d+)\]\s*=\s*\{(.*?)\n\};',
                         ctext, re.S):
        names = re.findall(r'"([^"]*)"', m.group(3))
        out['names'][m.group(1)] = {'declared': int(m.group(2)), 'names': names}
    return out


def _cmp_png_indexed(path, w, h, pal, pix, transparent, tag):
    """Сверка 8bpp палитровой записи C с PNG без потерь. Вернуть список ошибок."""
    errs = []
    try:
        img = png_read(path)
    except Exception as e:
        return ['C: %s — PNG %s не читается (%s)' % (tag, path, e)]
    if (img['w'], img['h']) != (w, h):
        return ['C: %s — размер PNG %dx%d не совпадает с записью %dx%d'
                % (tag, img['w'], img['h'], w, h)]
    colors = set()
    exp = [None] * (w * h)
    for x, y, r, g, b, a in png_rgba_rows(img):
        if a >= 128:
            colors.add((r, g, b))
            exp[y * w + x] = rgb565((r, g, b))
        else:
            exp[y * w + x] = None
    if len(pal) != len(colors) + 1:
        errs.append('C: %s — palette_len=%d, а уникальных непрозрачных цветов PNG %d (+1 прозрачный)'
                    % (tag, len(pal), len(colors)))
    if pal and pal[0] != 0:
        errs.append('C: %s — palette[0]=0x%04X, ожидался 0 (прозрачный)' % (tag, pal[0]))
    exp_set = set(rgb565(c) for c in colors)
    got_set = set(pal[1:])
    if exp_set != got_set:
        miss = sorted(exp_set - got_set)
        extra = sorted(got_set - exp_set)
        errs.append('C: %s — палитра не совпадает с PNG: нет %d цветов (%s), лишних %d (%s)'
                    % (tag, len(miss), ', '.join('0x%04X' % v for v in miss[:4]),
                       len(extra), ', '.join('0x%04X' % v for v in extra[:4])))
    if len(errs) < 3:
        bad = 0
        first = None
        for i, e in enumerate(exp):
            idx = pix[i]
            if e is None:
                if idx != transparent:
                    bad += 1
                    if first is None:
                        first = (i % w, i // w, idx, None)
            else:
                if idx >= len(pal) or pal[idx] != e:
                    bad += 1
                    if first is None:
                        first = (i % w, i // w, idx, e)
        if bad:
            errs.append('C: %s — %d пикселей не совпадают с PNG (первый x=%d y=%d idx=%s, '
                        'ожидался цвет %s)' % (tag, bad, first[0], first[1], first[2],
                                               '0x%04X' % first[3] if first[3] is not None else 'прозрачный'))
    return errs


def _cmp_png_rgb565(path, w, h, pix, tag):
    """Сверка 16bpp raw RGB565 (LE) записи C с PNG пиксель в пиксель."""
    try:
        img = png_read(path)
    except Exception as e:
        return ['C: %s — PNG %s не читается (%s)' % (tag, path, e)]
    if (img['w'], img['h']) != (w, h):
        return ['C: %s — размер PNG %dx%d не совпадает с записью %dx%d'
                % (tag, img['w'], img['h'], w, h)]
    exp = bytearray(w * h * 2)
    o = 0
    for x, y, r, g, b, a in png_rgba_rows(img):
        if a != 255:
            return ['C: %s — PNG содержит пиксель с alpha=%d' % (tag, a)]
        c = rgb565((r, g, b))
        exp[o] = c & 0xFF
        exp[o + 1] = (c >> 8) & 0xFF
        o += 2
    if bytes(exp) == pix:
        return []
    bad = 0
    first = None
    for i in range(0, min(len(exp), len(pix)), 2):
        if exp[i:i + 2] != pix[i:i + 2]:
            bad += 1
            if first is None:
                px = i // 2
                first = (px % w, px // w,
                         pix[i] | (pix[i + 1] << 8), exp[i] | (exp[i + 1] << 8))
    return ['C: %s — %d пикселей RGB565 не совпадают с PNG (первый x=%d y=%d: 0x%04X, ожидался 0x%04X)'
            % (tag, bad, first[0], first[1], first[2], first[3])]


def check_c_arrays(assets_dir, gen_dir=None, anim_dir=None):
    errors, warnings, info = [], [], {}
    c = _parse_c_arrays(assets_dir)
    errors.extend(c['errors'])
    if c['errors']:
        return errors, warnings, info
    if not c.get('hdr_has_type'):
        errors.append('C-заголовок: нет typedef struct { ... } WahV3GenImage')
    mac = c['macros']
    n_sprites = len(RANKS) * len(STATES)
    n_new = len(RANKS) * len([s for s in STATES if s in NEW_STATES])
    expected_macros = {
        'WAH_V3_GEN_SPRITES_COUNT': n_sprites,
        'WAH_V3_GEN_SPRITE_RANKS': len(RANKS),
        'WAH_V3_GEN_SPRITE_STATES': len(STATES),
        'WAH_V3_GEN_ANIM_COUNT': n_sprites,
        'WAH_V3_GEN_BG_COUNT': len(BG_NAMES),
    }
    for k, v in expected_macros.items():
        if mac.get(k) != v:
            errors.append('C-заголовок: %s=%r, ожидалось %d' % (k, mac.get(k), v))
    # enum bg order
    expected_enum = ['WAH_V3_GEN_BG_%s' % n[3:].upper() for n in BG_NAMES]
    for idx, e in enumerate(expected_enum):
        if c['enum_bg'].get(e) != idx:
            errors.append('C-заголовок: enum %s=%r, ожидалось %d' % (e, c['enum_bg'].get(e), idx))
    if c['enum_bg'] and sorted(c['enum_bg'].items(), key=lambda kv: kv[1]) and \
            [k for k, _ in sorted(c['enum_bg'].items(), key=lambda kv: kv[1])] != expected_enum:
        errors.append('C-заголовок: порядок enum WAH_V3_GEN_BG_* не совпадает с ожидаемым')

    groups = [
        ('wah_v3_gen_sprites', 'wah_v3_gen_sprites_names', EXPECTED_SPRITE_NAMES,
         SPRITE_W, SPRITE_H, 8, 0),
        ('wah_v3_gen_anim', 'wah_v3_gen_anim_names', EXPECTED_ANIM_NAMES,
         SPRITE_W, SPRITE_H, 8, 0),
        ('wah_v3_gen_bg', 'wah_v3_gen_bg_names', BG_NAMES, BG_W, BG_H, 16, 0xFF),
    ]
    stats = {}
    for arrname, namesname, expected_names, w, h, exp_bpp, exp_transp in groups:
        img = c['images'].get(arrname)
        nm = c['names'].get(namesname)
        if not img:
            errors.append('C: нет массива %s' % arrname)
            continue
        if not nm:
            errors.append('C: нет массива имён %s' % namesname)
            continue
        if img['declared'] != len(expected_names):
            errors.append('C: %s объявлен [%d], ожидалось [%d]'
                          % (arrname, img['declared'], len(expected_names)))
        if nm['declared'] != len(expected_names):
            errors.append('C: %s объявлен [%d], ожидалось [%d]'
                          % (namesname, nm['declared'], len(expected_names)))
        names = nm['names']
        if names != expected_names:
            for i, (got, exp) in enumerate(zip(names, expected_names)):
                if got != exp:
                    errors.append('C: %s[%d]="%s", ожидалось "%s"' % (namesname, i, got, exp))
                    break
            if len(names) != len(expected_names):
                errors.append('C: в %s %d имён, ожидалось %d'
                              % (namesname, len(names), len(expected_names)))
        entries = img['entries']
        if len(entries) != len(names):
            errors.append('C: %s — %d записей, имён %d' % (arrname, len(entries), len(names)))
        max_pal, png_checked, png_unchecked = 0, 0, 0
        for i, e in enumerate(entries):
            tag = '%s[%d]' % (arrname, i)
            ename = names[i] if i < len(names) else None
            if (e['w'], e['h']) != (w, h):
                errors.append('C: %s размер %dx%d, ожидалось %dx%d'
                              % (tag, e['w'], e['h'], w, h))
            if e['bpp'] != exp_bpp:
                errors.append('C: %s bpp=%d, ожидалось %d' % (tag, e['bpp'], exp_bpp))
            px = c['pix'].get(e['pix'])
            if px is None:
                errors.append('C: %s ссылается на несуществующий массив %s' % (tag, e['pix']))
                continue
            if c['pix_lens'].get(e['pix']) != len(px):
                errors.append('C: %s %s — объявленная длина %d не совпадает с числом байт %d'
                              % (tag, e['pix'], c['pix_lens'].get(e['pix']), len(px)))
            if exp_bpp == 16:
                if e['transparent'] != 0xFF:
                    errors.append('C: %s transparent=%d, ожидалось 255 (0xFF)'
                                  % (tag, e['transparent']))
                if e['palette_len'] != 0:
                    errors.append('C: %s palette_len=%d, ожидалось 0' % (tag, e['palette_len']))
                if e['pal'] != 'NULL':
                    errors.append('C: %s palette=%s, ожидалось NULL' % (tag, e['pal']))
                if len(px) != w * h * 2:
                    errors.append('C: %s %s длиной %d, ожидалось %d байт (w*h*2)'
                                  % (tag, e['pix'], len(px), w * h * 2))
                elif gen_dir and ename is not None:
                    path = os.path.join(gen_dir, 'bg', ename + '.png')
                    if os.path.isfile(path):
                        errs = _cmp_png_rgb565(path, w, h, px, tag)
                        errors.extend(errs)
                        if not errs:
                            png_checked += 1
                    else:
                        png_unchecked += 1
            else:
                if e['transparent'] != 0:
                    errors.append('C: %s transparent=%d, ожидалось 0' % (tag, e['transparent']))
                if e['pal'] == 'NULL':
                    errors.append('C: %s palette=NULL, у 8bpp должна быть палитра' % tag)
                    continue
                pal = c['pal'].get(e['pal'])
                if pal is None:
                    errors.append('C: %s ссылается на несуществующую палитру %s' % (tag, e['pal']))
                    continue
                if c['pal_lens'].get(e['pal']) != len(pal):
                    errors.append('C: палитра %s объявлена [%d], а значений %d'
                                  % (e['pal'], c['pal_lens'].get(e['pal']), len(pal)))
                if e['palette_len'] != len(pal):
                    errors.append('C: %s palette_len=%d, а палитра %s длиной %d'
                                  % (tag, e['palette_len'], e['pal'], len(pal)))
                if len(pal) < 2 or len(pal) > MAX_PALETTE_LEN:
                    errors.append('C: %s палитра длиной %d (ожидалось 2..%d)'
                                  % (tag, len(pal), MAX_PALETTE_LEN))
                if pal and pal[0] != 0:
                    errors.append('C: %s palette[0]=0x%04X, ожидался 0 (прозрачный)'
                                  % (tag, pal[0]))
                max_pal = max(max_pal, len(pal))
                if len(px) != w * h:
                    errors.append('C: %s %s длиной %d, ожидалось %d байт (w*h)'
                                  % (tag, e['pix'], len(px), w * h))
                    continue
                if pal:
                    mx = max(px) if px else 0
                    if mx >= len(pal):
                        errors.append('C: %s индекс %d >= palette_len %d' % (tag, mx, len(pal)))
                if gen_dir and ename is not None:
                    if arrname == 'wah_v3_gen_sprites':
                        path = os.path.join(gen_dir, 'sprites', ename + '.png')
                    else:
                        path = os.path.join(anim_dir, ename + '.png') if anim_dir else None
                    if path and os.path.isfile(path):
                        errs = _cmp_png_indexed(path, w, h, pal, px, e['transparent'], tag)
                        errors.extend(errs)
                        if not errs:
                            png_checked += 1
                    else:
                        png_unchecked += 1
        stats[arrname] = {'entries': len(entries), 'max_palette_len': max_pal,
                          'png_checked': png_checked, 'png_unchecked': png_unchecked}
    info['c'] = stats

    # 18 новых состояний: apothecary/chalice — в спрайтах и в кадрах
    sp_names = (c['names'].get('wah_v3_gen_sprites_names') or {}).get('names', [])
    an_names = (c['names'].get('wah_v3_gen_anim_names') or {}).get('names', [])
    new_sp = [n for n in sp_names if n.endswith('_apothecary') or n.endswith('_chalice')]
    new_an = [n for n in an_names if n.endswith('_apothecary_f2') or n.endswith('_chalice_f2')]
    if len(new_sp) != n_new:
        errors.append('C: новых состояний (apothecary/chalice) в спрайтах %d, ожидалось %d'
                      % (len(new_sp), n_new))
    if len(new_an) != n_new:
        errors.append('C: новых состояний (apothecary/chalice) в кадрах %d, ожидалось %d'
                      % (len(new_an), n_new))
    info['new_states'] = {'sprites': len(new_sp), 'anim': len(new_an)}
    return errors, warnings, info


def check_ledger(ledger_path):
    errors, warnings, info = [], [], {}
    if not os.path.isfile(ledger_path):
        warnings.append('ledger не найден: %s (проверка пропущена)' % ledger_path)
        return errors, warnings, info
    try:
        d = json.load(open(ledger_path, encoding='utf-8'))
    except Exception as e:
        errors.append('ledger.json не читается: %s' % e)
        return errors, warnings, info
    counts = d.get('counts') or {}
    want = {'sprites': len(RANKS) * len(STATES),
            'anim_frames': len(RANKS) * len(STATES),
            'backgrounds': len(BG_NAMES)}
    for k, v in want.items():
        if counts.get(k) != v:
            errors.append('ledger: counts.%s=%r, ожидалось %d' % (k, counts.get(k), v))
    stages = d.get('stages') or []
    if not stages:
        errors.append('ledger: нет этапов (stages)')
    s_cost = 0.0
    s_req = 0
    s_assets = {}
    for st in stages:
        c = st.get('cost_rub_json')
        if not isinstance(c, (int, float)):
            errors.append('ledger: этап %r без числовой cost_rub_json' % st.get('id'))
        else:
            s_cost += float(c)
        r = st.get('json_requests')
        if isinstance(r, int):
            s_req += r
        else:
            errors.append('ledger: этап %r без json_requests' % st.get('id'))
        for k in ('sprites', 'anim_frames', 'backgrounds'):
            if isinstance(st.get(k), int):
                s_assets[k] = s_assets.get(k, 0) + st[k]
        for k in ('id', 'date', 'model'):
            if not st.get(k):
                errors.append('ledger: этап %r без поля %s' % (st.get('id'), k))
    tot = d.get('totals') or {}
    if abs(s_cost - float(tot.get('cost_rub_json', -1))) > 0.005:
        errors.append('ledger: сумма этапов %.2f != totals.cost_rub_json %r'
                      % (s_cost, tot.get('cost_rub_json')))
    if s_req != tot.get('json_requests'):
        errors.append('ledger: сумма запросов %d != totals.json_requests %r'
                      % (s_req, tot.get('json_requests')))
    for k, v in want.items():
        if s_assets.get(k, 0) != v:
            errors.append('ledger: сумма %s по этапам %d, ожидалось %d'
                          % (k, s_assets.get(k, 0), v))
    for k in ('cost_rub_json', 'cost_rub_json_raw_files', 'cost_rub_claimed_balance'):
        if not isinstance(tot.get(k), (int, float)):
            errors.append('ledger: totals.%s не число' % k)
    info['ledger'] = {'stages': len(stages), 'cost_rub_json': round(s_cost, 2),
                      'json_requests': s_req, 'assets': s_assets}
    return errors, warnings, info


# --------------------------------------------------------------------------
# report
# --------------------------------------------------------------------------
def run_checks(gen_dir, assets_dir, ledger_path, anim_dir=None):
    e1, w1, i1 = check_png_art(gen_dir)
    e2, w2, i2 = check_c_arrays(assets_dir, gen_dir=gen_dir, anim_dir=anim_dir)
    e3, w3, i3 = check_ledger(ledger_path)
    info = {'png': i1, 'c': i2.get('c', {}), 'new_states': i2.get('new_states'),
            'ledger': i3.get('ledger')}
    return e1 + e2 + e3, w1 + w2 + w3, info


def print_report(errors, warnings, info, quiet=False):
    print('== check_gen_assets ==')
    png = info.get('png', {})
    sp = png.get('sprites', {})
    bg = png.get('backgrounds', {})
    if sp:
        print('спрайты: проверено %d/%d; PNG-палитра %d..%d цв.; '
              'полупрозрачных спрайтов %d; min непрозрачных px %d'
              % (sp.get('checked', 0), sp.get('expected', 0), sp.get('min_png_colors', 0),
                 sp.get('max_png_colors', 0), sp.get('semi_transparent', 0),
                 sp.get('min_opaque_px', 0)))
    if bg:
        print('фоны: проверено %d/%d; PNG-палитра %d..%d цв.'
              % (bg.get('checked', 0), bg.get('expected', 0), bg.get('min_png_colors', 0),
                 bg.get('max_png_colors', 0)))
    c = info.get('c', {})
    for arr, st in c.items():
        print('C %s: записей %d, max палитра %d цв., сверено с PNG %d, без PNG %d'
              % (arr, st.get('entries', 0), st.get('max_palette_len', 0),
                 st.get('png_checked', 0), st.get('png_unchecked', 0)))
    ns = info.get('new_states')
    if ns:
        print('новые состояния: спрайтов %d/18, кадров %d/18' % (ns['sprites'], ns['anim']))
    lg = info.get('ledger')
    if lg:
        print('ledger: этапов %d, запросов %d, cost_rub_json %.2f, ассеты %s'
              % (lg.get('stages', 0), lg.get('json_requests', 0),
                 lg.get('cost_rub_json', 0.0), lg.get('assets')))
    shown = 0
    for e in errors:
        if quiet and shown >= 20:
            print('  ... ещё ошибок: %d' % (len(errors) - shown))
            break
        print('ERROR: ' + e)
        shown += 1
    for w in warnings:
        print('WARN: ' + w)
    if errors:
        print('ИТОГ: FAIL — ошибок %d, предупреждений %d' % (len(errors), len(warnings)))
    else:
        print('ИТОГ: PASS — 0 ошибок, предупреждений %d' % len(warnings))


# --------------------------------------------------------------------------
# selftest: синтетический мини-артпак — валидный принимается, порча ловится
# --------------------------------------------------------------------------
def _make_sprite(path, w=SPRITE_W, h=SPRITE_H, bottom=ANCHOR_Y, color=(200, 30, 30),
                 empty=False, extra_color=False):
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            if not empty and bottom - 20 < y <= bottom and 30 <= x <= 66:
                if extra_color:
                    col = ((10 + 13 * ((x + y) % 17)) % 256, 120, 200)
                else:
                    col = color
                row += bytes(col + (255,))
            else:
                row += b'\x00\x00\x00\x00'
        rows.append(bytes(row))
    png_write(path, w, h, 6, rows)


def _make_frame(path, w=SPRITE_W, h=SPRITE_H, bottom=ANCHOR_Y):
    """Кадр f2: 18 цветов (шире старого лимита 16)."""
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            if bottom - 20 < y <= bottom and 30 <= x <= 66:
                col = ((7 + 11 * ((x * 3 + y) % 18)) % 256, 90, 160)
                row += bytes(col + (255,))
            else:
                row += b'\x00\x00\x00\x00'
        rows.append(bytes(row))
    png_write(path, w, h, 6, rows)


def _make_bg(path, w=BG_W, h=BG_H, color=(12, 14, 18)):
    rows = []
    for y in range(h):
        row = bytearray()
        for x in range(w):
            row += bytes((color[0] ^ (x & 3), color[1] ^ (y & 3), (color[2] + (x * 7 + y * 3) % 29) & 0xFF))
        rows.append(bytes(row))
    png_write(path, w, h, 2, rows)


def _sync_assets_from_gen(gen_dir, assets_dir, ranks, states, bg_names):
    """Собрать минимальный C-файл в формате T-0070 под сгенерированные PNG."""
    defs, kind_ents = [], {'sprites': [], 'anim': [], 'bg': []}
    lists = [
        ('sprites', ['%s_%s' % (r, s) for r in ranks for s in states],
         lambda n: os.path.join(gen_dir, 'sprites', n + '.png')),
        ('anim', ['%s_%s_f2' % (r, s) for r in ranks for s in states],
         lambda n: os.path.join(gen_dir, 'frames', n + '.png')),
        ('bg', bg_names, lambda n: os.path.join(gen_dir, 'bg', n + '.png')),
    ]
    for kind, names, pathf in lists:
        for i, n in enumerate(names):
            img = png_read(pathf(n))
            w, h = img['w'], img['h']
            pname, xname = 'PAL_gen_%s_%d' % (kind, i), 'PIX_gen_%s_%d' % (kind, i)
            if kind == 'bg':
                pix = bytearray(w * h * 2)
                o = 0
                for x, y, r, g, b, a in png_rgba_rows(img):
                    c = rgb565((r, g, b))
                    pix[o] = c & 0xFF
                    pix[o + 1] = (c >> 8) & 0xFF
                    o += 2
                defs.append('static const uint8_t %s[%d] = {%s};'
                            % (xname, len(pix), ','.join('0x%02X' % v for v in pix)))
                kind_ents[kind].append((n, w, h, 16, 255, 0, 'NULL', xname))
            else:
                cmap = {}
                colors = []
                pix = bytearray(w * h)
                for x, y, r, g, b, a in png_rgba_rows(img):
                    if a < 128:
                        continue
                    col = (r, g, b)
                    if col not in cmap:
                        colors.append(col)
                        cmap[col] = len(colors)
                    pix[y * w + x] = cmap[col]
                pal = [0] + [rgb565(c) for c in colors]
                defs.append('static const uint16_t %s[%d] = {%s};'
                            % (pname, len(pal), ','.join('0x%04X' % v for v in pal)))
                defs.append('static const uint8_t %s[%d] = {%s};'
                            % (xname, len(pix), ','.join('0x%02X' % v for v in pix)))
                kind_ents[kind].append((n, w, h, 8, 0, len(pal), pname, xname))
    out_blocks = []
    for kind, ents in kind_ents.items():
        arr = 'wah_v3_gen_%s' % kind
        nms = 'wah_v3_gen_%s_names' % kind
        out_blocks.append('const WahV3GenImage %s[%d] = {\n%s\n};'
                          % (arr, len(ents),
                             '\n'.join('    { %d, %d, %d, %d, %d, %s, %s },' % (w, h, bpp, tr, pl, p, x)
                                       for _n, w, h, bpp, tr, pl, p, x in ents)))
        out_blocks.append('const char *const %s[%d] = {\n%s\n};'
                          % (nms, len(ents), '\n'.join('    "%s",' % n for n, *_ in ents)))
    hdr = ['#ifndef WAH_ASSETS_V3_GEN_DATA_H', '#define WAH_ASSETS_V3_GEN_DATA_H',
           '#include <stdint.h>', '#include "assets_v3_data.h"',
           '#define WAH_V3_GEN_SPRITES_COUNT %d' % (len(ranks) * len(states)),
           '#define WAH_V3_GEN_SPRITE_RANKS %d' % len(ranks),
           '#define WAH_V3_GEN_SPRITE_STATES %d' % len(states),
           '#define WAH_V3_GEN_ANIM_COUNT %d' % (len(ranks) * len(states)),
           '#define WAH_V3_GEN_BG_COUNT %d' % len(bg_names),
           'typedef struct {', '    uint16_t w;', '    uint16_t h;', '    uint8_t bpp;',
           '    uint8_t transparent;', '    uint16_t palette_len;',
           '    const uint16_t *palette;', '    const uint8_t *pixels;',
           '} WahV3GenImage;', 'enum {']
    for i, n in enumerate(bg_names):
        hdr.append('    WAH_V3_GEN_BG_%s = %d,' % (n[3:].upper(), i))
    hdr.append('};')
    hdr += ['extern const WahV3GenImage wah_v3_gen_sprites[%d];' % (len(ranks) * len(states)),
            'extern const char *const wah_v3_gen_sprites_names[%d];' % (len(ranks) * len(states)),
            'extern const WahV3GenImage wah_v3_gen_anim[%d];' % (len(ranks) * len(states)),
            'extern const char *const wah_v3_gen_anim_names[%d];' % (len(ranks) * len(states)),
            'extern const WahV3GenImage wah_v3_gen_bg[%d];' % len(bg_names),
            'extern const char *const wah_v3_gen_bg_names[%d];' % len(bg_names),
            '#endif']
    os.makedirs(assets_dir, exist_ok=True)
    open(os.path.join(assets_dir, 'assets_v3_gen_data.h'), 'w').write('\n'.join(hdr) + '\n')
    open(os.path.join(assets_dir, 'assets_v3_gen_data.c'), 'w').write(
        '#include "assets_v3_gen_data.h"\n' + '\n'.join(defs) + '\n' + '\n'.join(out_blocks) + '\n')


def selftest():
    """Синтетический прогон: PASS на валидном мини-паке (17-й цвет сохраняется),
    FAIL на порче палитры/индексов/bpp/длины/фона."""
    global RANKS, STATES, BG_NAMES, EXPECTED_SPRITE_NAMES, EXPECTED_ANIM_NAMES
    failures = []
    tmp = tempfile.mkdtemp(prefix='wah_qa_selftest_')
    try:
        gen = os.path.join(tmp, 'gen')
        assets = os.path.join(tmp, 'assets')
        os.makedirs(os.path.join(gen, 'sprites'))
        os.makedirs(os.path.join(gen, 'frames'))
        os.makedirs(os.path.join(gen, 'bg'))
        ranks = ['scout', 'devastator']
        states = ['calm', 'apothecary']
        bgs = ['bg_bridge', 'bg_title']
        saved = (RANKS, STATES, BG_NAMES, EXPECTED_SPRITE_NAMES, EXPECTED_ANIM_NAMES)
        RANKS, STATES, BG_NAMES = ranks, states, bgs
        EXPECTED_SPRITE_NAMES = ['%s_%s' % (r, s) for r in ranks for s in states]
        EXPECTED_ANIM_NAMES = ['%s_%s_f2' % (r, s) for r in ranks for s in states]
        try:
            for n in EXPECTED_SPRITE_NAMES:
                _make_sprite(os.path.join(gen, 'sprites', n + '.png'),
                             extra_color=(n == 'scout_calm'))
            for n in EXPECTED_ANIM_NAMES:
                _make_frame(os.path.join(gen, 'frames', n + '.png'))
            for n in bgs:
                _make_bg(os.path.join(gen, 'bg', n + '.png'))
            _sync_assets_from_gen(gen, assets, ranks, states, bgs)
            ledger = os.path.join(tmp, 'ledger.json')
            nsp = len(ranks) * len(states)
            json.dump({'counts': {'sprites': nsp, 'anim_frames': nsp, 'backgrounds': len(bgs)},
                       'stages': [{'id': 'st', 'date': '2026-12-19', 'model': 'm',
                                   'cost_rub_json': 3.0, 'json_requests': 1,
                                   'sprites': nsp, 'anim_frames': nsp, 'backgrounds': len(bgs)}],
                       'totals': {'cost_rub_json': 3.0, 'json_requests': 1,
                                  'cost_rub_json_raw_files': 3.0,
                                  'cost_rub_claimed_balance': 3.0}},
                      open(ledger, 'w', encoding='utf-8'))
            e, w, info = run_checks(gen, assets, ledger, anim_dir=os.path.join(gen, 'frames'))
            if e:
                failures.append('валидный мини-пак не прошёл: %s' % e)
            if w:
                failures.append('валидный мини-пак дал WARN: %s' % w)
            # 17-й цвет спрайта сохранён: palette_len = 17 + 1 = 18
            st = info.get('c', {}).get('wah_v3_gen_sprites', {})
            if st.get('max_palette_len', 0) != 18:
                failures.append('17-й цвет не сохранён: max палитра %d, ожидалось 18'
                                % st.get('max_palette_len', 0))
            if info.get('c', {}).get('wah_v3_gen_bg', {}).get('png_checked') != len(bgs):
                failures.append('фоны не сверены с PNG пиксель в пиксель')
            cpath = os.path.join(assets, 'assets_v3_gen_data.c')
            orig = open(cpath, encoding='utf-8').read()

            def run_c(text):
                open(cpath, 'w', encoding='utf-8').write(text)
                return check_c_arrays(assets, gen_dir=gen, anim_dir=os.path.join(gen, 'frames'))[0]

            # порча 1: палитра усечена (у scout_calm отброшен последний цвет: 17 вместо 17+1)
            m = re.search(r'static const uint16_t PAL_gen_sprites_0\[18\] = \{([^}]*)\};', orig)
            vals = [v.strip() for v in m.group(1).split(',') if v.strip()]
            t = orig[:m.start()] + 'static const uint16_t PAL_gen_sprites_0[%d] = {%s};' % (
                len(vals) - 1, ', '.join(vals[:-1])) + orig[m.end():]
            t = t.replace('{ 96, 112, 8, 0, 18, PAL_gen_sprites_0,',
                          '{ 96, 112, 8, 0, %d, PAL_gen_sprites_0,' % (len(vals) - 1), 1)
            if not any('palette_len=17' in x for x in run_c(t)):
                failures.append('усечение палитры не поймано')
            # порча 2: подмена цвета в палитре
            t = orig.replace('PAL_gen_sprites_0[18] = {0x0000,',
                             'PAL_gen_sprites_0[18] = {0x0000, 0xF800,', 1)
            if not any('палитра не совпадает с PNG' in x for x in run_c(t)):
                failures.append('подмена палитры не поймана')
            # порча 3: неверный bpp
            t = orig.replace('{ 96, 112, 8, 0,', '{ 96, 112, 4, 0,', 1)
            if not any('bpp=4' in x for x in run_c(t)):
                failures.append('неверный bpp не пойман')
            # порча 4: неверная длина пикселей
            t = orig.replace('PIX_gen_sprites_0[10752] = {', 'PIX_gen_sprites_0[10751] = {', 1)
            if not any('длиной' in x or 'объявленная длина' in x for x in run_c(t)):
                failures.append('неверная длина пикселей не поймана')
            # порча 5: подмена индекса пикселя (вне палитры)
            m = re.search(r'PIX_gen_sprites_0\[10752\] = \{(.*?)\};', orig, re.S)
            tok = re.search(r'0x[0-9A-Fa-f]{2}', m.group(1))
            t = orig[:m.start(1)] + m.group(1)[:tok.start()] + '0xFF' + m.group(1)[tok.end():] + orig[m.end(1):]
            if not any('не совпадают с PNG' in x or 'индекс' in x for x in run_c(t)):
                failures.append('подмена индекса пикселя не поймана')
            # порча 6: неверный пиксель фона (RGB565)
            m = re.search(r'PIX_gen_bg_0\[115200\] = \{(.*?)\};', orig, re.S)
            tok = re.search(r'0x[0-9A-Fa-f]{2}', m.group(1))
            new = '0x00' if tok.group(0).upper() != '0X00' and tok.group(0).upper() != '0x00' else '0xFF'
            t = orig[:m.start(1)] + m.group(1)[:tok.start()] + new + m.group(1)[tok.end():] + orig[m.end(1):]
            if not any('RGB565 не совпадают' in x for x in run_c(t)):
                failures.append('подмена пикселя фона не поймана')

            # порчи PNG-арта
            _make_sprite(os.path.join(gen, 'sprites', 'scout_calm.png'), bottom=ANCHOR_Y - 3)
            e2, _, _ = check_png_art(gen)
            if not any('bbox y=' in x for x in e2):
                failures.append('порча якоря y не поймана')
            _make_sprite(os.path.join(gen, 'sprites', 'scout_calm.png'))
            _make_sprite(os.path.join(gen, 'sprites', 'scout_calm.png'), empty=True)
            e4, _, _ = check_png_art(gen)
            if not any('пустой' in x for x in e4):
                failures.append('пустой спрайт не пойман')
            _make_sprite(os.path.join(gen, 'sprites', 'scout_calm.png'))
            rows = [bytes([10, 10, 10, 255] * BG_W) for _ in range(BG_H)]
            rows[5] = bytes([10, 10, 10, 255] * (BG_W - 1) + [1, 2, 3, 128])
            png_write(os.path.join(gen, 'bg', 'bg_bridge.png'), BG_W, BG_H, 6, rows)
            e5, _, _ = check_png_art(gen)
            if not any('alpha-мусор' in x for x in e5):
                failures.append('alpha-мусор фона не пойман')
            _make_bg(os.path.join(gen, 'bg', 'bg_bridge.png'))
            # порча 7: переименовано в C
            t = orig.replace('"scout_apothecary"', '"scout_chalice"', 1)
            if not any('ожидалось' in x for x in run_c(t)):
                failures.append('подмена имени в C не поймана')
            open(cpath, 'w', encoding='utf-8').write(orig)
        finally:
            RANKS, STATES, BG_NAMES, EXPECTED_SPRITE_NAMES, EXPECTED_ANIM_NAMES = saved
    finally:
        for dp, dns, fns in os.walk(tmp, topdown=False):
            for f in fns:
                try:
                    os.remove(os.path.join(dp, f))
                except OSError:
                    pass
            for d in dns:
                try:
                    os.rmdir(os.path.join(dp, d))
                except OSError:
                    pass
        try:
            os.rmdir(tmp)
        except OSError:
            pass
    if failures:
        for f in failures:
            print('SELFTEST FAIL: ' + f)
        print('SELFTEST: FAIL')
        return 1
    print('SELFTEST: PASS (валидный мини-пак с 17 цветами принят; порчи палитры/индексов/bpp/'
          'длины/фона/имени/якоря/пустого спрайта/alpha-мусора пойманы)')
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(description='QA gen-артпака «Вахагочи» (T-0068 → T-0070)')
    root = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
    ap.add_argument('--gen', default=os.path.join(root, 'visual', 'v3', 'gen'),
                    help='каталог visual/v3/gen (по умолчанию из корня репо)')
    ap.add_argument('--assets', default=os.path.join(root, 'assets', 'v3'),
                    help='каталог assets/v3 с assets_v3_gen_data.c/.h')
    ap.add_argument('--anim', default=None,
                    help='необязательный каталог PNG-кадров f2 для полной сверки палитры кадров')
    ap.add_argument('--ledger', default=None, help='путь к ledger.json (по умолчанию <gen>/ledger.json)')
    ap.add_argument('--strict-png-palette', action='store_true',
                    help='устаревший флаг (T-0068): лимита 16 цветов больше нет (T-0070), оставлен для совместимости')
    ap.add_argument('--quiet', action='store_true', help='печатать не более 20 ошибок')
    ap.add_argument('--selftest', action='store_true', help='самопроверка скрипта на синтетике')
    a = ap.parse_args(argv)
    if a.selftest:
        return selftest()
    ledger = a.ledger or os.path.join(a.gen, 'ledger.json')
    errors, warnings, info = run_checks(a.gen, a.assets, ledger, anim_dir=a.anim)
    print_report(errors, warnings, info, quiet=a.quiet)
    return 1 if errors else 0


if __name__ == '__main__':
    sys.exit(main())
