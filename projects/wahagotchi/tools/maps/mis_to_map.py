#!/usr/bin/env python3
"""T-0081: конвертер миссий Space Hulk (3DO/PC .MIS, 74 796 Б) в наш формат карты.

Формат .MIS разобран в space-hulk-recomp/docs/reverse_engineering/
03_hulkdata_mission_format.md (little-endian в 3DO-образе).
Выход: maps/<id>.map.json (ASCII-сетка + двери/спавны/объекты/зоны).
"""
import json
import os
import struct
import sys

MIS_SIZE = 74796


def u32(raw, off):
    return struct.unpack_from('<I', raw, off)[0]


def fx(raw, off):
    return u32(raw, off) / 65536.0


def facing_name(f):
    low = f & 0xC0
    if low == 0x00:
        return 'N'
    if low == 0x40:
        return 'E'
    if low == 0x80:
        return 'S'
    return 'W'


def tile_of(coord):
    return int(coord)


def parse_mis(raw, name):
    if len(raw) != MIS_SIZE:
        raise ValueError('%s: размер %d, ждали %d' % (name, len(raw), MIS_SIZE))
    W = u32(raw, 12)
    H = u32(raw, 16)
    if W <= 0 or H <= 0 or W * H > 7500:
        raise ValueError('%s: плохие размеры %dx%d' % (name, W, H))
    grid = [u32(raw, 24 + 4 * i) for i in range(W * H)]

    rows = []
    for y in range(H):
        line = []
        for x in range(W):
            v = grid[y * W + x]
            if v & 1:
                ch = '#'
            elif v & 0x00800000:
                ch = '+'
            elif v & 0x00400000:
                ch = '!'
            elif v & 0x00100000:
                ch = '^'
            else:
                ch = '.'
            line.append(ch)
        rows.append(''.join(line))

    doors = []
    for i in range(41):
        o = 0x0EA78 + i * 36
        f = u32(raw, o)
        x = tile_of(fx(raw, o + 4))
        y = tile_of(fx(raw, o + 8))
        if f == 0 and x == 0 and y == 0:
            continue
        if not (0 <= x < W and 0 <= y < H):
            continue
        doors.append({'x': x, 'y': y, 'facing': facing_name(f),
                      'door': (f & 0xFF) == 0xC0})

    spawns = []
    for i in range(15):
        o = 0x0F040 + i * 28
        f = u32(raw, o)
        x = tile_of(fx(raw, o + 4))
        y = tile_of(fx(raw, o + 8))
        if f == 0 and x == 0 and y == 0:
            continue
        if not (0 <= x < W and 0 <= y < H):
            continue
        spawns.append({'x': x, 'y': y, 'facing': facing_name(f),
                       'flags': '0x%08X' % f})

    zones = []
    for i in range(12):
        o = 0x0F1E8 + i * 28
        f = u32(raw, o)
        if f == 0:
            continue
        x = tile_of(fx(raw, o + 12))
        y = tile_of(fx(raw, o + 16))
        w = tile_of(fx(raw, o + 20))
        h = tile_of(fx(raw, o + 24))
        kind = {0xC0000003: 'room', 0xC0000004: 'waypoint',
                0xC0000001: 'exit'}.get(f, 'other')
        if f & 0x80800009 == 0x80800009:
            kind = 'rule'
        zones.append({'kind': kind, 'x': x, 'y': y, 'w': w, 'h': h,
                      'flags': '0x%08X' % f})

    marines = []
    for i in range(10):
        o = 0x11B08 + i * 184
        f = u32(raw, o)
        if f == 0:
            continue
        x = fx(raw, o + 4)
        y = fx(raw, o + 8)
        if not (0 <= x < W and 0 <= y < H):
            continue
        marines.append({'x': tile_of(x), 'y': tile_of(y),
                        'facing': facing_name(f),
                        'slot_mask': '0x%08X' % u32(raw, o + 28),
                        'weapon': '0x%X' % u32(raw, o + 32)})

    objects = []
    for i in range(10):
        o = 0x12240 + i * 40
        f = u32(raw, o)
        if f == 0:
            continue
        x = fx(raw, o + 4)
        y = fx(raw, o + 8)
        if not (0 <= x < W and 0 <= y < H):
            continue
        objects.append({'x': tile_of(x), 'y': tile_of(y),
                        'subtype': '0x%04X' % u32(raw, o + 32),
                        'flags': '0x%08X' % f})

    aliens = []
    for i in range(20):
        o = 0x112E0 + i * 104
        f = u32(raw, o)
        if f == 0:
            continue
        x = fx(raw, o + 4)
        y = fx(raw, o + 8)
        if not (0 <= x < W and 0 <= y < H):
            continue
        aliens.append({'x': tile_of(x), 'y': tile_of(y),
                       'facing': facing_name(f)})

    theme = u32(raw, 0x12418 + 8)
    flags = u32(raw, 0x12418 + 16)
    wave = {'mode': u32(raw, 0x112C8), 'delay': u32(raw, 0x112C8 + 4),
            'rate': u32(raw, 0x112C8 + 8), 'reserve': u32(raw, 0x112C8 + 12),
            'cap': u32(raw, 0x112C8 + 16), 'mult': u32(raw, 0x112C8 + 20)}

    return {
        'format': 1,
        'id': name.lower(),
        'source': name + '.MIS',
        'width': W,
        'height': H,
        'theme': theme,
        'mission_flags': '0x%08X' % flags,
        'rows': rows,
        'doors': doors,
        'spawns': spawns,
        'zones': zones,
        'marines': marines,
        'objects': objects,
        'aliens': aliens,
        'wave': wave,
    }


def main():
    if len(sys.argv) < 2:
        raise SystemExit('usage: mis_to_map.py <in.mis> [out.json] | --dir <mis_dir> <out_dir>')
    if sys.argv[1] == '--dir':
        mis_dir, out_dir = sys.argv[2], sys.argv[3]
        os.makedirs(out_dir, exist_ok=True)
        n = 0
        for fn in sorted(os.listdir(mis_dir)):
            if not fn.upper().endswith('.MIS'):
                continue
            with open(os.path.join(mis_dir, fn), 'rb') as f:
                raw = f.read()
            m = parse_mis(raw, fn[:-4])
            with open(os.path.join(out_dir, m['id'] + '.map.json'), 'w') as f:
                json.dump(m, f, ensure_ascii=False, separators=(',', ':'))
            n += 1
        print('converted', n)
        return
    src = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else None
    with open(src, 'rb') as f:
        raw = f.read()
    m = parse_mis(raw, os.path.basename(src)[:-4])
    if out:
        with open(out, 'w') as f:
            json.dump(m, f, ensure_ascii=False, indent=1)
        print('wrote', out)
    else:
        print(json.dumps({k: (m[k] if k != 'rows' else len(m['rows'])) for k in m},
                         ensure_ascii=False, indent=1))


if __name__ == '__main__':
    main()
