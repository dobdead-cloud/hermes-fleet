#!/usr/bin/env python3
"""T-0074: многопроходный стенд баланса (multi-seed, mean ± 95% CI).

Запуск:
  python3 tools/sim/balance_bench.py --seeds 5 --lives 1000 --horizon-days 30 \
      --scenarios attentive,offline72,active_only,active_only_mid,active_only_vet,heal_only
"""
from __future__ import annotations

import argparse
import json
import math
import os
import pathlib
import statistics
import sys
from concurrent.futures import ProcessPoolExecutor

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import simulate  # noqa: E402

METRICS = [
    "death_rate", "death_company_rate", "dreadnought_rate", "guard_rate",
    "mean_days_death", "mean_req_care", "mean_art_min", "mean_relics",
    "mean_level", "burial_events", "mean_dc_days", "mean_dc_sorties", "psy_shocks",
]
COUNT_DIAGS = [
    "dc_entry_sources", "dc_entry_ranks", "death_contexts", "dc_death_contexts",
    "death_by_rank", "death_level_buckets", "rage_roll_sources",
]


def run_one(task):
    seed, scenario, lives, horizon_days = task
    sim_lives = []
    for i in range(lives):
        life = simulate.Life(seed, i, scenario)
        life.run(horizon_days * 86400)
        sim_lives.append(life)
    return seed, scenario, simulate.summarize(sim_lives, horizon_days, seed, scenario)


def aggregate(seeds, summaries):
    n = len(summaries)
    out = {"per_seed": {}, "metrics": {}}
    for s in summaries:
        out["per_seed"][str(s["seed"])] = {
            k: s.get(k) for k in ["death_rate", "death_company_rate",
                                  "dreadnought_rate", "guard_rate", "mean_days_death"]
        }
    for k in METRICS:
        vals = [float(s.get(k, 0.0)) for s in summaries]
        mean = statistics.mean(vals) if vals else 0.0
        std = statistics.stdev(vals) if len(vals) > 1 else 0.0
        ci = 1.96 * std / math.sqrt(len(vals)) if len(vals) > 1 else 0.0
        out["metrics"][k] = {
            "mean": round(mean, 4), "std": round(std, 4),
            "ci95": round(ci, 4), "min": round(min(vals), 4) if vals else 0.0,
            "max": round(max(vals), 4) if vals else 0.0,
        }
    diag = {}
    for k in COUNT_DIAGS:
        acc = {}
        for s in summaries:
            for name, count in s.get(k, {}).items():
                acc[name] = acc.get(name, 0) + int(count)
        diag[k] = dict(sorted(acc.items()))
    out["aggregate"] = diag
    out["seeds"] = seeds
    return out


def main(argv=None) -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--seeds", type=int, default=5)
    ap.add_argument("--seed-base", type=int, default=20261217)
    ap.add_argument("--lives", type=int, default=1000)
    ap.add_argument("--horizon-days", type=int, default=30)
    ap.add_argument("--scenarios", type=str, default="attentive,offline72,active_only,active_only_mid,active_only_vet,heal_only")
    ap.add_argument("--workers", type=int, default=min(8, os.cpu_count() or 1))
    ap.add_argument("--json", type=str, default="")
    args = ap.parse_args(argv)
    scenarios = [x.strip() for x in args.scenarios.split(",") if x.strip()]
    for sc in scenarios:
        if sc not in simulate.SCENARIOS:
            print(f"unknown scenario: {sc}", file=sys.stderr)
            return 2
    seeds = [args.seed_base + i for i in range(args.seeds)]
    tasks = [(seed, sc, args.lives, args.horizon_days) for sc in scenarios for seed in seeds]
    by_scenario = {sc: [] for sc in scenarios}
    with ProcessPoolExecutor(max_workers=max(1, min(args.workers, len(tasks)))) as ex:
        for seed, scenario, summary in ex.map(run_one, tasks):
            by_scenario[scenario].append(summary)
    result = {
        "policy_version": simulate.POLICY_VERSION,
        "seed_base": args.seed_base,
        "seeds": seeds,
        "lives": args.lives,
        "horizon_days": args.horizon_days,
        "scenarios": {},
    }
    print(f"policy={simulate.POLICY_VERSION} seeds={seeds} lives={args.lives} horizon={args.horizon_days}d")
    for sc in scenarios:
        agg = aggregate(seeds, by_scenario[sc])
        result["scenarios"][sc] = agg
        m = agg["metrics"]
        print(f"{sc:18s} death={m['death_rate']['mean']:.3f}±{m['death_rate']['ci95']:.3f} "
              f"DC={m['death_company_rate']['mean']:.3f} Dread={m['dreadnought_rate']['mean']:.3f} "
              f"Guard={m['guard_rate']['mean']:.3f} days={m['mean_days_death']['mean']:.2f}; "
              f"DC_entry={agg['aggregate']['dc_entry_sources']}; deaths={agg['aggregate']['death_contexts']}")
    if args.json:
        out = pathlib.Path(args.json)
        out.parent.mkdir(parents=True, exist_ok=True)
        out.write_text(json.dumps(result, ensure_ascii=False, indent=2), encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
