#!/usr/bin/env python3
"""T-0055: спрайты v3 «Вахагочи» из утверждённого ростера visual/base_roster/.

42 спрайта 96x112 (7 рангов x 6 состояний) + отдельный Дредноут
(sp_dreadnought_calm.png, блок extras в manifest_v3.json). Источник — только
8 утверждённых владельцем PNG из visual/base_roster/ (01_scout.png ...
08_dreadnought.png), прозрачный фон. Палитра 16 цветов (как в T-0050), индекс 0
прозрачный, tRNS=[0,255x15], якорь ног [48,106] (подошвы на y=110), 1px
контур (индекс 2), масштаб без сглаживания (majority/nearest по ячейке).

Пайплайн для каждого ранга:
  1. RGBA из base_roster -> маска alpha>=128 -> обрезка по bbox;
  2. квантование в 16-цветную палитру v3 (индексы 2..15);
  3. уменьшение до целевой высоты (ширина <= 92) голосованием по ячейке:
     цвет ячейки = самый частый квантованный индекс, ячейка с <40% непрозрачных
     пикселей -> прозрачная (никакого смешивания цветов);
  4. медианный фильтр 3x3, 1px контур (индекс 2) по 4-соседям;
  5. посадка подошвами на y=110, по центру x=48;
  6. состояние: база `calm` + пиксельные модификации (см. apply_state):
     repair (снятая пластина, ключ, искры), pray (колено, нимб, меч),
     thirst (сгорбленность, алые линзы, капли, аура), rage (чёрная броня
     Роты Смерти, красные косые кресты, алые линзы, аура), wounded (колено,
     сколы, кровь, искры).

Читает PNG ростера через Pillow (только чтение), PNG пишет сам (stdlib,
zlib/struct, 4bpp indexed + tRNS), формат идентичен gen_assets_v3.py.

Запуск (из корня проекта):
  python assets/v3/tools/gen_assets_v3_roster.py [путь_к visual/base_roster]
Результат:
  assets/v3/sprites/sp_<rank>_<state>.png (42),
  assets/v3/sprites/sp_dreadnought_calm.png,
  assets/v3/preview_sheet.png (672x672),
  assets/v3/preview_dreadnought.png (96x112).
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
PROJECT = os.path.dirname(os.path.dirname(V3))
sys.path.insert(0, HERE)

import gen_assets_v3_ref as base  # noqa: E402  (общие помощники рисования)

SPRITE_W, SPRITE_H = base.SPRITE_W, base.SPRITE_H
ANCHOR_Y = base.ANCHOR_Y
MAX_W = 92
PALETTE = base.PALETTE
RANKS = base.RANKS
STATES = base.STATES

# ранг -> (файл ростера, целевая высота фигуры в спрайте)
RANK_SRC = {
    "scout":        ("01_scout.png", 100),
    "devastator":   ("02_devastator.png", 100),
    "stormtrooper": ("03_assault.png", 100),
    "tactical":     ("04_tactical.png", 100),
    "sergeant":     ("05_sergeant.png", 100),
    "terminator":   ("06_terminator.png", 100),
    "sanguinary":   ("07_sanguinary_guard.png", 100),
}
DREAD_SRC = ("08_dreadnought.png", 100)

get = base.get
put = base.put
bbox = base.bbox
new_canvas = base.new_canvas
write_png = base.write_png
quant = base.quant


def read_rgba(path):
    """PNG -> (w, h, bytearray индексов палитры, 0 = прозрачный)."""
    from PIL import Image
    im = Image.open(path).convert("RGBA")
    w, h = im.size
    data = list(im.getdata())
    px = bytearray(w * h)
    for i, (r, g, b, a) in enumerate(data):
        if a >= 128:
            px[i] = quant((r, g, b))
    return w, h, px


def crop_bbox(px, w, h):
    xs0, ys0, xs1, ys1 = w, h, -1, -1
    for y in range(h):
        row = y * w
        for x in range(w):
            if px[row + x]:
                if x < xs0: xs0 = x
                if x > xs1: xs1 = x
                if y < ys0: ys0 = y
                if y > ys1: ys1 = y
    if xs1 < 0:
        raise RuntimeError("пустое изображение")
    fw, fh = xs1 - xs0 + 1, ys1 - ys0 + 1
    out = bytearray(fw * fh)
    for y in range(fh):
        src = (ys0 + y) * w + xs0
        out[y * fw:(y + 1) * fw] = px[src:src + fw]
    return out, fw, fh


def majority_scale(fig, fw, fh, target_h):
    """Уменьшение без сглаживания: голосование по ячейке.

    Цвет dst-пикселя — самый частый квантованный индекс в его ячейке исходника;
    ячейка, где непрозрачных пикселей < 40%, становится прозрачной. Никаких
    новых цветов и полупрозрачности.
    """
    s = min(float(target_h) / fh, float(MAX_W) / fw)
    ow = max(1, min(MAX_W, int(round(fw * s))))
    oh = max(1, int(round(fh * s)))
    out = bytearray(ow * oh)
    for dy in range(oh):
        sy0 = dy * fh // oh
        sy1 = max(sy0 + 1, (dy + 1) * fh // oh)
        for dx in range(ow):
            sx0 = dx * fw // ow
            sx1 = max(sx0 + 1, (dx + 1) * fw // ow)
            cnt = {}
            for sy in range(sy0, sy1):
                row = sy * fw
                for sx in range(sx0, sx1):
                    v = fig[row + sx]
                    if v:
                        cnt[v] = cnt.get(v, 0) + 1
            if not cnt:
                continue
            total = (sy1 - sy0) * (sx1 - sx0)
            if sum(cnt.values()) * 5 < total * 2:
                continue
            out[dy * ow + dx] = max(cnt.items(), key=lambda kv: (kv[1], kv[0]))[0]
    return out, ow, oh


def median3(fig, w, h):
    """Медианный (модальный) фильтр 3x3 по фигуре: чистит одиночные пиксели."""
    out = bytearray(fig)
    for y in range(1, h - 1):
        for x in range(1, w - 1):
            cnt = {}
            for dy in (-1, 0, 1):
                for dx in (-1, 0, 1):
                    v = fig[(y + dy) * w + (x + dx)]
                    if v:
                        cnt[v] = cnt.get(v, 0) + 1
            if cnt:
                v, n = max(cnt.items(), key=lambda kv: (kv[1], kv[0]))
                if n >= 6 and v != fig[y * w + x]:
                    out[y * w + x] = v
    return out


def add_outline(c):
    """1px чёрный контур (индекс 2) по 4-соседям силуэта."""
    add = []
    for y in range(SPRITE_H):
        for x in range(SPRITE_W):
            if c[y * SPRITE_W + x]:
                continue
            if (get(c, x + 1, y) or get(c, x - 1, y) or
                    get(c, x, y + 1) or get(c, x, y - 1)):
                if 1 <= x <= SPRITE_W - 2 and y <= SPRITE_H - 1:
                    add.append((x, y))
    for x, y in add:
        put(c, x, y, 2)
    return c


def build_base(src_dir, fname, target_h):
    """Файл ростера -> базовый спрайт calm (96x112, контур, подошвы на y=110)."""
    w, h, px = read_rgba(os.path.join(src_dir, fname))
    fig, fw, fh = crop_bbox(px, w, h)
    small, ow, oh = majority_scale(fig, fw, fh, target_h)
    small = median3(small, ow, oh)
    ox = (SPRITE_W - ow) // 2
    oy = ANCHOR_Y + 1 - oh
    c = new_canvas()
    for y in range(oh):
        for x in range(ow):
            v = small[y * ow + x]
            if v:
                put(c, ox + x, oy + y, v)
    add_outline(c)
    # ширина с контуром не должна упираться в правый край
    bx0, by0, bx1, by1 = bbox(c)
    if bx1 >= SPRITE_W - 1:
        raise RuntimeError("%s: фигура срезана правым краем (x1=%d)" % (fname, bx1))
    return c, (ow, oh, bx0, by0, bx1, by1)


# ---------------------------------------------------------------- состояния

def apply_state(c, rank, state):
    if state == "calm":
        return c

    x0, y0, x1, y1 = bbox(c)
    W, H = x1 - x0 + 1, y1 - y0 + 1
    cx = (x0 + x1) // 2

    if state == "repair":
        # снятая пластина наплечника: открытый механизм (тёмно-красный корпус,
        # стальные рёбра/обод, золотые заклёпки), 3 искры и стальной ключ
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
        base.draw_spark(c, ax1 + 2, ay0 - 2, 12, 13)
        base.draw_spark(c, x1 - 5, y0 + int(H * 0.20), 13, 6)
        base.draw_spark(c, ax1 + 1, ay1 + 2, 12, 13)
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
        base.kneel(c, 16)
        x0, y0, x1, y1 = bbox(c)
        cx = (x0 + x1) // 2
        base.draw_halo(c, cx, max(9, y0 - 6), 12, 4)
        cy = y0 + int((y1 - y0) * 0.30)
        put(c, cx, cy, 13)
        put(c, cx - 1, cy + 1, 12)
        put(c, cx, cy + 1, 13)
        put(c, cx + 1, cy + 1, 12)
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
        base.shift_top(c, max(0, min(3, 94 - x1)), 5, 0.55)
        base.recolor_eyes(c, 10)
        x0, y0, x1, y1 = bbox(c)
        W, H = x1 - x0 + 1, y1 - y0 + 1
        cx = (x0 + x1) // 2
        ey = y0 + max(2, int(H * 0.17))
        for dx in (-5, -4, 4, 5):
            for yy in (ey, ey + 1):
                if get(c, cx + dx, yy):
                    put(c, cx + dx, yy, 10)
        base.draw_drop(c, x1 - 4, y0 + int(H * 0.18), 7, 9, 10)
        base.draw_drop(c, cx - 7, y0 + int(H * 0.42), 6, 9, 10)
        base.draw_drop(c, cx + 9, y0 + int(H * 0.58), 5, 9, 10)
        base.outline_aura(c, 9, 10, density=3)
        return c

    if state == "rage":
        # Чёрная броня Роты Смерти: красное и золото -> чёрный/сталь,
        # белое -> сталь, зелёные линзы -> красные
        base.recolor(c, {9: 3, 8: 2, 7: 2, 10: 5, 6: 5, 5: 3, 3: 2, 4: 9, 14: 9,
                         11: 2, 12: 3, 13: 5, 15: 2})
        x0, y0, x1, y1 = bbox(c)
        W, H = x1 - x0 + 1, y1 - y0 + 1
        cx = (x0 + x1) // 2
        base.draw_cross(c, x0 + int(W * 0.17), y0 + int(H * 0.17), 5, 9, 10)
        base.draw_cross(c, x1 - int(W * 0.17), y0 + int(H * 0.17), 5, 9, 10)
        ey = y0 + max(2, int(H * 0.15))
        for dx in (-4, -3, 3, 4):
            if get(c, cx + dx, ey) or get(c, cx + dx, ey - 1) or get(c, cx + dx, ey + 1):
                put(c, cx + dx, ey, 10)
        base.outline_aura(c, 9, 10, density=4)
        base.draw_cross(c, x0 + int(W * 0.17), y0 + int(H * 0.17), 4, 9, 10)
        base.draw_cross(c, x1 - int(W * 0.17), y0 + int(H * 0.17), 4, 9, 10)
        return c

    if state == "wounded":
        base.kneel(c, 16)
        x0, y0, x1, y1 = bbox(c)
        base.shift_top(c, max(0, min(2, 94 - x1)), 2, 0.55)
        x0, y0, x1, y1 = bbox(c)
        W, H = x1 - x0 + 1, y1 - y0 + 1
        cx = (x0 + x1) // 2
        base.draw_drop(c, cx - 5, y0 + int(H * 0.30), 7, 9, 10)
        base.draw_drop(c, cx + 7, y0 + int(H * 0.46), 6, 8, 9)
        base.draw_drop(c, cx - 11, y0 + int(H * 0.58), 5, 9, 10)
        base.draw_drop(c, cx + 12, y1 - 12, 5, 7, 9)
        for i, (dx, dy) in enumerate(((-6, 12), (4, 18), (9, 10), (-2, 25),
                                      (12, 22), (-9, 30), (3, 32))):
            x, y = cx + dx, y0 + dy
            if get(c, x, y):
                put(c, x, y, 5 if i % 2 else 3)
                put(c, x + 1, y, 3 if i % 2 else 5)
        base.draw_spark(c, x1 - 6, y1 - 4, 12, 13)
        base.draw_spark(c, x0 + 4, y1 - 7, 13, 6)
        return c

    raise ValueError("неизвестное состояние %s" % state)


# ---------------------------------------------------------------- сборка

def build_sprites(src_dir):
    out = {}
    meta = {}
    for rank in RANKS:
        fname, th = RANK_SRC[rank]
        base_c, info = build_base(src_dir, fname, th)
        meta[rank] = {"src": fname, "box": "%dx%d" % (info[4] - info[2] + 1,
                                                     info[5] - info[3] + 1),
                      "raw": "%dx%d" % (info[0], info[1])}
        print("%-13s <- %-26s фигура %dx%d (исходник %dx%d)" % (
            rank, fname, info[4] - info[2] + 1, info[5] - info[3] + 1,
            info[0], info[1]))
        for state in STATES:
            c = bytearray(base_c)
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


def make_preview_single(sp):
    px = bytearray([1]) * (SPRITE_W * SPRITE_H)
    for y in range(SPRITE_H):
        for x in range(SPRITE_W):
            v = sp[y * SPRITE_W + x]
            if v != 0:
                px[y * SPRITE_W + x] = v
    return SPRITE_W, SPRITE_H, px


def update_manifest(src_label):
    mpath = os.path.join(V3, "manifest_v3.json")
    with open(mpath, encoding="utf-8") as f:
        man = json.load(f)
    man["task"] = "T-0055"
    man["reference"] = "visual/base_roster (8 утверждённых PNG + roster.png)"
    man["generator"] = "assets/v3/tools/gen_assets_v3_roster.py"
    man["roster"] = src_label
    man["extras"] = [{
        "file": "sprites/sp_dreadnought_calm.png",
        "name": "dreadnought_calm",
        "w": SPRITE_W, "h": SPRITE_H,
        "note": "отдельный Дредноут (не ранг), 96x112, якорь [48,106]",
    }]
    with open(mpath, "w", encoding="utf-8") as f:
        json.dump(man, f, ensure_ascii=False, indent=1)
        f.write("\n")


def main():
    src_dir = sys.argv[1] if len(sys.argv) > 1 else os.environ.get(
        "WAH_BASE_ROSTER", os.path.join(PROJECT, "visual", "base_roster"))
    if not os.path.isdir(src_dir):
        print("нет каталога ростера: %s" % src_dir, file=sys.stderr)
        return 1
    sprites, meta = build_sprites(src_dir)
    for rank in RANKS:
        for state in STATES:
            write_png(os.path.join(V3, "sprites", "sp_%s_%s.png" % (rank, state)),
                      SPRITE_W, SPRITE_H, PALETTE, sprites[(rank, state)],
                      transparent=0)
    w, h, px = make_preview_sheet(sprites)
    write_png(os.path.join(V3, "preview_sheet.png"), w, h, PALETTE, px)
    # Дредноут — отдельный спрайт (extras), в 42-массив не входит
    dread, dinfo = build_base(src_dir, DREAD_SRC[0], DREAD_SRC[1])
    write_png(os.path.join(V3, "sprites", "sp_dreadnought_calm.png"),
              SPRITE_W, SPRITE_H, PALETTE, dread, transparent=0)
    w, h, px = make_preview_single(dread)
    write_png(os.path.join(V3, "preview_dreadnought.png"), w, h, PALETTE, px)
    print("%-13s <- %-26s фигура %dx%d (исходник %dx%d)" % (
        "dreadnought", DREAD_SRC[0], dinfo[4] - dinfo[2] + 1,
        dinfo[5] - dinfo[3] + 1, dinfo[0], dinfo[1]))
    update_manifest(os.path.basename(os.path.normpath(src_dir)))
    print("sprites=%d (+dreadnought) preview=%dx%d" % (
        len(sprites), SPRITE_W * 7, SPRITE_H * 6))
    return 0


if __name__ == "__main__":
    sys.exit(main())
