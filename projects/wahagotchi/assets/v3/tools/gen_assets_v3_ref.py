#!/usr/bin/env python3
"""T-0053: спрайты v3 «Вахагочи» по референс-листу IX Легиона (visual/ref_v3/).

Производные спрайты 96x112 из референс-листа: 7 рангов x 6 состояний, палитра
16 цветов (как в T-0050), индекс 0 — прозрачный, якорь ног [48,106] (подошвы
на y=110), масштаб только nearest-neighbour (целочисленный сэмпл без
сглаживания).

Пайплайн для каждого ранга:
  1. панель блока из reference_index.csv -> маска фона (сиреневый/кремовый фон
     панели, длинные прямые линии рамок отбрасываются);
  2. заливка от заданной точки (seed) -> связная компонента = одна фигура;
  3. каждый пиксель компоненты квантуется в ближайший цвет палитры v3 (только
     цвета 2..13; индекс 0 — прозрачный);
  4. nearest-neighbour масштаб под целевую высоту ранга (ширина <= MAX_W) и
     посадка подошвами на y=110;
  5. состояние: база `calm` + пиксельные модификации (см. apply_state).

Читает панели референса через Pillow (только чтение), PNG пишет сам (stdlib,
zlib/struct, 4bpp indexed + tRNS), формат идентичен gen_assets_v3.py.

Запуск:
  python assets/v3/tools/gen_assets_v3_ref.py [путь_к_visual/ref_v3]
Результат: assets/v3/sprites/sp_<rank>_<state>.png (42),
           assets/v3/preview_sheet.png (672x672),
           visual/sprite_pilot_tactical.png (576x112).
"""
import csv
import json
import math
import os
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
PROJECT = os.path.dirname(os.path.dirname(V3))

SPRITE_W, SPRITE_H = 96, 112
ANCHOR_Y = 110
MAX_W = 92

RANKS = ["scout", "devastator", "stormtrooper", "tactical",
         "sergeant", "terminator", "sanguinary"]
STATES = ["calm", "repair", "pray", "thirst", "rage", "wounded"]

PALETTE = [
    (0, 0, 0), (10, 31, 13), (22, 26, 32), (52, 60, 72),
    (46, 94, 154), (152, 164, 178), (232, 238, 240), (74, 12, 18),
    (142, 20, 28), (210, 36, 44), (255, 90, 90), (110, 82, 22),
    (200, 154, 52), (255, 224, 122), (0, 255, 65), (0, 122, 44),
]

# Ранг -> блок (id в reference_index.csv), точка-затравка компоненты в
# координатах панели и целевая высота фигуры в спрайте.
RANK_CFG = {
    "scout":        {"block": 2,  "seed": (560, 100), "h": 96},
    "devastator":   {"block": 33, "seed": (155, 90),  "h": 100},
    "stormtrooper": {"block": 34, "seed": (128, 90),  "h": 102},
    "tactical":     {"block": 30, "seed": (103, 95),  "h": 100},
    "sergeant":     {"block": 36, "seed": (45, 100),  "h": 104},
    "terminator":   {"block": 63, "seed": (140, 95),  "h": 104},
    "sanguinary":   {"block": 24, "seed": (67, 100),  "h": 92},
}


# ---------------------------------------------------------------- PNG (stdlib)

def png_chunk(tag, data):
    return (struct.pack(">I", len(data)) + tag + data +
            struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF))


def write_png(path, w, h, palette, pixels, transparent=None):
    """palette: 16 (r,g,b); pixels: bytearray(w*h) индексы 0..15."""
    ihdr = struct.pack(">IIBBBBB", w, h, 4, 3, 0, 0, 0)
    plte = b"".join(bytes(c) for c in palette[:16])
    out = b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"PLTE", plte)
    if transparent is not None:
        out += png_chunk(b"tRNS", bytes([0] + [255] * 15))
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        row = pixels[y * w:(y + 1) * w]
        for x in range(0, w, 2):
            hi = row[x] & 0x0F
            lo = (row[x + 1] & 0x0F) if x + 1 < w else 0
            raw.append((hi << 4) | lo)
    out += png_chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + png_chunk(b"IEND", b"")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(out)


# ---------------------------------------------------------------- референс

def is_bg(c):
    r, g, b = c
    if abs(r - 200) < 22 and abs(g - 191) < 22 and abs(b - 231) < 22:
        return True                       # сиреневый фон ячейки
    if abs(r - 239) < 22 and abs(g - 228) < 22 and abs(b - 176) < 22:
        return True                       # кремовый фон подписи
    return False


def quant(c):
    """RGB референса -> индекс палитры v3 (2..14), детерминированно.

    Референс — пиксель-арт с антиалиасингом: сначала оттенки серого сводятся к
    обводке (2)/стали (5)/белому (6), зелёные линзы — к зелёному (14/15),
    остальные цвета — к ближайшему цвету палитры 2..13.
    """
    r, g, b = c
    mx = max(r, g, b)
    mn = min(r, g, b)
    if mx < 45:
        return 2                          # чёрная обводка
    if mx - mn < 20:                      # серый
        v = (r + g + b) // 3
        if v < 50:
            return 2
        if v < 110:
            return 3
        if v < 205:
            return 5
        return 6
    if g > r + 30 and g > b + 20:         # зелёный (линзы/свечение)
        return 14 if g > 150 else 15
    if r > g + 30 and r > b + 30:         # красное/кровь (тёмные оттенки — 7..10)
        cand = (7, 8, 9, 10)
    else:
        cand = tuple(range(2, 14))
    best, bd = cand[0], 1 << 30
    for i in cand:
        pr, pg, pb = PALETTE[i]
        d = (r - pr) ** 2 + (g - pg) ** 2 + (b - pb) ** 2
        if d < bd:
            bd, best = d, i
    return best


def clean_figure(fig, fw, fh):
    """Медианный фильтр 3x3 по квантованной фигуре: убирает одиночные
    антиалиасинговые пиксели, плоские области не трогает."""
    out = bytearray(fig)
    for y in range(1, fh - 1):
        for x in range(1, fw - 1):
            cnt = {}
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    v = fig[(y + dy) * fw + (x + dx)]
                    if v:
                        cnt[v] = cnt.get(v, 0) + 1
            if cnt:
                v, n = max(cnt.items(), key=lambda kv: kv[1])
                if n >= 6 and v != fig[y * fw + x]:
                    out[y * fw + x] = v
    return out


def load_index(ref_dir):
    rows = {}
    with open(os.path.join(ref_dir, "reference_index.csv"), encoding="utf-8") as f:
        for row in csv.DictReader(f):
            rows[int(row["id"])] = row
    return rows


def extract_figure(ref_dir, index, block, seed):
    """Панель блока -> маска фона -> компонента от seed -> квантованная фигура."""
    from PIL import Image
    rel = index[block]["crop"].replace("/", os.sep)
    im = Image.open(os.path.join(ref_dir, rel)).convert("RGB")
    w, h = im.size
    px = im.load()
    mask = [[not is_bg(px[x, y]) for x in range(w)] for y in range(h)]
    # длинные одноцветные прямые (рамки ячеек/линейки) — фон
    for y in range(h):
        x = 0
        while x < w:
            c = px[x, y]
            x2 = x
            while x2 < w and px[x2, y] == c:
                x2 += 1
            if x2 - x >= 40:
                for xx in range(x, x2):
                    mask[y][xx] = False
            x = x2
    for x in range(w):
        y = 0
        while y < h:
            c = px[x, y]
            y2 = y
            while y2 < h and px[x, y2] == c:
                y2 += 1
            if y2 - y >= 40:
                for yy in range(y, y2):
                    mask[yy][x] = False
            y = y2
    sx, sy = seed
    if not (0 <= sx < w and 0 <= sy < h and mask[sy][sx]):
        best = None
        for y in range(h):
            for x in range(w):
                if mask[y][x] and (best is None or
                                   (x - sx) ** 2 + (y - sy) ** 2 <
                                   (best[0] - sx) ** 2 + (best[1] - sy) ** 2):
                    best = (x, y)
        if best is None:
            raise RuntimeError("блок %d: маска пуста" % block)
        sx, sy = best
    stack = [(sx, sy)]
    seen = {(sx, sy)}
    comp = []
    while stack:
        cx, cy = stack.pop()
        comp.append((cx, cy))
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            nx, ny = cx + dx, cy + dy
            if 0 <= nx < w and 0 <= ny < h and mask[ny][nx] and (nx, ny) not in seen:
                seen.add((nx, ny))
                stack.append((nx, ny))
    xs = [p[0] for p in comp]
    ys = [p[1] for p in comp]
    x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
    # отсечь тонкие хвосты (1-2 px), прилипшие к фигуре рамки/линейки:
    # два шага эрозии по 4-соседям, bbox ядра -> обрезка исходной компоненты
    core = set(comp)
    for _ in range(2):
        nxt = set()
        for (x, y) in core:
            n = sum(1 for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))
                    if (x + dx, y + dy) in core)
            if n >= 3:
                nxt.add((x, y))
        if not nxt:
            break
        core = nxt
    if core:
        cx0 = min(p[0] for p in core)
        cx1 = max(p[0] for p in core)
        cy0 = min(p[1] for p in core)
        cy1 = max(p[1] for p in core)
        comp = [p for p in comp if cx0 <= p[0] <= cx1 and cy0 <= p[1] <= cy1]
        x0, x1, y0, y1 = cx0, cx1, cy0, cy1
    fw, fh = x1 - x0 + 1, y1 - y0 + 1
    fig = bytearray(fw * fh)
    for x, y in comp:
        fig[(y - y0) * fw + (x - x0)] = quant(px[x, y])
    return clean_figure(fig, fw, fh), fw, fh, len(comp)


# ---------------------------------------------------------------- спрайт

def new_canvas():
    return bytearray(SPRITE_W * SPRITE_H)


def get(c, x, y):
    if 0 <= x < SPRITE_W and 0 <= y < SPRITE_H:
        return c[y * SPRITE_W + x]
    return 0


def put(c, x, y, v):
    if 0 <= x < SPRITE_W and 0 <= y < SPRITE_H:
        c[y * SPRITE_W + x] = v


def paint(c, x, y, v, only_opaque=False):
    if 0 <= x < SPRITE_W and 0 <= y < SPRITE_H:
        if only_opaque and c[y * SPRITE_W + x] == 0:
            return
        c[y * SPRITE_W + x] = v


def bbox(c):
    xs0, ys0, xs1, ys1 = SPRITE_W, SPRITE_H, -1, -1
    for y in range(SPRITE_H):
        for x in range(SPRITE_W):
            if c[y * SPRITE_W + x]:
                if x < xs0: xs0 = x
                if x > xs1: xs1 = x
                if y < ys0: ys0 = y
                if y > ys1: ys1 = y
    if xs1 < 0:
        raise RuntimeError("пустой спрайт")
    return xs0, ys0, xs1, ys1


def place(fig, fw, fh, target_h):
    """Nearest-neighbour: целочисленный сэмпл, вписано в MAX_W, подошвы на ANCHOR_Y."""
    s = min(float(target_h) / fh, float(MAX_W) / fw)
    ow = max(1, int(round(fw * s)))
    oh = max(1, int(round(fh * s)))
    if ow > MAX_W:
        ow = MAX_W
    ox = (SPRITE_W - ow) // 2
    oy = ANCHOR_Y + 1 - oh
    c = new_canvas()
    for dy in range(oh):
        sy = dy * fh // oh
        for dx in range(ow):
            sx = dx * fw // ow
            v = fig[sy * fw + sx]
            if v:
                put(c, ox + dx, oy + dy, v)
    return c


# ---------------------------------------------------------------- пиксельные добавки

def kneel(c, drop):
    """Опустить корпус на drop px (колено): верх съезжает вниз поверх
    укороченных ног, верхние drop строк ног стираются, подошвы на месте."""
    x0, y0, x1, y1 = bbox(c)
    H = y1 - y0 + 1
    cut = y0 + int(H * 0.62)
    top = [(x, y, get(c, x, y)) for y in range(y0, cut + 1) for x in range(SPRITE_W)]
    for x, y, _ in top:
        put(c, x, y, 0)
    for y in range(cut + 1, min(y1, cut + drop) + 1):
        for x in range(SPRITE_W):
            put(c, x, y, 0)
    for x, y, v in top:
        if v:
            put(c, x, y + drop, v)
    return c


def shift_top(c, dx, dy, frac):
    """Сгорбить: верхние frac высоты сдвинуть на (dx, dy)."""
    x0, y0, x1, y1 = bbox(c)
    ys = y0 + int((y1 - y0) * frac)
    part = [(x, y, get(c, x, y)) for y in range(y0, ys + 1) for x in range(SPRITE_W)]
    for x, y, _ in part:
        put(c, x, y, 0)
    for x, y, v in part:
        if v:
            put(c, x + dx, y + dy, v)
    return c


def draw_cross(c, cx, cy, r, col, tip):
    for d in range(-r, r + 1):
        for sx, sy in ((d, d), (d, -d)):
            x, y = cx + sx, cy + sy
            if get(c, x, y):
                put(c, x, y, tip if abs(d) == r else col)


def draw_drop(c, cx, top, size, col, hi):
    for i in range(size):
        half = 1 if i < size // 2 else 2
        y = top + i
        for dx in range(-half, half + 1):
            put(c, cx + dx, y, col)
    put(c, cx, top + size - 2, hi)
    put(c, cx - 1, top + size - 1, hi)


def draw_spark(c, cx, cy, col, hi):
    put(c, cx, cy, hi)
    for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        put(c, cx + dx, cy + dy, col)
    for dx, dy in ((3, 0), (-3, 0), (0, 3), (0, -3)):
        put(c, cx + dx, cy + dy, col)


def draw_halo(c, cx, cy, rx, ry):
    """Золотой нимб (кольцо) и тонкий луч вверх."""
    for a in range(0, 360, 4):
        rad = a * math.pi / 180.0
        x = cx + int(round(rx * math.cos(rad)))
        y = cy + int(round(ry * math.sin(rad)))
        if 1 <= x < SPRITE_W - 1 and 1 <= y < SPRITE_H - 1:
            put(c, x, y, 13 if (a // 4) % 3 else 12)
    for y in range(1, max(2, cy - ry)):
        put(c, cx, y, 12)
        put(c, cx + 1, y, 13 if y % 4 else 12)


def outline_aura(c, col, col2, density=3):
    add = []
    for y in range(1, SPRITE_H - 1):
        for x in range(1, SPRITE_W - 1):
            if c[y * SPRITE_W + x]:
                continue
            near = (get(c, x + 1, y) or get(c, x - 1, y) or
                    get(c, x, y + 1) or get(c, x, y - 1))
            if near and ((x * 7 + y * 5) % density) == 0:
                add.append((x, y, col2 if ((x + y) % 5) == 0 else col))
    for x, y, v in add:
        put(c, x, y, v)


def recolor(c, mapping):
    for i in range(len(c)):
        v = c[i]
        if v in mapping:
            c[i] = mapping[v]


def recolor_eyes(c, col):
    """Синие линзы шлема (индекс 4) в верхней части -> col; иначе якорная точка."""
    x0, y0, x1, y1 = bbox(c)
    H = y1 - y0 + 1
    W = x1 - x0 + 1
    n = 0
    for y in range(y0, y0 + max(1, int(H * 0.34))):
        for x in range(x0 + int(W * 0.28), x1 - int(W * 0.28) + 1):
            if get(c, x, y) in (4, 14):
                put(c, x, y, col)
                n += 1
    if n == 0:
        cx = (x0 + x1) // 2
        ey = y0 + max(2, int(H * 0.16))
        for dx in (-4, -3, 3, 4):
            if get(c, cx + dx, ey) or get(c, cx + dx, ey + 1):
                put(c, cx + dx, ey, col)


# ---------------------------------------------------------------- состояния

def apply_state(c, rank, state):
    if state == "calm":
        return c

    x0, y0, x1, y1 = bbox(c)
    W, H = x1 - x0 + 1, y1 - y0 + 1
    cx = (x0 + x1) // 2

    if state == "repair":
        # снятая пластина на наплечнике: открытый механизм (тёмно-красный
        # корпус, стальные рёбра/обод, золотые заклёпки), искры и ключ
        ax0, ax1 = x0 + int(W * 0.03), x0 + int(W * 0.29)
        ay0, ay1 = y0 + int(H * 0.07), y0 + int(H * 0.28)
        for y in range(ay0, ay1 + 1):
            for x in range(ax0, ax1 + 1):
                if get(c, x, y):
                    v = 7
                    if x == ax0 or x == ax1:
                        v = 5
                    elif (y - ay0) % 3 == 0:
                        v = 3
                    put(c, x, y, v)
        for x in (ax0 + 2, ax1 - 2):
            for y in (ay0 + 1, ay1 - 1):
                put(c, x, y, 12)
        draw_spark(c, ax1 + 2, ay0 - 2, 12, 13)
        draw_spark(c, x1 - 5, y0 + int(H * 0.20), 13, 6)
        draw_spark(c, ax1 + 1, ay1 + 2, 12, 13)
        # гаечный ключ у бедра (сталь, вертикально, 2 px)
        wx, wy = x1 - 7, y0 + int(H * 0.42)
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

    if state == "pray":
        kneel(c, 16)
        x0, y0, x1, y1 = bbox(c)
        cx = (x0 + x1) // 2
        draw_halo(c, cx, max(9, y0 - 6), 12, 4)
        # золотая печать-капля на груди
        cy = y0 + int((y1 - y0) * 0.30)
        put(c, cx, cy, 13)
        put(c, cx - 1, cy + 1, 12)
        put(c, cx, cy + 1, 13)
        put(c, cx + 1, cy + 1, 12)
        # меч, воткнутый в землю, у правого колена
        sx = x1 - 3
        sy0 = y0 + int((y1 - y0) * 0.42)
        for y in range(sy0, y1 + 1):
            put(c, sx, y, 5)
            put(c, sx + 1, y, 6 if (y % 3) else 5)
        for ddx in range(-3, 4):
            put(c, sx + ddx, sy0, 12)
        put(c, sx, sy0 - 1, 12)
        put(c, sx + 1, sy0 - 1, 12)
        put(c, sx, sy0 - 2, 13)
        put(c, sx + 1, sy0 - 2, 13)
        return c

    if state == "thirst":
        shift_top(c, max(0, min(3, 94 - x1)), 5, 0.55)
        recolor_eyes(c, 10)
        x0, y0, x1, y1 = bbox(c)
        W, H = x1 - x0 + 1, y1 - y0 + 1
        cx = (x0 + x1) // 2
        # алые линзы (2 px в высоту)
        ey = y0 + max(2, int(H * 0.17))
        for dx in (-5, -4, 4, 5):
            for yy in (ey, ey + 1):
                if get(c, cx + dx, yy):
                    put(c, cx + dx, yy, 10)
        draw_drop(c, x1 - 4, y0 + int(H * 0.18), 7, 9, 10)
        draw_drop(c, cx - 7, y0 + int(H * 0.42), 6, 9, 10)
        draw_drop(c, cx + 9, y0 + int(H * 0.58), 5, 9, 10)
        outline_aura(c, 9, 10, density=3)
        return c

    if state == "rage":
        # Чёрная броня Роты Смерти: красный -> чёрный/сталь, белое -> сталь
        recolor(c, {9: 3, 8: 2, 7: 2, 10: 5, 6: 5, 5: 3, 3: 2, 4: 9, 14: 9})
        x0, y0, x1, y1 = bbox(c)
        W, H = x1 - x0 + 1, y1 - y0 + 1
        cx = (x0 + x1) // 2
        draw_cross(c, x0 + int(W * 0.17), y0 + int(H * 0.17), 5, 9, 10)
        draw_cross(c, x1 - int(W * 0.17), y0 + int(H * 0.17), 5, 9, 10)
        ey = y0 + max(2, int(H * 0.15))
        for dx in (-4, -3, 3, 4):
            if get(c, cx + dx, ey) or get(c, cx + dx, ey - 1) or get(c, cx + dx, ey + 1):
                put(c, cx + dx, ey, 10)
        outline_aura(c, 9, 10, density=4)
        draw_cross(c, x0 + int(W * 0.17), y0 + int(H * 0.17), 4, 9, 10)
        draw_cross(c, x1 - int(W * 0.17), y0 + int(H * 0.17), 4, 9, 10)
        return c

    if state == "wounded":
        kneel(c, 16)
        x0, y0, x1, y1 = bbox(c)
        shift_top(c, max(0, min(2, 94 - x1)), 2, 0.55)
        x0, y0, x1, y1 = bbox(c)
        W, H = x1 - x0 + 1, y1 - y0 + 1
        cx = (x0 + x1) // 2
        draw_drop(c, cx - 5, y0 + int(H * 0.30), 7, 9, 10)
        draw_drop(c, cx + 7, y0 + int(H * 0.46), 6, 8, 9)
        draw_drop(c, cx - 11, y0 + int(H * 0.58), 5, 9, 10)
        draw_drop(c, cx + 12, y1 - 12, 5, 7, 9)
        for i, (dx, dy) in enumerate(((-6, 12), (4, 18), (9, 10), (-2, 25), (12, 22), (-9, 30), (3, 32))):
            x, y = cx + dx, y0 + dy
            if get(c, x, y):
                put(c, x, y, 5 if i % 2 else 3)
                put(c, x + 1, y, 3 if i % 2 else 5)
        draw_spark(c, x1 - 6, y1 - 4, 12, 13)
        draw_spark(c, x0 + 4, y1 - 7, 13, 6)
        return c

    raise ValueError("неизвестное состояние %s" % state)


# ---------------------------------------------------------------- сборка

def build_sprites(ref_dir):
    index = load_index(ref_dir)
    out = {}
    meta = {}
    for rank in RANKS:
        cfg = RANK_CFG[rank]
        fig, fw, fh, npix = extract_figure(ref_dir, index, cfg["block"], cfg["seed"])
        base = place(fig, fw, fh, cfg["h"])
        bx0, by0, bx1, by1 = bbox(base)
        meta[rank] = {"block": cfg["block"], "label": index[cfg["block"]]["label"],
                      "fig": "%dx%d" % (fw, fh), "pix": npix,
                      "sprite_box": "%dx%d" % (bx1 - bx0 + 1, by1 - by0 + 1)}
        print("%-13s блок %-2d %-45s фигура %dx%d -> %dx%d" % (
            rank, cfg["block"], index[cfg["block"]]["label"][:45], fw, fh,
            bx1 - bx0 + 1, by1 - by0 + 1))
        for state in STATES:
            c = bytearray(base)
            apply_state(c, rank, state)
            out[(rank, state)] = c
    return out, meta


def make_preview_sheet(sprites):
    cols, rows = len(RANKS), len(STATES)
    w, h = SPRITE_W * cols, SPRITE_H * rows
    px = bytearray([1]) * (w * h)
    for ri, rank in enumerate(RANKS):
        for si, state in enumerate(STATES):
            sp = sprites[(rank, state)]
            ox, oy = ri * SPRITE_W, si * SPRITE_H
            for y in range(SPRITE_H):
                src = y * SPRITE_W
                dst = (oy + y) * w + ox
                for x in range(SPRITE_W):
                    v = sp[src + x]
                    if v != 0:
                        px[dst + x] = v
    return w, h, px


def make_pilot_tactical(sprites):
    w, h = SPRITE_W * len(STATES), SPRITE_H
    px = bytearray([1]) * (w * h)
    for si, state in enumerate(STATES):
        sp = sprites[("tactical", state)]
        ox = si * SPRITE_W
        for y in range(SPRITE_H):
            for x in range(SPRITE_W):
                v = sp[y * SPRITE_W + x]
                if v != 0:
                    px[y * w + ox + x] = v
    return w, h, px


def main():
    ref_dir = sys.argv[1] if len(sys.argv) > 1 else os.environ.get(
        "WAH_REF_V3", os.path.join(PROJECT, "visual", "ref_v3"))
    if not os.path.isdir(ref_dir):
        print("нет каталога референса: %s" % ref_dir, file=sys.stderr)
        return 1
    sprites, meta = build_sprites(ref_dir)
    for rank in RANKS:
        for state in STATES:
            write_png(os.path.join(V3, "sprites", "sp_%s_%s.png" % (rank, state)),
                      SPRITE_W, SPRITE_H, PALETTE, sprites[(rank, state)],
                      transparent=0)
    w, h, px = make_preview_sheet(sprites)
    write_png(os.path.join(V3, "preview_sheet.png"), w, h, PALETTE, px)
    w, h, px = make_pilot_tactical(sprites)
    write_png(os.path.join(PROJECT, "visual", "sprite_pilot_tactical.png"), w, h, PALETTE, px)
    # манифест: палитра/якорь/размеры не меняются, только пометка задачи
    mpath = os.path.join(V3, "manifest_v3.json")
    if os.path.isfile(mpath):
        with open(mpath, encoding="utf-8") as f:
            man = json.load(f)
        man["task"] = "T-0053"
        man["reference"] = "visual/ref_v3 (reference_index.csv)"
        man["generator"] = "assets/v3/tools/gen_assets_v3_ref.py"
        with open(mpath, "w", encoding="utf-8") as f:
            json.dump(man, f, ensure_ascii=False, indent=1)
            f.write("\n")
    print("sprites=%d preview=%dx%d pilot=%dx%d" % (len(sprites), SPRITE_W * 7,
                                                    SPRITE_H * 6, w, h))
    for r in RANKS:
        print("  %-13s %s" % (r, meta[r]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
