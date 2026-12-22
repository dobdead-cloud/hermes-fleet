#!/usr/bin/env python3
"""T-0086: звуки из Space Hulk 3DO (HULKDATA/SOUND).

Режет банк SFX и музыкальные архивы 3DO на отдельные WAV:

  * `EFFECTS/HULKFX.FRM`  — 44 безымянных RIFF WAVE подряд, режем по
    `next = cur + 8 + riff_size` -> `hulkfx_01.wav` .. `hulkfx_44.wav`;
  * `EFFECTS/FRONTFX.FRM` — 1 WAV -> `frontfx_01.wav`;
  * `MUSIC/MUSIC.FF`      — архив `u32 count` + `count x (u32 offset,
    char name[13])` -> `music/TRACK*.WAV` (запись 0 — `FFCREATE.EXE`, мусор);
  * `ENGLISH/CAMPAIGN/CAMPAIGN.FF` -> `campaign/CMP*.WAV`.

Источник — каталог с уже вынутыми файлами (`--src`) или сам ISO
(`--iso`, нужен pycdlib; пути в ISO: `/HULKDATA/SOUND/...`).

Пример:
  python3 tools/sounds/extract_sound.py --iso ~/spacehulk/sh_3do.iso \
      --out ~/spacehulk/snd/out
  python3 tools/sounds/extract_sound.py --src ~/spacehulk/snd --out ~/spacehulk/snd/out --list
"""
import argparse
import io
import json
import os
import struct
import sys
import wave

FF_HDR = 4

# пути внутри ISO 9660 (3DO, uppercase; `;1` — версия файла)
ISO_FILES = {
    "HULKFX.FRM": "/HULKDATA/SOUND/EFFECTS/HULKFX.FRM;1",
    "FRONTFX.FRM": "/HULKDATA/SOUND/EFFECTS/FRONTFX.FRM;1",
    "MUSIC.FF": "/HULKDATA/SOUND/MUSIC/MUSIC.FF;1",
    "CAMPAIGN.FF": "/HULKDATA/SOUND/ENGLISH/CAMPAIGN/CAMPAIGN.FF;1",
}


def iso_dump(iso_path, out_dir, only=None):
    """Достаёт FRM/FF из ISO в out_dir (pycdlib)."""
    try:
        import pycdlib
    except ImportError:
        sys.exit("нет pycdlib: pip install pycdlib (или распакуйте ISO сами и --src)")
    iso = pycdlib.PyCdlib()
    iso.open(iso_path)
    os.makedirs(out_dir, exist_ok=True)
    for name, iso_path_ in ISO_FILES.items():
        if only and name not in only:
            continue
        dst = os.path.join(out_dir, name)
        iso.get_file_from_iso(local_path=dst, iso_path=iso_path_)
        print("iso: %s -> %s (%d Б)" % (iso_path_, dst, os.path.getsize(dst)))
    iso.close()


def split_frm(data):
    """FRM: последовательность RIFF WAVE; вернуть список bytes-клипов."""
    clips = []
    pos = 0
    while pos + 8 <= len(data):
        if data[pos:pos + 4] != b"RIFF":
            nxt = data.find(b"RIFF", pos)
            if nxt < 0:
                break
            pos = nxt
        riff_size = struct.unpack_from("<I", data, pos + 4)[0]
        end = pos + 8 + riff_size
        if end > len(data):
            break
        clips.append(data[pos:end])
        pos = end
    return clips


def split_ff(data):
    """FF: u32 count + count*(u32 offset, char name[13]); вернуть [(name, bytes)]."""
    count = struct.unpack_from("<I", data, 0)[0]
    entries = []
    for i in range(count):
        off = struct.unpack_from("<I", data, FF_HDR + i * 17)[0]
        raw = data[FF_HDR + i * 17 + 4:FF_HDR + i * 17 + 4 + 13]
        name = raw.split(b"\0")[0].decode("latin1")
        entries.append((name, off))
    out = []
    for i, (name, off) in enumerate(entries):
        end = entries[i + 1][1] if i + 1 < len(entries) else len(data)
        blob = data[off:end]
        if not name or blob[:4] != b"RIFF":
            continue  # FFCREATE.EXE / пустой хвост
        out.append((name, blob))
    return entries, out


def wav_info(clip):
    w = wave.open(io.BytesIO(clip))
    return {
        "rate": w.getframerate(),
        "ch": w.getnchannels(),
        "bits": w.getsampwidth() * 8,
        "frames": w.getnframes(),
        "dur": round(w.getnframes() / float(w.getframerate()), 3),
    }


def extract(src_dir, out_dir, list_only=False):
    os.makedirs(out_dir, exist_ok=True)
    manifest = {"hulkfx": [], "ff": {}}
    for fn, prefix in (("HULKFX.FRM", "hulkfx"), ("FRONTFX.FRM", "frontfx")):
        path = os.path.join(src_dir, fn)
        if not os.path.exists(path):
            print("нет %s — пропуск" % path)
            continue
        clips = split_frm(open(path, "rb").read())
        for i, c in enumerate(clips):
            name = "%s_%02d.wav" % (prefix, i + 1)
            info = wav_info(c)
            info["file"] = name
            info["bytes"] = len(c)
            manifest["hulkfx" if prefix == "hulkfx" else "frontfx"] = \
                manifest.get("hulkfx" if prefix == "hulkfx" else "frontfx", [])
            manifest["hulkfx" if prefix == "hulkfx" else "frontfx"].append(info)
            if not list_only:
                open(os.path.join(out_dir, name), "wb").write(c)
        print("%s: %d клипов" % (fn, len(clips)))

    for fn, sub in (("MUSIC.FF", "music"), ("CAMPAIGN.FF", "campaign")):
        path = os.path.join(src_dir, fn)
        if not os.path.exists(path):
            print("нет %s — пропуск" % path)
            continue
        entries, items = split_ff(open(path, "rb").read())
        d = os.path.join(out_dir, sub)
        os.makedirs(d, exist_ok=True)
        manifest["ff"][fn] = []
        for name, blob in items:
            info = wav_info(blob)
            info["file"] = "%s/%s" % (sub, name)
            info["bytes"] = len(blob)
            manifest["ff"][fn].append(info)
            if not list_only:
                open(os.path.join(d, name), "wb").write(blob)
        print("%s: %d записей (всего в индексе %d)" % (fn, len(items), len(entries)))

    with open(os.path.join(out_dir, "manifest.json"), "w", encoding="utf-8") as f:
        json.dump(manifest, f, ensure_ascii=False, indent=1)
    return manifest


def main():
    ap = argparse.ArgumentParser(description="Извлечение звуков Space Hulk 3DO")
    ap.add_argument("--iso", help="путь к sh_3do.iso (нужен pycdlib)")
    ap.add_argument("--src", help="каталог с HULKFX.FRM/MUSIC.FF (если ISO уже распакован)")
    ap.add_argument("--out", default="snd_out", help="куда писать WAV")
    ap.add_argument("--list", action="store_true", help="только посчитать/показать, без записи")
    a = ap.parse_args()
    if not a.iso and not a.src:
        ap.error("нужен --iso или --src")
    if a.iso:
        iso_dump(a.iso, a.src or a.out)
        if not a.src:
            a.src = a.out
    m = extract(a.src, a.out, a.list)
    if a.list:
        for k in ("hulkfx", "frontfx"):
            for it in m.get(k, []):
                print(it["file"], it["dur"], "s", it["rate"], "Hz", it["bits"], "bit")
        for fn, items in m["ff"].items():
            for it in items:
                print(it["file"], it["dur"], "s", it["rate"], "Hz", it["ch"], "ch")


if __name__ == "__main__":
    main()
