#!/usr/bin/env python3
"""T-0056: QA GIF-анимаций v3 «Вахагочи» (43 GIF + кадры + манифест + обзоры).

Проверяет: наличие всех 43 GIF (42 состояния + dreadnought), размер 96×112,
2–4 кадра, loop=0 (∞), длительности кадров 120–250 мс, ≤16 цветов,
прозрачность (index 0; фон не «чёрный квадрат»), кадр 1 пиксельно равен
статичному спрайту T-0055, кадры PNG совпадают с кадрами GIF, малые отличия
кадров 2+ (без разрушения силуэта/обрезки), валидность anim_manifest.json
(43 записи), наличие overview.png/overview.gif и превью.
Код возврата 0 — чисто.
"""
import glob
import json
import os
import sys
import warnings

from PIL import Image, ImageSequence

warnings.filterwarnings("ignore", category=DeprecationWarning)

HERE = os.path.dirname(os.path.abspath(__file__))
V3 = os.path.dirname(HERE)
ROOT = os.path.dirname(os.path.dirname(V3))
SPRITES = os.path.join(V3, "sprites")
ANIM = os.path.join(V3, "anim")
FRAMES = os.path.join(V3, "anim_frames")
VISUAL = os.path.join(ROOT, "visual", "v3", "t0056")
W, H = 96, 112
RANKS = ["scout", "devastator", "stormtrooper", "tactical",
         "sergeant", "terminator", "sanguinary"]
STATES = ["calm", "repair", "pray", "thirst", "rage", "wounded"]
EXPECT = ["%s_%s" % (r, s) for r in RANKS for s in STATES] + ["dreadnought"]
BEST = ["sergeant_calm", "terminator_rage", "sanguinary_pray", "scout_repair",
        "dreadnought"]

fails = []
checks = 0


def check(cond, msg):
    global checks
    checks += 1
    if not cond:
        fails.append(msg)
    return bool(cond)


def read_gif(path):
    im = Image.open(path)
    frames = []
    durs = []
    for fr in ImageSequence.Iterator(im):
        frames.append(fr.convert("RGBA"))
        durs.append(fr.info.get("duration"))
    return im, frames, durs


def opaque_mask(im):
    px = im.load()
    return {(x, y) for y in range(im.height) for x in range(im.width)
            if px[x, y][3] > 0}


def main():
    manifest_path = os.path.join(V3, "anim_manifest.json")
    if not os.path.isfile(manifest_path):
        print("FAIL: нет anim_manifest.json")
        return 1
    man = json.load(open(manifest_path, encoding="utf-8"))
    entries = man.get("animations", [])
    check(len(entries) == 43, "манифест: записей %d, нужно 43" % len(entries))
    check([e["key"] for e in entries] == EXPECT, "манифест: состав/порядок ключей")
    by_key = {e["key"]: e for e in entries}
    check(len(man.get("palette", [])) == 16, "манифест: палитра не 16 цветов")

    total_frames = 0
    total_bytes = 0
    max_gif = (0, "")
    fps_list = []
    changed_pct = []

    for key in EXPECT:
        gif = os.path.join(ANIM, key + ".gif")
        if not check(os.path.isfile(gif), "%s: нет GIF" % key):
            continue
        total_bytes += os.path.getsize(gif)
        if os.path.getsize(gif) > max_gif[0]:
            max_gif = (os.path.getsize(gif), key)
        im, frames, durs = read_gif(gif)
        n = len(frames)
        total_frames += n
        check(im.size == (W, H), "%s: размер %s" % (key, im.size))
        check(2 <= n <= 4, "%s: кадров %d" % (key, n))
        check(im.info.get("loop", -1) == 0, "%s: loop=%r" % (key, im.info.get("loop")))
        check(len(set(frames[0].getdata())) <= 16,
              "%s: цветов %d" % (key, len(set(frames[0].getdata()))))
        check(all(d is not None and 120 <= d <= 250 for d in durs),
              "%s: длительности %r" % (key, durs))
        if durs and all(durs):
            fps = 1000.0 * n / sum(durs)
            fps_list.append(fps)
            check(4.0 <= fps <= 8.0, "%s: fps %.2f" % (key, fps))

        # источник T-0055
        src_name = "sp_dreadnought_calm.png" if key == "dreadnought" else \
            "sp_%s.png" % key
        src = Image.open(os.path.join(SPRITES, src_name)).convert("RGBA")
        check(frames[0].tobytes() == src.tobytes(),
              "%s: кадр 1 не равен спрайту %s" % (key, src_name))
        src_opaque = opaque_mask(src)
        check(len(src_opaque) > 500, "%s: пустой спрайт" % key)

        # прозрачность: фон прозрачный, углы кадра пустые
        for fi, fr in enumerate(frames):
            a = fr.getchannel("A")
            check(a.getpixel((0, 0)) == 0 and a.getpixel((W - 1, 0)) == 0
                  and a.getpixel((0, H - 1)) == 0 and a.getpixel((W - 1, H - 1)) == 0,
                  "%s f%d: углы не прозрачны" % (key, fi + 1))
            n_transp = sum(1 for v in a.getdata() if v == 0)
            check(n_transp > W * H * 0.2, "%s f%d: прозрачных мало (%d)" % (key, fi + 1, n_transp))
            check(len(set(fr.getdata())) <= 16, "%s f%d: >16 цветов" % (key, fi + 1))

        # кадры 2+: малые отличия (сдвиг ±1 px / акцент / искра), силуэт сохранён
        op0 = opaque_mask(frames[0])
        r0 = frames[0].load()
        for fi, fr in enumerate(frames[1:], 2):
            opi = opaque_mask(fr)
            ri = fr.load()
            # "нет обрезки": ни один непрозрачный пиксель не потерян (сдвиг ±1
            # сохраняет площадь; капля/искра могут добавить 1–4 пикселя)
            d_area = len(opi) - len(op0)
            check(0 <= d_area <= 4, "%s f%d: площадь силуэта %d vs %d (обрезка?)"
                  % (key, fi, len(opi), len(op0)))
            ysi = [y for _, y in opi]
            check(max(ysi) >= max(y for _, y in op0) - 0,
                  "%s f%d: силуэт обрезан снизу" % (key, fi))
            # минимальное отличие от кадра 1 при сдвиге dx ∈ {-1,0,+1}
            best = None
            for dx in (-1, 0, 1):
                d = 0
                for y in range(H):
                    for x in range(W):
                        sx = x - dx
                        v0 = r0[sx, y] if 0 <= sx < W else (0, 0, 0, 0)
                        if v0 != ri[x, y]:
                            d += 1
                best = d if best is None else min(best, d)
            pct = 100.0 * best / len(op0)
            changed_pct.append(pct)
            check(pct <= 12.0, "%s f%d: отличий от кадра 1 (со сдвигом) %.1f%%"
                  % (key, fi, pct))

        # кадры PNG = кадры GIF
        for fi in range(n):
            fp = os.path.join(FRAMES, key, "f%02d.png" % (fi + 1))
            if not check(os.path.isfile(fp), "%s: нет кадра %s" % (key, fp)):
                continue
            pim = Image.open(fp).convert("RGBA")
            check(pim.size == (W, H), "%s f%d PNG размер" % (key, fi + 1))
            check(pim.tobytes() == frames[fi].tobytes(),
                  "%s f%d: PNG != GIF" % (key, fi + 1))
        extra = sorted(glob.glob(os.path.join(FRAMES, key, "f*.png")))
        check(len(extra) == n, "%s: PNG-кадров %d, в GIF %d" % (key, len(extra), n))

        # манифест, запись
        e = by_key.get(key)
        if check(e is not None, "%s: нет записи в манифесте" % key):
            check(e["gif"] == "anim/%s.gif" % key, "%s: путь gif" % key)
            check(e["width"] == W and e["height"] == H, "%s: w/h" % key)
            check(e["num_frames"] == n, "%s: num_frames" % key)
            check(e["durations_ms"] == durs, "%s: durations_ms != GIF" % key)
            check(e["loop"] == 0, "%s: loop" % key)
            check(e["source"] == "sprites/" + src_name, "%s: source" % key)
            check(e["anchor"] == [48, 106], "%s: anchor" % key)

    # лишних GIF нет
    gifs = sorted(os.path.basename(p) for p in glob.glob(os.path.join(ANIM, "*.gif")))
    check(gifs == sorted(k + ".gif" for k in EXPECT),
          "в anim/ лишние/недостающие GIF: %d" % len(gifs))

    # обзоры и превью
    ovp = os.path.join(VISUAL, "overview.png")
    ovg = os.path.join(VISUAL, "overview.gif")
    check(os.path.isfile(ovp), "нет overview.png")
    if os.path.isfile(ovp):
        im = Image.open(ovp)
        check(im.size[0] > 1000 and im.size[1] > 400, "overview.png размер %s" % (im.size,))
    if check(os.path.isfile(ovg), "нет overview.gif"):
        im, frames, durs = read_gif(ovg)
        check(len(frames) >= 3, "overview.gif кадров %d" % len(frames))
        check(im.info.get("loop", -1) == 0, "overview.gif loop")
        check(im.size == (10 + 4 * (W * 2 + 10), 20 + H * 2), "overview.gif размер %s" % (im.size,))
    for key in BEST:
        p = os.path.join(VISUAL, "preview_%s.gif" % key)
        if check(os.path.isfile(p), "нет превью %s" % key):
            im, frames, durs = read_gif(p)
            check(im.size == (W * 2, H * 2), "превью %s размер %s" % (key, im.size))
            check(im.info.get("loop", -1) == 0, "превью %s loop" % key)

    # спрайты T-0055 не тронуты (состав 43 файла)
    sp = sorted(glob.glob(os.path.join(SPRITES, "sp_*.png")))
    check(len(sp) == 43, "спрайтов T-0055: %d" % len(sp))

    print("GIF: %d, кадров всего: %d, суммарно %.1f КБ, макс %.1f КБ (%s)" % (
        len(gifs), total_frames, total_bytes / 1024.0,
        max_gif[0] / 1024.0, max_gif[1]))
    if fps_list:
        print("fps: %.2f…%.2f (среднее %.2f)" % (min(fps_list), max(fps_list),
                                                  sum(fps_list) / len(fps_list)))
    if changed_pct:
        print("отличия кадров 2+: %.2f%%…%.2f%% пикселей от кадра 1" % (
            min(changed_pct), max(changed_pct)))
    print("проверок: %d, провалов: %d" % (checks, len(fails)))
    for f in fails[:40]:
        print("FAIL:", f)
    print("QA:", "PASS" if not fails else "FAIL")
    return 0 if not fails else 1


if __name__ == "__main__":
    sys.exit(main())
