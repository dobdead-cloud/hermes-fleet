"""T-0082: вшивание карт кампании в эмулятор.

Читает maps/<id>.map.json (T-0081) и пишет tools/emu/maps_embed.h/.c с
таблицей `emu_map_*` для ходьбы по карте (TZ_V6 §T-0082). В таблицу идут
только поля, нужные ходьбе и показу: сетка rows, стартовые морпехи,
генокрады, объекты и зоны только с `campaign: true` (TZ_V6 §T-0081).

Запуск: python3 tools/maps/gen_map_embed.py [--maps tut3,cm1,orig4,cmp01,cmp03,cm5]
"""
import argparse
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))  # projects/wahagotchi
MAPS = os.path.join(ROOT, "maps")
OUT_DIR = os.path.join(ROOT, "tools", "emu")
# T-0141: кампания из 20 миссий (TZ_V9 §3) — 6 прежних + 14 самых больших карт.
DEFAULT_MAPS = ["tut3", "cm1", "cmp01", "orig4", "cmp03", "cm5",
                "cmp17", "cmp18", "cmp19", "cmp20", "hist4_2", "cmp09",
                "hist3_4", "hist4_1", "cmp12", "cmp04", "hist3_3", "cmp10",
                "cmp11", "hist2_4"]

DIRS = {"N": 0, "E": 1, "S": 2, "W": 3}
ZONE_KIND = {"room": "WAH_MAP_ZONE_ROOM", "exit": "WAH_MAP_ZONE_EXIT",
             "waypoint": "WAH_MAP_ZONE_WAYPOINT", "rule": "WAH_MAP_ZONE_RULE"}


def load(mid):
    with open(os.path.join(MAPS, mid + ".map.json"), "r", encoding="utf-8") as f:
        d = json.load(f)
    rows = d["rows"]
    w, h = d["width"], d["height"]
    assert len(rows) == h, (mid, len(rows), h)
    assert all(len(r) == w for r in rows), (mid, [len(r) for r in rows])
    flat = "".join(rows)
    assert all(c in "#.+!^" for c in flat), (mid, sorted(set(flat) - set("#.+!^")))
    return d, w, h, flat


def c_str(s):
    return '"' + s.replace("\\", "\\\\").replace('"', '\\"') + '"'


def c_arr(s):
    # C99: строковый литерал > 4095 символов — -Woverlength-strings (сборка -pedantic
    # падает на картах > 4095 клеток: 84x53, 81x66...). Пишем массивом символов.
    return "{ " + ", ".join("'%s'" % c for c in s) + ", 0 }"


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--maps", default=",".join(DEFAULT_MAPS))
    args = ap.parse_args()
    ids = [m for m in args.maps.split(",") if m]

    maps = []
    for mid in ids:
        d, w, h, flat = load(mid)
        marines = [{"x": m["x"], "y": m["y"],
                    "dir": DIRS.get(m.get("facing", "E"), 1)} for m in d.get("marines", [])]
        aliens = [{"x": a["x"], "y": a["y"],
                   "dir": DIRS.get(a.get("facing", "E"), 1)} for a in d.get("aliens", [])]
        objects = [{"x": o["x"], "y": o["y"],
                    "subtype": int(str(o.get("subtype", "0")), 16) & 0xFFFF}
                   for o in d.get("objects", [])]
        zones = []
        for z in d.get("zones", []):
            if not z.get("campaign"):
                continue
            zones.append({"x": z["x"], "y": z["y"], "w": z.get("w", 0), "h": z.get("h", 0),
                          "kind": ZONE_KIND[z["kind"]]})
        spawns = [{"x": s["x"], "y": s["y"],
                   "dir": DIRS.get(s.get("facing", "E"), 1)} for s in d.get("spawns", [])]
        wave = d.get("wave") or {}
        maps.append({"id": mid, "w": w, "h": h, "flat": flat, "marines": marines,
                     "aliens": aliens, "objects": objects, "zones": zones,
                     "spawns": spawns, "wave_delay": int(wave.get("delay", 0) or 0)})

    h_lines = [
        "/* Автогенерация: python3 tools/maps/gen_map_embed.py (T-0082). Руками не править. */",
        "#ifndef WAH_MAPS_EMBED_H",
        "#define WAH_MAPS_EMBED_H",
        "",
        "#include \"mapwalk.h\"",
        "",
        "int emu_map_count(void);",
        "const wah_map_def *emu_map_get(int idx);",
        "const wah_map_def *emu_map_find(const char *id);",
        "",
        "#endif /* WAH_MAPS_EMBED_H */",
        "",
    ]
    with open(os.path.join(OUT_DIR, "maps_embed.h"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(h_lines))

    c = [
        "/* Автогенерация: python3 tools/maps/gen_map_embed.py (T-0082). Руками не править. */",
        "#include \"maps_embed.h\"",
        "",
        "#include <string.h>",
        "",
    ]
    for m in maps:
        c.append("/* %s: %dx%d, морпехов %d, генокрадов %d, объектов %d, зон campaign %d */" % (
            m["id"], m["w"], m["h"], len(m["marines"]), len(m["aliens"]),
            len(m["objects"]), len(m["zones"])))
        c.append("static const char map_rows_%s[] = %s;" % (m["id"], c_arr(m["flat"])))
    c.append("")
    c.append("static const wah_map_def MAPS[] = {")
    for m in maps:
        marines = ", ".join("{ %du, %du, %du }" % (a["x"], a["y"], a["dir"]) for a in m["marines"]) or "{ 0u, 0u, 0u }"
        aliens = ", ".join("{ %du, %du, %du }" % (a["x"], a["y"], a["dir"]) for a in m["aliens"]) or "{ 0u, 0u, 0u }"
        objects = ", ".join("{ %du, %du, 0x%04Xu }" % (o["x"], o["y"], o["subtype"]) for o in m["objects"]) or "{ 0u, 0u, 0u }"
        zones = ", ".join("{ %du, %du, %du, %du, %s }" % (z["x"], z["y"], z["w"], z["h"], z["kind"])
                          for z in m["zones"]) or "{ 0u, 0u, 0u, 0u, WAH_MAP_ZONE_ROOM }"
        spawns = ", ".join("{ %du, %du, %du }" % (a["x"], a["y"], a["dir"]) for a in m["spawns"]) or "{ 0u, 0u, 0u }"
        c.append("    { %s, %du, %du, map_rows_%s," % (c_str(m["id"]), m["w"], m["h"], m["id"]))
        c.append("      %du, { %s }," % (len(m["marines"]), marines))
        c.append("      %du, { %s }," % (len(m["aliens"]), aliens))
        c.append("      %du, { %s }," % (len(m["objects"]), objects))
        c.append("      %du, { %s }," % (len(m["zones"]), zones))
        c.append("      %du, { %s }, %du }," % (len(m["spawns"]), spawns, m["wave_delay"]))
    c.append("};")
    c.append("")
    c.append("#define MAP_COUNT ((int)(sizeof(MAPS) / sizeof(MAPS[0])))")
    c.append("")
    c.append("int emu_map_count(void)")
    c.append("{")
    c.append("    return MAP_COUNT;")
    c.append("}")
    c.append("")
    c.append("const wah_map_def *emu_map_get(int idx)")
    c.append("{")
    c.append("    if (idx < 0 || idx >= MAP_COUNT) {")
    c.append("        return NULL;")
    c.append("    }")
    c.append("    return &MAPS[idx];")
    c.append("}")
    c.append("")
    c.append("const wah_map_def *emu_map_find(const char *id)")
    c.append("{")
    c.append("    int i;")
    c.append("")
    c.append("    if (id == NULL) {")
    c.append("        return NULL;")
    c.append("    }")
    c.append("    for (i = 0; i < MAP_COUNT; i++) {")
    c.append("        if (MAPS[i].id != NULL && strcmp(MAPS[i].id, id) == 0) {")
    c.append("            return &MAPS[i];")
    c.append("        }")
    c.append("    }")
    c.append("    return NULL;")
    c.append("}")
    c.append("")
    with open(os.path.join(OUT_DIR, "maps_embed.c"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(c))
    print("maps_embed: %d карт (%s)" % (len(maps), ", ".join(m["id"] for m in maps)))
    for m in maps:
        print("  %s %dx%d doors(=+ в сетке) %d marines %d aliens %d objects %d zones(campaign) %d" % (
            m["id"], m["w"], m["h"], m["flat"].count("+"), len(m["marines"]),
            len(m["aliens"]), len(m["objects"]), len(m["zones"])))


if __name__ == "__main__":
    main()