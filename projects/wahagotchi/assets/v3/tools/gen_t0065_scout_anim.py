#!/usr/bin/env python3
"""T-0065 (переделка): пилот «арт-фёрст» анимаций 6 состояний — Скаут.

Каждый кадр рисуется ЦЕЛЬНЫМ на высоком разрешении (канва 256x272, как
утверждённый visual/base_roster/01_scout.png), а затем прогоняется через тот же
пайплайн, что T-0055 (gen_assets_v3_roster): quantize в палитру v3 ->
downscale голосованием по ячейке без сглаживания (majority_scale) ->
медианный фильтр 3x3 -> 1 px контур индексом 2 -> 96x112.

Правки состояний делаются по высокому разрешению: меняется поза (наклон/
оседание/колено), перерисовываются руки, колено, чаша в руках, рана с кровью,
угольная броня, наплечник-механизм и сварка, нимб-кольцо, дым, линзы и т.д.
Готовый 96x112 не двигается строками как основа.

Состояния (visual/v3/t0065/frames/scout_<state>_<n>.png):
  calm     4 кадра — дыхание (корпус +/-1 px, кивок, визор ярче на вдохе)
  repair   4 кадра — снятая пластина -> открытый механизм на плече, сварка:
                      горячая точка + искры у шва;
  pray     4 кадра — поза «колено» (ноги перерисованы по высокому разрешению),
                      нимб-кольцо (без луча), наклон головы, дым 2-3 px;
  chalice  3 кадра — подвариант: колено, чаша 10x12 в руках, вино видно,
                      алые искры;
  thirst   4 кадра — сгорбленность/наклон, алые линзы, капли крови, контраст;
  rage     4 кадра — угольная броня 3 ступени, алые линзы, крупные кресты на
                      наплечниках, замах/удар/возврат;
  wounded  4 кадра — сколотая пластина и тёмная пробоина, потёк/капли крови,
                      корпус просел, визор тускнеет.

Запуск (из корня проекта):
  python assets/v3/tools/gen_t0065_scout_anim.py [путь_к visual/base_roster]
Результат:
  visual/v3/t0065/frames/scout_<state>_<n>.png + ..._x3.png,
  visual/v3/t0065/scout_<state>.gif (3x, loop=0, 120-250 мс/кадр),
  visual/v3/t0065/scout_states_sheet.png (все кадры, 3x),
  visual/v3/t0065/manifest_t0065.json.
"""
import json
import math
import os
import sys

from PIL import Image, ImageChops, ImageDraw

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
PROJECT = os.path.dirname(os.path.dirname(V3))
OUT = os.path.join(PROJECT, "visual", "v3", "t0065")
sys.path.insert(0, HERE)

import gen_assets_v3_roster as r55  # noqa: E402
from gen_assets_v3_ref import (PALETTE, SPRITE_W, SPRITE_H, ANCHOR_Y,  # noqa: E402
                               quant, write_png)

W, H = SPRITE_W, SPRITE_H
SW, SH = 256, 272          # высокое разрешение = исходник 01_scout.png
WAIST = 152                # линия пояса/бёдер в source-координатах
P = [tuple(c) + (255,) for c in PALETTE]
T = (0, 0, 0, 0)
RGB2IDX = {tuple(c): i for i, c in enumerate(PALETTE)}

ORDER = ["calm", "repair", "pray", "chalice", "thirst", "rage", "wounded"]
DUR = {
    "calm": [250, 250, 250, 250],
    "repair": [220, 160, 160, 220],
    "pray": [240, 220, 220, 240],
    "chalice": [220, 200, 230],
    "thirst": [170, 150, 150, 170],
    "rage": [160, 130, 120, 170],
    "wounded": [230, 220, 220, 230],
}
TITLES = {
    "calm": "CALM", "repair": "REPAIR", "pray": "PRAY", "chalice": "PRAY CHALICE",
    "thirst": "THIRST", "rage": "RAGE DC", "wounded": "WOUNDED",
}


# ---------------------------------------------------------------- высокое разрешение


def load_base(src_dir):
    """01_scout.png -> RGBA-канва 256x272, цвета приведены к палитре v3."""
    w, h, px = r55.read_rgba(os.path.join(src_dir, "01_scout.png"))
    im = Image.new("RGBA", (w, h), T)
    ip = im.load()
    for i, v in enumerate(px):
        if v:
            ip[i % w, i // w] = P[v]
    return im


def poly(im, pts, fill, outline=None):
    ImageDraw.Draw(im).polygon([(int(x), int(y)) for x, y in pts],
                               fill=P[fill],
                               outline=P[outline] if outline is not None else None)


def rect(im, x0, y0, x1, y1, fill=None, outline=None, width=1):
    ImageDraw.Draw(im).rectangle([int(x0), int(y0), int(x1), int(y1)],
                                 fill=P[fill] if fill is not None else None,
                                 outline=P[outline] if outline is not None else None,
                                 width=width)


def ell(im, cx, cy, rx, ry, fill=None, outline=None, width=1):
    ImageDraw.Draw(im).ellipse([int(cx - rx), int(cy - ry), int(cx + rx), int(cy + ry)],
                               fill=P[fill] if fill is not None else None,
                               outline=P[outline] if outline is not None else None,
                               width=width)


def line(im, pts, fill, width=1):
    ImageDraw.Draw(im).line([(int(x), int(y)) for x, y in pts], fill=P[fill], width=width)


def erase_rect(im, x0, y0, x1, y1):
    ImageDraw.Draw(im).rectangle([int(x0), int(y0), int(x1), int(y1)], fill=T)


def move_head(im, dx=0, dy=0, box=(62, 2, 142, 58)):
    """Кивок: голова (в высоком разрешении) сдвигается и вставляется обратно."""
    if dx == 0 and dy == 0:
        return im
    x0, y0, x1, y1 = box
    head = im.crop((x0, y0, x1 + 1, y1 + 1))
    erase_rect(im, x0, y0, x1, y1)
    im.paste(head, (x0 + dx, y0 + dy), head)
    return im


def visor(im, mode, box=(74, 24, 136, 48)):
    """Визор: 0 — как есть; 1 — ярче; 2 — вспышка; 3 — тускнеет; 4 — погас."""
    ip = im.load()
    maps = {
        1: {15: 14, 14: 6},
        2: {15: 6, 14: 6},
        3: {14: 15, 15: 3},
        4: {14: 3, 15: 3},
        5: {14: 15, 15: 15},
    }
    m = maps.get(mode)
    if not m:
        return im
    x0, y0, x1, y1 = box
    for y in range(y0, y1 + 1):
        for x in range(x0, x1 + 1):
            r, g, b, a = ip[x, y]
            if a and (r, g, b) in RGB2IDX:
                si = RGB2IDX[(r, g, b)]
                if si in m:
                    ip[x, y] = P[m[si]]
    return im


def compose(base, dx=0, dy=0, angle=0.0, cut=WAIST, pivot=(104, 150),
            upper_proc=None):
    """Разрезать по поясу: низ неподвижен, верх сдвигается/поворачивается."""
    ls = max(0, cut + 1 + min(0, dy))
    lower = Image.new("RGBA", (SW, SH), T)
    lower.paste(base.crop((0, ls, SW, SH)), (0, ls))
    upper = Image.new("RGBA", (SW, SH), T)
    upper.paste(base.crop((0, 0, SW, cut + 1)), (0, 0))
    if upper_proc:
        upper = upper_proc(upper)
    if angle:
        upper = upper.rotate(angle, Image.NEAREST, center=pivot, fillcolor=T)
    shifted = Image.new("RGBA", (SW, SH), T)
    shifted.paste(upper, (dx, dy), upper)
    return Image.alpha_composite(lower, shifted)


def to_sprite(im):
    """Высокое разрешение -> палитра v3 -> majority_scale T-0055 -> контур -> 96x112."""
    w, h = im.size
    ip = im.load()
    idx = bytearray(w * h)
    for y in range(h):
        row = y * w
        for x in range(w):
            r, g, b, a = ip[x, y]
            if a >= 128:
                idx[row + x] = RGB2IDX.get((r, g, b), quant((r, g, b)))
    fig, fw, fh = r55.crop_bbox(idx, w, h)
    small, ow, oh = r55.majority_scale(fig, fw, fh, 100)
    small = r55.median3(small, ow, oh)
    ox = (W - ow) // 2
    oy = ANCHOR_Y + 1 - oh
    c = bytearray(W * H)
    for y in range(oh):
        for x in range(ow):
            v = small[y * ow + x]
            if v:
                c[(oy + y) * W + ox + x] = v
    r55.add_outline(c)
    return c


def floor_line(im, color=7):
    """Тонкая линия пола/тени по низу (держит ширину bbox 247 px)."""
    rect(im, 0, 268, 246, 271, fill=color)
    return im


# ---------------------------------------------------------------- 1. ПОКОЙ


def state_calm(base):
    frames = []
    c = base.copy()
    frames.append(to_sprite(c))

    def f2(u):
        return visor(u, 1)
    frames.append(to_sprite(compose(base, dy=-3, upper_proc=f2)))

    def f3(u):
        visor(u, 2)
        move_head(u, 0, -2)
        return u
    frames.append(to_sprite(compose(base, dy=-3, upper_proc=f3)))

    def f4(u):
        visor(u, 5)
        move_head(u, 0, 3)
        return u
    frames.append(to_sprite(compose(base, dy=2, upper_proc=f4)))
    return frames


# ---------------------------------------------------------------- 2. РЕМОНТ


def open_mechanism(im, cx=37, cy=47, rx=22, ry=26):
    """Открытый механизм на месте снятой пластины наплечника: овальная
    тёмная полость, чистое стальное кольцо, два ребра, крупная шестерня с
    золотой втулкой и медная шина (меньше мелкого шума)."""
    mask = im.split()[3]
    cav = Image.new("RGBA", (SW, SH), T)
    d = ImageDraw.Draw(cav)
    d.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], fill=P[2])
    d.ellipse([cx - rx, cy - ry, cx + rx, cy + ry], outline=P[5], width=6)
    d.ellipse([cx - rx + 7, cy - ry + 7, cx + rx - 7, cy + ry - 7],
              outline=P[3], width=3)
    # два стальных ребра
    line(cav, [(cx - 18, cy - 14), (cx + 18, cy - 14)], 5, 4)
    line(cav, [(cx - 18, cy + 16), (cx + 18, cy + 16)], 5, 4)
    # медная шина
    line(cav, [(cx - 16, cy + 16), (cx - 16, cy - 14)], 11, 3)
    # крупная шестерня
    for k in range(6):
        a = math.pi * k / 3.0
        tx = cx + int(round(13 * math.cos(a)))
        ty = cy + int(round(13 * math.sin(a)))
        d.rectangle([tx - 3, ty - 3, tx + 3, ty + 3], fill=P[5], outline=P[2])
    d.ellipse([cx - 11, cy - 11, cx + 11, cy + 11], fill=P[5], outline=P[2],
              width=2)
    d.ellipse([cx - 5, cy - 5, cx + 5, cy + 5], fill=P[2])
    d.ellipse([cx - 3, cy - 3, cx + 3, cy + 3], fill=P[12])
    # две заклёпки
    for rx0, ry0 in ((cx - 16, cy - 8), (cx + 16, cy - 8)):
        d.ellipse([rx0 - 3, ry0 - 3, rx0 + 3, ry0 + 3], fill=P[12], outline=P[2])
    cav.putalpha(ImageChops.multiply(cav.split()[3], mask))
    return Image.alpha_composite(im, cav)


SEAM = [(52, 58), (60, 64), (66, 72)]


def state_repair(base):
    frames = []
    weld_cfg = [
        # (flash_r, seam_col, sparks[(x,y,r,col)], arc)
        (0, 12, [(60, 64, 3, 12)], False),
        (7, 6, [(68, 72, 4, 13), (74, 80, 4, 13), (78, 88, 3, 12),
                (72, 94, 3, 12), (54, 48, 3, 13), (49, 40, 3, 12)], True),
        (4, 13, [(72, 84, 3, 12), (80, 96, 3, 12), (82, 74, 3, 12),
                 (50, 36, 3, 12), (44, 90, 3, 9)], False),
        (2, 8, [(78, 92, 2, 7), (86, 100, 2, 9), (46, 30, 2, 7)], False),
    ]
    for i, (fr, seam_col, sparks, arc) in enumerate(weld_cfg):
        c = base.copy()
        c = open_mechanism(c)
        # отогнутый край снятой красной пластины над механизмом
        poly(c, [(14, 30), (4, 14), (22, 16), (30, 26)], 8, 2)
        poly(c, [(8, 18), (20, 19), (24, 25), (16, 26)], 5)
        line(c, [(4, 14), (22, 16)], 9, 3)
        # тёмная кромка шва + горячая линия сварки
        line(c, SEAM, 2, width=9)
        line(c, SEAM, seam_col, width=5)
        if arc:
            # короткая дуга у шва (направленная, не звезда)
            line(c, [(63, 60), (68, 68), (72, 76)], 13, 5)
            line(c, [(64, 62), (68, 68)], 6, 3)
        if fr:
            ell(c, 60, 64, fr, fr, fill=13 if fr > 4 else 12, outline=6, width=3)
            if fr > 4:
                ell(c, 60, 64, fr - 3, fr - 3, fill=6)
        for sx, sy, sr, sc in sparks:
            ell(c, sx, sy, sr, sr, fill=sc, outline=2, width=2)
            if sr >= 4:
                ell(c, sx - 1, sy - 1, max(1, sr - 3), max(1, sr - 3), fill=6)
        if i in (1, 2):
            move_head(c, 2, 3)
        if i == 0:
            move_head(c, 0, 1)
        frames.append(to_sprite(c))
    return frames


# ---------------------------------------------------------------- 3/4. КОЛЕНО, МОЛИТВА, ЧАША

KNEE_DROP = 46


def kneel_base(base, upper_proc=None, angle=0.0, dx=0, dy=0):
    """Поза «колено» по высокому разрешению: верх корпуса опущен на 46 px и
    может быть наклонён; ноги перерисованы асимметрично — слева (у зрителя)
    бедро вниз и крупная наколенная чашка СТОИТ НА ЗЕМЛЕ (голень/стопа
    убраны назад тёмным силуэтом), справа нога согнута: бедро горизонтально,
    колено на высоте бедра, голень вертикально вниз, сапог стоит. Просвет
    фона между коленом и сапогом + тени контакта = читается «на колене»."""
    up = Image.new("RGBA", (SW, SH), T)
    up.paste(base.crop((0, 0, SW, WAIST + 1)), (0, 0))
    if upper_proc:
        up = upper_proc(up)
    if angle:
        up = up.rotate(angle, Image.NEAREST, center=(104, WAIST), fillcolor=T)
    im = Image.new("RGBA", (SW, SH), T)
    tmp = Image.new("RGBA", (SW, SH), T)
    tmp.paste(up, (dx, KNEE_DROP + dy), up)
    im = Image.alpha_composite(im, tmp)
    # таз/бёдра
    poly(im, [(78, 194), (134, 194), (144, 216), (124, 228), (74, 222)], 8, 2)
    poly(im, [(86, 200), (128, 200), (134, 212), (94, 212)], 9)
    # левая нога: бедро вниз к колену на земле (голень убрана назад)
    poly(im, [(68, 206), (102, 210), (84, 244), (44, 248)], 8, 2)
    poly(im, [(74, 212), (92, 216), (78, 238), (54, 242)], 9)
    # крупная красная наколенная чашка на земле; голень/сапог сложены
    # назад-влево и лежат на земле (виден носок позади колена)
    ell(im, 60, 247, 22, 17, fill=8, outline=2, width=3)
    ell(im, 60, 247, 15, 11, fill=9)
    ell(im, 54, 242, 8, 5, fill=10)
    line(im, [(42, 258), (60, 263), (78, 258)], 5, 4)
    poly(im, [(42, 252), (18, 254), (8, 264), (40, 268)], 8, 2)
    poly(im, [(38, 255), (22, 257), (16, 262), (38, 265)], 9)
    rect(im, 8, 265, 42, 270, fill=2)
    # контактная тень под коленом
    ell(im, 60, 266, 34, 5, fill=2)
    # правая нога: бедро почти горизонтально, колено на высоте бедра,
    # голень вертикально вниз, сапог стоит на земле
    # правая нога: колено впереди на высоте бедра (ближе к центру),
    # голень вниз, сапог стоит под телом (не разводим ноги в шпагат)
    poly(im, [(128, 198), (164, 196), (172, 212), (162, 228), (130, 220)], 8, 2)
    poly(im, [(138, 202), (158, 200), (164, 212), (156, 220)], 9)
    ell(im, 150, 212, 16, 15, fill=8, outline=2, width=3)
    ell(im, 150, 212, 10, 9, fill=9)
    ell(im, 145, 207, 6, 4, fill=10)
    poly(im, [(132, 226), (166, 220), (174, 258), (132, 262)], 8, 2)
    poly(im, [(138, 230), (156, 226), (160, 254), (138, 258)], 9)
    poly(im, [(158, 232), (170, 228), (174, 256), (160, 258)], 5, 2)
    poly(im, [(112, 252), (172, 244), (180, 268), (108, 270)], 8, 2)
    poly(im, [(158, 250), (178, 252), (180, 268), (152, 268)], 5, 2)
    ell(im, 146, 267, 34, 4, fill=2)
    rect(im, 108, 268, 180, 272, fill=2)
    floor_line(im, 3)
    return im


def draw_halo(im, cx, cy, rx, ry, accent_phase=0):
    d = ImageDraw.Draw(im)
    box = [cx - rx, cy - ry, cx + rx, cy + ry]
    base_c = 12 if accent_phase % 2 == 0 else 13
    acc_c = 13 if accent_phase % 2 == 0 else 12
    d.ellipse(box, outline=P[base_c], width=5)
    for k in range(4):
        a0 = (accent_phase * 55 + k * 90) % 360
        d.arc(box, a0, a0 + 40, fill=P[acc_c], width=5)
    return im


def draw_censer(im, x=24, y=256):
    """Кадило на полу слева: золотая чаша 12/13 с крышкой и ножками,
    тёмный контур."""
    ell(im, x, y, 15, 10, fill=12, outline=2, width=3)
    ell(im, x, y - 3, 11, 4, fill=13)
    rect(im, x - 13, y - 10, x + 13, y - 5, fill=12, outline=2, width=2)
    ell(im, x, y - 13, 8, 4, fill=11, outline=2, width=2)
    ell(im, x, y - 18, 3, 3, fill=13, outline=2, width=1)
    for dx in (-9, 0, 9):
        line(im, [(x + dx, y + 7), (x + dx, y + 15)], 2, 3)
    return im


def draw_smoke(im, x=116, y=228, stage=0):
    """Дым кадила: 3 серых клуба (на выходе 2-3 px), поднимаются вверх
    от кадила (чуть покачиваются и смещаются по кадрам), без металлического
    блика — только серый 5 и тёмный 3."""
    # тонкая струйка-дымка от кадила вверх, затем 3 серых клуба (2-3 px)
    line(im, [(x + 2, y + 18), (x - 2, y + 6), (x + 2, y - 8),
              (x - 1, y - 22), (x + 2, y - 38), (x - 2, y - 52)], 3, 4)
    puffs = [(x - 2 + stage * 2, y - stage * 5, 9, 7, 5),
             (x + 4 - stage * 2, y - 26 - stage * 5, 8, 6, 5),
             (x - 3 + stage * 2, y - 50 - stage * 5, 8, 7, 5)]
    for px, py, rx, ry, col in puffs:
        ell(im, px, py, rx, ry, fill=col)
        ell(im, px + 4, py + 4, max(3, rx - 4), max(3, ry - 3), fill=3)
    return im


def state_pray(base):
    # без меча и пистолета: руки сведены в молитве перед грудью, слева на
    # полу кадило и дым; это освобождает силуэт и читает колено+молитву
    nb = base.copy()
    erase_rect(nb, 150, 60, 256, 152)
    erase_rect(nb, 0, 92, 62, 152)
    kb = kneel_base(nb, angle=10)
    frames = []
    for i in range(4):
        c = kb.copy()
        # предплечья к крупным сложенным ладоням у груди
        poly(c, [(38, 168), (60, 154), (88, 144), (98, 156), (64, 180),
                 (44, 186)], 8, 2)
        poly(c, [(44, 164), (60, 154), (88, 146), (94, 154), (60, 168)], 9)
        poly(c, [(170, 166), (148, 152), (120, 144), (110, 156), (144, 178),
                 (164, 184)], 8, 2)
        poly(c, [(162, 162), (146, 152), (120, 146), (114, 154), (146, 164)], 9)
        # две стальные ладони-латы, сведённые в молитве: два острых кончика
        # пальцев сверху, расширение к ладоням, тёмный зазор по центру
        poly(c, [(102, 114), (96, 119), (91, 131), (92, 144), (97, 153),
                 (103, 154)], 5, 2)
        poly(c, [(106, 114), (112, 119), (117, 131), (116, 144), (111, 153),
                 (105, 154)], 5, 2)
        poly(c, [(99, 120), (94, 131), (95, 143), (99, 150), (100, 140),
                 (98, 130)], 6)
        poly(c, [(109, 120), (114, 131), (113, 143), (109, 150), (108, 140),
                 (110, 130)], 6)
        line(c, [(104, 115), (104, 153)], 2, 4)
        for fx in (96, 100):
            line(c, [(fx, 123), (fx, 138)], 2, 2)
        for fx in (108, 112):
            line(c, [(fx, 123), (fx, 138)], 2, 2)
        # алые манжеты у запястий
        ell(c, 96, 157, 11, 6, fill=8, outline=2, width=2)
        ell(c, 112, 157, 11, 6, fill=8, outline=2, width=2)
        line(c, [(90, 157), (102, 157)], 9, 3)
        line(c, [(106, 157), (118, 157)], 9, 3)
        if i == 1:
            move_head(c, 0, 4, box=(62, 48, 142, 104))
        elif i == 2:
            move_head(c, 0, 7, box=(62, 48, 142, 104))
        draw_halo(c, 104, 40, 42, 11, accent_phase=i)
        draw_censer(c, 216, 256)
        draw_smoke(c, 214, 228, i)
        frames.append(to_sprite(c))
    return frames


def draw_chalice(im, cx, cy, stage=0):
    """Широкая золотая чаша 10x12 (в высоком разрешении ~34x34): крупный
    венец с ярко-красным вином 9/10 (виден сверху и спереди), золотая чаша
    12/13, короткая ножка, основание, тёмный контур."""
    # основание и короткая ножка
    ell(im, cx, cy + 28, 16, 5, fill=12, outline=2, width=2)
    ell(im, cx - 5, cy + 27, 6, 2, fill=13)
    rect(im, cx - 4, cy + 13, cx + 4, cy + 27, fill=12, outline=2, width=2)
    line(im, [(cx - 1, cy + 15), (cx - 1, cy + 25)], 13, 2)
    # широкая чаша: золотой корпус и венец с КРАСНЫМ вином (большая чаша)
    poly(im, [(cx - 17, cy - 6), (cx + 17, cy - 6), (cx + 13, cy + 7),
              (cx + 6, cy + 13), (cx - 6, cy + 13), (cx - 13, cy + 7)],
         12, 2)
    poly(im, [(cx - 13, cy - 2), (cx - 10, cy + 6), (cx - 4, cy + 11),
              (cx - 7, cy - 1)], 13)
    poly(im, [(cx + 12, cy - 2), (cx + 9, cy + 6), (cx + 4, cy + 10),
              (cx + 6, cy - 1)], 11)
    # венец: тёмный + золотой кант, внутри ярко-красное вино с бликом
    ell(im, cx, cy - 6, 19, 8, outline=2, width=3)
    ell(im, cx, cy - 6, 17, 7, outline=12, width=3)
    ell(im, cx, cy - 6, 14, 5, fill=9, outline=7)
    ell(im, cx, cy - 8, 11, 2, fill=10)
    ell(im, cx - 4, cy - 9, 4, 1, fill=6)
    if stage == 1:
        ell(im, cx + 5, cy - 6, 4, 2, fill=10)
    return im


def state_chalice(base):
    # убрать с базы меч и кисти/пистолет до «колена» — руки перерисуем к чаше
    nb = base.copy()
    erase_rect(nb, 150, 60, 256, 152)
    erase_rect(nb, 0, 96, 62, 152)
    kb = kneel_base(nb, angle=8)
    frames = []
    for i in range(3):
        c = kb.copy()
        chx, chy = 104, 128 + (i == 1) * 2
        # предплечья от локтей к чаше перед грудью
        poly(c, [(38, 166), (60, 152), (86, 126), (98, 136), (66, 176),
                 (48, 182)], 8, 2)
        poly(c, [(44, 162), (62, 152), (86, 128), (92, 136), (62, 164)], 9)
        poly(c, [(170, 164), (148, 150), (124, 126), (112, 136), (142, 174),
                 (162, 180)], 8, 2)
        poly(c, [(164, 160), (146, 150), (124, 128), (118, 136), (148, 162)], 9)
        draw_chalice(c, chx, chy, i)
        # кисти-латы по бокам чаши (не закрывают вино сверху)
        ell(c, chx - 27, chy + 4, 9, 8, fill=8, outline=2, width=2)
        ell(c, chx + 27, chy + 4, 9, 8, fill=8, outline=2, width=2)
        # стальные пальцы держат чашу (по бокам, ниже венчика)
        for fy in (2, 8):
            ell(c, chx - 21, chy + fy, 6, 3, fill=5, outline=2, width=1)
            ell(c, chx + 21, chy + fy, 6, 3, fill=5, outline=2, width=1)
        # большие пальцы поверх корпуса чаши (ниже вина)
        ell(c, chx - 11, chy + 8, 6, 3, fill=8, outline=2, width=1)
        ell(c, chx + 11, chy + 8, 6, 3, fill=8, outline=2, width=1)
        if i == 1:
            move_head(c, 0, 4, box=(62, 48, 142, 104))
        elif i == 2:
            move_head(c, 0, 2, box=(62, 48, 142, 104))
        # алые искры: две в чёрном поле у головы + одна над чашей
        sparks = [[(chx - 46, chy - 34), (chx + 46, chy - 34), (chx + 20, chy - 26)],
                  [(chx - 50, chy - 40), (chx + 42, chy - 26), (chx - 22, chy - 28)],
                  [(chx - 42, chy - 26), (chx + 50, chy - 38), (chx + 18, chy - 24)]][i]
        for sx, sy in sparks:
            line(c, [(sx - 7, sy), (sx + 7, sy)], 10, 3)
            line(c, [(sx, sy - 7), (sx, sy + 7)], 10, 3)
            ell(c, sx, sy, 5, 5, fill=10, outline=2, width=1)
            ell(c, sx - 1, sy - 1, 2, 2, fill=6)
        frames.append(to_sprite(c))
    return frames


# ---------------------------------------------------------------- 5. ЖАЖДА


def state_thirst(base):
    frames = []
    cfg = [
        # (angle, dx, dy, head_dy, drop_y)
        (10, -4, 8, 10, 190),
        (14, -6, 12, 14, 208),
        (16, -7, 14, 16, 226),
        (12, -5, 10, 12, 244),
    ]
    for i, (ang, dx, dy, hdy, dropy) in enumerate(cfg):
        def proc(u, i=i, hdy=hdy):
            # все зелёные акценты -> красные (и линзы, и индикатор плеча)
            ip = u.load()
            for y in range(SH):
                for x in range(SW):
                    r, g, b, a = ip[x, y]
                    if a:
                        if (r, g, b) == PALETTE[14]:
                            ip[x, y] = P[10]
                        elif (r, g, b) == PALETTE[15]:
                            ip[x, y] = P[8]
            move_head(u, -3, hdy)
            # алые линзы в чёрных оправах (ярко читаются на красном шлеме)
            for ecx in (85, 113):
                ell(u, ecx, 35 + hdy, 12, 7, fill=2, outline=7, width=2)
                ell(u, ecx, 35 + hdy, 9, 4, fill=10)
                ell(u, ecx - 1, 34 + hdy, 4, 2, fill=6)
            # тёмный потёк крови из-под шлема по груди (контраст на броне)
            line(u, [(104, 90), (100, 106), (98, 124)], 2, 8)
            line(u, [(104, 90), (100, 106), (98, 124)], 7, 5)
            line(u, [(102, 90), (98, 106), (96, 122)], 10, 2)
            if i >= 1:
                line(u, [(24, 74), (44, 80)], 7, 5)
                line(u, [(150, 60), (170, 68)], 7, 5)
            return u
        c = compose(base, dx=dx, dy=dy, angle=ang, upper_proc=proc)
        # крупные капли крови падают в тёмный просвет между ног (видно на чёрном)
        for k, (dxx, dyy) in enumerate(((110, dropy), (116, dropy + 26))):
            if dyy < 252:
                ell(c, dxx, dyy, 7, 12, fill=10 if k == 0 else 9,
                    outline=2, width=2)
                ell(c, dxx - 2, dyy - 4, 3, 4, fill=6)
        frames.append(to_sprite(c))
    return frames


# ---------------------------------------------------------------- 6. ЧЁРНАЯ ЯРОСТЬ

RAGE_MAP = {7: 2, 8: 2, 9: 3, 10: 5, 11: 3, 12: 5, 13: 6, 14: 10, 15: 9,
            3: 3, 4: 3, 5: 5, 6: 6}


def charcoal(im):
    ip = im.load()
    for y in range(SH):
        for x in range(SW):
            r, g, b, a = ip[x, y]
            if a:
                si = RGB2IDX.get((r, g, b))
                if si in RAGE_MAP:
                    if si in (14, 15) and x > 150:
                        # зелёный индикатор правого наплечника -> сталь (не красный)
                        ip[x, y] = P[5 if si == 14 else 3]
                    else:
                        ip[x, y] = P[RAGE_MAP[si]]
    return im


def rim_light(im):
    """Подсветка кромок угольной брони (ступени 3 -> 5 -> 6), чтобы силуэт
    не сливался с чёрным фоном."""
    src = im.load()
    dst = im.copy()
    dp = dst.load()
    for y in range(SH):
        for x in range(SW):
            r, g, b, a = src[x, y]
            if not a or (r, g, b) != PALETTE[3]:
                continue
            near = False
            near_tl = False
            for dy in range(-3, 4):
                yy = y + dy
                if yy < 0 or yy >= SH:
                    continue
                for dx in range(-3, 4):
                    xx = x + dx
                    if xx < 0 or xx >= SW:
                        continue
                    if src[xx, yy][3] == 0:
                        near = True
                        if dx >= 0 and dy >= 0:
                            near_tl = True
                        break
                if near_tl:
                    break
            if near_tl:
                dp[x, y] = P[6]
            elif near:
                dp[x, y] = P[5]
    return dst


def cross_pattee(im, cx, cy, half, sw, fw, flare, fill=9, hi=10):
    """Крупный крест-патте (расширяющиеся концы) с тёмной обводкой:
    half — половина длины луча, sw — полуширина рукава, fw — полуширина
    на конце, flare — длина расширения у конца."""
    ll = half - flare

    def arm(pts):
        poly(im, pts, fill, 2)

    # левый / правый луч (от центра до конца, расширение у конца)
    arm([(cx - sw, cy - sw), (cx - ll, cy - sw), (cx - half, cy - fw),
         (cx - half, cy + fw), (cx - ll, cy + sw), (cx - sw, cy + sw)])
    arm([(cx + sw, cy - sw), (cx + ll, cy - sw), (cx + half, cy - fw),
         (cx + half, cy + fw), (cx + ll, cy + sw), (cx + sw, cy + sw)])
    # верхний / нижний луч
    arm([(cx - sw, cy - sw), (cx - sw, cy - ll), (cx - fw, cy - half),
         (cx + fw, cy - half), (cx + sw, cy - ll), (cx + sw, cy - sw)])
    arm([(cx - sw, cy + sw), (cx - sw, cy + ll), (cx - fw, cy + half),
         (cx + fw, cy + half), (cx + sw, cy + ll), (cx + sw, cy + sw)])
    rect(im, cx - sw, cy - sw, cx + sw, cy + sw, fill=fill)
    # блики по верхней/левой кромке
    line(im, [(cx - sw + 1, cy - ll), (cx - sw + 1, cy - sw)], hi, 2)
    line(im, [(cx - ll, cy - sw + 1), (cx - sw, cy - sw + 1)], hi, 2)
    return im


def state_rage(base):
    frames = []
    dark = rim_light(charcoal(base.copy()))
    cfg = [
        (0, 0, 0, False),
        (-9, 4, 2, False),
        (16, -7, 4, True),
        (5, -3, 1, False),
    ]
    for i, (ang, dx, dy, slash) in enumerate(cfg):
        def proc(u, i=i):
            cross_pattee(u, 37, 46, 22, 4, 7, 7)
            cross_pattee(u, 166, 38, 18, 4, 7, 6)
            return u
        c = compose(dark, dx=dx, dy=dy, angle=ang, upper_proc=proc)
        if slash:
            pts = []
            for k in range(19):
                t = k / 18.0
                a = math.radians(-72 + 118 * t)
                rr = 120 + 26 * t
                pts.append((104 + rr * math.cos(a), 150 + rr * math.sin(a)))
            line(c, pts, 9, 12)
            line(c, pts, 10, 5)
        if i == 1:
            move_head(c, 0, 2)
        frames.append(to_sprite(c))
    return frames


# ---------------------------------------------------------------- 7. РАНЕНИЕ


def draw_wound(u, stage=0):
    """Крупная рваная пробоина на груди: почти чёрная полость, тонкий
    сколотый стальной край (сверху-слева), трещины, тёмный потёк крови с
    алым бликом. Координаты — слой верха (до наклона/опускания)."""
    cx, cy = 124, 112
    gash = [(cx - 18, cy - 16), (cx - 4, cy - 22), (cx + 10, cy - 14),
            (cx + 16, cy - 2), (cx + 12, cy + 12), (cx + 16, cy + 24),
            (cx + 2, cy + 18), (cx - 8, cy + 22), (cx - 14, cy + 8),
            (cx - 20, cy + 2)]
    # трещины от удара
    for pts in ([(cx - 18, cy - 12), (cx - 34, cy - 20), (cx - 40, cy - 10)],
                [(cx + 10, cy - 20), (cx + 24, cy - 34)],
                [(cx - 12, cy + 12), (cx - 26, cy + 26)],
                [(cx + 12, cy + 16), (cx + 28, cy + 28)]):
        line(u, pts, 2, 4)
    # стальной сколотый обод только по верхней-левой кромке (не кольцо)
    poly(u, [(cx - 20, cy - 14), (cx - 6, cy - 26), (cx + 8, cy - 18),
             (cx + 2, cy - 12), (cx - 8, cy - 17), (cx - 15, cy - 8)],
         5, 2)
    line(u, [(cx - 17, cy - 14), (cx - 6, cy - 23), (cx + 5, cy - 17)], 6, 3)
    # почти чёрная полость (тёмно-бордовый 7 + чёрное дно)
    poly(u, gash, 7)
    poly(u, [(cx - 12, cy - 12), (cx + 2, cy - 12), (cx + 10, cy - 4),
             (cx + 6, cy + 6), (cx + 8, cy + 14), (cx - 4, cy + 12),
             (cx - 12, cy + 4)], 2)
    # кровь в полости (яркая 9/10 + белый блик)
    poly(u, [(cx - 6, cy + 1), (cx + 5, cy - 1), (cx + 7, cy + 8),
             (cx - 3, cy + 10)], 9)
    ell(u, cx - 1, cy + 5 + stage, 6, 3, fill=10)
    ell(u, cx - 3, cy + 4 + stage, 3, 1, fill=6)
    # два небольших отогнутых стальных лепестка
    for pts in ([(cx - 4, cy - 20), (cx + 2, cy - 32), (cx + 10, cy - 18)],
                [(cx + 14, cy - 2), (cx + 28, cy + 2), (cx + 14, cy + 8)]):
        poly(u, pts, 5, 2)
        line(u, [pts[0], pts[1]], 6, 3)
    # потёк крови: чёрная обводка -> тёмная кровь 8 -> яркий алый 10
    for sx, w in ((cx + 2, 13), (cx - 12, 8)):
        path = [(sx, cy + 12), (sx + 3, cy + 28), (sx - 1, cy + 44),
                (sx + 2, cy + 60)]
        line(u, path, 2, w + 9)
        line(u, path, 8, w)
        line(u, path, 9, max(3, w // 2))
        line(u, path, 10, max(2, w // 3))
        line(u, path, 6, 2)
    return u


def visor_dead(u):
    """Визор (и индикатор наплечника) меняет цвет на тусклый синий/тёмный —
    не ярко-зелёный."""
    ip = u.load()
    for y in range(SH):
        for x in range(SW):
            r, g, b, a = ip[x, y]
            if a:
                if (r, g, b) == PALETTE[14]:
                    ip[x, y] = P[4]
                elif (r, g, b) == PALETTE[15]:
                    ip[x, y] = P[3]
    return u


def state_wounded(base):
    frames = []
    cfg = [
        # (angle, dx, dy, head_dy, stage, drop_y)
        (8, -6, 0, 10, 0, 196),
        (11, -8, 3, 14, 1, 216),
        (12, -8, 4, 15, 2, 236),
        (9, -6, 1, 11, 3, 250),
    ]
    # база: меч убран из поднятой руки и лежит на полу (выпал)
    nb = base.copy()
    erase_rect(nb, 196, 54, 256, 146)
    for i, (ang, dx, dy, hdy, stage, dropy) in enumerate(cfg):
        def proc(u, stage=stage, hdy=hdy):
            draw_wound(u, stage)
            visor_dead(u)
            move_head(u, -4, hdy)
            # единый тусклый сине-серый визор в тёмной оправе (крупный)
            line(u, [(78, 36 + hdy), (120, 36 + hdy)], 2, 15)
            line(u, [(81, 36 + hdy), (117, 36 + hdy)], 4, 9)
            line(u, [(86, 35 + hdy), (100, 35 + hdy)], 6, 3)
            return u
        c = kneel_base(nb, upper_proc=proc, angle=ang, dx=dx, dy=dy)
        # упавший меч на полу справа + лужа крови под раненым
        line(c, [(182, 265), (242, 260)], 2, 11)
        line(c, [(183, 265), (241, 260)], 5, 7)
        line(c, [(184, 263), (240, 258)], 6, 2)
        line(c, [(180, 256), (186, 272)], 12, 5)
        line(c, [(176, 265), (184, 265)], 11, 5)
        # лужа крови на полу справа у выпавшего меча (на чёрном полу видно)
        ell(c, 214, 265, 32, 7, fill=2)
        ell(c, 214, 265, 28, 5, fill=8)
        ell(c, 210, 264, 20, 3, fill=9)
        ell(c, 204, 263, 10, 2, fill=10)
        ell(c, 198, 263, 4, 1, fill=6)
        # капли крови падают в просвет между коленом и сапогом + по ноге
        for k, (px, py) in enumerate(((118, dropy), (132, dropy + 26),
                                      (104, dropy + 44))):
            if py < 250:
                col = 10 if k == 0 else 9
                ell(c, px, py, 8, 12, fill=col, outline=2, width=2)
                ell(c, px - 2, py - 4, 3, 4, fill=6)
        frames.append(to_sprite(c))
    return frames


# ---------------------------------------------------------------- вывод

BUILDERS = {
    "calm": state_calm,
    "repair": state_repair,
    "pray": state_pray,
    "chalice": state_chalice,
    "thirst": state_thirst,
    "rage": state_rage,
    "wounded": state_wounded,
}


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


def save_png(path, w, h, px):
    write_png(path, w, h, list(PALETTE), px, transparent=0)


def write_outputs(frames):
    fdir = os.path.join(OUT, "frames")
    os.makedirs(fdir, exist_ok=True)
    man = {"task": "T-0065", "pilot": "scout", "method":
           "art-first high-res 256x272 -> T-0055 pipeline (quantize, "
           "majority downscale, median3, 1px outline) -> 96x112",
           "size": [W, H], "scale": 3,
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
    pal = []
    for (r, g, b) in PALETTE:
        pal.extend([r, g, b])
    pal += [0] * (256 * 3 - len(pal))
    for st in ORDER:
        imgs = []
        for c in frames[st]:
            w, h, big = upscale(c, 3, 0)
            im = Image.frombytes("P", (w, h), bytes(big))
            im.putpalette(pal)
            imgs.append(im)
        path = os.path.join(OUT, "scout_%s.gif" % st)
        imgs[0].save(path, save_all=True, append_images=imgs[1:],
                     duration=DUR[st], loop=0, disposal=2, optimize=False)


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


def write_sheet(frames):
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


def diff_px(a, b):
    return sum(1 for i in range(W * H) if a[i] != b[i])


def check(frames):
    ok = True
    for st in ORDER:
        fr = frames[st]
        for i, c in enumerate(fr):
            used = set(c)
            if len(used) > 16:
                print("!! %s %d: >16 цветов" % (st, i + 1))
                ok = False
            if 0 not in used:
                print("!! %s %d: нет прозрачного" % (st, i + 1))
                ok = False
        d = [diff_px(fr[i], fr[(i + 1) % len(fr)]) for i in range(len(fr))]
        print("%-8s кадров=%d длительности=%s отличия=%s" % (st, len(fr), DUR[st], d))
    return ok


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else os.environ.get(
        "WAH_BASE_ROSTER", os.path.join(PROJECT, "visual", "base_roster"))
    base = load_base(src_dir)
    frames = {}
    for st in ORDER:
        frames[st] = BUILDERS[st](base)
    write_outputs(frames)
    write_gifs(frames)
    w, h = write_sheet(frames)
    ok = check(frames)
    print("sheet=%dx%d ok=%s" % (w, h, ok))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
