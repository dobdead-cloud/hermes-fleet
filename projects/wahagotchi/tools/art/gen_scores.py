"""Этап 6: assets/audio/{jingles,sfx}.json -> tools/emu/scores_generated.h."""
import json
import os

ROOT = "C:/Users/dobde/projects/wahagotchi"
OUT = os.path.join(ROOT, "tools/emu/scores_generated.h")


def main():
    j = json.load(open(os.path.join(ROOT, "assets/audio/jingles.json"), encoding="utf-8"))
    s = json.load(open(os.path.join(ROOT, "assets/audio/sfx.json"), encoding="utf-8"))
    scores = [(x["name"], x["segments"]) for x in j["jingles"]] + \
             [("sfx_" + x["name"], x["segments"]) for x in s["sfx"]]
    lines = ["/* Сгенерировано tools/art/gen_scores.py из assets/audio/jingles.json и sfx.json — не править. */",
             "#ifndef WAH_SCORES_GENERATED_H",
             "#define WAH_SCORES_GENERATED_H",
             "",
             "typedef struct {",
             "    int16_t f0;",
             "    int16_t f1;",
             "    uint16_t ms;",
             "    uint16_t amp;",
             "    uint16_t gap;",
             "} WahScoreSeg;",
             ""]
    for i, (name, segs) in enumerate(scores):
        seg_txt = []
        for sg in segs:
            seg_txt.append("    { %d, %d, %d, %d, %d }" % (sg["f0"], sg["f1"], sg["ms"], sg["amp"], sg["gap"]))
        lines.append("static const WahScoreSeg WAH_SCORE_%d[] = {" % i)
        lines.append(",\n".join(seg_txt))
        lines.append("};")
    lines.append("")
    lines.append("#define WAH_SCORE_JINGLES 8")
    lines.append("#define WAH_SCORE_SFX 8")
    lines.append("#define WAH_SCORE_TOTAL %d" % len(scores))
    lines.append("static const WahScoreSeg *const WAH_SCORES[WAH_SCORE_TOTAL] = {")
    lines.append("    " + ", ".join("WAH_SCORE_%d" % i for i in range(len(scores))))
    lines.append("};")
    lines.append("static const uint8_t WAH_SCORE_COUNTS[WAH_SCORE_TOTAL] = { %s };" % ", ".join(str(len(x[1])) for x in scores))
    lines.append("static const char *const WAH_SCORE_NAMES[WAH_SCORE_TOTAL] = {")
    lines.append("    " + ", ".join('"%s"' % n for n, _ in scores))
    lines.append("};")
    lines.append("")
    lines.append("#endif")
    with open(OUT, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("OK: %s, scores=%d (%d jingles, %d sfx)" % (OUT, len(scores), len(j["jingles"]), len(s["sfx"])))


if __name__ == "__main__":
    main()
