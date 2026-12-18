#!/usr/bin/env python3
"""T-0065: пилот «арт-фёрст» анимаций 6 состояний — Скаут, покадровые спрайты.

Кадры — цельные спрайты 96x112 в 16-цветной палитре v3 (индекс 0 прозрачный),
по 3-4 кадра на состояние, без процедурных накладок в рантайме. Источник и
пайплайн — как T-0055: visual/base_roster/01_scout.png -> quantize -> downscale
голосованием по ячейке (gen_assets_v3_roster.build_base) -> 1px контур (индекс 2)
-> 96x112. Поза/детали каждого кадра правятся по этому 96x112 как по арт-
исходнику; каждый кадр — самостоятельный спрайт (поза + эффекты в одном арте).

Состояния (файлы visual/v3/t0065/frames/scout_<state>_<n>.png):
  calm     4 кадра — дыхание: торс +/-1 px с чистым швом по поясу, кивок
                     головы, визор ярче на вдохе;
  repair   4 кадра — открытый механизм наплечника (как T-0055), сварка:
                     горячий шов, вспышка 2 px, искры 1 px, гаснут по кадрам;
  pray     4 кадра — колено + нимб-кольцо (без луча-колонны), пульс 12<->13,
                     наклон головы, дым 2-3 серых пикселя;
  chalice  3 кадра — подвариант «Красная чаша»: чаша 10x12 в руке (с контуром),
                     алые искры 1 px;
  thirst   4 кадра — сгорбленность 2-5 px, алые линзы, капли крови 1-2 px,
                     покачивание;
  rage     4 кадра — угольная броня (3 ступени 2/3/5), алые линзы, красные
                     кресты на наплечниках, замах/удар/возврат со сдвигом 1-2 px;
  wounded  4 кадра — сколотая пластина и тёмная пробоина, кровь каплями вниз,
                     корпус просел на 2-3 px, голова опущена (без искр у ног).

Запуск (из корня проекта):
  python assets/v3/tools/gen_t0065_scout_anim.py [путь_к visual/base_roster]
Результат:
  visual/v3/t0065/frames/scout_<state>_<n>.png + ..._x3.png (288x336),
  visual/v3/t0065/scout_<state>.gif (3x, loop=0, 120-250 мс/кадр),
  visual/v3/t0065/scout_states_sheet.png (все кадры, 3x, подписи),
  visual/v3/t0065/manifest_t0065.json.
"""
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
PROJECT = os.path.dirname(os.path.dirname(V3))
OUT = os.path.join(PROJECT, "visual", "v3", "t0065")
sys.path.insert(0, HERE)

import gen_assets_v3_roster as r55  # noqa: E402
from gen_assets_v3_ref import (PALETTE, SPRITE_W, SPRITE_H, get, put,  # noqa: E402
                               write_png, kneel as ref_kneel)

W, H = SPRITE_W, SPRITE_H

ORDER = ["calm", "repair", "pray", "chalice", "thirst", "rage", "wounded"]
DUR = {
    "calm": [250, 250, 250, 250],
    "repair": [200, 140, 140, 220],
    "pray": [240, 240, 220, 240],
    "chalice": [220, 200, 220],
    "thirst": [160, 150, 150, 160],
    "rage": [160, 130, 120, 170],
    "wounded": [230, 230, 230, 230],
}
TITLES = {
    "calm": "CALM", "repair": "REPAIR", "pray": "PRAY", "chalice": "PRAY CHALICE",
    "thirst": "THIRST", "rage": "RAGE DC", "wounded": "WOUNDED",
}

# ------------------------------------------------------------------ помощники


def copyc(c):
    return bytearray(c)


def upscale(fr, k, bg=0):
    w, h = W * k, H * k
    out = bytearray(w * h)
    for y in range(H):
        row = y * W
        for x in range(W):
            v = fr[row + x]
            if v == 0:
                v = bg
            if v:
                for dy in range(k):
                    dst = (y * k + dy) * w + x * k
                    for dx in range(k):
                        out[dst + dx] = v
    return w, h, out


def diff_px(a, b):
    return sum(1 for i in range(W * H) if a[i] != b[i])


# ------------------------------------------------------------------ позы


def shift_rows(c, y0, y1, dy):
    """Сдвинуть строки y0..y1 (включительно) по Y на dy (в пределах кадра)."""
    if dy == 0:
        return c
    if dy > 0:
        for y in range(y1, y0 - 1, -1):
            for x in range(W):
                put(c, x, y + dy, get(c, x, y))
        for y in range(y0, y0 + dy):
            for x in range(W):
                put(c, x, y, 0)
    else:
        d = -dy
        for y in range(y0, y1 + 1):
            for x in range(W):
                put(c, x, y - d, get(c, x, y))
        for y in range(y1 - d + 1, y1 + 1):
            for x in range(W):
                put(c, x, y, 0)
    return c


def shift_rows_x(c, y0, y1, dx):
    """Сдвинуть строки y0..y1 (включительно) по X на dx."""
    if dx == 0:
        return c
    for y in range(y0, y1 + 1):
        row = [get(c, x, y) for x in range(W)]
        for x in range(W):
            put(c, x, y, 0)
        for x, v in enumerate(row):
            if v:
                put(c, x + dx, y, v)
    return c


def shift_block(c, x0, x1, y0, y1, dx, dy):
    """Сдвинуть прямоугольный блок пикселей (рука/клинок)."""
    if dx == 0 and dy == 0:
        return c
    buf = []
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            v = get(c, x, y)
            if v:
                buf.append((x, y, v))
                put(c, x, y, 0)
    for x, y, v in buf:
        put(c, x + dx, y + dy, v)
    return c


def breath(c0, torso_dy):
    """Торс (строки 12..40) вверх/вниз на 1 px, ноги (41..111) неподвижны.
    При вдохе (torso_dy=-1) шов по поясу добирается копией строки пояса y=41."""
    c = copyc(c0)
    belt = [get(c0, x, 41) for x in range(W)]
    shift_rows(c, 12, 40, torso_dy)
    if torso_dy == -1:
        for x in range(W):
            if belt[x]:
                put(c, x, 40, belt[x])
    return c


def put_bg(c, x, y, v):
    """Поставить пиксель на ближайший свободный (прозрачный) пиксель —
    искры и дым остаются видны на чёрном фоне, а не тонут в броне."""
    if get(c, x, y) == 0:
        put(c, x, y, v)
        return x, y
    for r in range(1, 4):
        for dy in range(-r, r + 1):
            for dx in range(-r, r + 1):
                if get(c, x + dx, y + dy) == 0:
                    put(c, x + dx, y + dy, v)
                    return x + dx, y + dy
    put(c, x, y, v)
    return x, y


def nod(c, dy, yoff=0):
    """Кивок: лицевая часть шлема (строки 19..31, колонки 26..53) сдвигается
    на dy px; гасится только область назначения, поэтому дыр не остаётся."""
    if dy == 0:
        return c
    x0, x1, y0, y1 = 26, 53, 19, 31
    src = [(x, y + yoff, get(c, x, y + yoff))
           for y in range(y0, y1 + 1) for x in range(x0, x1 + 1)]
    # гасим ровно область назначения (строки y0+dy..y1+dy)
    for y in range(y0 + dy, y1 + dy + 1):
        for x in range(x0, x1 + 1):
            put(c, x, y + yoff, 0)
    for x, y, v in src:
        if v:
            put(c, x, y + dy, v)
    return c


def visor(c, mode):
    """Визор (зелёные линзы 14/15 в области шлема): 0 — как есть,
    1 — на ступень ярче (15->14), 2 — вспышка (14->6, 15->14)."""
    if not mode:
        return c
    for y in range(12, 42):
        for x in range(26, 58):
            v = get(c, x, y)
            if v in (14, 15):
                if mode == 1:
                    if v == 15:
                        put(c, x, y, 14)
                elif mode == 2:
                    put(c, x, y, 14 if v == 15 else 6)
    return c


# ------------------------------------------------------------------ состояния

def state_calm(base):
    """Дыхание: 4 кадра. 1 — покой; 2 — вдох (торс +1 px вверх, голова
    приопускается, визор ярче); 3 — пик вдоха (голова поднята, вспышка визора);
    4 — выдох (торс на 1 px вниз, голова кивает)."""
    cfg = [
        (0, 0, 0),
        (-1, 1, 1),
        (-1, -1, 2),
        (1, 1, 1),
    ]
    frames = []
    for tdy, ndy, vm in cfg:
        c = breath(base, tdy)
        c = nod(c, ndy, yoff=tdy)
        visor(c, vm)
        frames.append(c)
    return frames


# ------------------------------- ремонт

REPAIR_CX0, REPAIR_CX1, REPAIR_CY0, REPAIR_CY1 = 4, 26, 19, 39
WELD = (17, 34)


def repair_base(base):
    """Открытый механизм на месте снятой пластины левого наплечника (как
    основа T-0055 repair): тёмно-красный корпус 7, стальные рёбра 3 через
    3 строки, стальной обод 5, золотые заклёпки 12, медные жилы 11;
    гаечный ключ в опущенной правой руке."""
    c = copyc(base)
    ax0, ax1, ay0, ay1 = REPAIR_CX0, REPAIR_CX1, REPAIR_CY0, REPAIR_CY1
    for y in range(ay0, ay1 + 1):
        for x in range(ax0, ax1 + 1):
            if get(c, x, y):
                v = 7
                if x == ax0 or x == ax1:
                    v = 5
                elif (y - ay0) % 3 == 0:
                    v = 3
                put(c, x, y, v)
    for x, y in ((10, 21), (24, 21), (10, 38), (24, 38)):
        if get(c, x, y):
            put(c, x, y, 12)
    for x, y in ((15, 22), (16, 22), (19, 22), (20, 22)):
        if get(c, x, y):
            put(c, x, y, 11)
    wx, wy = 87, 54
    for i in range(16):
        put(c, wx, wy + i, 5)
        put(c, wx + 1, wy + i, 6 if (i % 4) else 5)
    for ddx in (-1, 0, 1, 2):
        put(c, wx + ddx, wy - 1, 6)
    put(c, wx - 1, wy - 2, 6)
    put(c, wx + 2, wy - 2, 6)
    put(c, wx - 1, wy, 5)
    put(c, wx + 2, wy, 5)
    return c


def state_repair(base):
    """Сварка: 4 кадра — готовность, дуга (вспышка 2x2 px и горячий шов на
    плече), искры летят, тлеющие угли. Голова кивает к ремонтируемому плечу."""
    rb = repair_base(base)
    wx, wy = WELD
    # (head_dx, seam[(x,y,idx)], sparks[(x,y,idx)])
    cfg = [
        (0, [(wx, wy, 12)], []),
        (1, [(wx - 1, wy, 6), (wx, wy, 6), (wx, wy - 1, 13),
             (wx - 3, wy + 1, 13), (wx - 2, wy + 1, 6), (wx - 1, wy + 1, 13),
             (wx, wy + 1, 6), (wx + 1, wy + 1, 13), (wx + 2, wy + 1, 6)],
         [(4, 16, 13), (7, 11, 12), (2, 28, 12)]),
        (1, [(wx, wy, 6), (wx + 1, wy, 13),
             (wx - 2, wy + 1, 12), (wx - 1, wy + 1, 13), (wx, wy + 1, 9),
             (wx + 1, wy + 1, 12)],
         [(2, 13, 12), (9, 7, 10), (0, 24, 12)]),
        (0, [(wx, wy, 7), (wx - 1, wy + 1, 9), (wx, wy + 1, 8), (wx + 1, wy + 1, 9)],
         [(4, 12, 7), (10, 6, 8), (1, 21, 7)]),
    ]
    frames = []
    for hdx, seam, sparks in cfg:
        c = copyc(rb)
        if hdx:
            c = nod(c, 1)
        for x, y, v in seam:
            put(c, x, y, v)
        for x, y, v in sparks:
            put_bg(c, x, y, v)
        frames.append(c)
    return frames


# ------------------------------- молитва / чаша

def draw_ring(c, cx, cy, rx, ry, base_col, accent_col, accent_every=3, phase=0):
    """Нимб-кольцо (эллипс) без луча: акцентные пиксели каждые accent_every."""
    pts = {}
    n = 96
    for k in range(n):
        a = 2.0 * math.pi * k / n
        x = cx + int(round(rx * math.cos(a)))
        y = cy + int(round(ry * math.sin(a)))
        if 0 <= x < W and 0 <= y < H:
            pts[(x, y)] = k
    for (x, y), k in sorted(pts.items()):
        v = base_col
        if (k + phase) % accent_every == 0:
            v = accent_col
        put(c, x, y, v)
    return c


def pray_base(base):
    c = copyc(base)
    ref_kneel(c, 16)
    return c


PRAY_HEAD_CX = 40


def state_pray(base):
    """Молитва: колено (T-0055), нимб-кольцо над головой (без колонны),
    пульс 12<->13, лёгкий наклон головы, дым кадила 2-3 серых пикселя."""
    pb = pray_base(base)
    cy = 21
    cfg = [
        # (halo_base, halo_accent, phase, nod, smoke[(x,y,idx)])
        (12, 13, 0, 0, [(76, 63, 5), (77, 62, 3)]),
        (13, 12, 1, 1, [(76, 60, 5), (77, 59, 5), (75, 58, 3)]),
        (13, 12, 2, 1, [(76, 56, 5), (77, 55, 3)]),
        (12, 13, 1, 0, [(76, 52, 3), (77, 51, 5)]),
    ]
    frames = []
    for hb, ha, ph, ndy, smoke in cfg:
        c = copyc(pb)
        c = draw_ring(c, PRAY_HEAD_CX, cy, 11, 4, hb, ha, 3, ph)
        if ndy:
            c = nod(c, ndy, yoff=16)
        for x, y, v in smoke:
            put_bg(c, x, y, v)
        frames.append(c)
    return frames


CHALICE = [
    "..222222..",
    ".2CCCCCC2.",
    ".2B9999B2.",
    ".2B9AA9B2.",
    "..2B99B2..",
    "...2BB2...",
    "...2BB2...",
    "...2BB2...",
    "..2BBBB2..",
    ".2BBCCBB2.",
    "..2BBBB2..",
    "..222222..",
]
CH_MAP = {"2": 2, "B": 12, "C": 13, "9": 9, "A": 10}


def draw_chalice(c, ox, oy, full=True):
    for j, row in enumerate(CHALICE):
        for i, ch in enumerate(row):
            if ch == ".":
                continue
            put(c, ox + i, oy + j, CH_MAP[ch])
    for i in (3, 4, 5, 6):
        if full:
            put(c, ox + i, oy + 2, 10 if i in (4, 5) else 9)
            put(c, ox + i, oy + 3, 10)
        else:
            put(c, ox + i, oy + 2, 11)
            put(c, ox + i, oy + 3, 9)
    return c


def state_chalice(base):
    """«Красная чаша»: колено, чаша 10x12 в руках перед грудью (с тёмным
    контуром, чтобы читалась на красной броне), алые искры 1 px, 3 кадра."""
    pb = pray_base(base)
    ox, oy = 40, 46
    cfg = [
        (True, 0, [(43, 44, 10), (46, 45, 10)]),
        (True, 1, [(42, 44, 10), (44, 44, 10), (47, 45, 10)]),
        (False, 1, [(43, 45, 10), (45, 44, 10)]),
    ]
    frames = []
    for full, hdy, sparks in cfg:
        c = copyc(pb)
        c = draw_chalice(c, ox, oy, full)
        if hdy:
            c = nod(c, hdy, yoff=16)
        for x, y, v in sparks:
            put(c, x, y, v)
        frames.append(c)
    return frames


# ------------------------------- жажда

def red_lenses(c, box):
    """Зелёные линзы шлема (14/15) -> алые: 15 -> 10 (яркий алый),
    14 -> 6 (раскалённая сердцевина)."""
    x0, y0, x1, y1 = box
    n = 0
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            v = get(c, x, y)
            if v == 15:
                put(c, x, y, 10)
                n += 1
            elif v == 14:
                put(c, x, y, 6)
                n += 1
    return n


def state_thirst(base):
    """Жажда: сгорбленность/осевший корпус 2-4 px, наклон и качание 1-2 px,
    алые линзы, капли крови 1-2 px с подбородка."""
    cfg = [
        # (dx, dy, nod)
        (0, 2, 1),
        (1, 4, 2),
        (2, 3, 2),
        (1, 3, 1),
    ]
    drops = [
        [(4, 2, 10, 9, 2)],
        [(7, 2, 10, 9, 2), (4, 1, 10, 9, 1)],
        [(10, 2, 9, 8, 2), (7, 2, 10, 9, 1)],
        [(13, 1, 8, 7, 1), (10, 2, 9, 8, 2)],
    ]
    frames = []
    for i, (dx, dy, ndy) in enumerate(cfg):
        c = copyc(base)
        shift_rows(c, 12, 65, dy)
        shift_rows_x(c, 12, 65, dx)
        c = nod(c, ndy, yoff=dy)
        red_lenses(c, (28 + dx, 16 + dy, 58 + dx, 36 + dy))
        chin_x = 29 + dx
        ybase = 32 + dy
        for off, _size, top, bot, wide in drops[i]:
            y = ybase + off
            drop2(c, chin_x, y, top, bot, wide)
        frames.append(c)
    return frames


# ------------------------------- чёрная ярость / Рота Смерти

RAGE_MAP = {7: 2, 8: 2, 9: 3, 10: 5, 11: 3, 12: 5, 13: 6, 14: 10, 15: 9, 4: 9}


def charcoal(c):
    for i in range(len(c)):
        v = c[i]
        if v in RAGE_MAP:
            c[i] = RAGE_MAP[v]
    return c


def draw_cross(c, cx, cy, hw, hh, col=9, tip=10, thick=2):
    """Крест «+» по броне: вертикаль thick x (2*hh+1), горизонталь
    (2*hw+1) x thick, концы — tip; фон не трогаем."""
    for y in range(cy - hh, cy + hh + 1):
        for d in range(thick):
            x = cx + d
            if get(c, x, y) != 0:
                put(c, x, y, tip if y in (cy - hh, cy + hh) else col)
    for x in range(cx - hw, cx + hw + 1):
        for d in range(thick):
            y = cy + d
            if get(c, x, y) != 0:
                put(c, x, y, tip if x in (cx - hw, cx + hw) else col)
    return c


def blade_down(c):
    """Удар: клинок опущен вперёд-вниз — стираем поднятый клинок и рисуем
    стальную полосу 2 px от гарды (86,47) вниз-вправо."""
    for y in range(33, 46):
        for x in range(79, 96):
            put(c, x, y, 0)
    for y in range(46, 60):
        for x in range(88, 96):
            put(c, x, y, 0)
    for i in range(11):
        x = 86 + int(round(i * 0.8))
        y = 47 + i
        put(c, x, y, 6 if i % 3 == 0 else 5)
        put(c, x + 1, y, 5)
    return c


def state_rage(base):
    """Чёрная ярость/Рота Смерти: угольная броня (2/3/5), алые линзы, красные
    кресты на наплечниках; замах (клинок вверх, корпус назад), удар (клинок
    вниз, выпад 2 px, алый след 4 px) и возврат."""
    cfg = [
        # (upper_dx, blade, trail)
        (0, "rest", []),
        (-1, "up", []),
        (2, "down", [(88, 35, 10), (91, 39, 9), (93, 43, 9), (92, 47, 8)]),
        (1, "mid", []),
    ]
    frames = []
    for udx, blade, trail in cfg:
        c = copyc(base)
        charcoal(c)
        draw_cross(c, 15, 28, hw=6, hh=7, thick=2)
        draw_cross(c, 62, 28, hw=4, hh=4, thick=2)
        if blade == "up":
            c = shift_block(c, 78, 95, 33, 52, 0, -5)
        elif blade == "down":
            c = blade_down(c)
        elif blade == "mid":
            c = shift_block(c, 78, 95, 33, 52, 0, 3)
        c = shift_rows_x(c, 12, 65, udx)
        for x, y, v in trail:
            if get(c, x, y) == 0:
                put(c, x, y, v)
        frames.append(c)
    return frames


# ------------------------------- критическое ранение

# пробоина на правой половине груди (строка y, колонки x0..x1)
WOUND_ROWS = [
    (34, 44, 48),
    (35, 42, 50),
    (36, 41, 50),
    (37, 41, 50),
    (38, 41, 50),
    (39, 42, 49),
    (40, 42, 48),
    (41, 43, 47),
]


def draw_wound(c, stage=0):
    """Рана: сколотая/снятая пластина на груди — рваный стальной край 5/6,
    тёмная пробоина 2, кровь 7/8/9/10 по стадии; потёк к правому краю."""
    rows = {y: (a, b) for y, a, b in WOUND_ROWS}
    blood = (10, 9, 8, 7)[stage]
    for y, (x0, x1) in rows.items():
        for x in range(x0 - 1, x1 + 2):
            cur = get(c, x, y)
            if cur == 0:
                continue
            inside = rows[y][0] <= x <= rows[y][1]
            if inside:
                if y >= 38:
                    put(c, x, y, blood)
                elif y == 37 and (x % 3 == 0):
                    put(c, x, y, blood)
                else:
                    put(c, x, y, 2)
            elif cur != 2:
                if y <= 35:
                    put(c, x, y, 6 if (x + y) % 2 == 0 else 5)
                elif y >= 40:
                    put(c, x, y, 8)
                else:
                    put(c, x, y, 3 if (x + y) % 2 else 5)
    for x, y, v in ((40, 35, 6), (52, 36, 5), (40, 39, 6)):
        if get(c, x, y) not in (0, 2):
            put(c, x, y, v)
    # потёк крови от пробоины к поясу и к тёмному шву у правой руки
    for x, y, v in ((49, 41, 10), (49, 42, 9), (49, 43, 10), (50, 43, 9),
                    (51, 42, 10), (52, 43, 9), (54, 44, 9)):
        put(c, x, y, v)
    return c


def drop2(c, x, y, top=10, bot=9, wide=2):
    """Капля крови 1-2 px шириной."""
    if wide == 2:
        put(c, x, y, top)
        put(c, x + 1, y, bot)
        put(c, x, y + 1, bot)
        put(c, x + 1, y + 1, 8)
    else:
        put(c, x, y, top)
        put(c, x, y + 1, bot)
    return c


def state_wounded(base):
    """Критическое ранение: рана на груди читается (сколотая пластина,
    пробоина, потёк крови), кровь каплями 2 px падает по тёмному шву справа
    от груди; корпус просел на 2-3 px, голова опущена."""
    cfg = [
        # (slump_dy, head_dx, nod, wound_stage, drops[(x,y,top,bot,wide)])
        (2, 1, 1, 0, [(55, 47, 10, 9, 2), (55, 53, 10, 9, 2)]),
        (2, 1, 1, 1, [(55, 51, 10, 9, 2), (55, 57, 10, 9, 2)]),
        (3, 2, 1, 2, [(55, 56, 10, 9, 2), (55, 62, 9, 8, 2)]),
        (2, 2, 2, 3, [(55, 60, 9, 8, 2), (55, 66, 8, 7, 1)]),
    ]
    frames = []
    for sdy, hdx, ndy, stage, drops in cfg:
        c = copyc(base)
        draw_wound(c, stage)
        shift_rows(c, 12, 65, sdy)
        shift_rows_x(c, 12, 65, hdx)
        c = nod(c, ndy, yoff=sdy)
        for x, y, top, bot, wide in drops:
            drop2(c, x, y, top, bot, wide)
        frames.append(c)
    return frames


BUILDERS = {
    "calm": state_calm,
    "repair": state_repair,
    "pray": state_pray,
    "chalice": state_chalice,
    "thirst": state_thirst,
    "rage": state_rage,
    "wounded": state_wounded,
}

# ------------------------------------------------------------------ подписи (3x5)

FONT = {
    "A": ["010", "101", "111", "101", "101"],
    "B": ["110", "101", "110", "101", "110"],
    "C": ["011", "100", "100", "100", "011"],
    "D": ["110", "101", "101", "101", "110"],
    "E": ["111", "100", "110", "100", "111"],
    "G": ["011", "100", "101", "101", "011"],
    "H": ["101", "101", "111", "101", "101"],
    "I": ["111", "010", "010", "010", "111"],
    "L": ["100", "100", "100", "100", "111"],
    "M": ["101", "111", "111", "101", "101"],
    "N": ["101", "111", "101", "101", "101"],
    "O": ["010", "101", "101", "101", "010"],
    "P": ["111", "101", "111", "100", "100"],
    "R": ["110", "101", "110", "101", "101"],
    "S": ["011", "100", "010", "001", "110"],
    "T": ["111", "010", "010", "010", "010"],
    "U": ["101", "101", "101", "101", "111"],
    "W": ["101", "101", "111", "111", "101"],
    "Y": ["101", "101", "010", "010", "010"],
    " ": ["000", "000", "000", "000", "000"],
    "1": ["010", "110", "010", "010", "111"],
    "2": ["110", "001", "010", "100", "111"],
    "3": ["110", "001", "010", "001", "110"],
    "4": ["101", "101", "111", "001", "001"],
}


def draw_text(px, w, x0, y0, text, col, k):
    x = x0
    for ch in text:
        g = FONT.get(ch, FONT[" "])
        for j, row in enumerate(g):
            for i, bit in enumerate(row):
                if bit == "1":
                    for dy in range(k):
                        for dx in range(k):
                            xx, yy = x + i * k + dx, y0 + j * k + dy
                            if 0 <= xx < w:
                                px[yy * w + xx] = col
        x += 4 * k
    return x


# ------------------------------------------------------------------ вывод

def save_png(path, w, h, px):
    write_png(path, w, h, list(PALETTE), px, transparent=0)


def build_all(src_dir):
    base, _ = r55.build_base(src_dir, "01_scout.png", 100)
    base = bytearray(base)
    frames = {}
    for st in ORDER:
        frames[st] = BUILDERS[st](base)
    return base, frames


def write_outputs(frames):
    fdir = os.path.join(OUT, "frames")
    os.makedirs(fdir, exist_ok=True)
    man = {"task": "T-0065", "pilot": "scout", "size": [W, H], "scale": 3,
           "palette": [list(c) for c in PALETTE], "states": {}}
    for st in ORDER:
        fr = frames[st]
        rec = {"title": TITLES[st], "frames": [], "duration_ms": DUR[st]}
        for i, c in enumerate(fr):
            name = "scout_%s_%d" % (st, i + 1)
            save_png(os.path.join(fdir, name + ".png"), W, H, c)
            w, h, big = upscale(c, 3, 0)
            save_png(os.path.join(fdir, name + "_x3.png"), w, h, big)
            rec["frames"].append("frames/%s.png" % name)
        man["states"][st] = rec
    with open(os.path.join(OUT, "manifest_t0065.json"), "w", encoding="utf-8") as f:
        json.dump(man, f, ensure_ascii=False, indent=1)
        f.write("\n")


def write_gifs(frames):
    from PIL import Image
    pal = []
    for (r, g, b) in PALETTE:
        pal.extend([r, g, b])
    pal += [0] * (256 * 3 - len(pal))
    for st in ORDER:
        imgs = []
        for c in frames[st]:
            w, h, big = upscale(c, 3, 0)   # 0 = чёрный фон GIF
            im = Image.frombytes("P", (w, h), bytes(big))
            im.putpalette(pal)
            imgs.append(im)
        path = os.path.join(OUT, "scout_%s.gif" % st)
        imgs[0].save(path, save_all=True, append_images=imgs[1:],
                     duration=DUR[st], loop=0, disposal=2, optimize=False)


def write_sheet(frames):
    """Лист всех кадров 3x: строки — состояния, столбцы — кадры, слева подпись."""
    k = 3
    cols = 4
    rows = len(ORDER)
    lab_w = 190
    cell_w = W * k + 12
    cell_h = H * k + 12
    w = lab_w + cols * cell_w + 12
    h = rows * cell_h + 12
    px = bytearray([1]) * (w * h)
    for r in range(rows + 1):
        y = r * cell_h + 6
        if y < h:
            for x in range(w):
                px[y * w + x] = 3
    for c in range(cols + 1):
        x = lab_w + c * cell_w + 6
        if x < w:
            for y in range(h):
                px[y * w + x] = 3
    for r, st in enumerate(ORDER):
        y0 = r * cell_h + 12
        draw_text(px, w, 10, y0 + 10, TITLES[st], 13, 2)
        draw_text(px, w, 10, y0 + 30, "%dF" % len(DUR[st]), 14, 1)
        for i, c in enumerate(frames[st]):
            x0 = lab_w + i * cell_w + 12
            for y in range(H):
                for x in range(W):
                    v = c[y * W + x]
                    if v:
                        for dy in range(k):
                            dst = (y0 + y * k + dy) * w + x0 + x * k
                            for dx in range(k):
                                px[dst + dx] = v
            draw_text(px, w, x0 + 4, y0 + H * k - 12, str(i + 1), 14, 1)
    save_png(os.path.join(OUT, "scout_states_sheet.png"), w, h, px)
    return w, h


def rows_equal(a, b, y0, y1):
    for y in range(y0, y1 + 1):
        for x in range(W):
            if a[y * W + x] != b[y * W + x]:
                return False
    return True


def invariants(base, frames):
    """Проверки «ноги не дёргаются» и «состояния различаются» (числа для отчёта)."""
    res = {}
    rep = repair_base(base)
    res["calm_legs_same"] = all(rows_equal(f, base, 43, 111) for f in frames["calm"])
    res["repair_legs_same"] = all(rows_equal(f, rep, 44, 111)
                                  for f in frames["repair"])
    res["rage_legs_same"] = all(rows_equal(f, charcoal(copyc(base)), 66, 111)
                                for f in frames["rage"])
    res["thirst_legs_same"] = all(rows_equal(f, base, 70, 111)
                                  for f in frames["thirst"])
    res["wounded_legs_same"] = all(rows_equal(f, base, 70, 111)
                                   for f in frames["wounded"])
    pb = pray_base(base)
    res["pray_legs_same"] = all(rows_equal(f, pb, 66, 111) for f in frames["pray"])
    res["chalice_legs_same"] = all(rows_equal(f, pb, 66, 111)
                                   for f in frames["chalice"])
    calm = frames["calm"][0]
    res["diff_vs_calm"] = {st: min(diff_px(f, calm) for f in frames[st])
                           for st in ORDER}
    return res


def check(frames, base):
    ok = True
    if diff_px(base, frames["calm"][0]) != 0:
        print("!! calm_1 != base")
        ok = False
    s = set(base)
    print("база: цветов=%d индексы=%s" % (len(s), sorted(s)))
    for st in ORDER:
        fr = frames[st]
        for i, c in enumerate(fr):
            used = set(c)
            if len(used) > 16:
                print("!! %s %d: >16 цветов" % (st, i + 1))
                ok = False
            if 0 not in used:
                print("!! %s %d: нет прозрачного (index 0)" % (st, i + 1))
                ok = False
        print("%-8s кадров=%d длительности=%s отличия=%s" % (
            st, len(fr), DUR[st],
            [diff_px(fr[i], fr[(i + 1) % len(fr)]) for i in range(len(fr))]))
    return ok


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else os.environ.get(
        "WAH_BASE_ROSTER", os.path.join(PROJECT, "visual", "base_roster"))
    base, frames = build_all(src_dir)
    write_outputs(frames)
    write_gifs(frames)
    w, h = write_sheet(frames)
    ok = check(frames, base)
    inv = invariants(base, frames)
    for k, v in inv.items():
        print("  %s: %s" % (k, v))
    print("sheet=%dx%d, ok=%s" % (w, h, ok))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
