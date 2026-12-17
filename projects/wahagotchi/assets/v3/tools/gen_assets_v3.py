#!/usr/bin/env python3
"""T-0050: генератор ассетов v3 «Вахагочи» (только stdlib, детерминированно).

Пишет индексированные PNG 4bpp (палитра 16 цветов, индекс 0 — прозрачный):
  assets/v3/sprites/sp_<rank>_<state>.png   96x112, 7 рангов x 6 состояний
  assets/v3/icons/ic_<name>.png             16x16, иконки строк итогов и страниц
  assets/v3/emblem/emblem_ba_64.png         64x64, эмблема (крылатая капля)
  assets/v3/emblem/emblem_ba_96.png         96x96, эмблема (крылатая капля)
  assets/v3/preview_sheet.png               672x672, сетка спрайтов (для README)
  assets/v3/preview_icons.png               768x32, иконки x2 (для README)

Вся графика своя, процедурная: фигуры задаются в безразмерной сетке и
растеризуются по покрытию пикселя (без сглаживания). Якорь спрайта — ноги
(48, 106) в системе 96x112.
"""
import json
import math
import os
import struct
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)

SPRITE_W, SPRITE_H = 96, 112
ICON_SIZE = 16
EMBLEM_SIZES = (64, 96)

RANKS = ["scout", "devastator", "stormtrooper", "tactical",
         "sergeant", "terminator", "sanguinary"]
STATES = ["calm", "repair", "pray", "thirst", "rage", "wounded"]
ICONS = ["skull", "heart", "shield", "drop", "flame", "star", "coin", "relic",
         "clock", "mark", "missed", "damage", "order", "sleep", "lock",
         "trophy", "memorial", "page_bridge", "page_sortie", "page_ritual",
         "page_dossier", "page_reliquary", "page_chronicle", "page_cogitator"]

# Палитра v3: 16 цветов, индекс 0 — прозрачный.
# Зелёный фосфорный когитатор (#00FF41/#0A1F0D), акценты: кровь, золото, сталь, синий.
PALETTE = [
    (0, 0, 0),          # 0  прозрачный
    (10, 31, 13),       # 1  #0A1F0D тёмный контур/фон
    (22, 26, 32),       # 2  #161A20 почти чёрный (тень стали, броня Ярости тень)
    (52, 60, 72),       # 3  #343C48 сталь тёмная (броня Ярости)
    (46, 94, 154),      # 4  #2E5E9A синий акцент (силовое поле/ауспекс)
    (152, 164, 178),    # 5  #98A4B2 сталь светлая
    (232, 238, 240),    # 6  #E8EEF0 белый/кость/крылья
    (74, 12, 18),       # 7  #4A0C12 кровь/броня тень
    (142, 20, 28),      # 8  #8E141C кровь/броня
    (210, 36, 44),      # 9  #D2242C кровь/броня свет
    (255, 90, 90),      # 10 #FF5A5A алый горячий (глаза, аура, кровь-блик)
    (110, 82, 22),      # 11 #6E5216 золото тень
    (200, 154, 52),     # 12 #C89A34 золото
    (255, 224, 122),    # 13 #FFE07A золото свет
    (0, 255, 65),       # 14 #00FF41 зелёный фосфор (глаза покоя, UI, свечение)
    (0, 122, 44),       # 15 #007A2C зелёный тёмный (броня Скаута)
]


# ---------------------------------------------------------------- PNG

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


# ---------------------------------------------------------------- холст

class Canvas:
    """Растровый холст: рисуем в безразмерной сетке dw x dh, пишем в w x h."""

    def __init__(self, w, h, dw, dh):
        self.w, self.h = w, h
        self.sx = w / float(dw)
        self.sy = h / float(dh)
        self.px = bytearray(w * h)
        self.dxs = [(x + 0.5) / self.sx for x in range(w)]
        self.dys = [(y + 0.5) / self.sy for y in range(h)]

    def fill(self, pred, col):
        w, px, dxs = self.w, self.px, self.dxs
        for y in range(self.h):
            row = y * w
            dy = self.dys[y]
            for x in range(w):
                if pred(dxs[x], dy):
                    px[row + x] = col


# ---------------------------------------------------------------- фигуры

def p_rect(x0, y0, x1, y1):
    return lambda x, y: x0 <= x <= x1 and y0 <= y <= y1


def p_ell(cx, cy, rx, ry, rot=0.0):
    ca, sa = math.cos(rot), math.sin(rot)
    irx, iry = 1.0 / max(rx, 1e-6), 1.0 / max(ry, 1e-6)

    def f(x, y):
        dx, dy = x - cx, y - cy
        u = (dx * ca + dy * sa) * irx
        v = (-dx * sa + dy * ca) * iry
        return u * u + v * v <= 1.0
    return f


def p_cap(x0, y0, x1, y1, r):
    dx, dy = x1 - x0, y1 - y0
    l2 = dx * dx + dy * dy
    rr = r * r

    def f(x, y):
        px_, py_ = x - x0, y - y0
        if l2 <= 1e-12:
            return px_ * px_ + py_ * py_ <= rr
        t = (px_ * dx + py_ * dy) / l2
        if t < 0.0:
            t = 0.0
        elif t > 1.0:
            t = 1.0
        qx, qy = px_ - t * dx, py_ - t * dy
        return qx * qx + qy * qy <= rr
    return f


def p_poly(pts):
    n = len(pts)

    def f(x, y):
        inside = False
        j = n - 1
        for i in range(n):
            xi, yi = pts[i]
            xj, yj = pts[j]
            if (yi > y) != (yj > y):
                if x < (xj - xi) * (y - yi) / (yj - yi) + xi:
                    inside = not inside
            j = i
        return inside
    return f


def p_drop(cx, cy, r, tip):
    rr = r * r

    def f(x, y):
        if y >= cy:
            return (x - cx) ** 2 + (y - cy) ** 2 <= rr
        t = (y - (cy - tip)) / tip
        if t <= 0.0:
            return False
        hw = r * (t ** 0.62)
        return abs(x - cx) <= hw
    return f


def rect(c, x0, y0, x1, y1, col, oc=None, o=0.0):
    if oc is not None and o > 0.0:
        c.fill(p_rect(x0 - o, y0 - o, x1 + o, y1 + o), oc)
    c.fill(p_rect(x0, y0, x1, y1), col)


def ell(c, cx, cy, rx, ry, col, rot=0.0, oc=None, o=1.0):
    if oc is not None:
        c.fill(p_ell(cx, cy, rx + o, ry + o, rot), oc)
    c.fill(p_ell(cx, cy, rx, ry, rot), col)


def cap(c, x0, y0, x1, y1, r, col, oc=None, o=1.0):
    if oc is not None:
        c.fill(p_cap(x0, y0, x1, y1, r + o), oc)
    c.fill(p_cap(x0, y0, x1, y1, r), col)


def drop(c, cx, cy, r, tip, col, oc=None, o=1.0):
    if oc is not None:
        c.fill(p_drop(cx, cy, r + o, tip + o * 1.2), oc)
    c.fill(p_drop(cx, cy, r, tip), col)


def blade(c, pts, col, oc=None, grow=1.15):
    if oc is not None:
        cxm = sum(p[0] for p in pts) / len(pts)
        cym = sum(p[1] for p in pts) / len(pts)
        c.fill(p_poly([(cxm + (x - cxm) * grow, cym + (y - cym) * grow) for x, y in pts]), oc)
    c.fill(p_poly(pts), col)


# ---------------------------------------------------------------- роли цветов

def roles(rank, state):
    R = dict(OL=1, A=8, ASH=7, AHI=9, TRIM=12, TSH=11, THI=13,
             STEEL=5, SSH=3, SHI=6, EYE=14, BONE=6,
             BLOOD=9, BLOODH=10, BLOODS=7,
             WING=6, WINGSH=5, WINGH=6, GOLD=12, GOLDS=11, GOLDH=13,
             BLACK=2, BLUE=4, GREEN=15, GREENH=14,
             HELM=8, HELM_H=9, HELM_SH=7)
    if rank == "scout":
        R.update(A=15, ASH=1, AHI=14, HELM=15, HELM_H=14, HELM_SH=1)
    elif rank == "sergeant":
        R.update(HELM=9, HELM_H=10, HELM_SH=7)
    elif rank == "sanguinary":
        R.update(A=12, ASH=11, AHI=13, TRIM=8, TSH=7, THI=9,
                 HELM=12, HELM_H=13, HELM_SH=11, EYE=10)
    if state == "rage":
        R.update(A=2, ASH=1, AHI=3, HELM=2, HELM_H=3, HELM_SH=1,
                 TRIM=9, TSH=7, THI=10, EYE=10,
                 WING=3, WINGSH=2, WINGH=5, BLOOD=10, BLOODH=10, BLOODS=7)
    elif state == "thirst":
        R.update(EYE=10)
    return R


def pauldron_centers(rank):
    if rank == "scout":
        return [(29, 49), (67, 49)], 0.65
    if rank == "terminator":
        return [(19, 47), (77, 47)], 1.25
    return [(25, 47), (71, 47)], 1.0


# ---------------------------------------------------------------- крылья

def feather(c, cx, cy, a, L, wdt, col, shade, light, OL, os_=1.0):
    ell(c, cx, cy, L * 0.5, wdt, col, rot=a, oc=OL, o=1.15 * os_)
    perp = (math.sin(a), -math.cos(a))
    if perp[1] < 0:
        perp = (-perp[0], -perp[1])
    ell(c, cx + perp[0] * wdt * 0.28, cy + perp[1] * wdt * 0.28,
        L * 0.40, wdt * 0.30, shade, rot=a)
    ell(c, cx - perp[0] * wdt * 0.28, cy - perp[1] * wdt * 0.28,
        L * 0.34, wdt * 0.20, light, rot=a)


def draw_wing(c, side, R, base=(3.0, 46.0), span=38.0, up0=8.0, up_step=11.0,
              width=6.0, outline=None):
    OL = outline if outline is not None else R["OL"]
    for k in range(4, -1, -1):
        t = math.radians(up0 + k * up_step)
        a = (math.pi + t) if side < 0 else (2.0 * math.pi - t)
        bx = 48.0 + side * (base[0] + k * 1.2)
        by = base[1] + k * 1.6
        L = span - k * 4.0
        wdt = width - k * 0.35
        cx0 = bx + math.cos(a) * L * 0.46
        cy0 = by + math.sin(a) * L * 0.46
        feather(c, cx0, cy0, a, L, wdt, R["WING"], R["WINGSH"], R["WINGH"], OL)


# ---------------------------------------------------------------- справка по рангам

def is_heavy(rank):
    return rank == "terminator"


# ---------------------------------------------------------------- слои фигуры

def draw_rage_aura(c, R):
    cx, cy = 48.0, 52.0
    for ang_deg in (138, 162, 186, 210, 234, -54, -30, -6, 18, 42):
        a = math.radians(ang_deg)
        ab = 0.09
        r0, r1 = 29.0, 46.0
        pts = [(cx + r0 * math.cos(a - ab), cy + r0 * math.sin(a - ab)),
               (cx + r1 * math.cos(a), cy + r1 * math.sin(a)),
               (cx + r0 * math.cos(a + ab), cy + r0 * math.sin(a + ab))]
        blade(c, pts, R["BLOODH"], oc=R["OL"], grow=1.16)


def draw_back(c, rank, R):
    OL = R["OL"]
    if rank == "terminator":
        rect(c, 25, 26, 71, 45, R["SSH"], oc=OL)
        rect(c, 28, 31, 68, 34, R["STEEL"])
        for vx in (29, 57):
            rect(c, vx, 19, vx + 11, 29, R["SSH"], oc=OL)
            rect(c, vx + 2, 21, vx + 9, 22.5, R["STEEL"])
            rect(c, vx + 2, 24, vx + 9, 25.0, R["STEEL"])
    elif rank == "devastator":
        rect(c, 29, 27, 67, 46, R["SSH"], oc=OL)
        rect(c, 31, 29, 65, 31.5, R["STEEL"])
        for px_, py_ in ((33, 33), (53, 33)):
            rect(c, px_, py_, px_ + 12, py_ + 10, R["STEEL"], oc=OL)
            rect(c, px_ + 1.5, py_ + 1.5, px_ + 10.5, py_ + 4, R["SHI"])
            rect(c, px_ + 2, py_ + 6.5, px_ + 10, py_ + 8, R["SSH"])
        rect(c, 30, 26, 34, 32, R["TSH"], oc=OL)
        rect(c, 62, 26, 66, 32, R["TSH"], oc=OL)
    elif rank == "stormtrooper":
        rect(c, 38, 29, 58, 45, R["SSH"], oc=OL)
        rect(c, 40, 31, 56, 32.5, R["STEEL"])
        rect(c, 42, 36, 54, 42, R["STEEL"], oc=OL)
        rect(c, 44, 38, 52, 39.4, R["SSH"])
        for pcx in (21.0, 75.0):
            ell(c, pcx, 42, 7.0, 11.0, R["SSH"], oc=OL)
            ell(c, pcx, 41, 5.0, 8.0, R["TRIM"], oc=OL)
            ell(c, pcx, 41, 3.4, 6.2, R["SSH"])
            ell(c, pcx, 41, 1.8, 3.6, R["GOLDH"])
            rect(c, pcx - 4.2, 52, pcx + 4.2, 58, R["SSH"], oc=OL)
            rect(c, pcx - 2.2, 55, pcx + 2.2, 58, R["OL"])
        blade(c, [(15, 33), (4, 14), (10, 12), (24, 28)], R["TRIM"], oc=OL)
        blade(c, [(81, 33), (92, 14), (86, 12), (72, 28)], R["TRIM"], oc=OL)
        blade(c, [(17, 30), (8, 17), (11, 16), (22, 27)], R["GOLDH"])
        blade(c, [(79, 30), (88, 17), (85, 16), (74, 27)], R["GOLDH"])
    elif rank == "sanguinary":
        rect(c, 38, 32, 58, 44, R["SSH"], oc=OL)
        draw_wing(c, -1, R)
        draw_wing(c, 1, R)
        cap(c, 40, 11, 46, 15, 1.6, R["WING"], oc=OL)
        cap(c, 56, 11, 50, 15, 1.6, R["WING"], oc=OL)
    elif rank != "scout":
        rect(c, 38, 30, 58, 44, R["SSH"], oc=OL)
        rect(c, 39.5, 31, 56.5, 32.5, R["STEEL"])
        for vx in (40, 51):
            rect(c, vx, 27, vx + 5, 32, R["SSH"], oc=OL)
            rect(c, vx + 1.2, 28, vx + 3.8, 29.2, R["STEEL"])
        rect(c, 43, 36, 53, 41, R["STEEL"], oc=OL)
        rect(c, 45, 38, 51, 39.2, R["TSH"])


def draw_legs(c, rank, R):
    OL = R["OL"]
    if rank == "scout":
        centers = (40.0, 56.0)
        th = 5.0
        top, knee_y = 70.0, 88.0
        shin_w = 4.6
        boot_w = (5.8, 6.2)
        boot_y = (99.0, 106.0)
    elif rank == "terminator":
        centers = (35.5, 60.5)
        th = 8.6
        top, knee_y = 72.0, 92.0
        shin_w = 8.0
        boot_w = (10.0, 10.6)
        boot_y = (99.0, 107.5)
    else:
        centers = (39.5, 56.5)
        th = 5.6
        top, knee_y = 68.0, 87.5
        shin_w = 5.0
        boot_w = (6.4, 6.8)
        boot_y = (99.0, 106.5)
    for i, cx in enumerate(centers):
        rect(c, cx - th, top, cx + th, knee_y + 1.0, R["A"], oc=OL)
        rect(c, cx - th + 0.4, top + 0.4, cx - th + 2.6, knee_y, R["ASH"])
        rect(c, cx + th - 3.2, top + 5, cx + th - 1.0, knee_y - 4, R["AHI"])
        ell(c, cx, knee_y, shin_w + 0.4, 4.6, R["AHI"], oc=OL)
        rect(c, cx - shin_w + 0.6, knee_y + 3.2, cx + shin_w - 0.6, knee_y + 4.4, R["TRIM"])
        rect(c, cx - shin_w, knee_y + 4.0, cx + shin_w, boot_y[0], R["A"], oc=OL)
        rect(c, cx - shin_w + 0.4, knee_y + 5.0, cx - shin_w + 2.2, boot_y[0] - 1, R["ASH"])
        rect(c, cx + shin_w - 2.6, knee_y + 5.5, cx + shin_w - 0.8, boot_y[0] - 2, R["AHI"])
        outward = -1 if i == 0 else 1
        bx0 = cx - boot_w[0] if outward < 0 else cx - boot_w[0] + 0.4
        bx1 = cx + boot_w[1] - 0.4 if outward < 0 else cx + boot_w[1]
        rect(c, bx0, boot_y[0], bx1, boot_y[1], R["SSH"], oc=OL)
        rect(c, bx0 + 0.6, boot_y[0] + 0.5, bx1 - 0.6, boot_y[0] + 2.0, R["STEEL"])
        ell(c, cx + outward * (boot_w[1] - 2.0), boot_y[1] - 2.4,
            boot_w[1] * 0.55, 2.6, R["SSH"], oc=OL)
        rect(c, bx0 + 1.2, boot_y[1] - 1.6, bx1 - 1.2, boot_y[1] - 0.4, R["OL"])


def draw_torso(c, rank, R):
    OL = R["OL"]
    if rank == "scout":
        x0, x1, y0, y1 = 35.0, 61.0, 44.0, 72.0
    elif rank == "terminator":
        x0, x1, y0, y1 = 26.0, 70.0, 43.0, 78.0
    else:
        x0, x1, y0, y1 = 32.0, 64.0, 42.0, 73.0
    rect(c, x0, y0, x1, y1, R["A"], oc=OL)
    rect(c, x0 + 0.4, y0 + 0.4, x0 + 3.8, y1 - 0.4, R["ASH"])
    rect(c, x1 - 4.5, y0 + 2, x1 - 0.8, y0 + (y1 - y0) * 0.62, R["AHI"])
    cxm = (x0 + x1) * 0.5
    # сегменты живота
    rect(c, x0 + 1, y1 - 11, x1 - 1, y1 - 9.8, R["ASH"])
    rect(c, x0 + 1, y1 - 6.5, x1 - 1, y1 - 5.3, R["ASH"])
    # нагрудник
    if rank == "terminator":
        px0, px1, py0, py1 = 35.0, 61.0, 46.0, 63.0
    elif rank == "scout":
        px0, px1, py0, py1 = 40.0, 56.0, 47.0, 58.0
    else:
        px0, px1, py0, py1 = 38.5, 57.5, 44.5, 58.5
    rect(c, px0, py0, px1, py1, R["TRIM"], oc=OL)
    rect(c, px0 + 1.2, py0 + 1.2, px1 - 1.2, py1 - 1.4, R["AHI"])
    rect(c, px0 + 1.2, py0 + 1.2, px0 + 3.0, py1 - 1.4, R["A"])
    # эмблема-капля на груди (кроме Скаута)
    if rank == "scout":
        rect(c, cxm - 2.6, py0 + 4.0, cxm + 2.6, py0 + 6.0, R["GOLDH"])
    elif rank == "sanguinary":
        drop(c, cxm, (py0 + py1) * 0.5 + 0.5, 3.4, 8.0, R["TRIM"])
        ell(c, cxm - 1.4, (py0 + py1) * 0.5 + 0.4, 1.2, 1.8, R["BLOODH"])
    else:
        drop(c, cxm, (py0 + py1) * 0.5 + 0.5, 3.2, 7.6, R["BLOODS"])
        ell(c, cxm - 1.2, (py0 + py1) * 0.5, 1.1, 1.6, R["BLOODH"])
        ell(c, cxm + 1.0, (py0 + py1) * 0.5 + 1.6, 0.7, 1.0, R["BLOOD"])
    # ремень и подсумки
    by = y1 - 4.5
    rect(c, x0 - 1.0, by, x1 + 1.0, y1 + 1.0, R["SSH"], oc=OL)
    rect(c, cxm - 3.5, by + 1.0, cxm + 3.5, y1 + 0.2, R["TRIM"], oc=OL)
    rect(c, x1 - 9.0, by + 0.4, x1 - 3.0, y1 + 2.0, R["TSH"], oc=OL)
    if rank not in ("scout", "terminator"):
        rect(c, x0 + 1.0, by + 0.4, x0 + 6.0, y1 + 1.2, R["TSH"], oc=OL)
    if rank == "terminator":
        # табард из кости между ног
        rect(c, 44.0, 76.0, 52.0, 93.0, R["BONE"], oc=OL)
        rect(c, 44.0, 76.0, 46.2, 93.0, R["STEEL"])
        rect(c, 47.7, 82.0, 48.4, 93.0, R["OL"])
        rect(c, 44.5, 88.0, 51.5, 89.4, R["TRIM"])
    if rank == "devastator":
        # патронная лента через грудь
        for k in range(7):
            px_ = x0 + 5 + k * 3.4
            py_ = y0 + 3 + k * 3.1
            rect(c, px_, py_, px_ + 1.9, py_ + 2.4, R["GOLDH"], oc=OL)


def draw_arms(c, rank, R):
    OL = R["OL"]
    if rank == "terminator":
        cap(c, 19, 54, 15, 72, 6.2, R["A"], oc=OL)
        cap(c, 15, 70, 13, 80, 5.6, R["AHI"], oc=OL)
        ell(c, 13, 86, 8.6, 8.0, R["SSH"], oc=OL)
        rect(c, 7.0, 87.4, 19.0, 88.6, R["OL"])
        rect(c, 7.0, 90.6, 19.0, 91.8, R["OL"])
        ell(c, 19.5, 83.0, 3.0, 2.4, R["SSH"], oc=OL)
        rect(c, 8.5, 84.0, 15.0, 85.2, R["STEEL"])
        cap(c, 77, 54, 82, 72, 6.2, R["A"], oc=OL)
        cap(c, 81, 70, 83, 80, 5.6, R["AHI"], oc=OL)
        ell(c, 84, 84, 4.0, 4.0, R["SSH"], oc=OL)
        return
    r_up = 4.2 if rank == "scout" else 5.2
    r_fo = 3.9 if rank == "scout" else 4.8
    lx = 28.0 if rank == "scout" else 27.0
    rx = 68.0 if rank == "scout" else 69.0
    cap(c, lx, 52, lx - 2, 64, r_up, R["A"], oc=OL)
    cap(c, lx - 2, 64, lx - 3.2, 75, r_fo, R["AHI"], oc=OL)
    ell(c, lx - 3.4, 77.6, r_fo - 1.2, r_fo - 1.2, R["SSH"], oc=OL)
    cap(c, rx, 52, rx + 3, 64, r_up, R["A"], oc=OL)
    cap(c, rx + 3, 64, rx + 6, 75, r_fo, R["AHI"], oc=OL)
    ell(c, rx + 6.6, 77.6, r_fo - 1.2, r_fo - 1.2, R["SSH"], oc=OL)


def draw_pauldrons(c, rank, R):
    OL = R["OL"]
    if rank == "scout":
        for pcx in (29.0, 67.0):
            ell(c, pcx, 49, 7.2, 6.8, R["TRIM"], oc=OL)
            ell(c, pcx, 49.4, 5.6, 5.2, R["A"])
            ell(c, pcx - 1.4, 47.2, 2.6, 1.8, R["AHI"], rot=-0.4)
        return
    if rank == "terminator":
        for pcx, sgn in ((19.0, -1), (77.0, 1)):
            ell(c, pcx, 47, 14.5, 15.0, R["TRIM"], oc=OL)
            ell(c, pcx, 47.6, 12.4, 12.8, R["A"])
            ell(c, pcx - 4.0 * (-sgn), 38.5, 6.0, 3.6, R["AHI"], rot=-0.5)
            rect(c, pcx + sgn * 6.0 - 1.6, 44.0, pcx + sgn * 6.0 + 1.6, 54.0, R["ASH"])
        # крест терминатора на правом наплечнике
        rect(c, 75.2, 40.0, 78.8, 54.0, R["TRIM"], oc=OL)
        rect(c, 69.5, 45.4, 84.5, 48.6, R["TRIM"], oc=OL)
        rect(c, 76.2, 41.0, 77.8, 53.0, R["GOLDH"])
        rect(c, 70.5, 46.3, 83.5, 47.7, R["GOLDH"])
        return
    for sx in (-1, 1):
        pcx = 48.0 + sx * 23.0
        ell(c, pcx, 47, 10.6, 10.1, R["TRIM"], oc=OL)
        ell(c, pcx, 47.6, 8.8, 8.3, R["A"])
        ell(c, pcx - 2.4 * sx, 43.5, 4.6, 3.2, R["AHI"], rot=-0.45 * sx)
        rect(c, pcx + sx * 6.6 - 1.0, 51.0, pcx + sx * 6.6 + 1.0, 55.5, R["ASH"], oc=OL)
    if rank == "sanguinary":
        for sx in (-1, 1):
            pcx = 48.0 + sx * 23.0
            rect(c, pcx - 1.2, 43.5, pcx + 1.2, 51.5, R["TRIM"], oc=OL)
            rect(c, pcx - 3.6, 46.3, pcx + 3.6, 48.5, R["TRIM"], oc=OL)


def draw_head(c, rank, R, closed=False):
    OL = R["OL"]
    # шея
    if rank == "terminator":
        ell(c, 47.5, 41.0, 14.0, 4.6, R["SSH"], oc=OL)
        rect(c, 44, 30, 52, 42, R["SSH"], oc=OL)
    else:
        rect(c, 44, 34, 52, 43, R["SSH"], oc=OL)
    if rank == "scout":
        ell(c, 47.5, 25.5, 7.4, 8.4, R["HELM"], oc=OL)
        ell(c, 45.0, 20.6, 3.4, 2.2, R["HELM_H"], rot=-0.5)
        rect(c, 40.2, 25.0, 54.8, 29.8, R["SSH"], oc=OL)
        if closed:
            rect(c, 42.4, 27.0, 45.4, 27.9, R["OL"])
            rect(c, 49.6, 27.0, 52.6, 27.9, R["OL"])
        else:
            rect(c, 42.4, 26.4, 45.4, 28.8, R["EYE"])
            rect(c, 49.6, 26.4, 52.6, 28.8, R["EYE"])
        rect(c, 44.0, 31.0, 51.0, 32.2, R["ASH"])
        rect(c, 45.4, 33.0, 49.6, 36.0, R["SSH"], oc=OL)
        return
    if rank == "terminator":
        hy = 31.0
        hr = (7.6, 8.2)
    else:
        hy = 25.0
        hr = (8.6, 9.4)
    if rank == "sanguinary":
        # золотая маска
        ell(c, 47.5, hy, hr[0], hr[1], R["HELM"], oc=OL)
        ell(c, 44.6, hy - 4.8, 4.0, 2.4, R["HELM_H"], rot=-0.5)
        ell(c, 47.5, hy + 4.6, 5.6, 5.4, R["GOLDH"], oc=OL)
        rect(c, 47.2, hy + 4.4, 47.9, hy + 9.4, R["GOLD"])
        if closed:
            rect(c, 43.2, hy + 2.8, 45.8, hy + 3.7, R["OL"])
            rect(c, 49.4, hy + 2.8, 52.0, hy + 3.7, R["OL"])
        else:
            rect(c, 42.8, hy + 1.8, 45.8, hy + 4.4, R["EYE"])
            rect(c, 49.4, hy + 1.8, 52.4, hy + 4.4, R["EYE"])
        rect(c, 45.4, hy + 8.4, 49.8, hy + 9.4, R["TSH"])
        return
    ell(c, 47.5, hy, hr[0], hr[1], R["HELM"], oc=OL)
    ell(c, 44.4, hy - 4.4, 4.2, 2.6, R["HELM_H"], rot=-0.5)
    rect(c, 39.2, hy - 0.6, 55.8, hy + 1.0, R["HELM_SH"])
    ell(c, 47.5, hy + 4.6, 5.6, 5.2, R["SSH"], oc=OL)
    if closed:
        rect(c, 42.8, hy + 3.0, 45.8, hy + 4.0, R["OL"])
        rect(c, 49.4, hy + 3.0, 52.4, hy + 4.0, R["OL"])
    else:
        rect(c, 42.8, hy + 1.8, 45.8, hy + 4.6, R["EYE"])
        rect(c, 49.4, hy + 1.8, 52.4, hy + 4.6, R["EYE"])
    for gx in (45.1, 47.1, 49.1):
        rect(c, gx, hy + 6.4, gx + 1.0, hy + 9.2, R["OL"])
    rect(c, 46.8, hy - 10.4, 48.8, hy - 5.2, R["TRIM"], oc=OL)
    if rank == "sergeant":
        # лавровый венок на шлеме
        for ang_deg in range(196, 350, 22):
            a = math.radians(ang_deg)
            ex = 47.5 + 10.6 * math.cos(a)
            ey = hy + 9.8 * math.sin(a)
            ell(c, ex, ey, 2.1, 1.3, R["GOLDH"], rot=a + math.pi / 2, oc=OL)


def draw_weapon(c, rank, R):
    OL = R["OL"]
    if rank == "scout":
        # болт-пистолет в правой руке
        rect(c, 72, 76, 86, 81.5, R["SSH"], oc=OL)
        rect(c, 74, 77.2, 84, 78.4, R["STEEL"])
        rect(c, 71.5, 81.0, 76.0, 87.5, R["SSH"], oc=OL)
        cap(c, 85, 78.6, 90, 78.6, 1.5, R["STEEL"], oc=OL)
        cap(c, 88, 77.4, 88, 79.8, 0.7, R["OL"])
        # нож на поясе слева
        blade(c, [(34, 75), (28, 93), (31.5, 95), (38, 79)], R["STEEL"], oc=OL)
        blade(c, [(31.5, 84), (29.5, 92), (31, 93), (33.5, 85)], R["SHI"])
        rect(c, 35, 70, 39, 76, R["TSH"], oc=OL)
        return
    if rank == "devastator":
        # тяжёлый болтер
        rect(c, 63, 70, 88, 83, R["SSH"], oc=OL)
        rect(c, 65, 72, 86, 74.6, R["STEEL"])
        rect(c, 66, 79.4, 84, 81.6, R["STEEL"])
        rect(c, 88, 71.5, 92, 82.5, R["SSH"], oc=OL)
        cap(c, 90, 74.4, 92.5, 74.4, 1.3, R["STEEL"])
        cap(c, 90, 79.6, 92.5, 79.6, 1.3, R["STEEL"])
        rect(c, 66, 82, 78, 91, R["TSH"], oc=OL)
        rect(c, 68, 84, 76, 85.4, R["GOLDH"])
        # лента к ранцу
        cap(c, 61, 44, 66, 70, 2.2, R["TRIM"], oc=OL)
        for k in range(4):
            ell(c, 62.6 + k * 1.1, 50 + k * 5.2, 1.0, 1.0, R["GOLDH"])
        return
    if rank == "stormtrooper":
        # цепной меч в правой руке (вверх-вправо)
        cap(c, 78, 74, 88, 47, 3.0, R["SSH"], oc=OL)
        axis = (10.0, -27.0)
        alen = math.hypot(*axis)
        ux, uy = axis[0] / alen, axis[1] / alen
        px_, py_ = -uy, ux
        for k in range(8):
            t = 0.07 + k * 0.115
            tx = 78 + axis[0] * t + px_ * 3.6
            ty = 74 + axis[1] * t + py_ * 3.6
            ell(c, tx, ty, 1.7, 1.2, R["SHI"], rot=-0.35, oc=OL, o=0.7)
        for k in range(5):
            t = 0.12 + k * 0.17
            ell(c, 78 + axis[0] * t, 74 + axis[1] * t, 1.4, 0.7, R["STEEL"], rot=-0.35)
        ell(c, 76.5, 78.0, 6.4, 2.8, R["TRIM"], rot=-0.42, oc=OL)
        rect(c, 70.5, 81.0, 79.0, 88.0, R["SSH"], oc=OL)
        rect(c, 72, 83, 77.5, 84.4, R["STEEL"])
        return
    if rank == "tactical":
        rect(c, 68, 72, 88, 81.5, R["SSH"], oc=OL)
        rect(c, 70, 74, 86, 76.2, R["STEEL"])
        rect(c, 70, 78.8, 84, 80.0, R["STEEL"])
        rect(c, 75, 81.0, 82, 89.0, R["SSH"], oc=OL)
        rect(c, 76.4, 83, 80.6, 84.4, R["STEEL"])
        rect(c, 69.5, 69.0, 78.5, 72.4, R["SSH"], oc=OL)
        rect(c, 71, 70.0, 77, 70.9, R["STEEL"])
        cap(c, 86, 75.4, 91.5, 75.4, 1.7, R["STEEL"], oc=OL)
        cap(c, 88.5, 74.2, 88.5, 78.0, 0.6, R["OL"])
        return
    if rank == "sergeant":
        # штурмболтер
        rect(c, 67, 71, 89, 82, R["SSH"], oc=OL)
        rect(c, 69, 73, 87, 75.2, R["STEEL"])
        rect(c, 69, 79.0, 85, 80.4, R["STEEL"])
        cap(c, 87, 74.6, 92, 74.6, 1.6, R["STEEL"], oc=OL)
        cap(c, 87, 79.2, 92, 79.2, 1.6, R["STEEL"], oc=OL)
        rect(c, 75, 82, 86, 90, R["SSH"], oc=OL)
        rect(c, 77, 84, 84, 85.4, R["TSH"])
        rect(c, 71, 70, 79, 71.4, R["TRIM"])
        # силовой меч в левой руке (вниз)
        cap(c, 22, 82, 17, 106, 2.5, R["STEEL"], oc=OL)
        cap(c, 21.6, 84, 17.6, 103, 1.1, R["BLUE"])
        cap(c, 17.4, 80, 26.6, 82.4, 1.9, R["TRIM"], oc=OL)
        ell(c, 22.0, 78.2, 2.2, 2.2, R["TRIM"], oc=OL)
        return
    if rank == "terminator":
        # штурмболтер на правой руке + силовой кулак слева уже нарисован
        rect(c, 70, 72, 90, 83, R["SSH"], oc=OL)
        rect(c, 72, 74, 88, 76.4, R["STEEL"])
        rect(c, 72, 79.6, 86, 81.2, R["STEEL"])
        cap(c, 89, 75.4, 92, 75.4, 1.6, R["STEEL"], oc=OL)
        cap(c, 89, 80.2, 92, 80.2, 1.6, R["STEEL"], oc=OL)
        rect(c, 68, 80, 77, 90, R["SSH"], oc=OL)
        rect(c, 70, 82, 75.5, 83.4, R["TSH"])
        return
    if rank == "sanguinary":
        # глефа Энкармин (древко вертикально в правой руке)
        cap(c, 77.0, 16, 77.0, 105, 1.9, R["GOLD"], oc=OL)
        cap(c, 77.0, 18, 77.0, 100, 0.7, R["GOLDH"])
        blade(c, [(77.0, 1.5), (86.0, 9.0), (87.5, 22.0), (80.5, 27.0),
                  (72.5, 25.0), (68.5, 14.0)], R["BLOOD"], oc=OL)
        blade(c, [(77.0, 5.0), (83.0, 10.5), (84.0, 20.0), (79.5, 23.0),
                  (74.5, 21.5), (71.7, 14.0)], R["BLOODH"])
        cap(c, 72.5, 25.0, 80.5, 27.0, 1.2, R["TRIM"], oc=OL)
        ell(c, 77.0, 104.0, 2.4, 2.4, R["TRIM"], oc=OL)


# ---------------------------------------------------------------- состояния

def draw_overlay(c, rank, state, R):
    OL = R["OL"]
    if state == "rage":
        centers, scale = pauldron_centers(rank)
        hw = 1.6 * scale
        hh = 5.0 * scale
        for pcx, pcy in centers:
            cy_ = 47.0 if rank != "scout" else 49.0
            rect(c, pcx - hw, cy_ - hh, pcx + hw, cy_ + hh, R["BLOODH"], oc=OL)
            rect(c, pcx - hh, cy_ - hw, pcx + hh, cy_ + hw, R["BLOODH"], oc=OL)
        # пена у рта
        gy = 35.5 if rank != "terminator" else 41.0
        gx = 43.2 if rank != "terminator" else 43.6
        ell(c, gx, gy, 1.1, 0.9, R["BONE"])
        ell(c, gx + 1.8, gy + 1.2, 0.9, 0.8, R["BONE"])
        ell(c, gx - 1.4, gy + 1.4, 0.7, 0.7, R["BONE"])
        return
    if state == "repair":
        # гаечный ключ в левой руке
        cap(c, 22, 74, 13, 52, 2.2, R["STEEL"], oc=OL)
        cap(c, 13, 52, 8.5, 41, 1.8, R["STEEL"], oc=OL)
        cap(c, 13, 52, 18.5, 42, 1.8, R["STEEL"], oc=OL)
        ell(c, 13, 52, 3.2, 3.2, R["SSH"], oc=OL)
        # искры
        for sx, sy, s in ((9, 36, 1.7), (15, 32, 1.2), (5, 44, 1.1),
                          (21, 37, 1.0), (11, 28, 1.0), (24, 30, 0.8)):
            ell(c, sx, sy, s, s, R["GOLDH"])
            ell(c, sx, sy, s * 0.5, s * 0.5, R["BONE"])
        # снятая панель на левом бедре и провода
        rect(c, 35, 78, 44, 86, R["BLACK"], oc=OL)
        rect(c, 37, 80, 42, 81.4, R["GOLD"])
        rect(c, 37, 83, 40, 84.2, R["BLOOD"])
        # царапины на торсе
        cap(c, 55, 44, 60, 50, 0.5, R["ASH"])
        cap(c, 52, 46, 57, 49, 0.5, R["ASH"])
        # ящик с инструментом у ног слева
        rect(c, 4, 96, 22, 106, R["SSH"], oc=OL)
        rect(c, 4.6, 96.6, 21.4, 98.4, R["STEEL"])
        rect(c, 11, 98.4, 15, 101.4, R["TRIM"], oc=OL)
        cap(c, 8, 96, 10, 92, 1.0, R["SSH"], oc=OL)
        cap(c, 18, 96, 16, 92, 1.0, R["SSH"], oc=OL)
        return
    if state == "pray":
        # сложенные руки на груди (поверх оружия не рисуем — руки у груди)
        ell(c, 47.5, 57.0, 5.4, 4.4, R["AHI"], oc=OL)
        ell(c, 47.5, 57.0, 2.8, 2.4, R["SSH"])
        cap(c, 47.5, 54.6, 47.5, 59.4, 0.45, OL)
        # чётки
        for k in range(5):
            ang = math.radians(62 + k * 14)
            ell(c, 47.5 + 9.0 * math.cos(ang), 62.0 + 6.0 * math.sin(ang),
                1.1, 1.1, R["GOLDH"], oc=OL)
        # нимб-лучи над головой
        for ang_deg in (-142, -116, -90, -64, -38):
            a = math.radians(ang_deg)
            x0, y0 = 47.5 + 13.0 * math.cos(a), 24.0 + 13.0 * math.sin(a)
            x1, y1 = 47.5 + 19.0 * math.cos(a), 24.0 + 19.0 * math.sin(a)
            cap(c, x0, y0, x1, y1, 1.0, R["GOLDH"], oc=OL)
        # свечи у ног
        for cx0 in (10.0, 76.0):
            rect(c, cx0, 92, cx0 + 5, 106, R["BONE"], oc=OL)
            rect(c, cx0 + 0.6, 92.6, cx0 + 4.4, 94.2, R["STEEL"])
            rect(c, cx0 + 1.6, 98, cx0 + 3.4, 106, R["STEEL"])
            drop(c, cx0 + 2.5, 90.0, 3.0, 5.0, R["GOLDH"], oc=OL)
            drop(c, cx0 + 2.5, 90.0, 1.5, 2.8, R["BONE"])
        return
    if state == "thirst":
        # кровавый пот вокруг головы и плеч
        for dx, dy, r in ((20, 30, 2.4), (76, 32, 2.2), (30, 18, 1.8),
                          (64, 18, 2.0), (34, 90, 1.6), (84, 62, 1.5)):
            drop(c, dx, dy, r, r * 2.4, R["BLOOD"], oc=OL)
            ell(c, dx - r * 0.3, dy + r * 0.3, r * 0.32, r * 0.32, R["BLOODH"])
        # кровь из-под маски
        my = 42.5 if rank != "terminator" else 45.0
        drop(c, 44.5, my, 2.2, 5.2, R["BLOOD"], oc=OL)
        drop(c, 47.5, my + 4.0, 1.8, 4.4, R["BLOODH"], oc=OL)
        # алые прожилки по броне
        cap(c, 36, 48, 40, 66, 0.6, R["BLOODH"])
        cap(c, 58, 50, 62, 68, 0.6, R["BLOODH"])
        cap(c, 41, 75, 44, 92, 0.6, R["BLOODH"])
        # дрожь (штрихи у рук)
        for yy in (70, 74, 78):
            cap(c, 12, yy, 17, yy, 0.5, OL)
            cap(c, 79, yy, 84, yy, 0.5, OL)
        return
    if state == "wounded":
        # кровь на левом наплечнике и торсе
        ell(c, 24, 46, 6.4, 4.4, R["BLOOD"], rot=-0.4)
        ell(c, 22, 44, 3.0, 1.9, R["BLOODH"], rot=-0.4)
        drop(c, 58, 54, 3.0, 7.0, R["BLOOD"])
        drop(c, 58, 66, 2.0, 5.0, R["BLOODH"])
        # потёки по правой ноге
        drop(c, 56, 92, 2.0, 4.4, R["BLOOD"])
        drop(c, 53, 101, 1.8, 4.0, R["BLOODH"])
        # трещины на нагруднике
        cap(c, 51, 46, 55, 52, 0.5, OL)
        cap(c, 55, 52, 52, 57, 0.5, OL)
        # разбитый наплечник: зарубка
        cap(c, 19, 40, 31, 54, 1.5, OL)
        cap(c, 20, 41, 30, 53, 0.6, R["SSH"])
        # бинт на левом предплечье
        for yy in (65, 69, 73):
            rect(c, 21.0, yy, 27.8, yy + 1.9, R["BONE"], oc=OL)
            rect(c, 22.4, yy + 0.6, 26.4, yy + 1.0, R["STEEL"])
        # лужа крови у ног
        ell(c, 48, 108.0, 17.0, 2.6, R["BLOOD"])
        ell(c, 42, 107.6, 7.0, 1.2, R["BLOODH"])
        return


# ---------------------------------------------------------------- спрайт

def draw_sprite(rank, state):
    c = Canvas(SPRITE_W, SPRITE_H, SPRITE_W, SPRITE_H)
    R = roles(rank, state)
    if state == "rage":
        draw_rage_aura(c, R)
    draw_back(c, rank, R)
    draw_legs(c, rank, R)
    draw_torso(c, rank, R)
    draw_arms(c, rank, R)
    draw_pauldrons(c, rank, R)
    draw_head(c, rank, R, closed=(state == "pray"))
    if state != "pray":
        draw_weapon(c, rank, R)
    if state != "calm":
        draw_overlay(c, rank, state, R)
    return c


# ---------------------------------------------------------------- иконки

def draw_icon(name):
    c = Canvas(ICON_SIZE, ICON_SIZE, ICON_SIZE, ICON_SIZE)
    OL = 1
    if name == "skull":
        ell(c, 8, 6.2, 4.6, 4.6, 6, oc=OL)
        rect(c, 5.6, 9.4, 10.4, 12.8, 6, oc=OL)
        ell(c, 6.2, 6.9, 1.5, 1.4, OL)
        ell(c, 9.8, 6.9, 1.5, 1.4, OL)
        blade(c, [(8, 8.0), (7.2, 9.6), (8.8, 9.6)], OL)
        for xx in (6.9, 7.9, 8.9):
            rect(c, xx, 10.9, xx + 0.5, 12.4, OL)
        rect(c, 6.0, 12.2, 10.0, 13.0, 5)
    elif name == "heart":
        ell(c, 5.4, 6.2, 2.9, 2.9, 9, oc=OL)
        ell(c, 10.6, 6.2, 2.9, 2.9, 9, oc=OL)
        blade(c, [(2.7, 7.4), (13.3, 7.4), (8.0, 13.8)], 9, oc=OL)
        ell(c, 4.6, 5.4, 1.1, 1.1, 10)
    elif name == "shield":
        blade(c, [(3.0, 2.6), (13.0, 2.6), (13.0, 9.0), (8.0, 14.2), (3.0, 9.0)], 12, oc=OL)
        blade(c, [(4.4, 4.0), (11.6, 4.0), (11.6, 8.6), (8.0, 12.6), (4.4, 8.6)], 5)
        rect(c, 7.1, 4.2, 8.9, 12.2, 4)
        rect(c, 4.8, 6.0, 11.2, 7.2, 13)
    elif name == "drop":
        drop(c, 8, 9.0, 4.3, 7.4, 9, oc=OL)
        ell(c, 6.6, 8.2, 1.2, 1.7, 10, rot=0.3)
        ell(c, 6.2, 7.6, 0.6, 0.9, 6, rot=0.3)
    elif name == "flame":
        blade(c, [(8.0, 1.2), (11.6, 6.0), (12.4, 9.8), (8.0, 14.6),
                  (3.6, 9.8), (4.4, 6.0)], 9, oc=OL)
        blade(c, [(8.0, 4.4), (10.4, 8.0), (10.8, 10.4), (8.0, 13.2),
                  (5.2, 10.4), (5.6, 8.0)], 10)
        ellipse = p_ell(8.0, 10.2, 1.5, 2.2)
        c.fill(ellipse, 13)
    elif name == "star":
        pts = []
        for k in range(10):
            a = math.radians(-90 + k * 36)
            rr = 6.8 if k % 2 == 0 else 3.0
            pts.append((8.0 + rr * math.cos(a), 8.4 + rr * math.sin(a)))
        blade(c, pts, 12, oc=OL)
        ell(c, 7.2, 7.0, 1.3, 1.3, 13)
    elif name == "coin":
        ell(c, 8, 8, 6.0, 6.0, 12, oc=OL)
        ell(c, 8, 8, 4.6, 4.6, 11)
        ell(c, 8, 8, 4.0, 4.0, 13)
        rect(c, 7.3, 5.0, 8.7, 11.0, 11)
        rect(c, 5.4, 6.4, 10.6, 7.6, 11)
        rect(c, 5.8, 9.0, 10.2, 10.0, 11)
        cap(c, 5.2, 4.4, 7.4, 2.8, 0.8, 6)
    elif name == "relic":
        ell(c, 8, 4.4, 4.4, 3.0, 12, oc=OL)
        blade(c, [(3.8, 4.6), (12.2, 4.6), (11.4, 8.6), (8.0, 9.6),
                  (4.6, 8.6)], 12, oc=OL)
        ell(c, 8, 5.0, 3.0, 1.4, 10)
        rect(c, 7.0, 9.4, 9.0, 11.6, 12, oc=OL)
        ell(c, 8, 10.4, 1.3, 1.0, 13)
        rect(c, 4.2, 11.6, 11.8, 13.6, 12, oc=OL)
        rect(c, 5.0, 12.2, 11.0, 12.9, 13)
        ell(c, 4.0, 5.4, 1.2, 1.6, 12, oc=OL)
        ell(c, 12.0, 5.4, 1.2, 1.6, 12, oc=OL)
    elif name == "clock":
        ell(c, 8, 8, 6.2, 6.2, 5, oc=OL)
        ell(c, 8, 8, 4.8, 4.8, 3)
        for ang_deg in range(0, 360, 90):
            a = math.radians(ang_deg)
            cap(c, 8 + 4.4 * math.cos(a), 8 + 4.4 * math.sin(a),
                8 + 5.6 * math.cos(a), 8 + 5.6 * math.sin(a), 0.6, 13)
        cap(c, 8, 8, 8, 4.8, 0.85, 14)
        cap(c, 8, 8, 10.8, 9.6, 0.85, 13)
        ell(c, 8, 8, 1.3, 1.3, 14)
    elif name == "mark":
        ell(c, 8, 8, 6.4, 6.4, 14, oc=OL)
        ell(c, 8, 8, 4.4, 4.4, 3, oc=OL)
        ell(c, 8, 8, 3.0, 3.0, 1)
        rect(c, 7.3, 0.8, 8.7, 15.2, 14)
        rect(c, 0.8, 7.3, 15.2, 8.7, 14)
        ell(c, 8, 8, 1.6, 1.6, 10)
    elif name == "missed":
        ell(c, 8, 8, 6.0, 6.0, 3, oc=OL)
        ell(c, 8, 8, 4.3, 4.3, 2)
        cap(c, 5.0, 5.0, 11.0, 11.0, 1.3, 10, oc=OL)
        cap(c, 11.0, 5.0, 5.0, 11.0, 1.3, 10, oc=OL)
    elif name == "damage":
        pts = []
        for k in range(16):
            a = math.radians(k * 22.5)
            rr = 7.0 if k % 2 == 0 else 3.4
            pts.append((8.0 + rr * math.cos(a), 8.0 + rr * math.sin(a)))
        blade(c, pts, 10, oc=OL)
        ell(c, 8, 8, 3.2, 3.2, 9)
        ell(c, 8, 8, 1.7, 1.7, 13)
    elif name == "order":
        rect(c, 4.0, 4.0, 12.0, 12.0, 6, oc=OL)
        rect(c, 2.8, 2.8, 13.2, 4.8, 5, oc=OL)
        rect(c, 2.8, 11.2, 13.2, 13.2, 5, oc=OL)
        rect(c, 5.4, 5.4, 10.6, 6.6, 3)
        rect(c, 5.4, 7.3, 10.6, 8.5, 3)
        rect(c, 5.4, 9.2, 8.8, 10.4, 3)
        ell(c, 10.4, 9.8, 2.0, 2.0, 9, oc=OL)
        ell(c, 10.4, 9.8, 0.9, 0.9, 10)
    elif name == "sleep":
        ell(c, 8.0, 8.0, 5.4, 5.4, 5, oc=OL)
        c.fill(p_ell(11.0, 6.4, 4.9, 4.9), 0)
        ell(c, 12.6, 2.6, 1.0, 1.0, 14)
        ell(c, 13.8, 5.8, 0.7, 0.7, 14)
        ell(c, 3.0, 3.6, 0.8, 0.8, 14)
        ell(c, 13.4, 10.6, 0.6, 0.6, 14)
    elif name == "lock":
        ell(c, 8, 6.6, 3.6, 3.8, 5, oc=OL)
        c.fill(p_ell(8, 6.8, 2.0, 2.2), 0)
        rect(c, 3.6, 7.2, 12.4, 13.6, 3, oc=OL)
        rect(c, 4.6, 8.2, 11.4, 12.6, 5)
        ell(c, 8, 9.8, 1.4, 1.4, 13)
        rect(c, 7.5, 10.2, 8.5, 12.0, 13)
    elif name == "trophy":
        ell(c, 3.6, 5.4, 1.7, 2.1, 12, oc=OL)
        c.fill(p_ell(4.0, 5.4, 0.8, 1.1), 0)
        ell(c, 12.4, 5.4, 1.7, 2.1, 12, oc=OL)
        c.fill(p_ell(12.0, 5.4, 0.8, 1.1), 0)
        ell(c, 8, 5.8, 4.6, 3.8, 12, oc=OL)
        ell(c, 8, 5.2, 3.4, 2.2, 13)
        rect(c, 7.0, 8.8, 9.0, 11.6, 12, oc=OL)
        rect(c, 4.6, 11.6, 11.4, 13.6, 5, oc=OL)
        rect(c, 5.6, 12.1, 10.4, 12.8, 6)
        ell(c, 6.6, 4.8, 1.1, 1.1, 6)
    elif name == "memorial":
        rect(c, 8.0, 2.0, 10.2, 13.8, 5, oc=OL)
        rect(c, 4.4, 5.0, 12.4, 7.0, 5, oc=OL)
        rect(c, 8.7, 3.2, 9.5, 12.8, 6)
        rect(c, 5.6, 5.8, 11.6, 6.4, 6)
        rect(c, 4.0, 13.0, 11.8, 14.6, 3, oc=OL)
        ell(c, 12.6, 10.0, 0.9, 0.9, 14)
    elif name == "page_bridge":
        rect(c, 1.8, 2.6, 14.2, 11.0, 3, oc=OL)
        rect(c, 3.2, 4.0, 12.8, 9.8, 1, oc=OL)
        cap(c, 4.2, 8.2, 6.2, 6.0, 0.75, 14)
        cap(c, 6.2, 6.0, 8.4, 8.6, 0.75, 14)
        cap(c, 8.4, 8.6, 11.8, 5.0, 0.75, 14)
        rect(c, 4.0, 5.0, 5.6, 5.6, 13)
        rect(c, 6.4, 11.0, 9.6, 13.0, 5, oc=OL)
        rect(c, 3.6, 13.0, 12.4, 14.6, 5, oc=OL)
    elif name == "page_sortie":
        ell(c, 8, 8, 6.4, 6.4, 3, oc=OL)
        ell(c, 8, 8, 4.6, 4.6, 14)
        ell(c, 8, 8, 3.4, 3.4, 1)
        cap(c, 8, 8, 12.6, 4.2, 0.9, 14)
        ell(c, 11.2, 6.4, 1.2, 1.2, 13)
        ell(c, 8, 8, 1.2, 1.2, 14)
        ell(c, 5.4, 10.6, 0.8, 0.8, 10)
    elif name == "page_ritual":
        ell(c, 8, 13.8, 5.2, 1.8, 5, oc=OL)
        rect(c, 6.2, 6.2, 9.8, 13.2, 6, oc=OL)
        rect(c, 6.2, 8.4, 7.6, 10.4, 5)
        rect(c, 7.6, 6.2, 8.4, 10.6, 5)
        cap(c, 8, 6.2, 8, 4.8, 0.5, 3)
        drop(c, 8, 4.2, 2.0, 3.6, 13, oc=OL)
        drop(c, 8, 4.4, 1.0, 1.9, 6)
        ell(c, 3.2, 5.0, 0.5, 0.5, 13)
        ell(c, 13.0, 3.4, 0.5, 0.5, 13)
    elif name == "page_dossier":
        rect(c, 2.6, 1.8, 13.4, 14.2, 3, oc=OL)
        rect(c, 4.2, 3.4, 11.8, 10.2, 1, oc=OL)
        rect(c, 5.3, 4.3, 10.7, 5.5, 14)
        rect(c, 5.3, 6.1, 9.5, 7.3, 14)
        rect(c, 5.3, 7.9, 10.3, 9.1, 14)
        rect(c, 5.2, 11.2, 6.8, 12.6, 12, oc=OL)
        rect(c, 7.6, 11.2, 9.2, 12.6, 12, oc=OL)
        rect(c, 10.0, 11.2, 11.6, 12.6, 12, oc=OL)
    elif name == "page_reliquary":
        ell(c, 8, 6.6, 5.6, 3.0, 12, oc=OL)
        rect(c, 2.4, 6.4, 13.6, 13.4, 12, oc=OL)
        rect(c, 3.4, 7.2, 12.6, 12.6, 11)
        rect(c, 6.2, 7.4, 9.8, 11.6, 13, oc=OL)
        drop(c, 8, 9.4, 1.5, 3.0, 10)
        rect(c, 3.0, 13.4, 5.6, 14.8, 5, oc=OL)
        rect(c, 10.4, 13.4, 13.0, 14.8, 5, oc=OL)
        rect(c, 7.2, 2.2, 8.8, 4.2, 13, oc=OL)
    elif name == "page_chronicle":
        rect(c, 2.8, 1.8, 13.2, 13.8, 8, oc=OL)
        rect(c, 2.8, 1.8, 5.0, 13.8, 7, oc=OL)
        rect(c, 5.6, 3.0, 12.4, 13.2, 6, oc=OL)
        rect(c, 5.6, 3.0, 12.4, 4.2, 5)
        rect(c, 7.0, 4.7, 11.0, 5.8, 3)
        rect(c, 7.0, 6.4, 10.2, 7.5, 3)
        rect(c, 7.0, 8.1, 11.0, 9.2, 3)
        rect(c, 7.0, 9.8, 9.4, 10.9, 3)
        rect(c, 9.6, 12.4, 10.8, 15.0, 10, oc=OL)
        for yy in (4.0, 7.2, 10.4):
            rect(c, 3.4, yy, 4.4, yy + 1.0, 12)
    elif name == "page_cogitator":
        cx0, cy0 = 8.0, 8.0
        for k in range(8):
            a = math.radians(k * 45)
            cap(c, cx0 + 4.0 * math.cos(a), cy0 + 4.0 * math.sin(a),
                cx0 + 6.6 * math.cos(a), cy0 + 6.6 * math.sin(a), 1.6, 5, oc=OL)
        ell(c, 8, 8, 5.2, 5.2, 5, oc=OL)
        ell(c, 8, 8, 3.6, 3.6, 3, oc=OL)
        ell(c, 8, 8, 1.6, 1.6, 14, oc=OL)
    return c


# ---------------------------------------------------------------- эмблема

def draw_emblem(size):
    c = Canvas(size, size, 96.0, 96.0)
    OL = 1
    k = 96.0 / size          # толщина обводки в безразмерных единицах под размер
    R = dict(OL=OL, WING=12, WINGSH=11, WINGH=13)
    for side in (-1, 1):
        for kk in range(4, -1, -1):
            t = math.radians(6.0 + kk * 10.0)
            a = (math.pi + t) if side < 0 else (2.0 * math.pi - t)
            bx = 48.0 + side * (3.0 + kk * 1.4)
            by = 48.0 + kk * 1.3
            L = 45.0 - kk * 4.2
            wdt = 6.8 - kk * 0.35
            cx0 = bx + math.cos(a) * L * 0.46
            cy0 = by + math.sin(a) * L * 0.46
            feather(c, cx0, cy0, a, L, wdt, R["WING"], R["WINGSH"], R["WINGH"], OL, os_=k)
        # плечо крыла: закрывает корни перьев
        ell(c, 48.0 + side * 19.0, 48.0, 12.0, 7.2, R["WING"], rot=-side * 0.30, oc=OL, o=1.2 * k)
        ell(c, 48.0 + side * 19.0, 46.6, 9.0, 3.6, R["WINGH"], rot=-side * 0.30)
        ell(c, 48.0 + side * 19.0, 50.4, 10.0, 3.0, R["WINGSH"], rot=-side * 0.30)
    drop(c, 48, 53.0, 13.0, 37.0, 9, oc=OL, o=1.5 * k)
    # тень слева и блик справа
    c.fill(p_drop(44.0, 55.0, 6.0, 18.0), 7)
    c.fill(p_drop(48, 53.0, 10.2, 29.0), 9)
    c.fill(p_drop(51.8, 50.0, 3.0, 9.0), 10)
    ell(c, 52.0, 44.0, 1.6, 2.6, 6, rot=-0.3)
    ell(c, 48.0, 33.0, 1.1, 2.0, 10)
    return c


# ---------------------------------------------------------------- прочее

def save_canvas(c, path, transparent=True):
    write_png(path, c.w, c.h, PALETTE, c.px,
              transparent=0 if transparent else None)


def make_preview_sheet(sprites):
    """Сетка 7 рангов (столбцы) x 6 состояний (строки) на фоне индекса 1."""
    cols, rows = len(RANKS), len(STATES)
    w, h = SPRITE_W * cols, SPRITE_H * rows
    px = bytearray([1]) * (w * h)
    for ri, rank in enumerate(RANKS):
        for si, state in enumerate(STATES):
            sp = sprites[(rank, state)].px
            ox, oy = ri * SPRITE_W, si * SPRITE_H
            for y in range(SPRITE_H):
                src = y * SPRITE_W
                dst = (oy + y) * w + ox
                for x in range(SPRITE_W):
                    v = sp[src + x]
                    if v != 0:
                        px[dst + x] = v
    return w, h, px


def make_preview_icons(icons, scale=2):
    cols = len(ICONS)
    w, h = cols * ICON_SIZE * scale, ICON_SIZE * scale
    px = bytearray([1]) * (w * h)
    for i, name in enumerate(ICONS):
        src = icons[name].px
        ox, oy = i * ICON_SIZE * scale, 0
        for y in range(ICON_SIZE):
            for x in range(ICON_SIZE):
                v = src[y * ICON_SIZE + x]
                if v == 0:
                    continue
                for sy in range(scale):
                    for sx in range(scale):
                        px[(oy + y * scale + sy) * w + ox + x * scale + sx] = v
    return w, h, px


def main():
    sprites = {}
    for rank in RANKS:
        for state in STATES:
            sprites[(rank, state)] = draw_sprite(rank, state)
            save_canvas(sprites[(rank, state)],
                        os.path.join(V3, "sprites", "sp_%s_%s.png" % (rank, state)))
    icons = {}
    for name in ICONS:
        icons[name] = draw_icon(name)
        save_canvas(icons[name], os.path.join(V3, "icons", "ic_%s.png" % name))
    emblems = {}
    for size in EMBLEM_SIZES:
        emblems[size] = draw_emblem(size)
        save_canvas(emblems[size], os.path.join(V3, "emblem", "emblem_ba_%d.png" % size))
    w, h, px = make_preview_sheet(sprites)
    write_png(os.path.join(V3, "preview_sheet.png"), w, h, PALETTE, px)
    w, h, px = make_preview_icons(icons)
    write_png(os.path.join(V3, "preview_icons.png"), w, h, PALETTE, px)
    manifest = {
        "version": 3, "task": "T-0050", "palette": [list(p) for p in PALETTE],
        "anchor": [48, 106],
        "sprites": [{"file": "sprites/sp_%s_%s.png" % (r, s), "rank": r, "state": s,
                     "w": SPRITE_W, "h": SPRITE_H}
                    for r in RANKS for s in STATES],
        "icons": [{"file": "icons/ic_%s.png" % n, "name": n,
                   "w": ICON_SIZE, "h": ICON_SIZE} for n in ICONS],
        "emblems": [{"file": "emblem/emblem_ba_%d.png" % sz, "name": "blood_angels",
                     "w": sz, "h": sz} for sz in EMBLEM_SIZES],
        "previews": [{"file": "preview_sheet.png", "w": len(RANKS) * SPRITE_W,
                      "h": len(STATES) * SPRITE_H},
                     {"file": "preview_icons.png", "w": len(ICONS) * ICON_SIZE * 2,
                      "h": ICON_SIZE * 2}],
    }
    with open(os.path.join(V3, "manifest_v3.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)
    print("sprites=%d icons=%d emblems=%d" % (len(sprites), len(icons), len(emblems)))


if __name__ == "__main__":
    main()
