#!/usr/bin/env python3
"""T-0086/T-0092: отбор сэмплов из распакованного банка -> assets/sounds/ + sound_samples.h.

Читает `tools/sounds/selection.json` (событие -> клип HULKFX), ресемплит в
целевую частоту события (`rate`, по умолчанию 24 000; новые клипы T-0092 —
в родной частоте банка 11 025), режет по длительности, нормирует пик, кладёт
WAV в `assets/sounds/` и пишет C-заголовок для `tools/emu/sound.c`.
Биты события — `bits` (16/8); `alias` — событие-алиас на уже собранный клип
(тот же массив, без второго WAV). Музыка (TRACK*) — 8-битная (бюджет flash).

Запуск (из каталога projects/wahagotchi):
  python3 tools/sounds/select_sound.py --src ~/spacehulk/snd/out
"""
import argparse
import json
import os
import struct
import wave

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
SEL = os.path.join(HERE, "selection.json")
ASSETS = os.path.join(ROOT, "assets", "sounds")
HDR = os.path.join(ROOT, "tools", "emu", "sound_samples.h")

# порядок совпадает с WAH_SND_* в tools/emu/sound.h (T-0086/T-0092)
EVENT_IDS = {
    "ping": "WAH_SND_PING",
    "click": "WAH_SND_CLICK",
    "shot": "WAH_SND_SHOT",
    "hit": "WAH_SND_HIT",
    "scream": "WAH_SND_SCREAM",
    "overheat": "WAH_SND_OVERHEAT",
    "step_l": "WAH_SND_STEP_L",
    "step_r": "WAH_SND_STEP_R",
    "door_open": "WAH_SND_DOOR_OPEN",
    "door_close": "WAH_SND_DOOR_CLOSE",
    "warning": "WAH_SND_WARNING",
    "growl_a": "WAH_SND_GROWL_A",
    "growl_b": "WAH_SND_GROWL_B",
    "melee": "WAH_SND_MELEE",
    "space": "WAH_SND_SPACE",
    "landing": "WAH_SND_LANDING",
    "music": "WAH_SND_MUSIC",
}


def read_wav(path):
    w = wave.open(path, "rb")
    ch = w.getnchannels()
    sr = w.getframerate()
    bits = w.getsampwidth() * 8
    n = w.getnframes()
    raw = w.readframes(n)
    w.close()
    if bits != 16:
        raise SystemExit("%s: ожидались 16-бит PCM, а тут %d" % (path, bits))
    s = struct.unpack("<%dh" % (n * ch), raw)
    if ch > 1:  # в моно: среднее каналов
        s = [sum(s[i * ch:(i + 1) * ch]) // ch for i in range(n)]
    return list(s), sr


def resample(s, sr_in, sr_out):
    if sr_in == sr_out or not s:
        return list(s)
    n_out = int(len(s) * sr_out / float(sr_in))
    out = []
    step = sr_in / float(sr_out)
    for i in range(n_out):
        pos = i * step
        j = int(pos)
        f = pos - j
        a = s[j]
        b = s[j + 1] if j + 1 < len(s) else a
        out.append(int(round(a + (b - a) * f)))
    return out


def normalize(s, peak_target=0.90):
    if not s:
        return s
    pk = max(abs(v) for v in s) or 1
    target = 32767 * peak_target
    if pk > target:  # только затухание, тихие не разгоняем
        g = target / pk
        s = [int(round(v * g)) for v in s]
    return s


def fade_tail(s, sr, ms=12):
    n = min(len(s), int(sr * ms / 1000))
    for i in range(n):
        s[len(s) - n + i] = int(s[len(s) - n + i] * (n - i) / float(n))
    return s


def write_wav(path, s, sr):
    w = wave.open(path, "wb")
    w.setnchannels(1)
    w.setsampwidth(2)
    w.setframerate(sr)
    w.writeframes(struct.pack("<%dh" % len(s), *s))
    w.close()


def cut(s, sr, ms, from_ms=0):
    a = int(sr * from_ms / 1000)
    b = a + int(sr * ms / 1000)
    return s[a:b]


def to_bits(s, bits):
    """PCM16 -> U8 со смещением 128 для bits=8, либо S16 как есть."""
    if bits == 16:
        return list(s)
    if bits == 8:
        return [max(0, min(255, int(round(v / 256.0)) + 128)) for v in s]
    raise SystemExit("bits: только 16 или 8, а тут %d" % bits)


MAX_OUT_SAMPLES = 24000 * 3 // 2  # WAH_SND_MAX_SAMPLES (1.5 с при 24 кГц)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--src", required=True, help="каталог из extract_sound.py (с hulkfx_*.wav)")
    a = ap.parse_args()
    sel = json.load(open(SEL, encoding="utf-8"))
    default_rate = int(sel["rate"])
    os.makedirs(ASSETS, exist_ok=True)

    arrays = []   # (name, bits, rate, list[int])
    table = []    # (event, array_index, len, bits, loop, rate)
    total_bytes = 0
    print("событие    клип              длина  бит  Гц     пик")
    for ev in sel["events"]:
        name = ev["event"]
        if "alias" in ev:
            tgt = ev["alias"]
            hit = [row for row in table if row[0] == tgt]
            if not hit:
                raise SystemExit("%s: алиас на неизвестное событие %s" % (name, tgt))
            _n, ai, ln, bits, _loop, rate = hit[0]
            table.append((name, ai, ln, bits, 0, rate))
            print("%-10s %-17s %5d %4d %5d  (алиас %s)" % (name, "alias:" + tgt, ln, bits, rate, tgt))
            continue
        rate = int(ev.get("rate", default_rate))
        bits = int(ev.get("bits", 16))
        src = os.path.join(a.src, ev["src"])
        s, sr = read_wav(src)
        s = resample(s, sr, rate)
        s = cut(s, rate, ev["ms"], ev.get("from_ms", 0))
        s = fade_tail(s, rate)
        s = normalize(s)
        out_n = int(len(s) * default_rate / float(rate))
        if out_n > MAX_OUT_SAMPLES:
            raise SystemExit("%s: %d сэмплов на %d Гц > WAH_SND_MAX_SAMPLES (%d)"
                             % (name, out_n, default_rate, MAX_OUT_SAMPLES))
        write_wav(os.path.join(ASSETS, name + ".wav"), s, rate)
        q = to_bits(s, bits)
        arrays.append((name, bits, rate, q))
        table.append((name, len(arrays) - 1, len(q), bits, 0, rate))
        total_bytes += len(q) * (2 if bits == 16 else 1)
        print("%-10s %-17s %5d %4d %5d  %5d" % (name, ev["src"], out_n, bits, rate,
                                                max(abs(v) for v in s)))

    musics = sel.get("music", [])
    if isinstance(musics, dict):
        musics = [musics]
    for mu in musics:
        s, sr = read_wav(os.path.join(a.src, mu["src"]))
        s = resample(s, sr, default_rate)
        s = cut(s, default_rate, mu["ms"], mu.get("from_ms", 0))
        s = normalize(s, 0.80)
        mname = mu.get("name", "music")
        write_wav(os.path.join(ASSETS, mname + ".wav"), s, default_rate)
        bits = int(mu.get("bits", 8))
        q = to_bits(s, bits)
        arrays.append((mname, bits, default_rate, q))
        total_bytes += len(q) * (2 if bits == 16 else 1)
        table.append((mname, len(arrays) - 1, len(q), bits, 1, default_rate))
        print("%-12s %-17s %5d %4d %5d" % (mname, mu["src"], len(s), bits, default_rate))

    max_bytes = int(sel["max_bytes"])
    print("итого встроено: %d Б (бюджет %d Б)" % (total_bytes, max_bytes))
    if total_bytes > max_bytes:
        raise SystemExit("бюджет превышен: %d > %d" % (total_bytes, max_bytes))

    lines = []
    lines.append("/* Сгенерировано tools/sounds/select_sound.py из tools/sounds/selection.json.")
    lines.append(" * T-0086/T-0091/T-0092: сэмплы Space Hulk 3DO (HULKFX.FRM, MUSIC.FF), моно.")
    lines.append(" * rate — частота хранения клипа (Гц); новые клипы T-0092 — 11025 (родная банка).")
    lines.append(" * Не править руками — менять selection.json и перегенерировать. */")
    lines.append("#ifndef WAH_SOUND_SAMPLES_H")
    lines.append("#define WAH_SOUND_SAMPLES_H")
    lines.append("")
    lines.append("#include <stdint.h>")
    lines.append("")
    lines.append("#define WAH_SND_SAMPLE_RATE 24000")
    lines.append("#define WAH_SND_SAMPLE_BYTES %du" % total_bytes)
    lines.append("")
    lines.append("typedef struct {")
    lines.append("    const void *data; /* PCM S16 (bits=16) или U8 (bits=8) */")
    lines.append("    uint32_t len;     /* сэмплов */")
    lines.append("    uint8_t bits;     /* 16 / 8 */")
    lines.append("    uint8_t loop;     /* 1 — фоновая дорожка, играть петлёй */")
    lines.append("    uint16_t rate;    /* частота хранения, Гц (24000 / 11025) */")
    lines.append("    const char *name;")
    lines.append("} WahSndSample;")
    lines.append("")
    for i, (name, bits, rate, arr) in enumerate(arrays):
        if bits == 16:
            lines.append("/* %s: %d сэмплов (S16, %d Гц) */" % (name, len(arr), rate))
            lines.append("static const int16_t WAH_SND_DATA_%d[%d] = {" % (i, len(arr)))
            for k in range(0, len(arr), 16):
                lines.append("    " + ",".join(str(v) for v in arr[k:k + 16]) + ",")
            lines.append("};")
        else:
            lines.append("/* %s: %d сэмплов (U8, %d Гц) */" % (name, len(arr), rate))
            lines.append("static const uint8_t WAH_SND_DATA_%d[%d] = {" % (i, len(arr)))
            for k in range(0, len(arr), 24):
                lines.append("    " + ",".join(str(v) for v in arr[k:k + 24]) + ",")
            lines.append("};")
        lines.append("")
    lines.append("#define WAH_SND_SAMPLE_COUNT %d" % len(table))
    lines.append("static const WahSndSample WAH_SND_SAMPLES[WAH_SND_SAMPLE_COUNT] = {")
    for (name, ai, ln, bits, loop, rate) in table:
        lines.append('    { WAH_SND_DATA_%d, %du, %d, %d, %du, "%s" },' % (ai, ln, bits, loop, rate, name))
    lines.append("};")
    lines.append("")
    lines.append("#endif /* WAH_SOUND_SAMPLES_H */")
    open(HDR, "w", encoding="utf-8").write("\n".join(lines) + "\n")
    print("записано: %s, %s" % (ASSETS, HDR))


if __name__ == "__main__":
    main()
