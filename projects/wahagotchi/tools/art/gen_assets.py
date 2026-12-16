"""Этап 6: генератор собственных ассетов «Вахагочи» (без внешних библиотек).

Пишет PNG с индексированной палитрой 4bpp (16 цветов):
  assets/sprites/sp_<skin>_<variant>.png  96x96, tRNS: индекс 0 прозрачный
  assets/icons/ic_<name>.png              16x16, tRNS: индекс 0 прозрачный
  assets/backgrounds/bg_<sector>.png      240x240, 16 цветов
  assets/manifest.json — перечень, якоря, палитры, размеры.

Спрайты: 4 скина x (4 ступени x 3 состояния Изъяна + Рота Смерти + дредноут) = 56.
Все пиксели — свои, процедурная пиксель-арт заглушка заменена на ассеты.
"""
import json
import os
import random
import struct
import zlib

ROOT = "C:/Users/dobde/projects/wahagotchi"
A = os.path.join(ROOT, "assets")
SKINS = ["blood_angels", "flesh_tearers", "angels_vermillion", "lamenters"]
STATES = ["calm", "thirst", "rage"]
SECTORS = ["reactor", "hive", "cathedral", "flooded", "bridge", "warp"]
SPRITE_W = SPRITE_H = 96
ICON_SIZE = 16
BG_SIZE = 240


# ---------- PNG (индексированный, 4 bpp) ----------

def png_chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data) & 0xFFFFFFFF)


def write_png(path, w, h, palette, pixels, transparent=None):
    """palette: список (r,g,b), ровно 16; pixels: bytearray(w*h) индексы 0..15."""
    depth = 4
    ct = 3
    ihdr = struct.pack(">IIBBBBB", w, h, depth, ct, 0, 0, 0)
    plte = b"".join(bytes(c) for c in palette[:16])
    trns = bytes([0] + [255] * 15) if transparent is not None else None
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        row = pixels[y * w:(y + 1) * w]
        for x in range(0, w, 2):
            hi = row[x] & 0x0F
            lo = (row[x + 1] & 0x0F) if x + 1 < w else 0
            raw.append((hi << 4) | lo)
    out = b"\x89PNG\r\n\x1a\n" + png_chunk(b"IHDR", ihdr) + png_chunk(b"PLTE", plte)
    if trns is not None:
        out += png_chunk(b"tRNS", trns)
    out += png_chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + png_chunk(b"IEND", b"")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(out)


class Canvas:
    def __init__(self, w, h):
        self.w = w
        self.h = h
        self.px = bytearray(w * h)

    def p(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y * self.w + x] = c

    def rect(self, x0, y0, x1, y1, c):
        for y in range(y0, y1 + 1):
            for x in range(x0, x1 + 1):
                self.p(x, y, c)

    def frame(self, x0, y0, x1, y1, c):
        for x in range(x0, x1 + 1):
            self.p(x, y0, c)
            self.p(x, y1, c)
        for y in range(y0, y1 + 1):
            self.p(x0, y, c)
            self.p(x1, y, c)

    def disc(self, cx, cy, r, c):
        for y in range(cy - r, cy + r + 1):
            for x in range(cx - r, cx + r + 1):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r:
                    self.p(x, y, c)

    def line(self, x0, y0, x1, y1, c):
        dx = abs(x1 - x0)
        dy = -abs(y1 - y0)
        sx = 1 if x0 < x1 else -1
        sy = 1 if y0 < y1 else -1
        err = dx + dy
        while True:
            self.p(x0, y0, c)
            if x0 == x1 and y0 == y1:
                break
            e2 = 2 * err
            if e2 >= dy:
                err += dy
                x0 += sx
            if e2 <= dx:
                err += dx
                y0 += sy

    def cross(self, cx, cy, r, c):
        for i in range(-r, r + 1):
            self.rect(cx + i - 1, cy + i - 1, cx + i, cy + i, c)
            self.rect(cx + i - 1, cy - i - 1, cx + i, cy - i, c)


# ---------- палитры ----------

def sprite_palette(skin, state, variant):
    # 0 прозрачный; 1 контур; 2 броня; 3 тень; 4 свет; 5 кант; 6 тёмный кант;
    # 7 сталь; 8 сталь свет; 9 глаза; 10 кожа/ткань; 11 кость; 12 кровь/акцент;
    # 13 крылья свет; 14 крылья тень; 15 белый/чекер
    pal = [
        (0, 0, 0), (11, 13, 18),
        (172, 24, 28), (104, 14, 18), (214, 58, 54),
        (232, 190, 72), (150, 112, 32),
        (108, 112, 120), (168, 174, 184),
        (110, 230, 140), (62, 48, 40), (214, 200, 170), (210, 28, 36),
        (246, 238, 212), (196, 180, 140), (244, 244, 244),
    ]
    if skin == "flesh_tearers":
        pal[2], pal[3], pal[4] = (126, 20, 26), (70, 10, 14), (166, 44, 48)
        pal[5], pal[6] = (36, 36, 40), (16, 16, 18)
        pal[11], pal[13], pal[14] = (222, 208, 178), (230, 220, 190), (170, 156, 128)
    elif skin == "angels_vermillion":
        pal[2], pal[3], pal[4] = (214, 86, 28), (140, 48, 14), (246, 132, 58)
        pal[5], pal[6] = (246, 224, 178), (186, 150, 104)
        pal[13], pal[14] = (250, 242, 224), (208, 190, 160)
    elif skin == "lamenters":
        pal[2], pal[3], pal[4] = (232, 200, 44), (164, 132, 20), (252, 232, 112)
        pal[5], pal[6] = (246, 246, 246), (28, 28, 32)
        pal[12] = (210, 28, 36)

    # Глаза по состоянию Изъяна.
    pal[9] = {0: (110, 230, 140), 1: (255, 190, 50), 2: (255, 60, 40)}[state]

    variant_kind = variant
    if variant_kind == "stage4":
        # Сангвинарная гвардия: золотой доспех.
        pal[2], pal[3], pal[4] = (220, 176, 54), (150, 110, 24), (252, 220, 120)
        pal[5], pal[6] = (250, 238, 190), (176, 150, 80)
    elif variant_kind == "dc":
        pal[2], pal[3], pal[4] = (24, 24, 30), (10, 10, 14), (52, 52, 60)
        pal[5], pal[6] = (206, 30, 34), (140, 16, 20)
        pal[9], pal[12] = (255, 50, 40), (206, 30, 34)
        pal[13], pal[14] = (86, 86, 94), (40, 40, 46)
    elif variant_kind == "dread":
        pal[9] = (255, 50, 40)
        pal[2], pal[3], pal[4] = (pal[2][0] * 9 // 10, pal[2][1] * 3 // 4, pal[2][2] * 3 // 4), \
                                 (pal[3][0] * 3 // 4, pal[3][1] * 3 // 4, pal[3][2] * 3 // 4), pal[2]
    return pal


# ---------- спрайты 96x96 ----------

def draw_marine(c, variant, state, skin):
    # Ноги
    if variant == "stage1":
        c.rect(37, 64, 46, 82, 2)
        c.rect(50, 64, 59, 82, 2)
        c.rect(36, 82, 47, 88, 10)
        c.rect(49, 82, 60, 88, 10)
        c.rect(37, 70, 46, 71, 5)
    else:
        c.rect(34, 62, 45, 82, 2)
        c.rect(51, 62, 62, 82, 2)
        c.rect(34, 62, 36, 82, 3)
        c.rect(51, 62, 53, 82, 3)
        c.rect(34, 69, 45, 70, 5)
        c.rect(51, 69, 62, 70, 5)
        c.rect(32, 82, 47, 89, 10)
        c.rect(49, 82, 64, 89, 10)
        c.rect(32, 88, 47, 89, 1)
        c.rect(49, 88, 64, 89, 1)
        # колени-блики
        c.rect(40, 75, 43, 78, 4)
        c.rect(52, 75, 55, 78, 4)

    # Торс
    if variant == "stage1":
        c.rect(37, 40, 59, 63, 2)
        c.rect(37, 40, 39, 63, 3)
        c.rect(44, 43, 52, 49, 5)      # нагрудник
        c.rect(40, 58, 56, 61, 10)     # ремень
    else:
        c.rect(33, 38, 63, 63, 2)
        c.rect(33, 38, 36, 63, 3)
        c.rect(40, 40, 56, 47, 5)      # нагрудник-кант
        c.rect(43, 42, 53, 45, 6)
        c.rect(38, 52, 58, 56, 3)      # пресс-пластина
        c.rect(36, 58, 60, 62, 10)     # ремень
        c.rect(46, 58, 50, 62, 5)

    # Ранец / прыжковый ранец
    if variant in ("stage2", "stage3", "dc"):
        c.rect(36, 26, 60, 38, 3)
        c.rect(40, 27, 45, 35, 7)
        c.rect(51, 27, 56, 35, 7)
        c.rect(40, 27, 45, 28, 8)
        c.rect(51, 27, 56, 28, 8)
    if variant == "stage3":
        c.rect(24, 22, 36, 36, 3)
        c.rect(60, 22, 72, 36, 3)
        c.rect(26, 26, 34, 31, 7)
        c.rect(62, 26, 70, 31, 7)
        c.rect(27, 33, 33, 35, 9)
        c.rect(63, 33, 69, 35, 9)

    # Наплечники
    if variant == "stage1":
        c.disc(33, 44, 7, 2)
        c.disc(33, 44, 7, 0)
        c.rect(27, 40, 39, 48, 2)
        c.rect(27, 40, 39, 41, 5)
    else:
        big = 6 if variant in ("stage3", "dc") else 0
        lx0, lx1 = 28 - 12 - big // 2, 44 - 12 - big // 2 + 16
        lx0, lx1 = 16 - big, 33
        rx0, rx1 = 63, 80 + big
        c.rect(lx0, 30, lx1, 54, 2)
        c.rect(rx0, 30, rx1, 54, 2)
        c.rect(lx0, 30, lx1, 33, 5)
        c.rect(rx0, 51, rx1, 54, 5)
        c.rect(lx0, 30, lx0 + 1, 54, 3)
        c.rect(rx1 - 1, 30, rx1, 54, 3)
        c.rect(lx0 + 4, 37, lx0 + 12, 45, 4) if lx0 + 12 < lx1 - 2 else None
        c.rect(rx0 + 4, 37, rx0 + 10, 45, 4) if rx0 + 10 < rx1 - 2 else None
        if skin == "lamenters":
            for yy in range(3):
                for xx in range(3):
                    col = 15 if ((xx + yy) % 2 == 0) else 1
                    c.rect(lx0 + 3 + xx * 4, 36 + yy * 4, lx0 + 5 + xx * 4, 38 + yy * 4, col)
                    c.rect(rx0 + 3 + xx * 4, 36 + yy * 4, rx0 + 5 + xx * 4, 38 + yy * 4, col)
            c.rect(rx0 + 8, 44, rx0 + 10, 50, 12)
        if variant == "dc":
            c.cross((lx0 + lx1) // 2, 42, 5, 5)
            c.cross((rx0 + rx1) // 2, 42, 5, 5)

    # Голова / шлем
    hy = 26 if variant != "stage1" else 28
    c.disc(48, hy, 9, 2)
    c.rect(40, hy + 1, 56, hy + 8, 3)
    c.rect(43, hy + 1, 53, hy + 6, 1)      # лицевая пластина
    c.rect(44, hy + 3, 47, hy + 4, 9)      # глаза
    c.rect(49, hy + 3, 52, hy + 4, 9)
    c.rect(45, hy + 7, 51, hy + 8, 7)      # решётка
    c.rect(46, hy - 7, 50, hy - 4, 5)      # гребень
    if variant == "stage4":
        c.disc(48, hy - 6, 13, 5)
        c.disc(48, hy - 6, 11, 0)
        c.rect(0, 0, 0, 0, 0)

    # Оружие
    if variant in ("stage2", "stage3", "stage4", "dc"):
        c.rect(66, 52, 90, 58, 7)
        c.rect(66, 52, 90, 53, 8)
        c.rect(84, 56, 91, 62, 3)
        c.rect(68, 58, 74, 64, 3)
        c.rect(60, 56, 66, 60, 10)
    else:
        c.rect(62, 54, 84, 57, 7)
        c.rect(66, 58, 70, 63, 10)

    if variant == "stage4":
        # Крылья
        for side in (0, 1):
            for k in range(4):
                x0 = 2 + k * 4 if side == 0 else 94 - k * 4
                x1 = 26 - k * 2 if side == 0 else 70 + k * 2
                c.rect(min(x0, x1), 20 + k * 9, max(x0, x1), 28 + k * 9, 13 if k % 2 == 0 else 14)
            c.rect(2 if side == 0 else 86, 18, 14 if side == 0 else 94, 56, 14)

    if state >= 1:
        c.rect(33, 46, 35, 53, 12)
        c.rect(60, 46, 62, 53, 12)
    if state == 2:
        c.rect(36, 63, 40, 66, 12)
        c.rect(54, 63, 58, 66, 12)
        c.rect(42, 34, 46, 35, 12)


def draw_dread(c, state):
    c.rect(22, 22, 74, 80, 2)
    c.rect(22, 22, 26, 80, 3)
    c.rect(22, 22, 74, 26, 4)
    c.rect(30, 30, 66, 64, 1)          # саркофаг
    c.rect(34, 36, 62, 54, 3)
    c.rect(38, 42, 46, 46, 9)          # глаза
    c.rect(50, 42, 58, 46, 9)
    c.rect(34, 56, 62, 58, 7)
    c.rect(42, 60, 54, 64, 7)
    c.rect(8, 34, 24, 68, 3)           # левая рука-орудие
    c.rect(4, 44, 12, 52, 7)
    c.rect(74, 34, 90, 68, 3)
    c.rect(84, 44, 92, 54, 7)
    c.rect(26, 80, 44, 90, 3)
    c.rect(52, 80, 70, 90, 3)
    c.rect(26, 88, 44, 90, 1)
    c.rect(52, 88, 70, 90, 1)
    c.rect(22, 54, 26, 66, 5)
    c.rect(70, 54, 74, 66, 5)
    if state >= 2:
        c.rect(38, 48, 58, 50, 12)


def gen_sprites(manifest):
    total = 0
    for skin in SKINS:
        variants = [("stage1", 1, s) for s in range(3)] + \
                   [("stage2", 2, s) for s in range(3)] + \
                   [("stage3", 3, s) for s in range(3)] + \
                   [("stage4", 4, s) for s in range(3)] + \
                   [("dc", 0, 2), ("dread", 0, 0)]
        for vname, stage, state in variants:
            c = Canvas(SPRITE_W, SPRITE_H)
            pal = sprite_palette(skin, state, vname)
            if vname == "dread":
                draw_dread(c, state)
            else:
                draw_marine(c, vname, state, skin)
            fname = "sp_%s_%s%s.png" % (skin, vname, ("_%d" % state) if vname.startswith("stage") else "")
            path = os.path.join(A, "sprites", fname)
            write_png(path, SPRITE_W, SPRITE_H, pal, c.px, transparent=0)
            total += os.path.getsize(path)
            manifest["sprites"].append({
                "file": "sprites/" + fname, "skin": skin, "variant": vname,
                "stage": stage, "state": state if vname not in ("dc",) else 2,
                "w": SPRITE_W, "h": SPRITE_H, "anchor": [48, 88],
            })
    return total


# ---------- иконки 16x16 ----------

ICON_PAL = [
    (0, 0, 0), (11, 13, 18), (244, 244, 240), (232, 190, 72), (214, 44, 48),
    (110, 220, 140), (120, 190, 230), (150, 158, 170), (72, 78, 90),
    (246, 232, 196), (255, 150, 50), (170, 90, 210), (120, 230, 230),
    (150, 100, 60), (200, 206, 214), (150, 24, 30),
]


def gen_icons(manifest):
    icons = []
    names = ["order", "mission", "feed", "heal", "art", "chalice", "train", "unit_card",
             "reliquary", "chronicle", "settings", "back", "equip_bolter", "equip_flamer",
             "equip_hammer", "blip"]
    for idx, name in enumerate(names):
        c = Canvas(16, 16)
        i = idx
        if i == 0:      # приказ дня — свиток
            c.rect(3, 2, 12, 14, 9); c.frame(3, 2, 12, 14, 3)
            for y in (5, 7, 9, 11): c.rect(5, y, 10, y, 1)
        elif i == 1:    # зачистка — радар
            c.disc(8, 8, 6, 1); c.disc(8, 8, 5, 5); c.disc(8, 8, 2, 1)
            c.line(8, 2, 8, 14, 5); c.line(2, 8, 14, 8, 5); c.line(8, 8, 12, 4, 2)
        elif i == 2:    # кормить — миска
            c.rect(2, 7, 13, 12, 7); c.rect(3, 7, 12, 9, 3); c.rect(4, 12, 11, 13, 8)
            c.line(5, 3, 5, 5, 14); c.line(8, 2, 8, 5, 14); c.line(11, 3, 11, 5, 14)
        elif i == 3:    # лечить — крест
            c.rect(6, 2, 9, 13, 2); c.rect(2, 6, 13, 9, 2); c.frame(6, 2, 9, 13, 4)
            c.rect(6, 6, 9, 9, 4)
        elif i == 4:    # искусство — холст и кисть
            c.frame(2, 3, 10, 11, 3); c.rect(3, 4, 9, 10, 1)
            c.line(12, 2, 7, 8, 14); c.rect(11, 2, 13, 4, 2); c.rect(5, 8, 7, 10, 4)
        elif i == 5:    # красная чаша
            c.rect(3, 3, 12, 6, 3); c.rect(4, 4, 11, 5, 4); c.rect(6, 7, 9, 2, 0) if False else None
            c.rect(6, 7, 9, 9, 3); c.rect(7, 10, 8, 12, 3); c.rect(4, 13, 11, 14, 3)
        elif i == 6:    # тренировка — штанга
            c.rect(2, 5, 4, 11, 14); c.rect(11, 5, 13, 11, 14); c.rect(4, 7, 11, 8, 7)
            c.rect(1, 6, 1, 10, 8); c.rect(14, 6, 14, 10, 8)
        elif i == 7:    # карточка бойца
            c.frame(1, 3, 14, 12, 2); c.disc(5, 7, 2, 3); c.rect(4, 9, 6, 11, 4)
            c.rect(8, 5, 13, 5, 7); c.rect(8, 8, 12, 8, 7); c.rect(8, 10, 11, 10, 7)
        elif i == 8:    # реликварий — сундук
            c.rect(2, 5, 13, 12, 13); c.rect(2, 5, 13, 8, 3); c.frame(2, 5, 13, 12, 1)
            c.rect(7, 7, 8, 10, 3); c.rect(3, 8, 12, 8, 8)
        elif i == 9:    # хроника — книга
            c.rect(1, 3, 7, 12, 9); c.rect(8, 3, 14, 12, 9); c.line(7, 3, 7, 12, 1)
            c.line(8, 3, 8, 12, 1)
            for y in (6, 8, 10): c.rect(3, y, 6, y, 1); c.rect(9, y, 12, y, 1)
        elif i == 10:   # настройки — шестерня
            c.disc(8, 8, 4, 7); c.disc(8, 8, 2, 1)
            c.rect(7, 2, 8, 3, 7); c.rect(7, 12, 8, 13, 7)
            c.rect(2, 7, 3, 8, 7); c.rect(12, 7, 13, 8, 7)
        elif i == 11:   # назад — стрелка
            c.rect(3, 7, 13, 8, 2); c.line(7, 4, 3, 7, 2); c.line(3, 8, 7, 12, 2)
            c.line(4, 4, 3, 7, 2); c.line(4, 12, 3, 8, 2)
        elif i == 12:   # болтер
            c.rect(2, 6, 12, 8, 7); c.rect(10, 7, 14, 9, 8); c.rect(5, 9, 7, 12, 13)
            c.rect(4, 5, 8, 6, 8)
        elif i == 13:   # огнемёт
            c.rect(3, 6, 10, 9, 4); c.rect(10, 7, 13, 8, 7); c.rect(4, 4, 6, 5, 10)
            c.rect(12, 5, 14, 6, 10); c.rect(13, 3, 15, 4, 10)
        elif i == 14:   # молот и щит
            c.rect(4, 2, 8, 5, 3); c.rect(5, 6, 6, 12, 7)
            c.disc(11, 9, 4, 7); c.frame(8, 6, 14, 12, 8); c.rect(10, 8, 12, 10, 3)
        else:           # блип — знак вопроса
            c.rect(5, 3, 10, 4, 3); c.rect(9, 5, 10, 7, 3); c.rect(7, 8, 8, 9, 3)
            c.rect(7, 11, 8, 12, 3)
        fname = "ic_%02d_%s.png" % (idx, name)
        path = os.path.join(A, "icons", fname)
        write_png(path, ICON_SIZE, ICON_SIZE, ICON_PAL, c.px, transparent=0)
        manifest["icons"].append({"file": "icons/" + fname, "name": name,
                                  "w": ICON_SIZE, "h": ICON_SIZE})


# ---------- фоны 240x240 ----------

def bg_palette(kind):
    p = [(0, 0, 0)] * 16
    if kind == "reactor":
        base = [(4, 8, 12), (10, 20, 26), (16, 34, 42), (24, 52, 62), (36, 80, 90),
                (60, 120, 126), (110, 190, 170), (160, 230, 150), (220, 250, 180),
                (46, 56, 66), (70, 84, 96), (100, 116, 128), (150, 160, 90), (200, 180, 60),
                (120, 30, 26), (40, 90, 120)]
    elif kind == "hive":
        base = [(8, 4, 10), (18, 10, 20), (30, 16, 30), (46, 24, 42), (66, 34, 52),
                (92, 48, 66), (120, 66, 78), (150, 90, 90), (190, 130, 110),
                (60, 90, 50), (90, 140, 60), (140, 200, 80), (200, 240, 120),
                (60, 40, 70), (100, 70, 110), (150, 110, 160)]
    elif kind == "cathedral":
        base = [(6, 6, 10), (14, 12, 18), (24, 20, 28), (38, 30, 38), (56, 44, 48),
                (80, 64, 60), (110, 90, 78), (146, 120, 96), (190, 160, 124),
                (230, 200, 160), (120, 26, 30), (190, 50, 44), (40, 70, 130),
                (70, 110, 190), (200, 160, 50), (150, 120, 40)]
    elif kind == "flooded":
        base = [(4, 10, 12), (10, 22, 24), (16, 36, 38), (24, 52, 52), (34, 70, 66),
                (48, 90, 82), (68, 112, 100), (96, 140, 124), (140, 180, 160),
                (70, 54, 40), (100, 76, 52), (136, 104, 70), (176, 140, 96),
                (60, 30, 20), (120, 60, 30), (30, 90, 100)]
    elif kind == "bridge":
        base = [(4, 8, 18), (10, 18, 36), (16, 28, 56), (24, 42, 80), (36, 60, 106),
                (56, 86, 136), (86, 120, 170), (126, 160, 200), (176, 206, 230),
                (30, 36, 50), (48, 56, 74), (74, 86, 106), (110, 124, 146),
                (70, 220, 140), (240, 190, 70), (220, 60, 50)]
    else:  # warp
        base = [(8, 2, 14), (18, 6, 26), (30, 10, 42), (46, 14, 62), (70, 20, 88),
                (100, 30, 120), (140, 50, 150), (180, 80, 180), (230, 140, 220),
                (250, 210, 250), (40, 20, 70), (90, 40, 120), (150, 90, 190),
                (20, 60, 90), (60, 140, 180), (120, 220, 240)]
    return base


def gen_backgrounds(manifest):
    total = 0
    for kind in SECTORS:
        rnd = random.Random("wah-bg-" + kind)
        c = Canvas(BG_SIZE, BG_SIZE)
        pal = bg_palette(kind)
        # фон: вертикальные полосы-градиент
        for y in range(BG_SIZE):
            for x in range(BG_SIZE):
                if y < 24:
                    idx = 1
                elif y < 200:
                    idx = 2 + ((y - 24) * 3) // 176
                    if (x + y) % 37 == 0:
                        idx += 1
                else:
                    idx = 1
                c.p(x, y, idx)
        if kind == "reactor":
            c.disc(120, 110, 62, 3); c.disc(120, 110, 48, 4)
            c.disc(120, 110, 34, 6); c.disc(120, 110, 22, 7); c.disc(120, 110, 12, 8)
            for x in (26, 44, 196, 214):
                c.rect(x, 24, x + 10, 200, 9); c.rect(x + 2, 24, x + 3, 200, 10)
            for y in (60, 140):
                c.rect(10, y, 230, y + 6, 9); c.rect(10, y, 230, y, 10)
            for x in range(80, 161, 16):
                c.rect(x, 182, x + 8, 196, 12)
                c.rect(x, 186, x + 8, 188, 13)
            for i in range(40):
                x = rnd.randrange(8, 232); y = rnd.randrange(28, 196)
                c.p(x, y, 11)
        elif kind == "hive":
            for i in range(9):
                x = 16 + i * 26
                c.line(x, 24, 120 + (x - 120) // 3, 200, 4)
                c.line(x + 6, 24, x + 2, 200, 5)
            for (x, y, r) in ((60, 150, 18), (120, 172, 22), (182, 148, 16), (96, 110, 12)):
                c.disc(x, y, r, 9); c.disc(x, y, r - 5, 10); c.disc(x, y - 2, r - 10, 12)
                c.disc(x, y - 2, max(1, r - 16), 13)
            for i in range(30):
                x = rnd.randrange(100, 150); y = rnd.randrange(30, 180)
                c.p(x, y, 14)
        elif kind == "cathedral":
            for x in (28, 72, 168, 212):
                c.rect(x, 24, x + 12, 200, 4); c.rect(x + 2, 24, x + 4, 200, 6)
                c.disc(x + 6, 30, 14, 5); c.disc(x + 6, 30, 10, 2)
            for (x, col, col2) in ((96, 10, 11), (120, 14, 15), (144, 12, 13)):
                c.rect(x, 44, x + 18, 120, 1)
                c.rect(x + 2, 46, x + 16, 118, col)
                c.rect(x + 5, 50, x + 13, 70, col2)
                c.rect(x + 2, 90, x + 16, 118, col2)
            c.rect(100, 140, 140, 200, 5); c.disc(120, 140, 20, 6)
            c.rect(112, 148, 128, 186, 3)
        elif kind == "flooded":
            c.rect(0, 150, 240, 200, 3)
            for y in range(150, 200, 6):
                for x in range((y // 6) % 12, 240, 12):
                    c.line(x, y, x + 5, y, 4)
            for x in (40, 190):
                c.rect(x, 24, x + 14, 200, 9); c.rect(x + 3, 24, x + 5, 200, 10)
            c.rect(0, 74, 240, 82, 9); c.rect(0, 76, 240, 78, 10)
            for x in range(12, 240, 22):
                c.rect(x, 82, x + 4, 142, 10)
            c.rect(0, 140, 240, 146, 11); c.rect(0, 140, 240, 141, 12)
            for i in range(26):
                c.p(rnd.randrange(0, 240), rnd.randrange(152, 198), 7)
            for y in (30, 52, 118):
                c.rect(60, y, 180, y + 3, 13)
        elif kind == "bridge":
            for (x0, x1) in ((16, 100), (140, 224)):
                c.rect(x0, 40, x1, 120, 1); c.frame(x0, 40, x1, 120, 5)
                for i in range(40):
                    c.p(rnd.randrange(x0 + 2, x1 - 1), rnd.randrange(42, 118), 8)
            c.rect(0, 130, 240, 200, 9)
            for x in (24, 76, 164, 200):
                c.rect(x, 150, x + 24, 176, 10); c.rect(x + 2, 152, x + 22, 160, 1)
                c.rect(x + 4, 164, x + 10, 170, 13); c.rect(x + 14, 164, x + 20, 170, 14 if x < 120 else 15)
            c.rect(104, 142, 136, 180, 11); c.rect(112, 132, 128, 148, 12)
            c.rect(0, 188, 240, 200, 10)
        else:
            c.disc(120, 112, 56, 4); c.disc(120, 112, 44, 5); c.disc(120, 112, 30, 6)
            c.disc(120, 112, 16, 8); c.disc(120, 112, 6, 9)
            for i in range(14):
                x0 = rnd.randrange(10, 70); y0 = rnd.randrange(30, 190)
                c.line(x0, y0, x0 + rnd.randrange(20, 60), y0 + rnd.randrange(-30, 30), 15)
                c.line(x0 + 4, y0, x0 + rnd.randrange(20, 50), y0 + rnd.randrange(-20, 20), 8)
            for i in range(18):
                x = rnd.randrange(8, 232); y = rnd.randrange(28, 196)
                c.rect(x, y, x + rnd.randrange(2, 8), y + rnd.randrange(1, 4), 11)
            for x in range(20, 220, 30):
                c.rect(x, 24, x + 2, 200, 3)
        fname = "bg_%s.png" % kind
        path = os.path.join(A, "backgrounds", fname)
        write_png(path, BG_SIZE, BG_SIZE, pal, c.px)
        total += os.path.getsize(path)
        manifest["backgrounds"].append({"file": "backgrounds/" + fname, "sector": kind,
                                        "w": BG_SIZE, "h": BG_SIZE})
    return total


def main():
    # чистим старые png
    for sub in ("sprites", "icons", "backgrounds"):
        d = os.path.join(A, sub)
        os.makedirs(d, exist_ok=True)
        for f in os.listdir(d):
            if f.endswith(".png"):
                os.remove(os.path.join(d, f))
    manifest = {"version": 1, "sprites": [], "icons": [], "backgrounds": []}
    total = gen_sprites(manifest)
    gen_icons(manifest)
    total += gen_backgrounds(manifest)
    for sub in ("sprites", "icons", "backgrounds"):
        d = os.path.join(A, sub)
        for f in os.listdir(d):
            if f.endswith(".png"):
                total += os.path.getsize(os.path.join(d, f))
    manifest["total_png_bytes"] = total
    with open(os.path.join(A, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)
        f.write("\n")
    print("sprites=%d icons=%d backgrounds=%d png_bytes=%d" % (
        len(manifest["sprites"]), len(manifest["icons"]), len(manifest["backgrounds"]), total))


if __name__ == "__main__":
    main()
