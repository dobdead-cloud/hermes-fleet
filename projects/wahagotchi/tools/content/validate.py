#!/usr/bin/env python3
"""Валидатор контента «Вахагочи»: схемы этапа 0 + ссылочная целостность.

Запуск: python3 tools/content/validate.py [--stage 2|5] [--content DIR] [--quiet]
Коды ошибок: E_JSON, E_SCHEMA, E_DUP_ID, E_REF, E_REF_KIND, E_BOSS_SECTOR,
E_DUP_CHOICE, E_DUP_ORDER, E_ACH_TARGET, E_COUNT.
Только stdlib (jsonschema на ноутбуке нет).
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

TYPES = [
    "orders", "sectors", "enemies", "equipment", "events", "day_orders",
    "lines", "relics", "achievements", "bosses", "branches",
]
V1_COUNTS = {
    "sectors": 6, "equipment": 3, "day_orders": 10, "achievements": 20,
    "bosses": 2, "events_regular": 20, "urgent": 8,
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


def check_refs(data, ids, kinds, errors, warnings):
    def need(src, field, value, target_type, message=None):
        if value not in ids[target_type]:
            errors.append(f"[E_REF] {src}: поле {field} ссылается на неизвестный "
                          f"{target_type} {value!r}" + (f" ({message})" if message else ""))

    # orders
    orders = data.get("orders", [])
    base_orders = [o for o in orders if o.get("kind") == "order"]
    if len(base_orders) != 1:
        errors.append(f"[E_COUNT] orders: должен быть ровно 1 орден (kind=order), сейчас {len(base_orders)}")
    for o in orders:
        src = f"orders.{o.get('id')}"
        if o.get("kind") == "skin":
            base = o.get("base_order_id")
            need(src, "base_order_id", base, "orders")
            base_kinds = [x for x in orders if x.get("id") == base]
            if base_kinds and base_kinds[0].get("kind") != "order":
                errors.append(f"[E_REF_KIND] {src}: base_order_id={base!r} не является орденом (kind!=order)")
            if base == o.get("id"):
                errors.append(f"[E_REF_KIND] {src}: base_order_id ссылается сам на себя")
            for lid in o.get("line_ids", []):
                need(src, "line_ids", lid, "lines")
        else:
            if o.get("id") in {x.get("id") for x in base_orders} and o.get("kind") == "order":
                pass

    # sectors
    for s in data.get("sectors", []):
        src = f"sectors.{s.get('id')}"
        for eid in s.get("enemy_ids", []):
            need(src, "enemy_ids", eid, "enemies")
        boss = s.get("boss_id")
        if boss is not None:
            need(src, "boss_id", boss, "bosses")
            b = next((x for x in data.get("bosses", []) if x.get("id") == boss), None)
            if b is not None and b.get("sector_id") != s.get("id"):
                errors.append(f"[E_BOSS_SECTOR] {src}: boss_id={boss!r} числится за отсеком "
                              f"{b.get('sector_id')!r}; взаимная ссылка не сходится")
        for kind in s.get("loot_kinds", []):
            if kind not in kinds["relics"]:
                warnings.append(f"[W_LOOT_KIND] {src}: loot_kinds={kind!r}, а реликвий такого вида нет")
    sector_orders = [s.get("order") for s in data.get("sectors", [])]
    if len(sector_orders) != len(set(sector_orders)):
        errors.append(f"[E_DUP_ORDER] sectors: номера order повторяются: {sector_orders}")
    elif sector_orders and sorted(sector_orders) != list(range(1, len(sector_orders) + 1)):
        warnings.append(f"[W_ORDER] sectors: order не 1..N: {sector_orders}")

    # bosses
    for b in data.get("bosses", []):
        src = f"bosses.{b.get('id')}"
        need(src, "sector_id", b.get("sector_id"), "sectors")
        need(src, "enemy_id", b.get("enemy_id"), "enemies")
        reward = b.get("reward", {})
        if "relic_id" in reward:
            need(src, "reward.relic_id", reward["relic_id"], "relics")

    # events
    for e in data.get("events", []):
        src = f"events.{e.get('id')}"
        cond = e.get("conditions", {})
        if "sector_id" in cond:
            need(src, "conditions.sector_id", cond["sector_id"], "sectors")
        choice_ids = [c.get("id") for c in e.get("choices", [])]
        if len(choice_ids) != len(set(choice_ids)):
            errors.append(f"[E_DUP_CHOICE] {src}: id вариантов повторяются: {choice_ids}")
        for c in e.get("choices", []):
            for eff in c.get("effects", []):
                if eff.get("op") == "relic_grant":
                    need(f"{src}.choices.{c.get('id')}", "relic_grant.relic_id",
                         eff.get("relic_id"), "relics")

    # lines
    for ln in data.get("lines", []):
        src = f"lines.{ln.get('id')}"
        cond = ln.get("conditions", {})
        if "sector_id" in cond:
            need(src, "conditions.sector_id", cond["sector_id"], "sectors")
        if "boss_id" in cond:
            need(src, "conditions.boss_id", cond["boss_id"], "bosses")

    # relics
    for r in data.get("relics", []):
        src = f"relics.{r.get('id')}"
        if "sector_id" in r:
            need(src, "sector_id", r["sector_id"], "sectors")

    # achievements
    for a in data.get("achievements", []):
        src = f"achievements.{a.get('id')}"
        cond = a.get("condition", {})
        ctype = cond.get("type")
        if ctype in ("sector_clear", "boss_defeated"):
            target = cond.get("target")
            if target is None:
                errors.append(f"[E_ACH_TARGET] {src}: для условия {ctype} нужен target")
            else:
                need(src, "condition.target", target,
                     "sectors" if ctype == "sector_clear" else "bosses")

    # branches
    for br in data.get("branches", []):
        src = f"branches.{br.get('id')}"
        for ex in br.get("exclusive_with", []):
            need(src, "exclusive_with", ex, "branches")
            if ex == br.get("id"):
                errors.append(f"[E_REF_KIND] {src}: exclusive_with ссылается сам на себя")

    # equipment / day_orders / enemies — ссылок между типами нет.

    # предупреждения об неиспользуемых сущностях (критерий этапа 5)
    used_enemies = set()
    for s in data.get("sectors", []):
        used_enemies.update(s.get("enemy_ids", []))
    for b in data.get("bosses", []):
        if b.get("enemy_id"):
            used_enemies.add(b["enemy_id"])
    for e in sorted(ids["enemies"] - used_enemies):
        warnings.append(f"[W_UNUSED] enemies: {e!r} не входит ни в один отсек/босса")


def counters(data, errors, warnings, stage):
    def count(name):
        return len(data.get(name, []))

    ev = data.get("events", [])
    regular = [e for e in ev if e.get("category") != "urgent"]
    urgent = [e for e in ev if e.get("category") == "urgent"]
    c = {
        "orders": count("orders"),
        "sectors": count("sectors"),
        "enemies": count("enemies"),
        "equipment": count("equipment"),
        "events": len(regular),
        "urgent": len(urgent),
        "day_orders": count("day_orders"),
        "lines": count("lines"),
        "relics": count("relics"),
        "achievements": count("achievements"),
        "bosses": count("bosses"),
        "branches": count("branches"),
    }
    for key, want in V1_COUNTS.items():
        if key == "events_regular":
            if not (20 <= c["events"] <= 25):
                errors.append(f"[E_COUNT] событий (без urgent) {c['events']}, нужно 20–25")
        elif c[key] != want:
            errors.append(f"[E_COUNT] {key}: {c[key]}, по объёму v1 нужно {want}")
    if stage >= 5 and c["lines"] < 300:
        errors.append(f"[E_COUNT] lines: {c['lines']} < 300 (критерий этапа 5)")
    elif c["lines"] < 300:
        warnings.append(f"[W_COUNTER] lines: {c['lines']} < 300 — наполнение до ≥300 в этапе 5")
    return c


def validate_all(content_dir=None, schema_dir=None, stage=2):
    content_dir = pathlib.Path(content_dir) if content_dir else HERE
    schema_dir = pathlib.Path(schema_dir) if schema_dir else content_dir / "schema"
    data, errors = load_content(content_dir, schema_dir)
    ids = index_ids(data, errors)
    kinds = {
        "relics": {r.get("kind") for r in data.get("relics", []) if isinstance(r, dict)},
    }
    warnings: list[str] = []
    check_refs(data, ids, kinds, errors, warnings)
    counts = counters(data, errors, warnings, stage)
    return data, errors, warnings, counts


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Валидатор контента «Вахагочи»")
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
    print(f"OK: контент валиден (этап {args.stage}), ошибок 0, предупреждений {len(warnings)}.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
