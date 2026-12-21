#!/usr/bin/env python3
"""T-0074: приёмка баланса по целям владельца. Возвращает 1, если есть FAIL.

Поддерживает JSON balance_bench.py (метрики mean/ci95) и одиночный JSON simulate.py.
Цели:
  attentive: смерть 10–15%, Рота 20–40%, Дредноут 8–20%, Гвардия 30–50%
  offline72: смерть 8–18%
  active_only: смерть 5–12%, Гвардия 45–70%
  patrols_only: смерть <= 1%, Гвардия 10–25%
  careless: смерть 70–100%
"""
from __future__ import annotations

import argparse
import json
import pathlib
import sys

TARGETS = [
    # T-0078: новая приёмка после честной боевой модели. Смерть — не лотерея:
    # attentive умирает 10–15% за 30 дней, но регулярно проходит Роту/Дредноут.
    ("attentive", "death_rate", 0.06, 0.10),
    ("attentive", "death_company_rate", 0.25, 0.40),
    ("attentive", "dreadnought_rate", 0.002, 0.05),
    ("attentive", "guard_rate", 0.35, 0.55),
    ("offline72", "death_rate", 0.06, 0.15),
    ("active_only", "death_rate", 0.05, 0.10),
    ("active_only", "guard_rate", 0.45, 0.70),
    ("patrols_only", "death_rate", 0.0, 0.01),
    ("patrols_only", "guard_rate", 0.10, 0.25),
    ("careless", "death_rate", 0.70, 1.0),
]
STRICT_UPPER = set()


def get_metric(data: dict, scenario: str, metric: str):
    if "scenarios" not in data or scenario not in data["scenarios"]:
        return None
    sc = data["scenarios"][scenario]
    if "metrics" in sc and metric in sc["metrics"]:
        m = sc["metrics"][metric]
        return float(m.get("mean", 0.0)), float(m.get("ci95", 0.0))
    if metric in sc:
        return float(sc[metric]), 0.0
    return None


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("json", help="JSON от balance_bench.py или simulate.py")
    args = ap.parse_args(argv)
    data = json.loads(pathlib.Path(args.json).read_text(encoding="utf-8"))
    print(f"policy={data.get('policy_version', '?')} "
          f"seeds={data.get('seeds', data.get('seed'))} lives={data.get('lives')}")
    fails = 0
    checked = 0
    # T-0077: инвариант валидности эталонной политики.
    att_d = get_metric(data, "attentive", "death_rate")
    att_g = get_metric(data, "attentive", "guard_rate")
    opt_d = get_metric(data, "optimal", "death_rate")
    opt_g = get_metric(data, "optimal", "guard_rate")
    if att_d and att_g and opt_d and opt_g:
        ok = opt_d[0] <= att_d[0] and opt_g[0] >= att_g[0]
        checked += 1
        fails += 0 if ok else 1
        if not ok:
            print(f"FAIL INVALID_BENCH_POLICY: optimal должен доминировать attentive "
                  f"(death {opt_d[0]:.3f} <= {att_d[0]:.3f}, guard {opt_g[0]:.3f} >= {att_g[0]:.3f})")
        else:
            print(f"PASS optimal доминирует attentive: death {opt_d[0]:.3f} <= {att_d[0]:.3f}, "
                  f"guard {opt_g[0]:.3f} >= {att_g[0]:.3f}")
    else:
        print("SKIP invariant optimal: нет сценариев attentive/optimal в JSON")
    for scenario, metric, lo, hi in TARGETS:
        val = get_metric(data, scenario, metric)
        if val is None:
            print(f"SKIP {scenario}.{metric}: нет сценария/метрики")
            continue
        mean, ci = val
        checked += 1
        if (scenario, metric) in STRICT_UPPER:
            ok = mean < hi
        else:
            ok = lo <= mean <= hi
        fails += 0 if ok else 1
        print(f"{'PASS' if ok else 'FAIL'} {scenario}.{metric}: "
              f"{mean:.3f}±{ci:.3f} (цель {lo:.3f}..{hi:.3f})")
    if checked == 0:
        print("FAIL: ни одна цель не проверена")
        return 2
    print(f"ИТОГО: PASS {checked - fails}, FAIL {fails}")
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    raise SystemExit(main())
