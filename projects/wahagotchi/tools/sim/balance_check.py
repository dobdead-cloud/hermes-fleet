#!/usr/bin/env python3
"""T-0074: приёмка баланса по целям владельца. Возвращает 1, если есть FAIL.

Поддерживает JSON balance_bench.py (метрики mean/ci95) и одиночный JSON simulate.py.
Цели:
  attentive: смерть 12–15%, Гвардия >=20%
  offline72: смерть < 35%
  active_only: смерть < 45%
  patrols_only: смерть <= 1%
"""
from __future__ import annotations

import argparse
import json
import pathlib
import sys

TARGETS = [
    ("attentive", "death_rate", 0.12, 0.15),
    ("attentive", "guard_rate", 0.20, 1.0),
    ("offline72", "death_rate", 0.0, 0.35),     # верхняя граница строгая <
    ("active_only", "death_rate", 0.0, 0.45),   # строгая <
    ("patrols_only", "death_rate", 0.0, 0.01),
]
STRICT_UPPER = {("offline72", "death_rate"), ("active_only", "death_rate")}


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
