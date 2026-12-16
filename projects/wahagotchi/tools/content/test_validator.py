#!/usr/bin/env python3
"""Самопроверка валидатора контента: набор заведомо битых копий.

Каждый тест портит одну сущность во временной копии контента и ждёт
конкретный код ошибки. Запуск: python3 tools/content/test_validator.py
"""
from __future__ import annotations

import copy
import json
import pathlib
import shutil
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import validate as V  # noqa: E402

TYPES = V.TYPES


def load_base():
    return {n: json.loads((HERE / f"{n}.json").read_text(encoding="utf-8")) for n in TYPES}


def run_mutated(mutator):
    data = load_base()
    mutator(data)
    tmp = pathlib.Path(tempfile.mkdtemp(prefix="wch_val_"))
    try:
        for n in TYPES:
            (tmp / f"{n}.json").write_text(json.dumps(data[n], ensure_ascii=False), encoding="utf-8")
        data2, errors, warnings, counts = V.validate_all(tmp, HERE / "schema", stage=2)
        return errors, warnings, counts
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def find(doc, eid):
    for ent in doc:
        if ent.get("id") == eid:
            return ent
    raise KeyError(eid)


# --- мутации: каждая ломает ровно одну связь/правило ---
def m_sector_enemy(d): find(d["sectors"], "reactor")["enemy_ids"].append("ghost_enemy")
def m_sector_boss(d): find(d["sectors"], "bridge")["boss_id"] = "ghost_boss"
def m_boss_sector_mismatch(d): find(d["bosses"], "magus_cult")["sector_id"] = "hive"
def m_boss_sector(d): find(d["bosses"], "patriarch")["sector_id"] = "ghost_sector"
def m_boss_enemy(d): find(d["bosses"], "magus_cult")["enemy_id"] = "ghost_enemy"
def m_boss_reward_relic(d): find(d["bosses"], "patriarch")["reward"]["relic_id"] = "ghost_relic"
def m_event_cond_sector(d): find(d["events"], "e_sector_reactor_glow")["conditions"]["sector_id"] = "ghost_sector"
def m_event_choice_dup(d):
    e = find(d["events"], "e_sector_reactor_glow")
    e["choices"][1]["id"] = e["choices"][0]["id"]
def m_event_relic_grant(d):
    for e in d["events"]:
        for c in e["choices"]:
            for ef in c["effects"]:
                if ef["op"] == "relic_grant":
                    ef["relic_id"] = "ghost_relic"
                    return
    raise AssertionError("нет relic_grant")
def m_line_sector(d): find(d["lines"], "sector_hive_1")["conditions"]["sector_id"] = "ghost_sector"
def m_line_boss(d): find(d["lines"], "boss_magus_1")["conditions"]["boss_id"] = "ghost_boss"
def m_relic_sector(d): find(d["relics"], "plate_reactor_log")["sector_id"] = "ghost_sector"
def m_ach_sector_target(d): find(d["achievements"], "ach_sector_reactor")["condition"]["target"] = "ghost_sector"
def m_ach_boss_target_missing(d): find(d["achievements"], "ach_boss_magus")["condition"].pop("target")
def m_ach_boss_target(d): find(d["achievements"], "ach_boss_patriarch")["condition"]["target"] = "ghost_boss"
def m_branch_exclusive(d): find(d["branches"], "branch_stormtrooper")["exclusive_with"] = ["ghost_branch"]
def m_branch_exclusive_self(d): find(d["branches"], "branch_stormtrooper")["exclusive_with"] = ["branch_stormtrooper"]
def m_dup_id_enemy(d): d["enemies"].append(copy.deepcopy(d["enemies"][0]))
def m_skin_base_unknown(d): find(d["orders"], "flesh_tearers")["base_order_id"] = "ghost_order"
def m_skin_base_skin(d): find(d["orders"], "flesh_tearers")["base_order_id"] = "lamenters"
def m_order_line_unknown(d): find(d["orders"], "lamenters")["line_ids"][0] = "ghost_line"
def m_line_too_long(d): find(d["lines"], "calm_1")["text"] = ["x" * 39]
def m_extra_field(d): find(d["enemies"], "genestealer_pure")["secret"] = "лишнее"
def m_palette_15(d): find(d["orders"], "blood_angels")["palette"] = find(d["orders"], "blood_angels")["palette"][:15]
def m_event_one_choice(d): find(d["events"], "e_base_rats")["choices"] = find(d["events"], "e_base_rats")["choices"][:1]
def m_equipment_special_bad(d): find(d["equipment"], "heavy_flamer")["special"] = ["teleport"]
def m_skin_missing_lines(d): find(d["orders"], "flesh_tearers").pop("line_ids")
def m_sector_dup_order(d): find(d["sectors"], "hive")["order"] = 1
def m_equipment_count(d): d["equipment"] = d["equipment"][:2]
def m_event_bad_enum(d): find(d["events"], "e_base_rats")["category"] = "boss"
def m_bad_id_pattern(d): find(d["enemies"], "genestealer_pure")["id"] = "Genestealer-Pure"
def m_badge_missing_required(d): find(d["relics"], "plate_reactor_log").pop("passive")
def m_ach_bad_target_kind(d): find(d["achievements"], "ach_sector_reactor")["condition"]["target"] = "magus_cult"
def m_branch_stage_bad(d): find(d["branches"], "career_tactical")["to_stage"] = "primaris"


CASES = [
    ("sector enemy_ids → неизвестный", m_sector_enemy, "E_REF"),
    ("sector boss_id → неизвестный", m_sector_boss, "E_REF"),
    ("boss.sector_id ↔ sector.boss_id расходятся", m_boss_sector_mismatch, "E_BOSS_SECTOR"),
    ("boss sector_id → неизвестный", m_boss_sector, "E_REF"),
    ("boss enemy_id → неизвестный", m_boss_enemy, "E_REF"),
    ("boss reward.relic_id → неизвестный", m_boss_reward_relic, "E_REF"),
    ("event conditions.sector_id → неизвестный", m_event_cond_sector, "E_REF"),
    ("event duplicate choice id", m_event_choice_dup, "E_DUP_CHOICE"),
    ("event relic_grant → неизвестный", m_event_relic_grant, "E_REF"),
    ("line conditions.sector_id → неизвестный", m_line_sector, "E_REF"),
    ("line conditions.boss_id → неизвестный", m_line_boss, "E_REF"),
    ("relic sector_id → неизвестный", m_relic_sector, "E_REF"),
    ("achievement sector_clear → неизвестный отсек", m_ach_sector_target, "E_REF"),
    ("achievement boss_defeated без target", m_ach_boss_target_missing, "E_ACH_TARGET"),
    ("achievement boss_defeated → неизвестный босс", m_ach_boss_target, "E_REF"),
    ("branch exclusive_with → неизвестная ветка", m_branch_exclusive, "E_REF"),
    ("branch exclusive_with сам на себя", m_branch_exclusive_self, "E_REF_KIND"),
    ("дубль id среди врагов", m_dup_id_enemy, "E_DUP_ID"),
    ("skin base_order_id → неизвестный", m_skin_base_unknown, "E_REF"),
    ("skin base_order_id → другой скин", m_skin_base_skin, "E_REF_KIND"),
    ("order line_ids → неизвестная реплика", m_order_line_unknown, "E_REF"),
    ("реплика длиннее 38 символов", m_line_too_long, "E_SCHEMA"),
    ("лишнее поле в сущности", m_extra_field, "E_SCHEMA"),
    ("палитра из 15 цветов", m_palette_15, "E_SCHEMA"),
    ("событие с одним вариантом", m_event_one_choice, "E_SCHEMA"),
    ("снаряжение с чужим special", m_equipment_special_bad, "E_SCHEMA"),
    ("скин без line_ids", m_skin_missing_lines, "E_SCHEMA"),
    ("дубль номера order у отсеков", m_sector_dup_order, "E_DUP_ORDER"),
    ("снаряжения 2 вместо 3", m_equipment_count, "E_COUNT"),
    ("категория события вне enum", m_event_bad_enum, "E_SCHEMA"),
    ("id с заглавной буквы", m_bad_id_pattern, "E_SCHEMA"),
    ("реликвия без passive", m_badge_missing_required, "E_SCHEMA"),
    ("достижение sector_clear → id босса", m_ach_bad_target_kind, "E_REF"),
    ("ветка с несуществующей стадией primaris", m_branch_stage_bad, "E_SCHEMA"),
]


def main() -> int:
    # 1. Эталон чист.
    _data, errors, warnings, counts = V.validate_all(HERE, HERE / "schema", stage=2)
    ok = 0
    total = len(CASES) + 1
    if errors:
        print("ЭТАЛОН НЕ ВАЛИДЕН:")
        for e in errors:
            print("  ", e)
    else:
        print(f"эталон: 0 ошибок ({len(warnings)} предупреждений) — плюс 1")
        ok += 1
    # 2. Все мутации пойманы ожидаемым кодом.
    missed = []
    for name, mutator, code in CASES:
        errs, _, _ = run_mutated(mutator)
        hit = any(f"[{code}]" in e for e in errs)
        if hit:
            ok += 1
            continue
        missed.append((name, code, errs))
    for name, code, errs in missed:
        print(f"НЕ ПОЙМАН: {name} (ждали {code}); получено: {errs[:3]}")
    print(f"Самопроверка валидатора: {ok}/{total} (ловушек {len(CASES)}, поймано {ok - (1 if not errors else 0)})")
    return 0 if ok == total else 1


if __name__ == "__main__":
    sys.exit(main())
