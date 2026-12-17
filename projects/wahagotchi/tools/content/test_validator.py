#!/usr/bin/env python3
"""Самопроверка валидатора контента v3: эталон + заведомо битые копии."""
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
        data2, errors, warnings, counts = V.validate_all(tmp, HERE / "schema", stage=5)
        return errors, warnings, counts
    finally:
        shutil.rmtree(tmp, ignore_errors=True)


def find(doc, eid):
    for ent in doc:
        if isinstance(ent, dict) and ent.get("id") == eid:
            return ent
    raise KeyError(eid)


# --- мутации ---
def m_relic_tier_order(d): d["relics"][9]["tier"] = 2
def m_relic_tier_bad(d): d["relics"][0]["tier"] = 5
def m_relic_param_unknown(d): d["relics"][0]["params"]["bad_key"] = 1
def m_relic_extra_field(d): d["relics"][0]["secret"] = "x"
def m_relic_missing_effect(d): find(d["relics"], "token_10th_company").pop("effect")
def m_relic_dup_id(d): d["relics"].append(copy.deepcopy(d["relics"][0]))
def m_names_dup(d): d["names"][1] = d["names"][0]
def m_names_count(d): d["names"].pop()
def m_names_empty(d): d["names"][0] = ""
def m_ach_target_unknown(d): find(d["achievements"], "ach_patriarch_slayer")["trigger"]["target"] = "ghost"
def m_ach_target_missing(d): find(d["achievements"], "ach_patriarch_slayer")["trigger"].pop("target")
def m_ach_bad_trigger(d): find(d["achievements"], "ach_first_blood")["trigger"]["type"] = "boss_defeated"
def m_ach_dup_id(d): d["achievements"].append(copy.deepcopy(d["achievements"][0]))
def m_ach_count(d): d["achievements"].pop()
def m_enemy_bad_kind(d): find(d["enemies"], "patriarch")["kind"] = "boss"
def m_enemy_hp_bad(d): find(d["enemies"], "patriarch")["hp"] = 201
def m_enemy_dup_id(d): d["enemies"].append(copy.deepcopy(d["enemies"][0]))
def m_enemy_count(d): d["enemies"].pop()
def m_enemy_kinds_dup(d): find(d["enemies"], "genestealer_swarm")["kind"] = "single"
def m_day_extra_mod(d): find(d["day_orders"], "order_strict_review")["modifiers"]["bad"] = 1
def m_day_mod_range(d): find(d["day_orders"], "order_strict_review")["modifiers"]["xp_multiplier"] = 3.0
def m_day_count(d): d["day_orders"].pop()
def m_line_place_unknown(d): find(d["lines"], "place_reactor_1")["conditions"]["place_id"] = "ghost"
def m_line_enemy_unknown(d): find(d["lines"], "patriarch_war_1")["conditions"]["enemy_id"] = "ghost"
def m_line_rank_bad(d): find(d["lines"], "scout_1")["conditions"]["rank"] = 7
def m_line_old_category(d): find(d["lines"], "calm_1")["category"] = "event"
def m_line_too_long(d): find(d["lines"], "calm_1")["text"] = ["x" * 39]
def m_line_dup_id(d): d["lines"].append(copy.deepcopy(d["lines"][0]))
def m_rank_count(d): d["ranks"].pop()
def m_rank_bad_rank(d): find(d["ranks"], "scout")["rank"] = 2
def m_rank_bad_minute(d): find(d["ranks"], "scout")["active_minutes"] = [4]
def m_place_count(d): d["places"].pop()
def m_place_extra(d): d["places"][0]["hazard"] = "radiation"
def m_place_dup_id(d): d["places"].append(copy.deepcopy(d["places"][0]))

CASES = [
    ("тиры реликвий не 10×4 по порядку", m_relic_tier_order, "E_RELIC_TIER"),
    ("тир реликвии 5", m_relic_tier_bad, "E_SCHEMA"),
    ("неизвестный ключ параметра реликвии", m_relic_param_unknown, "E_SCHEMA"),
    ("лишнее поле реликвии", m_relic_extra_field, "E_SCHEMA"),
    ("реликвия без effect", m_relic_missing_effect, "E_SCHEMA"),
    ("дубль id реликвии", m_relic_dup_id, "E_DUP_ID"),
    ("дубль имени", m_names_dup, "E_SCHEMA"),
    ("имён 23", m_names_count, "E_SCHEMA"),
    ("пустое имя", m_names_empty, "E_SCHEMA"),
    ("ачивка: unknown target врага", m_ach_target_unknown, "E_REF"),
    ("ачивка: patriarch_killed без target", m_ach_target_missing, "E_ACH_TARGET"),
    ("ачивка: старый триггер boss_defeated", m_ach_bad_trigger, "E_SCHEMA"),
    ("дубль id ачивки", m_ach_dup_id, "E_DUP_ID"),
    ("ачивок 11", m_ach_count, "E_SCHEMA"),
    ("враг: плохой kind", m_enemy_bad_kind, "E_SCHEMA"),
    ("враг: hp 201", m_enemy_hp_bad, "E_SCHEMA"),
    ("дубль id врага", m_enemy_dup_id, "E_DUP_ID"),
    ("врагов 4", m_enemy_count, "E_SCHEMA"),
    ("типы врагов не уникальны", m_enemy_kinds_dup, "E_COUNT"),
    ("приказ: лишний модификатор", m_day_extra_mod, "E_SCHEMA"),
    ("приказ: xp_multiplier 3", m_day_mod_range, "E_SCHEMA"),
    ("приказов 9", m_day_count, "E_SCHEMA"),
    ("реплика: неизвестное место", m_line_place_unknown, "E_REF"),
    ("реплика: неизвестный враг", m_line_enemy_unknown, "E_REF"),
    ("реплика: rank 7", m_line_rank_bad, "E_SCHEMA"),
    ("реплика: удалённая категория event", m_line_old_category, "E_SCHEMA"),
    ("реплика длиннее 38", m_line_too_long, "E_SCHEMA"),
    ("дубль id реплики", m_line_dup_id, "E_DUP_ID"),
    ("рангов 6", m_rank_count, "E_SCHEMA"),
    ("ранг 0 на месте 2", m_rank_bad_rank, "E_COUNT"),
    ("ранг: актив 4 мин", m_rank_bad_minute, "E_SCHEMA"),
    ("мест 5", m_place_count, "E_SCHEMA"),
    ("место: лишнее поле hazard", m_place_extra, "E_SCHEMA"),
    ("дубль id места", m_place_dup_id, "E_DUP_ID"),
]


def main() -> int:
    _data, errors, warnings, counts = V.validate_all(HERE, HERE / "schema", stage=5)
    ok = 0
    total = len(CASES) + 1
    if errors:
        print("ЭТАЛОН НЕ ВАЛИДЕН:")
        for e in errors:
            print("  ", e)
    else:
        print(f"эталон: 0 ошибок ({len(warnings)} предупреждений) — плюс 1")
        ok += 1
    missed = []
    for name, mutator, code in CASES:
        errs, _, _ = run_mutated(mutator)
        if any(f"[{code}]" in e for e in errs):
            ok += 1
        else:
            missed.append((name, code, errs))
    for name, code, errs in missed:
        print(f"НЕ ПОЙМАН: {name} (ждали {code}); получено: {errs[:3]}")
    print(f"Самопроверка валидатора: {ok}/{total} (ловушек {len(CASES)}, поймано {ok - (1 if not errors else 0)})")
    return 0 if ok == total else 1


if __name__ == "__main__":
    sys.exit(main())
