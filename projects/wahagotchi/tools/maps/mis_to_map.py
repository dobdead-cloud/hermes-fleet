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

# Тип зоны/цели = flags & 0x0F (space-hulk-recomp: mis_obj_type_name,
# src/mission/mis_format.c; логика оценки — src/reimpl/objectives.c).
ZONE_TYPES = {
    1: 'reach',      # REACH / SURVIVE — дойти до зоны / выжить
    2: 'deliver',    # DELIVER ITEM — принести предмет в зону
    3: 'cleanse',    # CLEANSE ROOM — выжечь комнату
    4: 'seal',       # SEAL DOOR — запечатать дверь
    5: 'eliminate',  # ELIMINATE — убить N генокрадов (глобальное правило)
    6: 'timer',      # TIMER — пережить N минут (глобальное правило)
    7: 'toggle',     # TOGGLE SWITCH — переключить консоль
    8: 'defend',     # DEFEND ZONE — удержать зону
    9: 'retrieve',   # RETRIEVE ITEM — вынести предмет (глобальное правило)
}
# kind нашего формата (TZ_V6 §T-0081: room|waypoint|exit|rule).
ZONE_KIND = {
    1: 'exit',
    2: 'waypoint',
    3: 'room',
    4: 'waypoint',
    5: 'rule',
    6: 'rule',
    7: 'waypoint',
    8: 'room',
    9: 'rule',
}
# Какие типы наш сюжет кампании (TZ_V6 §T-0083) реально читает:
# exit-зоны (reach) и комнаты (cleanse room); остальное — mission rules
# исходной игры, помечены campaign=false.
CAMPAIGN_TYPES = {1, 3}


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
        p1 = u32(raw, o + 4)
        p2 = u32(raw, o + 8)
        x = tile_of(fx(raw, o + 12))
        y = tile_of(fx(raw, o + 16))
        w = tile_of(fx(raw, o + 20))
        h = tile_of(fx(raw, o + 24))
        # Зоны миссии (Space Hulk 3DO/PC): биты 31 = active, 30 = map focus,
        # 0x00800000 = in-zone only (deliver/retrieve), 0x00400000 = timer fail,
        # 0x00200000 = scanner highlight; тип — младший ниббл 1..9
        # (space-hulk-recomp: mis_obj_type_name / reimpl/objectives.c).
        # В наш kind (TZ_V6 §T-0081: room|waypoint|exit|rule) ложим по смыслу;
        # сам тип сохраняем в type_id/type, атрибуты — в attrs.
        type_id = f & 0x0F
        type_name = ZONE_TYPES.get(type_id, 'none')
        kind = ZONE_KIND.get(type_id, 'rule')
        spatial = w > 0 and h > 0
        zones.append({'kind': kind, 'type': type_name, 'type_id': type_id,
                      'x': x, 'y': y, 'w': w, 'h': h,
                      'param1': p1, 'param2': p2,
                      'spatial': spatial,
                      'campaign': spatial and type_id in CAMPAIGN_TYPES,
                      'flags': '0x%08X' % f,
                      'attrs': '0x%08X' % (f & ~0x0F)})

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


def zone_summary(zones):
    """Строка для INDEX.md: счёт по kind + сколько пригодно кампании."""
    order = ('room', 'waypoint', 'exit', 'rule')
    cnt = {k: 0 for k in order}
    camp = 0
    for z in zones:
        cnt[z['kind']] = cnt.get(z['kind'], 0) + 1
        if z.get('campaign'):
            camp += 1
    parts = ['%s %d' % (k, cnt[k]) for k in order if cnt[k]]
    if not parts:
        parts = ['-']
    return '%s (camp %d/%d)' % (', '.join(parts), camp, len(zones))


def write_index(maps, out_dir):
    lines = [
        '# Карты Space Hulk: Vengeance of the Blood Angels (3DO) -> наш формат',
        '',
        'Сгенерировано `tools/maps/mis_to_map.py` из `HULKDATA/MISSIONS/*.MIS`.',
        'Формат — `TZ_V6.md` §T-0081.',
        '',
        '| id | W x H | двери | спавны | бойцы | объекты | генокр. | зоны |',
        '|---|---|---|---|---|---|---|---|',
    ]
    for m in maps:
        lines.append('| %s | %dx%d | %d | %d | %d | %d | %d | %s |' % (
            m['id'], m['width'], m['height'], len(m['doors']), len(m['spawns']),
            len(m['marines']), len(m['objects']), len(m['aliens']),
            zone_summary(m['zones'])))
    tot = [0] * 12
    zcnt = {k: 0 for k in ('room', 'waypoint', 'exit', 'rule')}
    camp = 0
    tcnt = {}
    for m in maps:
        tot[0] += len(m['doors'])
        tot[1] += len(m['spawns'])
        tot[2] += len(m['marines'])
        tot[3] += len(m['objects'])
        tot[4] += len(m['aliens'])
        tot[5] += len(m['zones'])
        for z in m['zones']:
            zcnt[z['kind']] = zcnt.get(z['kind'], 0) + 1
            tcnt[z['type']] = tcnt.get(z['type'], 0) + 1
            if z.get('campaign'):
                camp += 1
    lines += [
        '',
        'Итого %d карт: двери %d, спавны %d, бойцы %d, объекты %d, '
        'генокрады %d, зоны %d (room %d, waypoint %d, exit %d, rule %d; '
        'campaign %d/%d).' % (
            len(maps), tot[0], tot[1], tot[2], tot[3], tot[4], tot[5],
            zcnt['room'], zcnt['waypoint'], zcnt['exit'], zcnt['rule'],
            camp, tot[5]),
        '',
        'Зоны: `kind` — room|waypoint|exit|rule (наш формат); `type` — тип '
        'цели исходной игры (flags & 0x0F): ' + ', '.join(
            '%s %d' % (t, tcnt[t]) for t in sorted(tcnt)) + '.',
        '`campaign: true` — пространственная зона типа reach/cleanse '
        '(exit/room), которую читает наш сюжет T-0083; остальные помечены '
        '`campaign: false` (deliver/seal/toggle/defend/eliminate/timer/'
        'retrieve и глобальные правила без геометрии) — T-0082 на них не '
        'опирается.',
        '',
    ]
    with open(os.path.join(out_dir, 'INDEX.md'), 'w') as f:
        f.write('\n'.join(lines))


def main():
    if len(sys.argv) < 2:
        raise SystemExit('usage: mis_to_map.py <in.mis> [out.json] | --dir <mis_dir> <out_dir>')
    if sys.argv[1] == '--dir':
        mis_dir, out_dir = sys.argv[2], sys.argv[3]
        os.makedirs(out_dir, exist_ok=True)
        n = 0
        maps = []
        for fn in sorted(os.listdir(mis_dir)):
            if not fn.upper().endswith('.MIS'):
                continue
            with open(os.path.join(mis_dir, fn), 'rb') as f:
                raw = f.read()
            m = parse_mis(raw, fn[:-4])
            maps.append(m)
            with open(os.path.join(out_dir, m['id'] + '.map.json'), 'w') as f:
                json.dump(m, f, ensure_ascii=False, separators=(',', ':'))
            n += 1
        write_index(maps, out_dir)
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
