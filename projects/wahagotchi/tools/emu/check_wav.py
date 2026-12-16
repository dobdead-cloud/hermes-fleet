"""Проверка WAV самотеста/звука «Вахагочи» (stdlib)."""
import struct
import sys
import wave


def main(path):
    w = wave.open(path, "rb")
    ch, sw, rate, n = w.getnchannels(), w.getsampwidth(), w.getframerate(), w.getnframes()
    data = w.readframes(n)
    w.close()
    vals = struct.unpack("<%dh" % (len(data) // 2), data)
    peak = max(abs(v) for v in vals) if vals else 0
    rms = (sum(v * v for v in vals) / len(vals)) ** 0.5 if vals else 0.0
    nonzero = sum(1 for v in vals if v != 0)
    print("file=%s channels=%d width=%d rate=%d frames=%d dur=%.2fs peak=%d rms=%.1f nonzero=%d"
          % (path, ch, sw, rate, n, n / float(rate), peak, rms, nonzero))
    if ch != 1 or sw != 2 or rate != 24000 or peak == 0 or nonzero == 0:
        print("FAIL")
        return 1
    print("OK")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1] if len(sys.argv) > 1 else "build/selftest_sound.wav"))
