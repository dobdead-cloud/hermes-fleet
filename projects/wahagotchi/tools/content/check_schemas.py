#!/usr/bin/env python3
"""Этап 0: структурная самопроверка JSON-схем контента (stdlib, без внешних зависимостей).

Полная валидация контента по схемам и ссылочная целостность — этап 2 (tools/content/validate.py).
"""
import json
import pathlib
import sys

EXPECTED = {
    "orders.schema.json": "ордена/скины",
    "sectors.schema.json": "отсеки",
    "enemies.schema.json": "враги",
    "equipment.schema.json": "снаряжение",
    "events.schema.json": "события",
    "day_orders.schema.json": "приказы дня",
    "lines.schema.json": "реплики",
    "relics.schema.json": "реликвии",
    "achievements.schema.json": "ачивки",
    "bosses.schema.json": "боссы",
    "branches.schema.json": "ветки",
}
DRAFT = "https://json-schema.org/draft/2020-12/schema"


def main() -> int:
    root = pathlib.Path(__file__).resolve().parent / "schema"
    files = sorted(p.name for p in root.glob("*.schema.json"))
    errors: list[str] = []
    ids: set[str] = set()
    if set(files) != set(EXPECTED):
        errors.append(f"состав схем не совпадает: есть {files}, ждём {sorted(EXPECTED)}")
    for name in files:
        try:
            doc = json.loads((root / name).read_text(encoding="utf-8"))
        except Exception as exc:  # noqa: BLE001
            errors.append(f"{name}: не JSON — {exc}")
            continue
        if doc.get("$schema") != DRAFT:
            errors.append(f"{name}: $schema не {DRAFT}")
        if not doc.get("$id") or doc["$id"] in ids:
            errors.append(f"{name}: пустой или дублирующийся $id")
        ids.add(doc.get("$id", ""))
        if doc.get("type") != "array":
            errors.append(f"{name}: корень должен быть массивом сущностей")
        if not doc.get("title"):
            errors.append(f"{name}: нет title")
        if "$defs" not in doc:
            errors.append(f"{name}: нет $defs")
        print(f"OK  {name:28s} {EXPECTED.get(name, '?')}")
    if errors:
        print("\nОШИБКИ:")
        for e in errors:
            print(" -", e)
        return 1
    print(f"\nСхем: {len(files)} — структурная проверка пройдена (полная валидация — этап 2).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
