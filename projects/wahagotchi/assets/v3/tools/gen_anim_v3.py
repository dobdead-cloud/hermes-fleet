#!/usr/bin/env python3
"""T-0056: GIF-анимации «Вахагочи» v3 на базе спрайтов T-0055.

Вход:  assets/v3/sprites/sp_<rank>_<state>.png (42 шт.) + sp_dreadnought_calm.png
Выход: assets/v3/anim/<key>.gif (43 шт.), assets/v3/anim_frames/<key>/f01.png…,
       assets/v3/anim_manifest.json,
       visual/v3/t0056/overview.png, overview.gif, preview_<key>.gif.

Кадр 1 — исходный спрайт T-0055 без изменений. Остальные кадры — малые
живые правки (сдвиг силуэта на 1 px, перекраска акцентных пикселей палитры,
одиночная искра/капля), без новых поз, оружия и шлемов. Палитра 16 цветов,
index 0 — прозрачность, GIF: loop=0 (∞), disposal=2, 120–250 мс на кадр.

Запуск (из корня проекта): python assets/v3/tools/gen_anim_v3.py
"""
import json
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(V3))
SPRITES = os.path.join(V3, "sprites")
ANIM = os.path.join(V3, "anim")
FRAMES = os.path.join(V3, "anim_frames")
VISUAL = os.path.join(ROOT, "visual", "v3", "t0056")

W, H = 96, 112
PALETTE = [
    (0, 0, 0), (10, 31, 13), (22, 26, 32), (52, 60, 72),
    (46, 94, 154), (152, 164, 178), (232, 238, 240), (74, 12, 18),
    (142, 20, 28), (210, 36, 44), (255, 90, 90), (110, 82, 22),
    (200, 154, 52), (255, 224, 122), (0, 255, 65), (0, 122, 44),
]
ANCHOR = [48, 106]

RANKS = ["scout", "devastator", "stormtrooper", "tactical",
         "sergeant", "terminator", "sanguinary"]
STATES = ["calm", "repair", "pray", "thirst", "rage", "wounded"]

# длительности кадров, мс (120–250 → 4–8 fps)
DURATIONS = {
    "calm": [160, 140, 140, 140],
    "repair": [140, 120, 180],
    "pray": [200, 180, 180, 180],
    "thirst": [140, 120, 140, 120],
    "rage": [140, 140, 140, 140],
    "wounded": [220, 180, 220, 180],
    "dreadnought": [140, 120, 140, 120],
}
PLAN = {
    "calm": "покачивание корпуса ±1 px, мерцание визора (14↔15, вспышка 14→6)",
    "repair": "блик на пластине 13→6, тусклый блик 13→12, искра у пластины",
    "pray": "пульсация золота нимба 12/13→13 (пик) и →12 (спад), покачивание ±1 px",
    "thirst": "пульс красной ауры (шахматное 10→9 по кадрам), дрожь ±1 px, капля 10",
    "rage": "красно-чёрное мерцание 9↔10, вспышка линз, тряска ±1 px",
    "wounded": "тяжёлое дыхание/покачивание ±1 px, капля крови 8",
    "dreadnought": "холостой ход ±1 px, сканер 14↔15→6, вспышка золота 13→12",
}


def load_grid(path):
    im = Image.open(path)
    px = im.load()
    return [[px[x, y] for x in range(W)] for y in range(H)]


def copy_grid(g):
    return [row[:] for row in g]


def shift_x(g, dx):
    """Сдвиг всего силуэта по X на ±1 px (поля спрайтов 1 px — обрезки нет)."""
    out = [[0] * W for _ in range(H)]
    for y in range(H):
        row = g[y]
        dst = out[y]
        for x in range(W):
            sx = x - dx
            if 0 <= sx < W:
                dst[x] = row[sx]
    return out


def recolor(g, src, dst):
    """Перекраска пикселей палитры (src → dst); src может быть кортежем индексов."""
    srcs = (src,) if isinstance(src, int) else tuple(src)
    out = copy_grid(g)
    for y in range(H):
        for x in range(W):
            if out[y][x] in srcs:
                out[y][x] = dst
    return out


def swap_colors(g, a, b):
    out = copy_grid(g)
    for y in range(H):
        for x in range(W):
            v = out[y][x]
            if v == a:
                out[y][x] = b
            elif v == b:
                out[y][x] = a
    return out


def dither_recolor(g, src, dst, parity):
    """Перекраска только части пикселей src→dst по шахматке (мягкий пульс ауры)."""
    out = copy_grid(g)
    for y in range(H):
        for x in range(W):
            if out[y][x] == src and ((x + y) & 1) == parity:
                out[y][x] = dst
    return out


def put_pixel(g, x, y, color):
    if 0 <= x < W and 0 <= y < H and g[y][x] == 0:
        g[y][x] = color
        return True
    return False


def add_drop(g, color, x_pref=48):
    """Капля/искра: 1 px цвета color под нижним пикселем силуэта, ближайшим к x_pref."""
    best = None
    for x in range(W):
        for y in range(H - 1, -1, -1):
            if g[y][x] != 0:
                if best is None or abs(x - x_pref) < abs(best[0] - x_pref):
                    best = (x, y)
                break
    if best and put_pixel(g, best[0], best[1] + 1, color):
        return True
    return False


def add_spark(g, color, x_pref=78):
    """Искра на 1 px рядом с верхней частью силуэта (у пластины/инструмента)."""
    for x in range(x_pref, x_pref - 30, -1):
        for y in range(20, 70):
            if g[y][x] != 0:
                for dx, dy in ((-2, -1), (2, -1), (0, -2), (3, 0)):
                    if put_pixel(g, x + dx, y + dy, color):
                        return True
                return False
    return False


def build_frames(state, base):
    """Список кадров (индексы палитры) для состояния. base — исходный спрайт."""
    if state == "calm":
        f2 = recolor(shift_x(base, 1), 14, 15)
        f3 = recolor(base, 14, 6)
        f4 = recolor(shift_x(base, -1), 14, 15)
        return [copy_grid(base), f2, f3, f4]
    if state == "repair":
        f2 = recolor(base, 13, 6)
        add_spark(f2, 13)
        f3 = recolor(base, 13, 12)
        add_spark(f3, 13)
        return [copy_grid(base), f2, f3]
    if state == "pray":
        f2 = recolor(shift_x(base, 1), (12, 13), 13)
        f3 = recolor(base, (12, 13), 12)
        f4 = recolor(shift_x(base, -1), (12, 13), 13)
        return [copy_grid(base), f2, f3, f4]
    if state == "thirst":
        f2 = dither_recolor(shift_x(base, 1), 10, 9, 0)
        f3 = copy_grid(base)
        f3 = dither_recolor(f3, 10, 9, 1)
        add_drop(f3, 10)
        f4 = dither_recolor(shift_x(base, -1), 10, 9, 1)
        return [copy_grid(base), f2, f3, f4]
    if state == "rage":
        f2 = swap_colors(shift_x(base, 1), 9, 10)
        f3 = recolor(base, 9, 10)
        f4 = recolor(shift_x(base, -1), 10, 9)
        return [copy_grid(base), f2, f3, f4]
    if state == "wounded":
        f2 = shift_x(base, 1)
        f3 = copy_grid(base)
        add_drop(f3, 8)
        f4 = shift_x(base, -1)
        add_drop(f4, 8, x_pref=52)
        return [copy_grid(base), f2, f3, f4]
    if state == "dreadnought":
        f2 = recolor(shift_x(base, 1), 14, 15)
        f3 = recolor(base, 14, 6)
        add_spark(f3, 13)
        f4 = recolor(shift_x(base, -1), (15, 13), 14)
        return [copy_grid(base), f2, f3, f4]
    raise ValueError(state)


def grid_to_image(g):
    im = Image.new("P", (W, H), 0)
    pal = []
    for c in PALETTE:
        pal.extend(c)
    im.putpalette(pal)
    px = im.load()
    for y in range(H):
        for x in range(W):
            px[x, y] = g[y][x]
    im.info["transparency"] = 0
    return im


def save_frames(key, frames):
    d = os.path.join(FRAMES, key)
    os.makedirs(d, exist_ok=True)
    paths = []
    for i, g in enumerate(frames, 1):
        p = os.path.join(d, "f%02d.png" % i)
        grid_to_image(g).save(p, transparency=0, bits=4)
        paths.append(p)
    return paths


def save_gif(key, frames, durations):
    ims = []
    for g in frames:
        im = grid_to_image(g)
        im.info["transparency"] = 0
        ims.append(im)
    out = os.path.join(ANIM, key + ".gif")
    ims[0].save(
        out, save_all=True, append_images=ims[1:], duration=durations,
        loop=0, disposal=2, transparency=0, optimize=False,
    )
    return out


def rgba_of(grid):
    return grid_to_image(grid).convert("RGBA")


def checker(w, h, s=8, a=(96, 104, 112), b=(120, 128, 136)):
    im = Image.new("RGB", (w, h), a)
    px = im.load()
    for y in range(h):
        for x in range(w):
            if ((x // s) + (y // s)) % 2:
                px[x, y] = b
    return im


def build_overview(all_frames, keys):
    """7×6: строки — ранги, столбцы — состояния, в ячейке все мини-кадры (×0.5)."""
    mini_w, mini_h = W // 2, H // 2
    gap = 2
    pad = 6
    label_w = 108
    head_h = 20
    cell_w = 4 * mini_w + 3 * gap + 2 * pad
    cell_h = mini_h + 2 * pad
    ow = label_w + 6 * cell_w
    oh = head_h + 7 * cell_h
    canvas = checker(ow, oh)
    dr = ImageDraw.Draw(canvas)
    try:
        font = ImageFont.load_default(size=12)
    except TypeError:
        font = ImageFont.load_default()
    for ci, st in enumerate(STATES):
        dr.text((label_w + ci * cell_w + pad, 4), st, fill=(232, 238, 240), font=font)
    for ri, rank in enumerate(RANKS):
        y0 = head_h + ri * cell_h
        dr.text((6, y0 + pad + mini_h // 2 - 6), rank, fill=(255, 224, 122), font=font)
        for ci, st in enumerate(STATES):
            key = "%s_%s" % (rank, st)
            frames = all_frames[key]
            x = label_w + ci * cell_w + pad
            for fi, g in enumerate(frames):
                mini = rgba_of(g).resize((mini_w, mini_h), Image.NEAREST)
                canvas.paste(mini, (x + fi * (mini_w + gap), y0 + pad), mini)
    out = os.path.join(VISUAL, "overview.png")
    canvas.save(out)
    return out


def build_overview_gif(all_frames, keys, name="overview.gif", scale=2):
    """Сводка: 4 лучших состояния в ряд, кадры синхронно (по кругу)."""
    cell_w, cell_h = W * scale, H * scale
    gap = 10
    n = len(keys)
    ow = gap + n * (cell_w + gap)
    oh = gap * 2 + cell_h
    nframes = max(len(all_frames[k]) for k in keys)
    ims = []
    for fi in range(nframes):
        canvas = Image.new("RGB", (ow, oh), (16, 20, 26))
        for i, k in enumerate(keys):
            frames = all_frames[k]
            g = frames[fi % len(frames)]
            big = rgba_of(g).resize((cell_w, cell_h), Image.NEAREST)
            canvas.paste(big, (gap + i * (cell_w + gap), gap), big)
        ims.append(canvas)
    out = os.path.join(VISUAL, name)
    ims[0].save(out, save_all=True, append_images=ims[1:],
                duration=[150] * nframes, loop=0, disposal=2, optimize=False)
    return out


def build_preview(key, frames, durations, scale=2):
    """Отдельное превью ×2 (прозрачность сохранена) для приложения к Issue."""
    size = (W * scale, H * scale)
    ims = []
    for g in frames:
        im = rgba_of(g).resize(size, Image.NEAREST)
        # та же 16-цветная палитра: конвертируем обратно в P
        p = Image.new("P", size, 0)
        pal = []
        for c in PALETTE:
            pal.extend(c)
        p.putpalette(pal)
        src = im.load()
        dst = p.load()
        for y in range(size[1]):
            for x in range(size[0]):
                r, gg, b, a = src[x, y]
                if a == 0:
                    dst[x, y] = 0
                else:
                    dst[x, y] = PALETTE.index((r, gg, b)) if (r, gg, b) in PALETTE else 2
        p.info["transparency"] = 0
        ims.append(p)
    out = os.path.join(VISUAL, "preview_%s.gif" % key)
    ims[0].save(out, save_all=True, append_images=ims[1:], duration=durations,
                loop=0, disposal=2, transparency=0, optimize=False)
    return out


def main():
    os.makedirs(ANIM, exist_ok=True)
    os.makedirs(FRAMES, exist_ok=True)
    os.makedirs(VISUAL, exist_ok=True)

    entries = []
    all_frames = {}
    keys = []
    items = [("%s_%s" % (r, s), r, s, "sp_%s_%s.png" % (r, s))
             for r in RANKS for s in STATES]
    items.append(("dreadnought", None, "calm", "sp_dreadnought_calm.png"))

    for key, rank, state, src_name in items:
        base = load_grid(os.path.join(SPRITES, src_name))
        frames = build_frames(state, base)
        durs = DURATIONS[state]
        assert len(frames) == len(durs), key
        save_frames(key, frames)
        save_gif(key, frames, durs)
        all_frames[key] = frames
        keys.append(key)
        entries.append({
            "key": key,
            "rank": rank,
            "state": state,
            "source": "sprites/" + src_name,
            "gif": "anim/%s.gif" % key,
            "frames_dir": "anim_frames/%s" % key,
            "frames": ["anim_frames/%s/f%02d.png" % (key, i + 1)
                       for i in range(len(frames))],
            "width": W,
            "height": H,
            "num_frames": len(frames),
            "durations_ms": durs,
            "loop": 0,
            "disposal": 2,
            "transparent_index": 0,
            "palette_size": len(PALETTE),
            "anchor": ANCHOR,
            "effect": PLAN[state],
        })

    manifest = {
        "version": 3,
        "task": "T-0056",
        "project": "wahagotchi",
        "description": "GIF-анимации v3: 42 состояния (7 рангов × 6 состояний) + Дредноут; "
                       "кадр 1 = статичный спрайт T-0055, loop=0 (∞), палитра 16 цветов, index 0 прозрачный.",
        "width": W,
        "height": H,
        "anchor": ANCHOR,
        "loop": 0,
        "loop_meaning": "infinite",
        "palette": [list(c) for c in PALETTE],
        "count": len(entries),
        "animations": entries,
    }
    with open(os.path.join(V3, "anim_manifest.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)

    ov_png = build_overview(all_frames, keys)
    best = ["sergeant_calm", "terminator_rage", "sanguinary_pray", "scout_thirst"]
    ov_gif = build_overview_gif(all_frames, best)
    previews = []
    for k in ["sergeant_calm", "terminator_rage", "sanguinary_pray",
              "scout_repair", "dreadnought"]:
        st = "dreadnought" if k == "dreadnought" else k.split("_", 1)[1]
        previews.append(build_preview(k, all_frames[k], DURATIONS[st]))

    print("animations:", len(entries))
    print("overview:", ov_png)
    print("overview_gif:", ov_gif)
    for p in previews:
        print("preview:", p)


if __name__ == "__main__":
    main()
