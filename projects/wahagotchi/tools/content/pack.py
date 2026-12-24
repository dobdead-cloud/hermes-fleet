#!/usr/bin/env python3
"""Пакер контента «Вахагочи» v3: JSON → core/content.h + core/content_data.c.

Запуск:
  python3 tools/content/pack.py
  python3 tools/content/pack.py --check
Только stdlib.
"""
from __future__ import annotations

import argparse
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import validate as content_validate  # noqa: E402

GEN_NOTE = "Сгенерировано tools/content/pack.py из JSON-файлов tools/content/ — руками не править."

ENEMY_KIND = {"single": 0, "swarm": 1, "jumper": 2, "shooter": 3, "patriarch": 4}
RING = {"outer": 0, "middle": 1, "inner": 2}
LINE_CAT = {
    "calm": 0, "thirst": 1, "rage": 2, "death_company": 3, "dreadnought": 4,
    "place": 5, "patriarch": 6, "advice": 7, "chronicle": 8,
    "rank_scout": 9, "rank_devastator": 10, "rank_stormtrooper": 11,
    "rank_tactical": 12, "rank_sergeant": 13, "rank_terminator": 14,
    "rank_sanguinary_guard": 15,
}
ACH_TRIGGER = {
    "kill_count": 0, "radar_no_damage_sec": 1, "sortie_no_jam": 2,
    "crit_streak": 3, "patriarch_killed": 4, "relic_count": 5,
    "rank_reached": 6, "dreadnought": 7, "death_company_runs": 8,
    "ritual_art_count": 9, "day_orders_done": 10,
}
RELIC_PARAMS = [
    "xp_bonus_pct", "crit_window_bonus_pct", "damage_bonus_pct",
    "combat_rage_growth_pct", "armor_max_bonus", "patrol_loot_bonus_pct",
    "passive_thirst_pct", "day_order_reward_pct", "cooling_bonus_pct",
    "hp_max_bonus", "patrol_duration_pct", "post_battle_thirst_pct",
    "dread_save_bonus_pct", "armor_damage_taken_pct", "fall_resist_bonus_pct",
    "auspex_cooldown_pct", "tier4_loot_bonus_pct", "passive_rage_pct", "hp_max_pct",
    "armor_max_pct", "guard_key", "center_autokill_single", "miss_no_rage",
    "dread_save_guarantee", "beam_speed_pct", "blip_fade_pct", "heat_gain_pct",
    "timer_heal_pct", "timer_repair_pct", "timer_prayer_pct",
    "instant_finish_pct", "evac_chance_pct", "parry_window_pct", "melee_block_pct",
    "patrol_damage_reduce_pct", "prayer_rage_extra", "relic_find_mission_pct",
    "dim_no_miss", "combat_rage_all_pct", "jam_clear_single",
]
RP = {k: i for i, k in enumerate(RELIC_PARAMS)}
RP_ENUM = {k: "WCH_RP_" + k.upper() for k in RELIC_PARAMS}


def cstr(value) -> str:
    if value is None:
        return "NULL"
    s = str(value).replace("\\", "\\\\").replace('"', '\\"').replace("\n", " ")
    return f'"{s}"'


def permille(value) -> int:
    return int(round(float(value) * 1000.0))


class Emitter:
    def __init__(self):
        self.lines: list[str] = []
        self.helpers: list[str] = []
        self.n = 0

    def text_array(self, prefix: str, lines) -> str:
        if not lines:
            return "NULL"
        self.n += 1
        name = f"g_{prefix}_{self.n}"
        self.helpers.append(
            "static const char *const " + name + "[] = { " +
            ", ".join(cstr(x) for x in lines) + " };")
        return name

    def id_array(self, prefix: str, ids) -> str:
        if not ids:
            return "NULL"
        self.n += 1
        name = f"g_{prefix}_{self.n}"
        self.helpers.append(
            "static const char *const " + name + "[] = { " +
            ", ".join(cstr(x) for x in ids) + " };")
        return name


def cond_literal(cond: dict | None) -> str:
    cond = cond or {}
    flag = 0
    if "min_rage" in cond: flag |= 1
    if "max_rage" in cond: flag |= 2
    if "min_thirst" in cond: flag |= 4
    if "max_thirst" in cond: flag |= 8
    if "rank" in cond: flag |= 16
    if "death_company" in cond: flag |= 32
    if "place_id" in cond: flag |= 64
    if "enemy_id" in cond: flag |= 128
    return "{ %uu, %uu, %uu, %uu, %uu, %d, %uu, %s, %s }" % (
        flag, cond.get("min_rage", 0), cond.get("max_rage", 0),
        cond.get("min_thirst", 0), cond.get("max_thirst", 0),
        cond.get("rank", -1), 1 if cond.get("death_company") else 0,
        cstr(cond.get("place_id")), cstr(cond.get("enemy_id")))


def mask(values, table) -> int:
    out = 0
    for v in values:
        out |= table[v]
    return out


def build(data, source_hash: int):
    em = Emitter()
    counts = {k: len(v) for k, v in data.items()}

    # helpers for relics
    relic_rows = []
    for r in data["relics"]:
        em.n += 1
        pname = f"g_relic_params_{em.n}"
        items = ", ".join("{ %s, %d }" % (RP_ENUM[k], int(v)) for k, v in r["params"].items())
        em.helpers.append(f"static const wah_content_relic_param {pname}[] = {{ {items} }};")
        relic_rows.append(
            "    { %s, %s, %uu, %s, %s, %uu }" % (
                cstr(r["id"]), cstr(r["name"]), r["tier"], cstr(r["effect"]),
                pname, len(r["params"])))

    rank_rows = []
    active_bits = {2: 1, 3: 2, 5: 4}
    patrol_bits = {1: 1, 2: 2, 3: 4}
    for r in data["ranks"]:
        rank_rows.append(
            "    { %s, %uu, %s, %uu, %uu, %uu, %uu, %s, %s, %s, %uu, %uu }" % (
                cstr(r["id"]), r["rank"], cstr(r["name"]),
                r["level_min"], r["level_max"], r["xp_min"], r["xp_max"],
                cstr(r["equipment"]), cstr(r["ability"]), cstr(r["summary"]),
                mask(r["active_minutes"], active_bits),
                mask(r["patrol_hours"], patrol_bits)))

    place_rows = [
        "    { %s, %s }" % (cstr(p["id"]), cstr(p["name"]))
        for p in data["places"]
    ]

    enemy_rows = []
    for e in data["enemies"]:
        vals = [
            cstr(e["id"]), cstr(e["name"]), f"{ENEMY_KIND[e['kind']]}u",
            f"{e['hp']}u", f"{e['hits_normal']}u", f"{e['hits_crit']}u",
            f"{e.get('hit_damage', 0)}u", f"{e['center_damage_ar']}u",
            f"{e['center_damage_pct']}u", f"{RING[e['start_ring']]}u",
            f"{e['rings_per_turn']}u", f"{e['attack_interval_turns']}u",
            f"{e['phase_count']}u", f"{e['phase2_threshold_hp']}u",
            f"{e['vent_skip_turns']}u", f"{e.get('boss_start_sec', 0)}u",
            f"{e.get('boss_duration_sec', 0)}u", cstr(e["description"]),
            cstr(e.get("sprite_id")),
        ]
        enemy_rows.append("    { " + ", ".join(vals) + " }")

    ach_rows = []
    for a in data["achievements"]:
        t = a["trigger"]
        ach_rows.append(
            "    { %s, %s, %s, %uu, %uu, %s, %uu }" % (
                cstr(a["id"]), cstr(a["name"]), cstr(a["description"]),
                ACH_TRIGGER[t["type"]], t.get("value", 0),
                cstr(t.get("target")), 1 if a.get("hidden") else 0))

    day_rows = []
    for d in data["day_orders"]:
        m = d["modifiers"]
        ref = em.text_array("day_text", d["text"])
        day_rows.append(
            "    { %s, %s, %s, %uu, { %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %uu, %uu } }" % (
                cstr(d["id"]), cstr(d["title"]), ref, len(d["text"]),
                permille(m.get("xp_multiplier", 1.0)),
                permille(m.get("requisition_multiplier", 1.0)),
                permille(m.get("loot_chance_delta", 0.0)),
                m.get("thirst_delta_per_hour", 0),
                m.get("rage_delta_per_hour", 0),
                permille(m.get("radar_heat_multiplier", 1.0)),
                permille(m.get("radar_cooling_multiplier", 1.0)),
                permille(m.get("crit_window_multiplier", 1.0)),
                permille(m.get("center_damage_multiplier", 1.0)),
                permille(m.get("blip_rate_multiplier", 1.0)),
                permille(m.get("patrol_reward_multiplier", 1.0)),
                permille(m.get("sortie_reward_multiplier", 1.0)),
                m.get("hp_max_bonus", 0),
                m.get("ar_max_bonus", 0)))

    line_rows = []
    for ln in data["lines"]:
        ref = em.text_array("line_text", ln["text"])
        tags = em.id_array("line_tags", ln.get("tags", []))
        line_rows.append(
            "    { %s, %uu, %s, %uu, %s, %s, %uu, %s }" % (
                cstr(ln["id"]), LINE_CAT[ln["category"]], ref, len(ln["text"]),
                cstr(ln.get("speaker")), cond_literal(ln.get("conditions")),
                len(ln.get("tags", [])), tags))

    name_rows = ", ".join(cstr(n) for n in data["names"])

    h = []
    h.append("/*")
    h.append(" * " + GEN_NOTE)
    h.append(" * Источник: %d JSON-файлов контента v3 в tools/content/; проверено validate.py." % len(data))
    h.append(" */")
    h.append("#ifndef WAH_CONTENT_H")
    h.append("#define WAH_CONTENT_H")
    h.append("")
    h.append("#include <stddef.h>")
    h.append("#include <stdint.h>")
    h.append("")
    h.append("#define WAH_CONTENT_SCHEMA_VERSION 3u")
    h.append("#define WAH_CONTENT_SOURCE_HASH 0x%08Xu" % source_hash)
    h.append('#define WCH_NAME_PREFIX "Брат "')
    for key in ("names", "ranks", "places", "enemies", "relics", "achievements", "day_orders", "lines"):
        h.append("#define WCH_%s_COUNT %uu" % (key.upper(), counts[key]))
    h.append("#define WCH_LINE_TEXT_MAX 5u")
    h.append("")
    feather = [i for i, r in enumerate(data["relics"])
               if r.get("id") == "primarch_wing_feather"]
    if feather:
        h.append("#define WCH_RELIC_FEATHER_IDX %uu /* «Перо из крыла Примарха» */" % feather[0])
    h.append("")
    h.append("typedef enum {")
    h.append("    WCH_ENEMY_SINGLE = 0, WCH_ENEMY_SWARM = 1, WCH_ENEMY_JUMPER = 2,")
    h.append("    WCH_ENEMY_SHOOTER = 3, WCH_ENEMY_PATRIARCH = 4")
    h.append("} wah_content_enemy_kind;")
    h.append("typedef enum { WCH_RING_OUTER = 0, WCH_RING_MIDDLE = 1, WCH_RING_INNER = 2 } wah_content_ring;")
    h.append("typedef enum {")
    cats = list(LINE_CAT.items())
    for i, (name, val) in enumerate(cats):
        comma = "," if i < len(cats) - 1 else ""
        line = f"    WCH_LCAT_{name.upper()} = {val}{comma}"
        if i % 4 == 0:
            h.append(line)
        else:
            h[-1] = h[-1] + " " + line.strip()
    h.append("} wah_content_line_cat;")
    h.append("typedef enum {")
    trigs = list(ACH_TRIGGER.items())
    for i, (name, val) in enumerate(trigs):
        comma = "," if i < len(trigs) - 1 else ""
        h.append(f"    WCH_ACH_{name.upper()} = {val}{comma}")
    h.append("} wah_content_ach_trigger;")
    h.append("typedef enum {")
    for i, k in enumerate(RELIC_PARAMS):
        comma = "," if i < len(RELIC_PARAMS) - 1 else ""
        h.append(f"    {RP_ENUM[k]} = {i}{comma}")
    h.append("} wah_content_relic_param_key;")
    h.append("")
    h.append("typedef struct {")
    h.append("    uint16_t flag;")
    h.append("    uint8_t min_rage, max_rage, min_thirst, max_thirst;")
    h.append("    int8_t rank;")
    h.append("    uint8_t death_company;")
    h.append("    const char *place_id;")
    h.append("    const char *enemy_id;")
    h.append("} wah_content_cond;")
    h.append("")
    h.append("typedef struct { uint8_t key; int16_t value; } wah_content_relic_param;")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t tier;")
    h.append("    const char *effect;")
    h.append("    const wah_content_relic_param *params;")
    h.append("    uint8_t param_count;")
    h.append("} wah_content_relic;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    const char *description;")
    h.append("    uint8_t trigger;")
    h.append("    uint16_t value;")
    h.append("    const char *target;")
    h.append("    uint8_t hidden;")
    h.append("} wah_content_achievement;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t kind;")
    h.append("    uint16_t hp;")
    h.append("    uint8_t hits_normal, hits_crit, hit_damage;")
    h.append("    uint8_t center_damage_ar, center_damage_pct;")
    h.append("    uint8_t start_ring, rings_per_turn, attack_interval_turns;")
    h.append("    uint8_t phase_count;")
    h.append("    uint16_t phase2_threshold_hp;")
    h.append("    uint8_t vent_skip_turns;")
    h.append("    uint16_t boss_start_sec, boss_duration_sec;")
    h.append("    const char *description;")
    h.append("    const char *sprite_id;")
    h.append("} wah_content_enemy;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    uint8_t rank;")
    h.append("    const char *name;")
    h.append("    uint8_t level_min, level_max;")
    h.append("    uint16_t xp_min, xp_max;")
    h.append("    const char *equipment;")
    h.append("    const char *ability;")
    h.append("    const char *summary;")
    h.append("    uint8_t active_mask;")
    h.append("    uint8_t patrol_mask;")
    h.append("} wah_content_rank;")
    h.append("")
    h.append("typedef struct { const char *id; const char *name; } wah_content_place;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *title;")
    h.append("    const char *const *text;")
    h.append("    uint8_t text_count;")
    h.append("    struct {")
    h.append("        int16_t xp_milli, req_milli, loot_delta_milli;")
    h.append("        int8_t thirst_per_hour, rage_per_hour;")
    h.append("        int16_t heat_milli, cooling_milli, crit_window_milli;")
    h.append("        int16_t center_damage_milli, blip_rate_milli;")
    h.append("        int16_t patrol_reward_milli, sortie_reward_milli;")
    h.append("        uint8_t hp_max_bonus, ar_max_bonus;")
    h.append("    } modifiers;")
    h.append("} wah_content_day_order;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    uint8_t category;")
    h.append("    const char *const *text;")
    h.append("    uint8_t text_count;")
    h.append("    const char *speaker;")
    h.append("    wah_content_cond conditions;")
    h.append("    uint8_t tag_count;")
    h.append("    const char *const *tags;")
    h.append("} wah_content_line;")
    h.append("")
    h.append("typedef struct {")
    h.append("    uint16_t schema_version;")
    for key in ("names", "ranks", "places", "enemies", "relics", "achievements", "day_orders", "lines"):
        h.append("    size_t %s_count;" % key)
    h.append("} wah_content_index;")
    h.append("")
    h.append("extern const char *const wch_names[WCH_NAMES_COUNT];")
    h.append("extern const wah_content_rank wch_ranks[WCH_RANKS_COUNT];")
    h.append("extern const wah_content_place wch_places[WCH_PLACES_COUNT];")
    h.append("extern const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT];")
    h.append("extern const wah_content_relic wch_relics[WCH_RELICS_COUNT];")
    h.append("extern const wah_content_achievement wch_achievements[WCH_ACHIEVEMENTS_COUNT];")
    h.append("extern const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT];")
    h.append("extern const wah_content_line wch_lines[WCH_LINES_COUNT];")
    h.append("")
    h.append("const wah_content_index *wah_content_get(void);")
    h.append("")
    h.append("#endif /* WAH_CONTENT_H */")
    header = "\n".join(h) + "\n"

    s = []
    s.append("/*")
    s.append(" * " + GEN_NOTE)
    s.append(" * Таблицы контента v3; источник — JSON-файлы tools/content/.")
    s.append(" */")
    s.append('#include "content.h"')
    s.append("")
    s.extend(em.helpers)
    s.append("")
    s.append("const char *const wch_names[WCH_NAMES_COUNT] = { " + name_rows + " };")
    s.append("")
    s.append("const wah_content_rank wch_ranks[WCH_RANKS_COUNT] = {")
    s.append(",\n".join(rank_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_place wch_places[WCH_PLACES_COUNT] = {")
    s.append(",\n".join(place_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT] = {")
    s.append(",\n".join(enemy_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_relic wch_relics[WCH_RELICS_COUNT] = {")
    s.append(",\n".join(relic_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_achievement wch_achievements[WCH_ACHIEVEMENTS_COUNT] = {")
    s.append(",\n".join(ach_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT] = {")
    s.append(",\n".join(day_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_line wch_lines[WCH_LINES_COUNT] = {")
    s.append(",\n".join(line_rows))
    s.append("};")
    s.append("")
    s.append("static const wah_content_index g_wch_index = {")
    s.append("    WAH_CONTENT_SCHEMA_VERSION,")
    for key in ("names", "ranks", "places", "enemies", "relics", "achievements", "day_orders", "lines"):
        s.append("    WCH_%s_COUNT," % key.upper())
    s.append("};")
    s.append("")
    s.append("const wah_content_index *wah_content_get(void)")
    s.append("{")
    s.append("    return &g_wch_index;")
    s.append("}")
    s.append("")
    return header, "\n".join(s) + "\n"


def source_hash(data) -> int:
    blob = json.dumps(data, ensure_ascii=False, sort_keys=True, separators=(",", ":")).encode("utf-8")
    h = 0x811C9DC5
    for b in blob:
        h ^= b
        h = (h * 0x01000193) & 0xFFFFFFFF
    return h


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Пакер контента «Вахагочи» v3")
    ap.add_argument("--check", action="store_true", help="только сверить, не писать")
    ap.add_argument("--out", default=str(ROOT / "core"))
    args = ap.parse_args(argv)
    data, errors, warnings, counts = content_validate.validate_all()
    if errors:
        for e in errors:
            print("ОШИБКА:", e)
        print("Пакер остановлен: контент не прошёл валидатор.")
        return 1
    header, source = build(data, source_hash(data))
    out = pathlib.Path(args.out)
    h_path = out / "content.h"
    c_path = out / "content_data.c"
    if args.check:
        same = h_path.exists() and c_path.exists() and \
            h_path.read_text(encoding="utf-8") == header and \
            c_path.read_text(encoding="utf-8") == source
        if not same:
            print("РАСХОЖДЕНИЕ: core/content.h или core/content_data.c не совпадают со сборкой из JSON.")
            return 1
        print("OK: content.h/content_data.c совпадают со сборкой из JSON.")
        return 0
    h_path.write_text(header, encoding="utf-8", newline="\n")
    c_path.write_text(source, encoding="utf-8", newline="\n")
    print("OK: core/content.h (%d байт, %d строк) и core/content_data.c (%d байт, %d строк)." % (
        len(header.encode("utf-8")), header.count("\n"),
        len(source.encode("utf-8")), source.count("\n")))
    print("Записей: " + ", ".join(f"{k}={v}" for k, v in counts.items()))
    print("Хэш источников: 0x%08X" % source_hash(data))
    return 0


if __name__ == "__main__":
    sys.exit(main())
