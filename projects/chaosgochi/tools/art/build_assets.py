#!/usr/bin/env python3
"""Сборка assets/chaosgochi/assets.bin (CGAS v2) из import/v16 + v17_1 + v18_1.

Запуск: python tools/art/build_assets.py [--import16 DIR] [--import17 DIR]
                                        [--import18 DIR] [--out DIR]
Требуется Pillow; остальное stdlib.

CGAS v2 (little-endian), заголовок 128 Б:
  0  'CGAS'  4  u8 version=2  5 u8 clips=81  6 u8 bgs=14  7 u8 portal=40
  8  u8 audio=14  9 u8 figures=9  10 u8 gfx_groups  11 u8 reserved
  12 u32 clip_off           16 u32 bg_off
  20 u32 portal_index_off   24 u32 portal_data_off
  28 u32 audio_index_off    32 u32 audio_data_off
  36 u32 lair_fx_off        40 u32 lair_fx_size
  44 u32 ritual_fx_off      48 u32 ritual_fx_size
  52 u32 seal_off           56 u32 seal_size
  60 u32 figure_index_off   64 u32 figure_data_off
  68 u32 gfx_archive_off    72 u32 gfx_archive_size
  76 u32 total_size         80 u32 data_crc32  (CRC32(body [128,total_size)))
  84..127 reserved (нули)

Секции:
  clips 81×21536 (палитра 16 RGB565 + 4 кадра 96×112 4bpp, порядок rank×state);
  bgs 14×28832 (палитра 16 + 240×240 4bpp; порядок BG_NAMES);
  portal_index 40×{u32 off,u32 size}; portal_data — кадры 8bpp с палитрой;
  audio_index 14×{u32 off,u32 size}; audio_data PCM S16LE mono 24 кГц
    (порядок: 12 из V16 + blaster, landing из V17.1, ресемпл из любого 16/22.05k);
  lair_fx (LFX1, 75 532 Б), ritual_fx (RIT, 354 223 Б), seal (21 536 Б);
  figure_index 9×{u32 off,u32 size}; figure_data 9 фигур по 21 536 Б;
  gfx_archive (CGFA v1, см. ниже).

CGFA v1 (сжатые кадры V18.1, offset = начало архива):
  0  'CGFA' u16 version=1 u16 group_count u32 group_table_off (absolute)
  group (16 Б): u16 id, u16 w, u16 h, u8 bpp (4|8), u8 flags (bit0 = alpha:
    индекс 0 прозрачный, палитра — цвета 1..n; если 0 — все индексы цвета 0..n-1),
    u32 frame_count, u32 frames_off (absolute).
  frame (12 Б): u32 data_off (absolute), u32 comp_len, u32 raw_len.
  data: zlib(payload); payload = u16 ncolors + ncolors×RGB565 + пиксели
    (4bpp: старший ниббл — чётный пиксель; 8bpp: байт на пиксель).
  Группы: 0x0101..0x0109 — Арена (формы 1..9, 32 кадра 204×152);
    0x0201 поле Дредноута (40×240×194, 8bpp, opaque);
    0x0202 кабина (40×240×194, 8bpp, alpha);
    0x0203 высадка Штурмовик (40×240×194, 8bpp, alpha);
    0x0204 высадка Опустошитель (40×240×194, 8bpp, alpha);
    0x0205/6/7 выстрелы Лево/Центр/Право (по 6×240×194, 8bpp, alpha);
    0x0208 попадание (16×240×194, 4bpp, alpha);
    0x0209 капсула (5×84×80, 4bpp, alpha);
    0x020A бластер (1×84×84, 4bpp, alpha);
    0x020B Штурмовик (1×96×112, 4bpp, alpha);
    0x020C Опустошитель (1×96×112, 4bpp, alpha);
    0x020D Пустошь (1×240×194, 8bpp, opaque).
"""
from __future__ import annotations

import argparse
import array
import hashlib
import json
import pathlib
import struct
import sys
import wave
import zlib

from PIL import Image

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent


def _rel_src(p):
    """Путь источника в манифесте — относительно корня проекта (без локальных путей)."""
    try:
        return pathlib.Path(p).resolve().relative_to(ROOT).as_posix()
    except ValueError:
        return pathlib.Path(p).name

CLIP_COUNT = 81
CLIP_PAL_BYTES = 32
CLIP_FRAME_BYTES = 96 * 112 // 2
CLIP_RECORD = CLIP_PAL_BYTES + 4 * CLIP_FRAME_BYTES          # 21536
BG_COUNT = 14
BG_NAMES = ["01_lair", "02_evolution", "03_altar", "04_trials", "05_duel",
            "06_invasion", "07_ritual", "08_forge", "09_arena",
            "10_possession", "11_ascension", "12_legacy", "13_link",
            "14_cogitator"]
BG_FILES = ["01_Логово.png", "02_Эволюция.png", "03_Алтарь.png",
            "04_Испытания.png", "05_Дуэль.png", "06_Отражение_вторжения.png",
            "07_Ритуал.png", "08_Кузница.png", "09_Арена.png",
            "10_Одержимость.png", "11_Вознесение.png", "12_Наследие.png",
            "13_Связь.png", "14_Когитатор.png"]
BG_PAL_BYTES = 32
BG_PIX_BYTES = 240 * 240 // 2
BG_RECORD = BG_PAL_BYTES + BG_PIX_BYTES                        # 28832
PORTAL_COUNT = 40
AUDIO_OLD = ["defeat", "step", "shot", "menu", "ritual", "reload",
             "reward", "impact", "growl", "ascension", "warp", "forge"]
AUDIO_NEW = ["blaster", "landing"]
AUDIO_NAMES = AUDIO_OLD + AUDIO_NEW
AUDIO_COUNT = len(AUDIO_NAMES)                                  # 14
FIGURE_COUNT = 9
FIGURE_BYTES = 21536
HEADER_BYTES = 128
MAGIC = b"CGAS"
VERSION = 2
DST_RATE = 24000
MAX_BLOB = 8 * 1024 * 1024

GFX_GROUPS = []
for _r in range(1, 10):
    GFX_GROUPS.append({"id": 0x0100 + _r, "dir": f"Спрайты/Арена/{_r:02d}_*",
                       "w": 204, "h": 152, "bpp": 4, "alpha": True,
                       "frames": 32, "kind": "arena", "rank": _r})
GFX_GROUPS += [
    {"id": 0x0201, "paths": "Фоны/Анимация/06_Дредноут/Поле_50мс/*.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": False, "frames": 40, "kind": "dread_field"},
    {"id": 0x0202, "paths": "Спрайты/Дредноут/Кабина_50мс/*.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": True, "frames": 40, "kind": "dread_cabin"},
    {"id": 0x0203, "paths": "Спрайты/Дредноут/Высадка_50мс/Штурмовик/*.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": True, "frames": 40, "kind": "land_assault"},
    {"id": 0x0204, "paths": "Спрайты/Дредноут/Высадка_50мс/Опустошитель/*.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": True, "frames": 40, "kind": "land_heavy"},
    {"id": 0x0205, "paths": "Спрайты/Дредноут/Выстрел_50мс/Левый/*.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": True, "frames": 6, "kind": "shot_left"},
    {"id": 0x0206, "paths": "Спрайты/Дредноут/Выстрел_50мс/Центр/*.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": True, "frames": 6, "kind": "shot_center"},
    {"id": 0x0207, "paths": "Спрайты/Дредноут/Выстрел_50мс/Правый/*.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": True, "frames": 6, "kind": "shot_right"},
    {"id": 0x0208, "paths": "Спрайты/Дредноут/Попадание_50мс/*.png",
     "w": 240, "h": 194, "bpp": 4, "alpha": True, "frames": 16, "kind": "hit"},
    {"id": 0x0209, "paths": "Спрайты/Дредноут/Капсула/*.png",
     "w": 84, "h": 80, "bpp": 4, "alpha": True, "frames": 5, "kind": "pod"},
    {"id": 0x020A, "paths": "Спрайты/Дредноут/Бластер.png",
     "w": 84, "h": 84, "bpp": 4, "alpha": True, "frames": 1, "kind": "spr_blaster"},
    {"id": 0x020B, "paths": "Спрайты/Дредноут/Штурмовик.png",
     "w": 96, "h": 112, "bpp": 4, "alpha": True, "frames": 1, "kind": "spr_assault"},
    {"id": 0x020C, "paths": "Спрайты/Дредноут/Опустошитель.png",
     "w": 96, "h": 112, "bpp": 4, "alpha": True, "frames": 1, "kind": "spr_heavy"},
    {"id": 0x020D, "paths": "Фоны/Анимация/06_Дредноут/Пустошь.png",
     "w": 240, "h": 194, "bpp": 8, "alpha": False, "frames": 1, "kind": "wastes"},
]


def rgb565(r: int, g: int, b: int) -> int:
    return ((r * 31 + 127) // 255) << 11 | ((g * 63 + 127) // 255) << 5 | ((b * 31 + 127) // 255)


def pal565(palette: list[int], n: int) -> bytes:
    out = bytearray()
    for i in range(n):
        r = palette[3 * i] if 3 * i < len(palette) else 0
        g = palette[3 * i + 1] if 3 * i + 1 < len(palette) else 0
        b = palette[3 * i + 2] if 3 * i + 2 < len(palette) else 0
        out += struct.pack("<H", rgb565(r, g, b))
    return bytes(out)


def load_p(path: pathlib.Path, size: tuple[int, int]):
    im = Image.open(path)
    if im.size != size:
        raise SystemExit(f"{path.name}: размер {im.size}, ожидается {size}")
    if im.mode != "P":
        raise SystemExit(f"{path.name}: режим {im.mode}, ожидается P")
    return im.tobytes(), (im.getpalette() or [])


def pack4(raw: bytes) -> bytes:
    out = bytearray(len(raw) // 2)
    for j in range(len(out)):
        even = raw[2 * j]
        odd = raw[2 * j + 1]
        if even > 15 or odd > 15:
            raise SystemExit("индекс >15 в 4bpp-картинке")
        out[j] = (even << 4) | odd
    return bytes(out)


def build_clips(imp: pathlib.Path) -> bytes:
    parts: list[bytes] = []
    for rank in range(1, 10):
        for state in range(1, 10):
            frames: list[bytes] = []
            pal = None
            for f in range(4):
                raw, palette = load_p(imp / "sprites" / f"r{rank}_s{state}_f{f}.png",
                                      (96, 112))
                if f == 0:
                    pal = palette
                frames.append(pack4(raw))
            parts.append(pal565(pal, 16) + b"".join(frames))
    out = b"".join(parts)
    assert len(out) == CLIP_COUNT * CLIP_RECORD, len(out)
    return out


def _rgba_index(path: pathlib.Path, size: tuple[int, int], alpha: bool,
                bpp: int):
    im = Image.open(path).convert("RGBA")
    if im.size != size:
        raise SystemExit(f"{path}: размер {im.size} != {size}")
    w, h = size
    px = im.tobytes()
    idx = bytearray(w * h)
    cmap: dict[tuple[int, int, int], int] = {}
    colors: list[tuple[int, int, int]] = []
    limit = 15 if (bpp == 4 and alpha) else (16 if bpp == 4 else 255)
    for i in range(w * h):
        r, g, b, a = px[4 * i], px[4 * i + 1], px[4 * i + 2], px[4 * i + 3]
        if alpha and a == 0:
            idx[i] = 0
            continue
        if alpha and a != 255:
            raise SystemExit(f"{path}: полупрозрачный пиксель {a}")
        key = (r, g, b)
        v = cmap.get(key)
        if v is None:
            if alpha:
                if len(colors) >= limit:
                    raise SystemExit(f"{path}: >{limit} цветов для {bpp}bpp")
                colors.append(key)
                v = len(colors)          # 1..n
            else:
                if len(colors) >= limit:
                    raise SystemExit(f"{path}: >{limit} цветов для {bpp}bpp")
                v = len(colors)          # 0..n-1
                colors.append(key)
            cmap[key] = v
        idx[i] = v
    pal = []
    for (r, g, b) in colors:
        pal.extend((r, g, b))
    payload = struct.pack("<H", len(colors)) + pal565(pal, len(colors))
    if bpp == 4:
        payload += pack4(bytes(idx))
    else:
        payload += bytes(idx)
    return payload, len(colors)


def build_gfx(imp18: pathlib.Path):
    enc_groups = []
    for g in GFX_GROUPS:
        if g["kind"] == "arena":
            d = sorted((imp18 / "Спрайты" / "Арена").glob(g["dir"].split("/")[-1]))
            if len(d) != 1:
                raise SystemExit(f"Арена {g['rank']}: каталог не найден")
            files = sorted(d[0].glob("*.png"))
        else:
            files = sorted(imp18.glob(g["paths"]))
        if len(files) != g["frames"]:
            raise SystemExit(f"группа 0x{g['id']:04X}: кадров {len(files)} != {g['frames']}")
        blobs = []
        palette_max = 0
        for f in files:
            payload, nc = _rgba_index(f, (g["w"], g["h"]), g["alpha"], g["bpp"])
            palette_max = max(palette_max, nc)
            comp = zlib.compress(payload, 9)
            blobs.append((f.name, comp, len(payload)))
        enc_groups.append({**g, "files": files, "blobs": blobs,
                           "palette_max": palette_max})
    # offsets
    header_len = 12
    table_len = 16 * len(enc_groups)
    dir_total = sum(12 * len(g["blobs"]) for g in enc_groups)
    cur = header_len + table_len + dir_total
    for g in enc_groups:
        cur += 12 * len(g["blobs"])
        for (_, comp, _) in g["blobs"]:
            cur += len(comp)
            cur = (cur + 3) & ~3
    return enc_groups, cur


def write_gfx(enc_groups, archive_size, archive_off: int) -> bytes:
    buf = bytearray(archive_size)
    struct.pack_into("<4sHHI", buf, 0, b"CGFA", 1, len(enc_groups),
                     archive_off + 12)
    cursor = 12 + 16 * len(enc_groups) + 12 * sum(len(g["blobs"]) for g in enc_groups)
    for gi, g in enumerate(enc_groups):
        frames_off = cursor
        cursor += 12 * len(g["blobs"])
        struct.pack_into("<HHHBBII", buf, 12 + 16 * gi, g["id"], g["w"], g["h"],
                         g["bpp"], 1 if g["alpha"] else 0, len(g["blobs"]),
                         archive_off + frames_off)
        for fi, (name, comp, raw_len) in enumerate(g["blobs"]):
            data_off = cursor
            struct.pack_into("<III", buf, frames_off + 12 * fi, archive_off + data_off,
                             len(comp), raw_len)
            buf[data_off:data_off + len(comp)] = comp
            cursor = (cursor + len(comp) + 3) & ~3
    assert cursor == archive_size, (cursor, archive_size)
    return bytes(buf)


def load_bg(imp18: pathlib.Path, fname: str):
    path = imp18 / "Фоны" / fname
    im = Image.open(path)
    if im.size != (240, 240):
        raise SystemExit(f"{fname}: размер {im.size}")
    if im.mode == "P":
        raw = im.tobytes()
        pal = im.getpalette() or []
        if max(raw) > 15:
            raise SystemExit(f"{fname}: >16 цветов")
        return raw, pal
    rgba = im.convert("RGBA").tobytes()
    cmap: dict[tuple[int, int, int], int] = {}
    colors: list[tuple[int, int, int]] = []
    raw = bytearray(57600)
    for i in range(57600):
        r, g, b, a = rgba[4 * i], rgba[4 * i + 1], rgba[4 * i + 2], rgba[4 * i + 3]
        if a != 255:
            raise SystemExit(f"{fname}: альфа {a} не поддерживается фоном")
        key = (r, g, b)
        v = cmap.get(key)
        if v is None:
            if len(colors) >= 16:
                raise SystemExit(f"{fname}: >16 цветов")
            v = len(colors)
            cmap[key] = v
            colors.append(key)
        raw[i] = v
    pal = []
    for (r, g, b) in colors:
        pal.extend((r, g, b))
    return bytes(raw), pal


def build_bgs(imp18: pathlib.Path) -> bytes:
    parts = []
    for fname in BG_FILES:
        raw, pal = load_bg(imp18, fname)
        parts.append(pal565(pal, 16) + pack4(raw))
    out = b"".join(parts)
    assert len(out) == BG_COUNT * BG_RECORD, len(out)
    return out


def build_portal(imp: pathlib.Path):
    data_parts: list[bytes] = []
    sizes: list[int] = []
    for i in range(PORTAL_COUNT):
        raw, pal = load_p(imp / "bg" / f"portal_{i:02d}.png", (240, 240))
        ncolors = max(raw) + 1
        rec = struct.pack("<H", ncolors) + pal565(pal, ncolors) + raw
        data_parts.append(rec)
        sizes.append(len(rec))
    return b"".join(data_parts), sizes


def audio_pcm(wav_path: pathlib.Path) -> bytes:
    w = wave.open(str(wav_path), "rb")
    try:
        src_rate = w.getframerate()
        if (w.getnchannels(), w.getsampwidth()) != (1, 2):
            raise SystemExit(f"{wav_path.name}: ожидается mono S16, получено "
                             f"ch={w.getnchannels()} w={w.getsampwidth()}")
        n_in = w.getnframes()
        src = array.array("h")
        src.frombytes(w.readframes(n_in))
    finally:
        w.close()
    if sys.byteorder != "little":
        src.byteswap()
    n_out = n_in * DST_RATE // src_rate
    out = array.array("h")
    for i in range(n_out):
        num = i * src_rate
        k = num // DST_RATE
        rem = num - k * DST_RATE
        if k + 1 < n_in:
            a = src[k]
            b = src[k + 1]
            val = a + (b - a) * rem / DST_RATE
        else:
            val = float(src[k])
        iv = int(val + 0.5) if val >= 0 else -int(-val + 0.5)
        if iv > 32767:
            iv = 32767
        elif iv < -32768:
            iv = -32768
        out.append(iv)
    if sys.byteorder != "little":
        out.byteswap()
    return out.tobytes()


def build_audio(imp16: pathlib.Path, imp17: pathlib.Path):
    data_parts: list[bytes] = []
    sizes: list[int] = []
    for name in AUDIO_OLD:
        pcm = audio_pcm(imp16 / "audio" / f"{name}.wav")
        data_parts.append(pcm)
        sizes.append(len(pcm))
    for name in AUDIO_NEW:
        pcm = audio_pcm(imp17 / "audio" / f"{name}.wav")
        data_parts.append(pcm)
        sizes.append(len(pcm))
    return b"".join(data_parts), sizes


def build_figures(imp17: pathlib.Path):
    parts = []
    sizes = []
    for r in range(1, 10):
        dirs = sorted((imp17 / "layers").glob(f"{r:02d}_*"))
        if len(dirs) != 1:
            raise SystemExit(f"figure {r}: каталог не найден")
        raw = (dirs[0] / "figure.bin").read_bytes()
        if len(raw) != FIGURE_BYTES:
            raise SystemExit(f"figure {r}: {len(raw)} != {FIGURE_BYTES}")
        parts.append(raw)
        sizes.append(len(raw))
    return b"".join(parts), sizes


def sha256(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Сборка assets.bin CGAS v2")
    ap.add_argument("--import16", dest="imp16", default=str(ROOT / "import" / "v16"))
    ap.add_argument("--import17", dest="imp17", default=str(ROOT / "import" / "v17_1"))
    ap.add_argument("--import18", dest="imp18", default=str(ROOT / "import" / "v18_1"))
    ap.add_argument("--out", default=str(ROOT / "assets" / "chaosgochi"))
    args = ap.parse_args(argv)
    imp16 = pathlib.Path(args.imp16)
    imp17 = pathlib.Path(args.imp17)
    imp18 = pathlib.Path(args.imp18)
    out_dir = pathlib.Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    clips = build_clips(imp16)
    bgs = build_bgs(imp18)
    portal_data, portal_sizes = build_portal(imp16)
    audio_data, audio_sizes = build_audio(imp16, imp17)
    lair_fx = (imp17 / "background" / "01_lair" / "01_lair_fx.bin").read_bytes()
    ritual_fx = (imp17 / "background" / "07_ritual" / "07_ritual_fx.bin").read_bytes()
    seal = (imp17 / "background" / "07_ritual" / "seal.bin").read_bytes()
    figures, figure_sizes = build_figures(imp17)

    enc_groups, gfx_size = build_gfx(imp18)

    # offsets
    off = HEADER_BYTES
    clip_off = off; off += len(clips)
    bg_off = off; off += len(bgs)
    portal_index_off = off; portal_index = bytearray()
    pdata_off = portal_index_off + PORTAL_COUNT * 8
    o = pdata_off
    for sz in portal_sizes:
        portal_index += struct.pack("<II", o, sz)
        o += sz
    assert o == pdata_off + len(portal_data)
    off = o
    audio_index_off = off; audio_index = bytearray()
    adata_off = audio_index_off + AUDIO_COUNT * 8
    o = adata_off
    for sz in audio_sizes:
        audio_index += struct.pack("<II", o, sz)
        o += sz
    assert o == adata_off + len(audio_data)
    off = o
    lair_fx_off = off; off += len(lair_fx)
    ritual_fx_off = off; off += len(ritual_fx)
    seal_off = off; off += len(seal)
    figure_index_off = off
    fig_data_off = figure_index_off + FIGURE_COUNT * 8
    figure_index = bytearray()
    o = fig_data_off
    for sz in figure_sizes:
        figure_index += struct.pack("<II", o, sz)
        o += sz
    assert o == fig_data_off + len(figures)
    off = o
    gfx_off = off
    gfx = write_gfx(enc_groups, gfx_size, gfx_off)
    off += len(gfx)
    total_size = off
    assert gfx_off + gfx_size == total_size

    body = b"".join([
        clips, bgs, bytes(portal_index), portal_data,
        bytes(audio_index), audio_data, lair_fx, ritual_fx, seal,
        bytes(figure_index), figures, gfx,
    ])
    assert HEADER_BYTES + len(body) == total_size
    data_crc = zlib.crc32(body) & 0xFFFFFFFF
    header = struct.pack(
        "<4s8B18I",
        MAGIC, VERSION, CLIP_COUNT, BG_COUNT, PORTAL_COUNT, AUDIO_COUNT,
        FIGURE_COUNT, len(enc_groups), 0,
        clip_off, bg_off, portal_index_off, pdata_off, audio_index_off,
        adata_off, lair_fx_off, len(lair_fx), ritual_fx_off, len(ritual_fx),
        seal_off, len(seal), figure_index_off, fig_data_off, gfx_off,
        len(gfx), total_size, data_crc,
    ) + bytes(HEADER_BYTES - 84)
    assert len(header) == HEADER_BYTES
    blob = header + body
    blob_path = out_dir / "assets.bin"
    blob_path.write_bytes(blob)

    sections = {
        "clips": {"offset": clip_off, "bytes": len(clips), "sha256": sha256(clips)},
        "bgs": {"offset": bg_off, "bytes": len(bgs), "sha256": sha256(bgs)},
        "portal_index": {"offset": portal_index_off, "bytes": len(portal_index),
                         "sha256": sha256(bytes(portal_index))},
        "portal_data": {"offset": pdata_off, "bytes": len(portal_data),
                        "sha256": sha256(portal_data)},
        "audio_index": {"offset": audio_index_off, "bytes": len(audio_index),
                        "sha256": sha256(bytes(audio_index))},
        "audio_data": {"offset": adata_off, "bytes": len(audio_data),
                       "sha256": sha256(audio_data)},
        "lair_fx": {"offset": lair_fx_off, "bytes": len(lair_fx),
                    "sha256": sha256(lair_fx)},
        "ritual_fx": {"offset": ritual_fx_off, "bytes": len(ritual_fx),
                      "sha256": sha256(ritual_fx)},
        "seal": {"offset": seal_off, "bytes": len(seal), "sha256": sha256(seal)},
        "figure_index": {"offset": figure_index_off, "bytes": len(figure_index),
                         "sha256": sha256(bytes(figure_index))},
        "figure_data": {"offset": fig_data_off, "bytes": len(figures),
                        "sha256": sha256(figures)},
        "gfx_archive": {"offset": gfx_off, "bytes": len(gfx),
                        "sha256": sha256(gfx)},
    }
    manifest = {
        "format": "CGAS",
        "version": VERSION,
        "file": "assets.bin",
        "file_bytes": len(blob),
        "sha256": sha256(blob),
        "header_bytes": HEADER_BYTES,
        "data_crc32": f"0x{data_crc:08X}",
        "counts": {"clips": CLIP_COUNT, "bgs": BG_COUNT, "portal": PORTAL_COUNT,
                   "audio": AUDIO_COUNT, "figures": FIGURE_COUNT,
                   "gfx_groups": len(enc_groups),
                   "gfx_frames": sum(len(g["blobs"]) for g in enc_groups)},
        "sections": sections,
        "clips": {"record_bytes": CLIP_RECORD, "palette_colors": 16,
                  "width": 96, "height": 112, "frames": 4,
                  "bytes_per_frame": CLIP_FRAME_BYTES, "bits": 4,
                  "order": "rank 1..9 x state 1..9"},
        "bgs": {"record_bytes": BG_RECORD, "palette_colors": 16, "width": 240,
                "height": 240, "bits": 4, "order": BG_NAMES,
                "files": BG_FILES},
        "portal": {"width": 240, "height": 240, "bits": 8, "frames": PORTAL_COUNT,
                   "frame_bytes": portal_sizes},
        "audio": {"rate": DST_RATE, "bits": 16, "channels": 1,
                  "order": AUDIO_NAMES, "frame_bytes": audio_sizes},
        "figures": {"record_bytes": FIGURE_BYTES, "count": FIGURE_COUNT,
                    "sizes": figure_sizes},
        "gfx": {
            "format": "CGFA", "version": 1, "compression": "zlib",
            "groups": [{
                "id": f"0x{g['id']:04X}", "kind": g.get("kind", "arena"),
                "width": g["w"], "height": g["h"], "bpp": g["bpp"],
                "alpha": g["alpha"], "frames": len(g["blobs"]),
                "palette_max": g["palette_max"],
                "compressed_bytes": sum(len(c) for (_, c, _) in g["blobs"]),
                "raw_bytes": sum(r for (_, _, r) in g["blobs"]),
            } for g in enc_groups],
        },
        "sources": {"import16": _rel_src(imp16), "import17": _rel_src(imp17),
                    "import18": _rel_src(imp18)},
    }
    (out_dir / "manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(f"build_assets OK: {blob_path.as_posix()} {len(blob)} Б "
          f"({len(blob) / 1048576:.2f} МиБ), sha256 {manifest['sha256'][:16]}…")
    print(f"  gfx: {manifest['counts']['gfx_groups']} групп, "
          f"{manifest['counts']['gfx_frames']} кадров, {len(gfx)} Б сжато")
    if len(blob) > MAX_BLOB:
        print("FAIL: превышен 8-МБ раздел assets")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
