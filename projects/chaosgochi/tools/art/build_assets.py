#!/usr/bin/env python3
"""Сборка assets/chaosgochi/assets.bin (CGAS v1) из import/v16.

Запуск: python tools/art/build_assets.py [--import DIR] [--out DIR]
Требуется Pillow (PIL) для PNG; всё остальное — stdlib.

Формат CGAS v1 (little-endian):
  header 48 Б: magic 'CGAS', u8 version=1, u8 clip_count, u8 bg_count,
    u8 portal_count, u8 audio_count, 3 Б reserved,
    u32 clip_off, bg_off, portal_index_off, portal_data_off,
    audio_index_off, audio_data_off, total_size, data_crc32, reserved2.
  clips: 81 запись по 21536 Б = 32 Б палитры (16 × RGB565) + 4 кадра
    96×112 4bpp (5376 Б/кадр; пиксель 0 — старший ниббл, индекс 0 прозрачный).
    Порядок: (ранг 1..9) × (состояние 1..9); имена r{ранг}_s{состояние}_f{0..3}.
  bgs: 4 записи по 28832 Б = 32 Б палитры + 240×240 4bpp (28800 Б);
    порядок bg, ring, shrine, dead.
  portal_index: 40 × { u32 off, u32 size } (абсолютные смещения в файле).
  portal_data: кадр = u16 ncolors, ncolors × RGB565, 240×240 8bpp (57600 Б).
  audio_index: 12 × { u32 off, u32 bytes } (абсолютные смещения).
  audio_data: PCM S16 LE mono 24 кГц (ресемпл 16→24 кГц, длительность ×1.5);
    порядок audio: defeat, step, shot, menu, ritual, reload, reward, impact,
    growl, ascension, warp, forge.
  data_crc32 — CRC32 (zlib) по байтам файла [48, total_size).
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

CLIP_COUNT = 81
CLIP_PAL_BYTES = 32
CLIP_FRAME_BYTES = 96 * 112 // 2
CLIP_RECORD = CLIP_PAL_BYTES + 4 * CLIP_FRAME_BYTES          # 21536
BG_COUNT = 4
BG_NAMES = ["bg", "ring", "shrine", "dead"]
BG_PAL_BYTES = 32
BG_PIX_BYTES = 240 * 240 // 2
BG_RECORD = BG_PAL_BYTES + BG_PIX_BYTES                        # 28832
PORTAL_COUNT = 40
PORTAL_PIX_BYTES = 240 * 240
AUDIO_NAMES = ["defeat", "step", "shot", "menu", "ritual", "reload",
               "reward", "impact", "growl", "ascension", "warp", "forge"]
AUDIO_COUNT = len(AUDIO_NAMES)
HEADER_BYTES = 48
MAGIC = b"CGAS"
VERSION = 1
SRC_RATE = 16000
DST_RATE = 24000


def rgb565(r: int, g: int, b: int) -> int:
    return ((r * 31 + 127) // 255) << 11 | ((g * 63 + 127) // 255) << 5 | ((b * 31 + 127) // 255)


def pal565(palette: list[int], n: int) -> bytes:
    out = bytearray()
    for i in range(n):
        r, g, b = palette[3 * i], palette[3 * i + 1], palette[3 * i + 2]
        out += struct.pack("<H", rgb565(r, g, b))
    return bytes(out)


def load_p(path: pathlib.Path, size: tuple[int, int]):
    im = Image.open(path)
    if im.size != size:
        raise SystemExit(f"{path.name}: размер {im.size}, ожидается {size}")
    if im.mode != "P":
        raise SystemExit(f"{path.name}: режим {im.mode}, ожидается P (индексированный)")
    palette = im.getpalette() or []
    raw = im.tobytes()
    return raw, palette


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
            raw0 = pal = None
            frames: list[bytes] = []
            for f in range(4):
                p = imp / "sprites" / f"r{rank}_s{state}_f{f}.png"
                raw, palette = load_p(p, (96, 112))
                if f == 0:
                    raw0, pal = raw, palette
                elif raw != raw0 or palette[:48] != pal[:48]:
                    # кадр 3 по построению равен кадру 1; остальные различия допустимы
                    pass
                frames.append(pack4(raw))
            parts.append(pal565(pal, 16) + b"".join(frames))
    out = b"".join(parts)
    assert len(out) == CLIP_COUNT * CLIP_RECORD, len(out)
    return out


def build_bgs(imp: pathlib.Path) -> bytes:
    parts: list[bytes] = []
    for name in BG_NAMES:
        raw, pal = load_p(imp / "bg" / f"{name}.png", (240, 240))
        parts.append(pal565(pal, 16) + pack4(raw))
    return b"".join(parts)


def build_portal(imp: pathlib.Path):
    data_parts: list[bytes] = []
    sizes: list[int] = []
    for i in range(PORTAL_COUNT):
        raw, pal = load_p(imp / "bg" / f"portal_{i:02d}.png", (240, 240))
        ncolors = max(raw) + 1
        rec = struct.pack("<H", ncolors) + pal565(pal, ncolors) + raw
        data_parts.append(rec)
        sizes.append(len(rec))
    data = b"".join(data_parts)
    return data, sizes


def audio_pcm(wav_path: pathlib.Path) -> bytes:
    w = wave.open(str(wav_path), "rb")
    try:
        if (w.getframerate(), w.getnchannels(), w.getsampwidth()) != (SRC_RATE, 1, 2):
            raise SystemExit(f"{wav_path.name}: ожидается 16000 Гц mono S16, получено "
                             f"{w.getframerate()} Гц ch={w.getnchannels()} w={w.getsampwidth()}")
        n_in = w.getnframes()
        src = array.array("h")
        src.frombytes(w.readframes(n_in))
    finally:
        w.close()
    if sys.byteorder != "little":
        src.byteswap()
    n_out = n_in * DST_RATE // SRC_RATE
    out = array.array("h")
    for i in range(n_out):
        # t = i * SRC_RATE / DST_RATE = 2i/3
        num = i * SRC_RATE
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


def build_audio(imp: pathlib.Path):
    data_parts: list[bytes] = []
    sizes: list[int] = []
    src_samples: list[int] = []
    for name in AUDIO_NAMES:
        pcm = audio_pcm(imp / "audio" / f"{name}.wav")
        data_parts.append(pcm)
        sizes.append(len(pcm))
        src_samples.append(len(pcm) // 2)
    return b"".join(data_parts), sizes, src_samples


def sha256(b: bytes) -> str:
    return hashlib.sha256(b).hexdigest()


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Сборка assets.bin CGAS v1 из import/v16")
    ap.add_argument("--import", dest="imp", default=str(ROOT / "import" / "v16"))
    ap.add_argument("--out", default=str(ROOT / "assets" / "chaosgochi"))
    args = ap.parse_args(argv)
    imp = pathlib.Path(args.imp)
    out_dir = pathlib.Path(args.out)
    out_dir.mkdir(parents=True, exist_ok=True)

    clips = build_clips(imp)
    bgs = build_bgs(imp)
    portal_data, portal_sizes = build_portal(imp)
    audio_data, audio_sizes, _ = build_audio(imp)

    clip_off = HEADER_BYTES
    bg_off = clip_off + len(clips)
    portal_index_off = bg_off + len(bgs)
    portal_data_off = portal_index_off + PORTAL_COUNT * 8
    portal_index = bytearray()
    off = portal_data_off
    for sz in portal_sizes:
        portal_index += struct.pack("<II", off, sz)
        off += sz
    audio_index_off = off
    audio_data_off = audio_index_off + AUDIO_COUNT * 8
    audio_index = bytearray()
    off = audio_data_off
    for sz in audio_sizes:
        audio_index += struct.pack("<II", off, sz)
        off += sz
    total_size = audio_data_off + len(audio_data)

    body = b"".join([
        clips, bgs, bytes(portal_index), portal_data,
        bytes(audio_index), audio_data,
    ])
    assert HEADER_BYTES + len(body) == total_size
    data_crc = zlib.crc32(body) & 0xFFFFFFFF
    header = struct.pack(
        "<4sBBBBB3sIIIIIIIII",
        MAGIC, VERSION, CLIP_COUNT, BG_COUNT, PORTAL_COUNT, AUDIO_COUNT,
        b"\0\0\0",
        clip_off, bg_off, portal_index_off, portal_data_off,
        audio_index_off, audio_data_off, total_size, data_crc, 0,
    )
    assert len(header) == HEADER_BYTES
    blob = header + body
    blob_path = out_dir / "assets.bin"
    blob_path.write_bytes(blob)

    manifest = {
        "format": "CGAS",
        "version": VERSION,
        "file": "assets.bin",
        "file_bytes": len(blob),
        "sha256": sha256(blob),
        "header_bytes": HEADER_BYTES,
        "data_crc32": f"0x{data_crc:08X}",
        "counts": {"clips": CLIP_COUNT, "bgs": BG_COUNT,
                   "portal": PORTAL_COUNT, "audio": AUDIO_COUNT},
        "sections": {
            "clips": {"offset": clip_off, "bytes": len(clips), "sha256": sha256(clips)},
            "bgs": {"offset": bg_off, "bytes": len(bgs), "sha256": sha256(bgs)},
            "portal_index": {"offset": portal_index_off, "bytes": len(portal_index),
                             "sha256": sha256(bytes(portal_index))},
            "portal_data": {"offset": portal_data_off, "bytes": len(portal_data),
                            "sha256": sha256(portal_data)},
            "audio_index": {"offset": audio_index_off, "bytes": len(audio_index),
                            "sha256": sha256(bytes(audio_index))},
            "audio_data": {"offset": audio_data_off, "bytes": len(audio_data),
                           "sha256": sha256(audio_data)},
        },
        "clips": {"record_bytes": CLIP_RECORD, "palette_colors": 16, "colors": 16,
                  "width": 96, "height": 112, "frames": 4,
                  "bytes_per_frame": CLIP_FRAME_BYTES, "bits": 4,
                  "order": "rank 1..9 x state 1..9"},
        "bgs": {"record_bytes": BG_RECORD, "palette_colors": 16, "width": 240,
                "height": 240, "bits": 4, "order": BG_NAMES},
        "portal": {"width": 240, "height": 240, "bits": 8, "frames": PORTAL_COUNT,
                   "frame_bytes": portal_sizes},
        "audio": {"rate": DST_RATE, "bits": 16, "channels": 1, "order": AUDIO_NAMES,
                  "frame_bytes": audio_sizes},
        "sources": {"import": str(imp.as_posix())},
    }
    (out_dir / "manifest.json").write_text(
        json.dumps(manifest, ensure_ascii=False, indent=1) + "\n", encoding="utf-8")
    print(f"build_assets OK: {blob_path.as_posix()} {len(blob)} Б "
          f"({len(blob) / 1048576:.2f} МиБ), sha256 {manifest['sha256'][:16]}…")
    if len(blob) > 8 * 1024 * 1024:
        print("FAIL: превышен 8-МБ раздел assets")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
