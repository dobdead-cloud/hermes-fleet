#!/usr/bin/env python3
"""Валидатор контента Chaosgochi v1: JSON Schema + смысловые инварианты.

Запуск: python tools/content/validate.py [--content DIR] [--quiet]
Коды ошибок: E_JSON, E_SCHEMA, E_DUP_ID, E_COUNT, E_ORDER, E_SUM, E_RULES, E_REF.
Только stdlib.
"""
from __future__ import annotations

import argparse
import json
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import cgischema  # noqa: E402

ARRAY_TYPES = ["ranks", "items", "games", "paths", "texts"]
OBJECT_TYPES = ["rules"]
TYPES = ARRAY_TYPES + OBJECT_TYPES

EXPECTED_RANK_IDS = [
    "renegade", "legionary", "raptor", "havoc", "juggernaut",
    "chosen", "champion", "lord", "ascended",
]
EXPECTED_ITEM_IDS = ["energy", "soul", "essence", "heart", "crystal", "relic"]
EXPECTED_GAME_IDS = ["duel", "invasion", "ritual", "forge", "arena", "control"]
EXPECTED_PATH_IDS = ["blood", "plague", "abyss", "pride", "undivided"]

GAME_RULE_KEYS = {
    "duel": {"attacks", "required_parries", "round_ms", "guard_ms",
             "parry_from_ms", "parry_until_ms", "counter_ms"},
    "invasion": {"targets", "required_hits", "interval_ms", "lanes", "breaches",
                 "prep_ms", "land_ms"},
    "ritual": {"chain_lengths", "show_ms", "response_ms", "allowed_errors"},
    "forge": {"attempts", "required_hits", "scale_max", "zone_width", "speed", "pause_ms"},
    "arena": {"waves", "exchanges_per_wave", "exchange_ms", "inactive_ms",
              "response_from_ms", "response_to_ms", "parry_permille",
              "combo_min_ms", "combo_max_ms", "answer_deadline_ms",
              "finisher_deadline_ms", "combo_shield", "parry_combo_shield",
              "shield_max", "required_answers"},
    "control": {"inside_ms", "radius_px", "field_x", "impulse_interval_ms", "impulse",
                "vmax", "accel", "brake"},
}

PATH_PARAM_KEYS = {
    "blood": {"need_wins", "bonus_rage"},
    "plague": {"need_healed", "heart_hp"},
    "abyss": {"need_wins", "bonus_favor"},
    "pride": {"need_perfect", "bonus_xp"},
    "undivided": {"need_wins_each", "bonus_will"},
}

HIDDEN_EVENT_IDS = [
    "ritual_win", "boss_win", "control_win", "emergency_loss",
    "perfect_duel", "use_essence", "use_soul", "hour_chaos_ge_90",
]
HIDDEN_ORDER = ["favor", "corruption", "glory", "essence"]


def load_json(path: pathlib.Path, errors: list[str]):
    try:
        return json.loads(path.read_text(encoding="utf-8"))
    except FileNotFoundError:
        errors.append(f"[E_JSON] {path.name}: файл не найден")
    except Exception as exc:  # noqa: BLE001
        errors.append(f"[E_JSON] {path.name}: {exc}")
    return None


def load_content(content_dir: pathlib.Path, schema_dir: pathlib.Path):
    errors: list[str] = []
    data: dict = {}
    for name in TYPES:
        doc = load_json(content_dir / f"{name}.json", errors)
        schema = load_json(schema_dir / f"{name}.schema.json", errors)
        want_list = name in ARRAY_TYPES
        if doc is not None and want_list and not isinstance(doc, list):
            errors.append(f"[E_SCHEMA] {name}.json: корень должен быть массивом")
            doc = None
        if doc is not None and (not want_list) and not isinstance(doc, dict):
            errors.append(f"[E_SCHEMA] {name}.json: корень должен быть объектом")
            doc = None
        if doc is not None and schema is not None:
            local: list[str] = []
            cgischema.validate(doc, schema, schema, name, local)
            errors.extend(f"[E_SCHEMA] {err}" for err in local)
        data[name] = doc if doc is not None else ([] if want_list else {})
    return data, errors


def check_counts(data, errors):
    if len(data["ranks"]) != 9:
        errors.append(f"[E_COUNT] ranks: {len(data['ranks'])}, ожидается 9")
    if len(data["items"]) != 6:
        errors.append(f"[E_COUNT] items: {len(data['items'])}, ожидается 6")
    if len(data["games"]) != 6:
        errors.append(f"[E_COUNT] games: {len(data['games'])}, ожидается 6")
    if len(data["paths"]) != 5:
        errors.append(f"[E_COUNT] paths: {len(data['paths'])}, ожидается 5")
    if len(data["texts"]) < 30:
        errors.append(f"[E_COUNT] texts: {len(data['texts'])}, нужно не менее 30")


def check_ids_and_order(data, errors):
    for name in ARRAY_TYPES:
        seen: set[str] = set()
        for i, ent in enumerate(data[name]):
            if not isinstance(ent, dict):
                continue
            eid = ent.get("id")
            if eid in seen:
                errors.append(f"[E_DUP_ID] {name}: id {eid!r} повторяется (элемент {i})")
            seen.add(eid)
    for name, expected in (("ranks", EXPECTED_RANK_IDS), ("items", EXPECTED_ITEM_IDS),
                           ("games", EXPECTED_GAME_IDS), ("paths", EXPECTED_PATH_IDS)):
        got = [e.get("id") for e in data[name] if isinstance(e, dict)]
        if got != expected:
            errors.append(f"[E_ORDER] {name}: порядок id {got} != {expected}")


def check_ranks(data, errors):
    ranks = data["ranks"]
    if len(ranks) != 9:
        return
    prev = -1
    for i, r in enumerate(ranks[:8]):
        if r.get("visible") is not True:
            errors.append(f"[E_RULES] ranks[{i}] {r.get('id')}: visible должен быть true")
        xp = r.get("xp")
        if not isinstance(xp, int):
            errors.append(f"[E_RULES] ranks[{i}] {r.get('id')}: xp должен быть целым")
            continue
        if (i == 0 and xp != 0) or xp <= prev:
            errors.append(f"[E_RULES] ranks[{i}] {r.get('id')}: xp {xp} не по возрастанию")
        prev = xp
    last = ranks[8]
    if last.get("visible") is not False or last.get("xp") is not None:
        errors.append("[E_RULES] ranks[8] ascended: visible=false и xp=null")


def check_games(data, errors):
    games = data["games"]
    for i, g in enumerate(games):
        if not isinstance(g, dict):
            continue
        gid = g.get("id")
        drop = g.get("drop_pct") or []
        if sum(drop) != 100:
            errors.append(f"[E_SUM] games[{i}] {gid}: сумма drop_pct = {sum(drop)}, нужна 100")
        if g.get("min_rank") == 0:
            errors.append(f"[E_RULES] games[{i}] {gid}: min_rank 1..8")
        rules = g.get("rules") or {}
        want = GAME_RULE_KEYS.get(gid, set())
        if set(rules) != want:
            errors.append(f"[E_RULES] games[{i}] {gid}: ключи rules {sorted(rules)} != {sorted(want)}")
        # локальные инварианты чисел
        if gid == "duel":
            if not (rules.get("parry_from_ms", 0) < rules.get("parry_until_ms", 0)):
                errors.append("[E_RULES] duel: parry_from_ms < parry_until_ms")
            if rules.get("required_parries", 0) > rules.get("attacks", 0):
                errors.append("[E_RULES] duel: required_parries <= attacks")
        if gid == "invasion":
            if rules.get("required_hits", 0) > rules.get("targets", 0):
                errors.append("[E_RULES] invasion: required_hits <= targets")
            if rules.get("lanes") != 3:
                errors.append("[E_RULES] invasion: lanes == 3 (три кнопки)")
        if gid == "ritual":
            if rules.get("chain_lengths") != sorted(rules.get("chain_lengths") or []):
                errors.append("[E_RULES] ritual: chain_lengths по возрастанию")
        if gid == "forge":
            if rules.get("zone_width", 0) >= rules.get("scale_max", 0):
                errors.append("[E_RULES] forge: zone_width < scale_max")
        if gid == "arena":
            req = rules.get("required_answers") or []
            waves = rules.get("waves", 0)
            if len(req) != waves or any(v > rules.get("exchanges_per_wave", 0) for v in req):
                errors.append("[E_RULES] arena: required_answers длины waves и <= exchanges_per_wave")
            rf = rules.get("response_from_ms") or []
            rt = rules.get("response_to_ms") or []
            ex = rules.get("exchange_ms", 0)
            inact = rules.get("inactive_ms", 0)
            if len(rf) != waves or len(rt) != waves:
                errors.append("[E_RULES] arena: response_from_ms/response_to_ms длины waves")
            else:
                for w in range(waves):
                    if not (inact < rf[w] < rt[w] <= ex):
                        errors.append(f"[E_RULES] arena: окно волны {w+1} вне (inactive, exchange]")
            if not (0 < rules.get("parry_permille", 0) <= 1000):
                errors.append("[E_RULES] arena: parry_permille в 1..1000")
            if not (0 <= rules.get("combo_min_ms", 0) <= rules.get("combo_max_ms", 0)):
                errors.append("[E_RULES] arena: combo_min_ms <= combo_max_ms")
            if rules.get("answer_deadline_ms", 0) > ex or rules.get("finisher_deadline_ms", 0) > ex:
                errors.append("[E_RULES] arena: дедлайны связки <= exchange_ms")
            if rules.get("finisher_deadline_ms", 0) < rules.get("answer_deadline_ms", 0):
                errors.append("[E_RULES] arena: финишёр не раньше Ответа")
            if rules.get("parry_combo_shield", 0) < rules.get("combo_shield", 0):
                errors.append("[E_RULES] arena: парирование даёт не меньше обычной связки")
            if rules.get("shield_max", 0) > 100:
                errors.append("[E_RULES] arena: shield_max <= 100")
        if gid == "control":
            if rules.get("inside_ms", 0) >= g.get("seconds", 0) * 1000:
                errors.append("[E_RULES] control: inside_ms < seconds*1000")
            if rules.get("impulse", 0) > rules.get("vmax", 0):
                errors.append("[E_RULES] control: impulse <= vmax")


def check_paths(data, errors):
    for i, p in enumerate(data["paths"]):
        if not isinstance(p, dict):
            continue
        pid = p.get("id")
        keys = set((p.get("params") or {}).keys())
        if keys != PATH_PARAM_KEYS.get(pid, set()):
            errors.append(f"[E_RULES] paths[{i}] {pid}: params {sorted(keys)} != {sorted(PATH_PARAM_KEYS.get(pid, set()))}")


def check_rules(data, errors):
    r = data["rules"]
    if not isinstance(r, dict) or not r:
        return
    hidden = r.get("hidden") or {}
    if hidden.get("order") != HIDDEN_ORDER:
        errors.append(f"[E_RULES] hidden.order: {hidden.get('order')} != {HIDDEN_ORDER}")
    deltas = hidden.get("deltas") or {}
    if set(deltas) != set(HIDDEN_EVENT_IDS):
        errors.append(f"[E_RULES] hidden.deltas: ключи {sorted(deltas)} != {sorted(HIDDEN_EVENT_IDS)}")
    for k, v in deltas.items():
        if not isinstance(v, list) or len(v) != 4:
            errors.append(f"[E_RULES] hidden.deltas[{k}]: нужно 4 числа")
    sh = r.get("sleep_hours") or []
    if len(sh) == 2 and sh[0] >= sh[1]:
        errors.append("[E_RULES] sleep_hours: from < to")
    hourly = r.get("hourly") or {}
    wr = hourly.get("will_range") or []
    if len(wr) == 2 and wr[0] >= wr[1]:
        errors.append("[E_RULES] hourly.will_range: from < to")
    asc = r.get("ascension") or {}
    if asc.get("chaos_min", 100) > asc.get("chaos_max", 0):
        errors.append("[E_RULES] ascension: chaos_min <= chaos_max")
    rit = asc.get("ritual") or {}
    if rit.get("success_roll_max", 0) >= rit.get("roll_max", 0):
        errors.append("[E_RULES] ascension.ritual: success_roll_max < roll_max")
    floors = r.get("relic_floor_at_boss") or {}
    if set(floors) != {"10", "20", "30"}:
        errors.append(f"[E_RULES] relic_floor_at_boss: ключи {sorted(floors)} != ['10','20','30']")
    else:
        vals = [floors["10"], floors["20"], floors["30"]]
        if not (vals == sorted(vals) and len(set(vals)) == 3):
            errors.append("[E_RULES] relic_floor_at_boss: значения возрастают и уникальны")


def validate_dir(content_dir: pathlib.Path, schema_dir: pathlib.Path, quiet: bool = False):
    data, errors = load_content(content_dir, schema_dir)
    check_counts(data, errors)
    check_ids_and_order(data, errors)
    check_ranks(data, errors)
    check_games(data, errors)
    check_paths(data, errors)
    check_rules(data, errors)
    if not quiet:
        for err in errors:
            print(err)
        if not errors:
            print("validate OK: ranks 9, items 6, games 6, paths 5, "
                  f"hidden {len(data['rules'].get('hidden', {}).get('deltas', {}))}, "
                  f"texts {len(data['texts'])}")
    return data, errors


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Валидатор контента Chaosgochi v1")
    ap.add_argument("--content", default=str(HERE))
    ap.add_argument("--schema", default=str(HERE / "schema"))
    ap.add_argument("--quiet", action="store_true")
    ap.add_argument("--stage", type=int, default=None,
                    help="совместимость с привычкой вызова; значение игнорируется")
    args = ap.parse_args(argv)
    _, errors = validate_dir(pathlib.Path(args.content), pathlib.Path(args.schema), args.quiet)
    if errors and args.quiet:
        print(f"validate FAIL: {len(errors)} ошибок")
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
