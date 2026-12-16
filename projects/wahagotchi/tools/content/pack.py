#!/usr/bin/env python3
"""Пакер контента «Вахагочи»: JSON (после валидатора) → core/content.h + core/content_data.c.

Запуск:
  python3 tools/content/pack.py            # собрать core/content.h и core/content_data.c
  python3 tools/content/pack.py --check    # только сверить, что файлы совпадают со сборкой
Только stdlib. Порядок элементов в sectors.json / equipment.json / bosses.json — это
индексы ядра (sector 0..5, equipment 0..2, boss 0..1), менять порядок нельзя.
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

BLIP = {"contact": 0, "stalker": 1, "ceiling": 2, "swarm": 3, "ritual": 4, "warp": 5}
LOOT = {"infoplate": 0, "gene_seed": 1, "armor_fragment": 2, "relic": 3, "command_plate": 4}
HAZARD = {"radiation": 0, "reinforcements": 1, "psychosis": 2, "flooded": 3,
          "heavy_combat": 4, "warp_distortion": 5}
ENEMY_KIND = {"genestealer": 0, "hybrid": 1, "daemon": 2, "chaos_terminator": 3}
ATTACK_TYPE = {"melee": 0, "ranged": 1, "hybrid": 2}
EVENT_CAT = {"sector": 0, "curse": 1, "career": 2, "base": 3, "urgent": 4}
EFFECT_OP = {"stat_add": 0, "scale_add": 1, "resource_add": 2, "relic_grant": 3,
             "injury_roll": 4, "flag_set": 5}
STAT = {"strength": 0, "agility": 1, "will": 2, "endurance": 3}
SCALE = {"satiety": 0, "energy": 1, "equipment": 2, "tradition": 3, "thirst": 4, "rage": 5}
RESOURCE = {"requisition": 0, "gene_seed": 1}
LINE_CAT = {"calm": 0, "thirst": 1, "rage": 2, "death_company": 3, "dreadnought": 4,
            "sector": 5, "boss": 6, "advice": 7, "career": 8, "event": 9}
ACH_TYPE = {"career_stage": 0, "mission_count": 1, "sector_clear": 2, "boss_defeated": 3,
            "relic_count": 4, "rage_reached": 5, "death_company": 6, "dreadnought": 7,
            "injury_count": 8, "last_stand": 9}
RELIC_KIND = {"infoplate": 0, "gene_seed": 1, "armor_fragment": 2, "relic": 3, "command_plate": 4}
RARITY = {"common": 0, "rare": 1, "unique": 2}
BOSS_KIND = {"magus": 0, "patriarch": 1, "chaos_terminator": 2, "warp_herald": 3}
BOSS_EFFECT = {"none": 0, "bleed": 1, "stun": 2, "rage": 3, "thirst": 4, "summon": 5}
WEAKNESS = {"melee": 0, "flamer": 1, "faith": 2}
ORDER_KIND = {"order": 0, "skin": 1}
BRANCH_KIND = {"career_step": 0, "branch": 1, "rubicon_outcome": 2}
STAGE = {"neophyte": 0, "tactical": 1, "stormtrooper": 2, "terminator": 3,
         "sanguinary_guard": 4, "dreadnought_furioso": 5, "dreadnought_librarian": 6}
BRANCH_GROUP = {"step3_choice": 1, "rubicon_outcome": 2}
PROFILE = {"balanced": 0, "flamer": 1, "hammer_shield": 2}
SPECIAL = {"incinerate_swarms": 1, "fuel_limit": 2, "thunder_charge": 4,
           "shield_block": 8, "overheat_jam": 16}


def cstr(value) -> str:
    if value is None:
        return "NULL"
    s = str(value).replace("\\", "\\\\").replace('"', '\\"').replace("\n", " ")
    return f'"{s}"'


def rgb565(color: str) -> int:
    r = int(color[1:3], 16) >> 3
    g = int(color[3:5], 16) >> 2
    b = int(color[5:7], 16) >> 3
    return (r << 11) | (g << 5) | b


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
    if "career_stage" in cond or "min_career_stage" in cond: flag |= 16
    if "death_company" in cond: flag |= 32
    if "sector_id" in cond: flag |= 64
    if "boss_id" in cond: flag |= 128
    career = cond.get("min_career_stage", cond.get("career_stage", 0))
    dc = 1 if cond.get("death_company") else 0
    return "{ %uu, %u, %u, %u, %u, %u, %u, %s, %s }" % (
        flag, cond.get("min_rage", 0), cond.get("max_rage", 0),
        cond.get("min_thirst", 0), cond.get("max_thirst", 0),
        career, dc, cstr(cond.get("sector_id")), cstr(cond.get("boss_id")))


def build(data, source_hash: int):
    em = Emitter()
    counts = {k: len(v) for k, v in data.items()}
    # --- orders
    em.helpers.append("")
    order_rows = []
    for o in data["orders"]:
        pal = ", ".join("0x%04X" % rgb565(c) for c in o["palette"])
        em.n += 1
        pal_name = f"g_pal_{em.n}"
        em.helpers.append(f"static const uint16_t {pal_name}[16] = {{ {pal} }};")
        shift = o.get("stat_shift", {})
        shift_arr = [shift.get(k, 0) for k in ("strength", "agility", "will", "endurance")]
        lines_ref = em.id_array("order_lines", o.get("line_ids"))
        order_rows.append(
            "    { %s, %uu, %s, %s, { %s }, %s, %s, %uu, %s }" % (
                cstr(o["id"]), ORDER_KIND[o["kind"]], cstr(o["name"]), pal_name,
                ", ".join(str(x) for x in shift_arr),
                cstr(o.get("base_order_id")), lines_ref, len(o.get("line_ids", [])),
                cstr(o.get("description"))))
    # --- sectors
    sector_rows = []
    for s in data["sectors"]:
        enemies_ref = em.id_array("sector_enemies", s["enemy_ids"])
        loot_mask = 0
        for k in s["loot_kinds"]:
            loot_mask |= 1 << LOOT[k]
        blip_mask = 0
        for k in s["blip_kinds"]:
            blip_mask |= 1 << BLIP[k]
        mods = s.get("modifiers", {})
        sector_rows.append(
            "    { %s, %s, %uu, %uu, %s, %uu, %s, %s, %uu, 0x%02Xu, 0x%02Xu, %s }" % (
                cstr(s["id"]), cstr(s["name"]), s["order"], HAZARD[s["hazard"]],
                cstr(s["summary"]), permille(mods.get("injury_risk_multiplier", 1.0)),
                enemies_ref, cstr(s.get("boss_id")), len(s["enemy_ids"]),
                loot_mask, blip_mask, cstr(s["background_id"])))
    # --- enemies
    enemy_rows = []
    for e in data["enemies"]:
        enemy_rows.append(
            "    { %s, %s, %uu, %uu, %uu, %uu, %uu, %uu, %uu, %uu, %uu, %s, %s }" % (
                cstr(e["id"]), cstr(e["name"]), ENEMY_KIND[e["kind"]], e["threat"],
                BLIP[e["blip_kind"]], e.get("reaction_window_sec", 5),
                ATTACK_TYPE[e["attack_type"]], e["armor"], e["attack_power"],
                e["xp"], e["requisition"], cstr(e.get("description")),
                cstr(e.get("sprite_id"))))
    # --- equipment
    equip_rows = []
    for q in data["equipment"]:
        m = q["modifiers"]
        special = 0
        for sp in q.get("special", []):
            special |= SPECIAL[sp]
        equip_rows.append(
            "    { %s, %s, %uu, %s, { %u, %u, %u, %u, %u, %u, %u, %d }, 0x%02Xu, %s }" % (
                cstr(q["id"]), cstr(q["name"]), PROFILE[q["profile"]], cstr(q["summary"]),
                m["ranged"], m["melee"], m["armor"], m["mobility"], m["heat_capacity"],
                m.get("fuel_shots", 0), m.get("block", 0), m.get("blip_window_mod_sec", 0),
                special, cstr(q.get("sprite_id"))))
    # --- day orders
    day_rows = []
    for d in data["day_orders"]:
        m = d["modifiers"]
        ref = em.text_array("day_text", d["text"])
        day_rows.append(
            "    { %s, %s, %s, %uu, { %d, %d, %d, %d, %d, %d, %d } }" % (
                cstr(d["id"]), cstr(d["title"]), ref, len(d["text"]),
                permille(m["xp_multiplier"]), permille(m["requisition_multiplier"]),
                permille(m.get("loot_chance_delta", 0.0)),
                m.get("thirst_delta_per_hour", 0), m.get("rage_delta_per_hour", 0),
                permille(m["injury_risk_multiplier"]), permille(m["blip_rate_multiplier"])))
    # --- events
    event_rows = []
    for e in data["events"]:
        text_ref = em.text_array("ev_text", e["text"])
        choice_names = []
        for c in e["choices"]:
            rt_ref = em.text_array("ev_ctext", c.get("result_text", []))
            eff_names = []
            for eff in c["effects"]:
                op = EFFECT_OP[eff["op"]]
                if eff["op"] == "stat_add":
                    eff_names.append("    { %uu, %uu, %d, 0, %s, 0, 0 }" % (op, STAT[eff["target"]], eff["delta"], "NULL"))
                elif eff["op"] == "scale_add":
                    eff_names.append("    { %uu, %uu, %d, 0, %s, 0, 0 }" % (op, SCALE[eff["target"]], eff["delta"], "NULL"))
                elif eff["op"] == "resource_add":
                    eff_names.append("    { %uu, %uu, %d, 0, %s, 0, 0 }" % (op, RESOURCE[eff["target"]], eff["delta"], "NULL"))
                elif eff["op"] == "relic_grant":
                    eff_names.append("    { %uu, 0u, 0, 0, %s, 0, 0 }" % (op, cstr(eff["relic_id"])))
                elif eff["op"] == "injury_roll":
                    eff_names.append("    { %uu, 0u, 0, 0, NULL, %u, %u }" % (
                        op, permille(eff["light_chance"]), permille(eff["heavy_chance"])))
                else:  # flag_set
                    eff_names.append("    { %uu, 0u, %d, 0, %s, 0, 0 }" % (
                        op, 1 if eff.get("value") else 0, cstr(eff["flag"])))
            eff_name = None
            if eff_names:
                em.n += 1
                eff_name = f"g_ev_eff_{em.n}"
                em.helpers.append(
                    f"static const wah_content_effect {eff_name}[] = {{\n" +
                    ",\n".join(eff_names) + "\n};")
            plan_name = None
            if c.get("result_text"):
                plan_name = c.get("result_text")
            em.n += 1
            cname = f"g_ev_choice_{em.n}"
            em.helpers.append(
                "static const wah_content_choice %s = { %s, %s, %s, %uu, %s, %uu };" % (
                    cname, cstr(c["id"]), cstr(c["label"]), rt_ref,
                    len(c.get("result_text", [])), eff_name or "NULL", len(c["effects"])))
            choice_names.append(cname)
        em.n += 1
        choices_ref = f"g_ev_choices_{em.n}"
        em.helpers.append(
            f"static const wah_content_choice {choices_ref}[] = {{ " +
            ", ".join(choice_names) + " };")
        event_rows.append(
            "    { %s, %s, %uu, %s, %uu, %s, %uu, %s, %s }" % (
                cstr(e["id"]), cstr(e["title"]), EVENT_CAT[e["category"]], text_ref,
                len(e["text"]), choices_ref, len(e["choices"]), cond_literal(e.get("conditions")),
                str(e.get("weight", 10))))
    # --- lines
    line_rows = []
    for ln in data["lines"]:
        ref = em.text_array("line_text", ln["text"])
        tags = em.id_array("line_tags", ln.get("tags", []))
        line_rows.append(
            "    { %s, %uu, %s, %uu, %s, %s, %uu, %s }" % (
                cstr(ln["id"]), LINE_CAT[ln["category"]], ref, len(ln["text"]),
                cstr(ln.get("speaker")), cond_literal(ln.get("conditions")),
                len(ln.get("tags", [])), tags))
    # --- relics
    relic_rows = []
    for r in data["relics"]:
        p = r["passive"]
        flavor_ref = em.text_array("relic_flavor", r.get("flavor", []))
        relic_rows.append(
            "    { %s, %s, %uu, %uu, %s, %s, { %u, %u, %u, %u, %u, %u, %u, %u }, %s, %uu, %s }" % (
                cstr(r["id"]), cstr(r["name"]), RELIC_KIND[r["kind"]], RARITY[r["rarity"]],
                cstr(r.get("sector_id")), cstr(r["summary"]),
                p.get("melee_bonus", 0), p.get("ranged_bonus", 0), p.get("armor_bonus", 0),
                p.get("thirst_reduction", 0), p.get("rage_reduction", 0),
                permille(p.get("xp_bonus", 0.0)), permille(p.get("requisition_bonus", 0.0)),
                p.get("blip_window_bonus_sec", 0), flavor_ref, len(r.get("flavor", [])),
                cstr(r.get("sprite_id"))))
    # --- achievements
    ach_rows = []
    for a in data["achievements"]:
        c = a["condition"]
        ach_rows.append(
            "    { %s, %s, %s, %uu, %uu, %s, %uu, %s }" % (
                cstr(a["id"]), cstr(a["name"]), cstr(a.get("description", "")),
                ACH_TYPE[c["type"]], c.get("value", 0), cstr(c.get("target")),
                1 if a.get("hidden") else 0, cstr(a.get("icon_id"))))
    # --- bosses
    boss_rows = []
    for b in data["bosses"]:
        intro_ref = em.text_array("boss_intro", b.get("intro", []))
        attack_names = []
        for atk in b["attacks"]:
            em.n += 1
            an = f"g_boss_atk_{em.n}"
            em.helpers.append("static const wah_content_boss_attack %s = { %s, %uu, %uu };" % (
                an, cstr(atk["name"]), atk["power"], BOSS_EFFECT[atk.get("effect", "none")]))
            attack_names.append(an)
        em.n += 1
        atk_ref = f"g_boss_attacks_{em.n}"
        em.helpers.append(
            f"static const wah_content_boss_attack {atk_ref}[] = {{ " +
            ", ".join(attack_names) + " };")
        rw = b["reward"]
        boss_rows.append(
            "    { %s, %s, %uu, %s, %s, %uu, %uu, %s, %uu, %uu, %s, %uu, %s, %uu, %uu }" % (
            cstr(b["id"]), cstr(b["name"]), BOSS_KIND[b["kind"]], cstr(b["sector_id"]),
            cstr(b["enemy_id"]), b["hp"], b["turn_limit"], atk_ref, len(b["attacks"]),
            WEAKNESS.get(b.get("weakness"), 0) if b.get("weakness") else 0,
            intro_ref, len(b.get("intro", [])), cstr(rw.get("relic_id")),
            rw["xp"], rw["requisition"]))
    # --- branches
    branch_rows = []
    for br in data["branches"]:
        flavor_ref = em.text_array("branch_flavor", br.get("flavor", []))
        excl_ref = em.id_array("branch_excl", br.get("exclusive_with", []))
        req = br.get("requirements", {})
        sm = req.get("stat_min", {})
        mods = br.get("modifiers", {})
        req_lit = "{ %u, { %u, %u, %u, %u }, %u, %u, %u }" % (
            1 if req else 0, sm.get("strength", 0), sm.get("agility", 0), sm.get("will", 0),
            sm.get("endurance", 0), req.get("injuries_min", 0), req.get("injuries_max", 0),
            1 if req.get("requires_will_high") else 0)
        mod_lit = "{ { %d, %d, %d, %d }, %u, %u, %u, %u }" % (
            mods.get("strength", 0), mods.get("agility", 0), mods.get("will", 0),
            mods.get("endurance", 0), permille(mods.get("melee_multiplier", 1.0)),
            permille(mods.get("damage_multiplier", 1.0)), mods.get("armor_bonus", 0),
            mods.get("blip_window_penalty_sec", 0))
        branch_rows.append(
            "    { %s, %s, %uu, %d, %d, %uu, %s, %uu, %s, %u, %s, %s, %s, %uu, %s }" % (
                cstr(br["id"]), cstr(br["name"]), BRANCH_KIND[br["kind"]],
                STAGE.get(br.get("from_stage"), -1), STAGE[br["to_stage"]],
                BRANCH_GROUP.get(br.get("branch_group"), 0), excl_ref,
                len(br.get("exclusive_with", [])), req_lit, 1 if mods else 0, mod_lit,
                cstr(br.get("description")), flavor_ref, len(br.get("flavor", [])), "NULL"))

    # --- header
    h = []
    h.append("/*")
    h.append(" * " + GEN_NOTE)
    h.append(" * Источник: 11 JSON-файлов контента в tools/content/; ссылочная целостность проверена validate.py.")
    h.append(" */")
    h.append("#ifndef WAH_CONTENT_H")
    h.append("#define WAH_CONTENT_H")
    h.append("")
    h.append("#include <stddef.h>")
    h.append("#include <stdint.h>")
    h.append("")
    h.append("#define WAH_CONTENT_SCHEMA_VERSION 1u")
    h.append("#define WAH_CONTENT_SOURCE_HASH 0x%08Xu" % source_hash)
    for key, cnt in counts.items():
        h.append("#define WCH_%s_COUNT %uu" % (key.upper(), cnt))
    h.append("#define WCH_LINE_TEXT_MAX 5u")
    h.append("")
    h.append("typedef enum {")
    h.append("    WCH_ORDER_ORDER = 0, WCH_ORDER_SKIN = 1")
    h.append("} wah_content_order_kind;")
    h.append("typedef enum {")
    h.append("    WCH_STAT_STRENGTH = 0, WCH_STAT_AGILITY = 1, WCH_STAT_WILL = 2, WCH_STAT_ENDURANCE = 3")
    h.append("} wah_content_stat;")
    h.append("typedef enum {")
    h.append("    WCH_LOOT_INFOPLATE = 0, WCH_LOOT_GENE_SEED = 1, WCH_LOOT_ARMOR_FRAGMENT = 2,")
    h.append("    WCH_LOOT_RELIC = 3, WCH_LOOT_COMMAND_PLATE = 4")
    h.append("} wah_content_loot_kind;")
    h.append("typedef enum {")
    h.append("    WCH_BLIP_CONTACT = 0, WCH_BLIP_STALKER = 1, WCH_BLIP_CEILING = 2,")
    h.append("    WCH_BLIP_SWARM = 3, WCH_BLIP_RITUAL = 4, WCH_BLIP_WARP = 5")
    h.append("} wah_content_blip_kind;")
    h.append("typedef enum {")
    h.append("    WCH_HAZARD_RADIATION = 0, WCH_HAZARD_REINFORCEMENTS = 1, WCH_HAZARD_PSYCHOSIS = 2,")
    h.append("    WCH_HAZARD_FLOODED = 3, WCH_HAZARD_HEAVY_COMBAT = 4, WCH_HAZARD_WARP = 5")
    h.append("} wah_content_hazard;")
    h.append("typedef enum {")
    h.append("    WCH_ECAT_SECTOR = 0, WCH_ECAT_CURSE = 1, WCH_ECAT_CAREER = 2,")
    h.append("    WCH_ECAT_BASE = 3, WCH_ECAT_URGENT = 4")
    h.append("} wah_content_event_cat;")
    h.append("typedef enum {")
    h.append("    WCH_LCAT_CALM = 0, WCH_LCAT_THIRST = 1, WCH_LCAT_RAGE = 2, WCH_LCAT_DEATH_COMPANY = 3,")
    h.append("    WCH_LCAT_DREADNOUGHT = 4, WCH_LCAT_SECTOR = 5, WCH_LCAT_BOSS = 6,")
    h.append("    WCH_LCAT_ADVICE = 7, WCH_LCAT_CAREER = 8, WCH_LCAT_EVENT = 9")
    h.append("} wah_content_line_cat;")
    h.append("typedef enum {")
    h.append("    WCH_ACH_CAREER_STAGE = 0, WCH_ACH_MISSION_COUNT = 1, WCH_ACH_SECTOR_CLEAR = 2,")
    h.append("    WCH_ACH_BOSS_DEFEATED = 3, WCH_ACH_RELIC_COUNT = 4, WCH_ACH_RAGE_REACHED = 5,")
    h.append("    WCH_ACH_DEATH_COMPANY = 6, WCH_ACH_DREADNOUGHT = 7, WCH_ACH_INJURY_COUNT = 8,")
    h.append("    WCH_ACH_LAST_STAND = 9")
    h.append("} wah_content_ach_type;")
    h.append("typedef enum {")
    h.append("    WCH_STAGE_NONE = -1, WCH_STAGE_NEOPHYTE = 0, WCH_STAGE_TACTICAL = 1,")
    h.append("    WCH_STAGE_STORMTROOPER = 2, WCH_STAGE_TERMINATOR = 3,")
    h.append("    WCH_STAGE_SANGUINARY_GUARD = 4, WCH_STAGE_DREAD_FURIOSO = 5,")
    h.append("    WCH_STAGE_DREAD_LIBRARIAN = 6")
    h.append("} wah_content_stage;")
    h.append("")
    h.append("typedef enum {")
    h.append("    WCH_BOSS_KIND_MAGUS = 0, WCH_BOSS_KIND_PATRIARCH = 1,")
    h.append("    WCH_BOSS_KIND_CHAOS_TERMINATOR = 2, WCH_BOSS_KIND_WARP_HERALD = 3")
    h.append("} wah_content_boss_kind;")
    h.append("typedef enum {")
    h.append("    WCH_BOSS_EFFECT_NONE = 0, WCH_BOSS_EFFECT_BLEED = 1, WCH_BOSS_EFFECT_STUN = 2,")
    h.append("    WCH_BOSS_EFFECT_RAGE = 3, WCH_BOSS_EFFECT_THIRST = 4, WCH_BOSS_EFFECT_SUMMON = 5")
    h.append("} wah_content_boss_effect;")
    h.append("")
    h.append("typedef struct {")
    h.append("    uint16_t flag;")
    h.append("    uint8_t min_rage, max_rage, min_thirst, max_thirst, career_min, death_company;")
    h.append("    const char *sector_id;")
    h.append("    const char *boss_id;")
    h.append("} wah_content_cond;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    uint8_t kind;")
    h.append("    const char *name;")
    h.append("    const uint16_t *palette;")
    h.append("    int8_t stat_shift[4];")
    h.append("    const char *base_order_id;")
    h.append("    const char *const *line_ids;")
    h.append("    uint8_t line_count;")
    h.append("    const char *description;")
    h.append("} wah_content_order;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t order;")
    h.append("    uint8_t hazard;")
    h.append("    const char *summary;")
    h.append("    uint16_t injury_milli;")
    h.append("    const char *const *enemy_ids;")
    h.append("    const char *boss_id;")
    h.append("    uint8_t enemy_count;")
    h.append("    uint8_t loot_mask;")
    h.append("    uint8_t blip_mask;")
    h.append("    const char *background_id;")
    h.append("} wah_content_sector;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t kind;")
    h.append("    uint8_t threat;")
    h.append("    uint8_t blip_kind;")
    h.append("    uint8_t reaction_window_sec;")
    h.append("    uint8_t attack_type;")
    h.append("    uint8_t armor;")
    h.append("    uint8_t attack_power;")
    h.append("    uint8_t xp;")
    h.append("    uint8_t requisition;")
    h.append("    const char *description;")
    h.append("    const char *sprite_id;")
    h.append("} wah_content_enemy;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t profile;")
    h.append("    const char *summary;")
    h.append("    struct {")
    h.append("        uint8_t ranged, melee, armor, mobility, heat_capacity, fuel_shots, block;")
    h.append("        int8_t blip_window_mod_sec;")
    h.append("    } modifiers;")
    h.append("    uint8_t special_mask;")
    h.append("    const char *sprite_id;")
    h.append("} wah_content_equipment;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *title;")
    h.append("    const char *const *text;")
    h.append("    uint8_t text_count;")
    h.append("    struct {")
    h.append("        int16_t xp_milli, req_milli, loot_delta_milli;")
    h.append("        int8_t thirst_per_hour, rage_per_hour;")
    h.append("        int16_t injury_milli, blip_milli;")
    h.append("    } modifiers;")
    h.append("} wah_content_day_order;")
    h.append("")
    h.append("typedef struct {")
    h.append("    uint8_t op;")
    h.append("    uint8_t target;")
    h.append("    int16_t delta;")
    h.append("    uint8_t flag_value;")
    h.append("    const char *relic_id;")
    h.append("    uint16_t light_per_mille, heavy_per_mille;")
    h.append("} wah_content_effect;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *label;")
    h.append("    const char *const *result_text;")
    h.append("    uint8_t result_count;")
    h.append("    const wah_content_effect *effects;")
    h.append("    uint8_t effect_count;")
    h.append("} wah_content_choice;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *title;")
    h.append("    uint8_t category;")
    h.append("    const char *const *text;")
    h.append("    uint8_t text_count;")
    h.append("    const wah_content_choice *choices;")
    h.append("    uint8_t choice_count;")
    h.append("    wah_content_cond conditions;")
    h.append("    uint8_t weight;")
    h.append("} wah_content_event;")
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
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t kind;")
    h.append("    uint8_t rarity;")
    h.append("    const char *sector_id;")
    h.append("    const char *summary;")
    h.append("    struct {")
    h.append("        uint8_t melee_bonus, ranged_bonus, armor_bonus, thirst_reduction, rage_reduction;")
    h.append("        uint16_t xp_milli, req_milli;")
    h.append("        uint8_t blip_window_bonus_sec;")
    h.append("    } passive;")
    h.append("    const char *const *flavor;")
    h.append("    uint8_t flavor_count;")
    h.append("    const char *sprite_id;")
    h.append("} wah_content_relic;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    const char *description;")
    h.append("    uint8_t type;")
    h.append("    uint16_t value;")
    h.append("    const char *target;")
    h.append("    uint8_t hidden;")
    h.append("    const char *icon_id;")
    h.append("} wah_content_achievement;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *name;")
    h.append("    uint8_t power;")
    h.append("    uint8_t effect;")
    h.append("} wah_content_boss_attack;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t kind;")
    h.append("    const char *sector_id;")
    h.append("    const char *enemy_id;")
    h.append("    uint8_t hp;")
    h.append("    uint8_t turn_limit;")
    h.append("    const wah_content_boss_attack *attacks;")
    h.append("    uint8_t attack_count;")
    h.append("    uint8_t weakness;")
    h.append("    const char *const *intro;")
    h.append("    uint8_t intro_count;")
    h.append("    const char *reward_relic_id;")
    h.append("    uint16_t reward_xp;")
    h.append("    uint16_t reward_requisition;")
    h.append("} wah_content_boss;")
    h.append("")
    h.append("typedef struct {")
    h.append("    uint8_t present;")
    h.append("    uint8_t stat_min[4];")
    h.append("    uint8_t injuries_min, injuries_max, requires_will_high;")
    h.append("} wah_content_requirements;")
    h.append("")
    h.append("typedef struct {")
    h.append("    int8_t stat[4];")
    h.append("    uint16_t melee_milli, damage_milli;")
    h.append("    uint8_t armor_bonus, blip_window_penalty_sec;")
    h.append("} wah_content_branch_mods;")
    h.append("")
    h.append("typedef struct {")
    h.append("    const char *id;")
    h.append("    const char *name;")
    h.append("    uint8_t kind;")
    h.append("    int8_t from_stage;")
    h.append("    int8_t to_stage;")
    h.append("    uint8_t branch_group;")
    h.append("    const char *const *exclusive_with;")
    h.append("    uint8_t exclusive_count;")
    h.append("    wah_content_requirements requirements;")
    h.append("    uint8_t has_modifiers;")
    h.append("    wah_content_branch_mods modifiers;")
    h.append("    const char *description;")
    h.append("    const char *const *flavor;")
    h.append("    uint8_t flavor_count;")
    h.append("    const char *art_id;")
    h.append("} wah_content_branch;")
    h.append("")
    h.append("typedef struct wah_content_index {")
    h.append("    uint16_t schema_version;")
    h.append("    size_t orders_count;")
    h.append("    size_t sectors_count;")
    h.append("    size_t enemies_count;")
    h.append("    size_t equipment_count;")
    h.append("    size_t events_count;")
    h.append("    size_t day_orders_count;")
    h.append("    size_t lines_count;")
    h.append("    size_t relics_count;")
    h.append("    size_t achievements_count;")
    h.append("    size_t bosses_count;")
    h.append("    size_t branches_count;")
    h.append("} wah_content_index;")
    h.append("")
    h.append("extern const wah_content_order wch_orders[WCH_ORDERS_COUNT];")
    h.append("extern const wah_content_sector wch_sectors[WCH_SECTORS_COUNT];")
    h.append("extern const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT];")
    h.append("extern const wah_content_equipment wch_equipment[WCH_EQUIPMENT_COUNT];")
    h.append("extern const wah_content_event wch_events[WCH_EVENTS_COUNT];")
    h.append("extern const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT];")
    h.append("extern const wah_content_line wch_lines[WCH_LINES_COUNT];")
    h.append("extern const wah_content_relic wch_relics[WCH_RELICS_COUNT];")
    h.append("extern const wah_content_achievement wch_achievements[WCH_ACHIEVEMENTS_COUNT];")
    h.append("extern const wah_content_boss wch_bosses[WCH_BOSSES_COUNT];")
    h.append("extern const wah_content_branch wch_branches[WCH_BRANCHES_COUNT];")
    h.append("")
    h.append("/* Возвращает ненулевой указатель на статическую таблицу индексов. */")
    h.append("const wah_content_index *wah_content_get(void);")
    h.append("")
    h.append("#endif /* WAH_CONTENT_H */")
    header = "\n".join(h) + "\n"

    # --- source
    s = []
    s.append("/*")
    s.append(" * " + GEN_NOTE)
    s.append(" * Таблицы контента в C; источник — JSON-файлы в tools/content/ (схема v1).")
    s.append(" */")
    s.append('#include "content.h"')
    s.append("")
    s.extend(em.helpers)
    s.append("")
    s.append("const wah_content_order wch_orders[WCH_ORDERS_COUNT] = {")
    s.append(",\n".join(order_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_sector wch_sectors[WCH_SECTORS_COUNT] = {")
    s.append(",\n".join(sector_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_enemy wch_enemies[WCH_ENEMIES_COUNT] = {")
    s.append(",\n".join(enemy_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_equipment wch_equipment[WCH_EQUIPMENT_COUNT] = {")
    s.append(",\n".join(equip_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_day_order wch_day_orders[WCH_DAY_ORDERS_COUNT] = {")
    s.append(",\n".join(day_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_event wch_events[WCH_EVENTS_COUNT] = {")
    s.append(",\n".join(event_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_line wch_lines[WCH_LINES_COUNT] = {")
    s.append(",\n".join(line_rows))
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
    s.append("const wah_content_boss wch_bosses[WCH_BOSSES_COUNT] = {")
    s.append(",\n".join(boss_rows))
    s.append("};")
    s.append("")
    s.append("const wah_content_branch wch_branches[WCH_BRANCHES_COUNT] = {")
    s.append(",\n".join(branch_rows))
    s.append("};")
    s.append("")
    s.append("static const wah_content_index g_wch_index = {")
    s.append("    WAH_CONTENT_SCHEMA_VERSION,")
    for key in ("orders", "sectors", "enemies", "equipment", "events", "day_orders",
                "lines", "relics", "achievements", "bosses", "branches"):
        s.append("    WCH_%s_COUNT," % key.upper())
    s.append("};")
    s.append("")
    s.append("const wah_content_index *wah_content_get(void)")
    s.append("{")
    s.append("    return &g_wch_index;")
    s.append("}")
    source = "\n".join(s) + "\n"
    return header, source


def source_hash(data) -> int:
    blob = json.dumps(data, ensure_ascii=False, sort_keys=True, separators=(",", ":")).encode("utf-8")
    h = 0x811C9DC5
    for b in blob:
        h ^= b
        h = (h * 0x01000193) & 0xFFFFFFFF
    return h


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Пакер контента «Вахагочи»")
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
    total_text = sum(len("\n".join(x)) for x in [])  # placeholder
    print("OK: core/content.h (%d байт, %d строк) и core/content_data.c (%d байт, %d строк)." % (
        len(header.encode("utf-8")), header.count("\n"),
        len(source.encode("utf-8")), source.count("\n")))
    print("Записей: " + ", ".join(f"{k}={v}" for k, v in counts.items()))
    print("Хэш источников: 0x%08X" % source_hash(data))
    return 0


if __name__ == "__main__":
    sys.exit(main())
