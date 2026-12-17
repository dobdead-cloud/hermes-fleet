#!/usr/bin/env python3
"""Валидатор контента «Вахагочи» v3: схемы + ссылочная целостность.

Запуск: python3 tools/content/validate.py [--stage 2|5] [--content DIR] [--quiet]
Коды: E_JSON, E_SCHEMA, E_DUP_ID, E_REF, E_ACH_TARGET, E_RELIC_TIER, E_COUNT.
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

import wahschema  # noqa: E402

TYPES = ["names", "ranks", "places", "enemies", "relics", "achievements", "day_orders", "lines"]
V3_COUNTS = {
    "names": 24, "ranks": 7, "places": 6, "enemies": 5, "relics": 40,
    "achievements": 12, "day_orders": 10,
}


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
    data: dict[str, list] = {}
    for name in TYPES:
        doc = load_json(content_dir / f"{name}.json", errors)
        schema = load_json(schema_dir / f"{name}.schema.json", errors)
        if doc is not None and not isinstance(doc, list):
            errors.append(f"[E_SCHEMA] {name}.json: корень должен быть массивом")
            doc = None
        if doc is not None and schema is not None:
            local: list[str] = []
            wahschema.validate(doc, schema, schema, name, local)
            errors.extend(f"[E_SCHEMA] {err}" for err in local)
        data[name] = doc if doc is not None else []
    return data, errors


def index_ids(data, errors):
    ids: dict[str, set[str]] = {}
    for name in TYPES:
        seen: set[str] = set()
        for i, ent in enumerate(data.get(name, [])):
            if not isinstance(ent, dict):
                continue
            eid = ent.get("id")
            if not isinstance(eid, str):
                continue
            if eid in seen:
                errors.append(f"[E_DUP_ID] {name}: id {eid!r} повторяется (элемент {i})")
            seen.add(eid)
        ids[name] = seen
    return ids


def check_refs(data, ids, errors, warnings):
    def need(src, field, value, target_type):
        if value not in ids[target_type]:
            errors.append(f"[E_REF] {src}: поле {field} ссылается на неизвестный {target_type} {value!r}")

    relics = data.get("relics", [])
    tiers = [r.get("tier") for r in relics if isinstance(r, dict)]
    expected = [1] * 10 + [2] * 10 + [3] * 10 + [4] * 10
    if tiers != expected:
        errors.append(f"[E_RELIC_TIER] relics: тиры должны идти 10×I, 10×II, 10×III, 10×IV; сейчас {tiers}")

    ranks = data.get("ranks", [])
    if [r.get("rank") for r in ranks if isinstance(r, dict)] != list(range(7)):
        errors.append("[E_COUNT] ranks: rank должны идти 0..6 по порядку")

    places = data.get("places", [])
    if len(places) != 6:
        warnings.append(f"[W_COUNT] places: {len(places)} != 6")

    enemies = data.get("enemies", [])
    kinds = [e.get("kind") for e in enemies if isinstance(e, dict)]
    if len(set(kinds)) != len(kinds) or set(kinds) != {"single", "swarm", "jumper", "shooter", "patriarch"}:
        errors.append(f"[E_COUNT] enemies: нужны 5 типов single/swarm/jumper/shooter/patriarch по одному, сейчас {kinds}")

    for a in data.get("achievements", []):
        src = f"achievements.{a.get('id')}"
        trig = a.get("trigger", {})
        if trig.get("type") == "patriarch_killed":
            target = trig.get("target")
            if target is None:
                errors.append(f"[E_ACH_TARGET] {src}: для patriarch_killed нужен target")
            else:
                need(src, "trigger.target", target, "enemies")

    for ln in data.get("lines", []):
        src = f"lines.{ln.get('id')}"
        cond = ln.get("conditions", {})
        if "place_id" in cond:
            need(src, "conditions.place_id", cond["place_id"], "places")
        if "enemy_id" in cond:
            need(src, "conditions.enemy_id", cond["enemy_id"], "enemies")


def counters(data, errors, warnings, stage):
    c = {name: len(data.get(name, [])) for name in TYPES}
    for key, want in V3_COUNTS.items():
        if c[key] != want:
            errors.append(f"[E_COUNT] {key}: {c[key]}, нужно {want}")
    if c["lines"] < 300:
        if stage >= 5:
            errors.append(f"[E_COUNT] lines: {c['lines']} < 300")
        else:
            warnings.append(f"[W_COUNTER] lines: {c['lines']} < 300")
    return c


def validate_all(content_dir=None, schema_dir=None, stage=2):
    content_dir = pathlib.Path(content_dir) if content_dir else HERE
    schema_dir = pathlib.Path(schema_dir) if schema_dir else content_dir / "schema"
    data, errors = load_content(content_dir, schema_dir)
    ids = index_ids(data, errors)
    warnings: list[str] = []
    check_refs(data, ids, errors, warnings)
    counts = counters(data, errors, warnings, stage)
    return data, errors, warnings, counts


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Валидатор контента «Вахагочи» v3")
    ap.add_argument("--stage", type=int, default=2, choices=(2, 5))
    ap.add_argument("--content", default=None)
    ap.add_argument("--quiet", action="store_true")
    args = ap.parse_args(argv)
    data, errors, warnings, counts = validate_all(args.content, None, args.stage)
    if not args.quiet:
        print("Счётчики:", ", ".join(f"{k}={v}" for k, v in counts.items()))
    for w in warnings:
        print("ПРЕДУПРЕЖДЕНИЕ:", w)
    if errors:
        print(f"\nОШИБКИ ({len(errors)}):")
        for e in errors:
            print(" -", e)
        return 1
    print(f"OK: контент v3 валиден (этап {args.stage}), ошибок 0, предупреждений {len(warnings)}.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
