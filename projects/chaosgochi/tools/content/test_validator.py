#!/usr/bin/env python3
"""Тесты валидатора Chaosgochi v1: валидный контент + мутации (stdlib).

Запуск: python tools/content/test_validator.py
"""
from __future__ import annotations

import json
import pathlib
import shutil
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import validate as V  # noqa: E402

SCHEMA = HERE / "schema"


def copy_content(dst: pathlib.Path) -> pathlib.Path:
    c = dst / "content"
    c.mkdir(parents=True)
    for name in V.TYPES:
        shutil.copyfile(HERE / f"{name}.json", c / f"{name}.json")
    return c


def mutate(path: pathlib.Path, fn):
    doc = json.loads(path.read_text(encoding="utf-8"))
    fn(doc)
    path.write_text(json.dumps(doc, ensure_ascii=False), encoding="utf-8")


def run(content: pathlib.Path):
    return V.validate_dir(content, SCHEMA, quiet=True)


def has(errors, code: str) -> bool:
    return any(e.startswith(f"[{code}]") for e in errors)


def main() -> int:
    cases = []

    def case(name, mutate_fn, code):
        cases.append((name, mutate_fn, code))

    def dup_rank(d):
        d[1]["id"] = d[0]["id"]
    case("dup-id", ("ranks", dup_rank), "E_DUP_ID")

    def bad_drop(d):
        d[0]["drop_pct"][0] += 1
    case("drop-sum", ("games", bad_drop), "E_SUM")

    def swap_games(d):
        d[0], d[1] = d[1], d[0]
    case("game-order", ("games", swap_games), "E_ORDER")

    def drop_delta(d):
        del d["hidden"]["deltas"]["ritual_win"]
    case("hidden-key", ("rules", drop_delta), "E_RULES")

    def bad_text_id(d):
        d[0]["id"] = "bad_lower"
    case("text-id", ("texts", bad_text_id), "E_SCHEMA")

    def extra_rule(d):
        d[0]["rules"]["lasers"] = 3
    case("extra-rule", ("games", extra_rule), "E_RULES")

    def bad_rank_xp(d):
        d[2]["xp"] = 100
    case("rank-xp", ("ranks", bad_rank_xp), "E_RULES")

    def bad_lanes(d):
        d[1]["rules"]["lanes"] = 4
    case("lanes", ("games", bad_lanes), "E_RULES")

    def bad_path_params(d):
        d[0]["params"] = {"need_wins": 1, "bonus_magic": 2}
    case("path-params", ("paths", bad_path_params), "E_RULES")

    failed = 0
    with tempfile.TemporaryDirectory() as td:
        base = pathlib.Path(td) / "base"
        content = copy_content(base)
        _, errors = run(content)
        if errors:
            print("FAIL baseline:", errors[:3])
            failed += 1
        else:
            print("ok baseline: 0 ошибок")
        for i, (name, (fname, fn), code) in enumerate(cases):
            d = pathlib.Path(td) / f"c{i}"
            c = copy_content(d)
            mutate(c / f"{fname}.json", fn)
            _, errors = run(c)
            if has(errors, code):
                print(f"ok {name}: {code}")
            else:
                print(f"FAIL {name}: нет {code}; errors={errors[:3]}")
                failed += 1
    total = 1 + len(cases)
    print(f"{total - failed}/{total} PASS")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
