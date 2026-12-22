#!/usr/bin/env python3
"""Таблицы отчёта T-0093 из JSON campaign_probe.

  python3 tools/sim/campaign_report.py reports/T-0093.json [--tables]
  python3 tools/sim/campaign_report.py reports/T-0093.json --combo
"""
import json
import sys

RANK_RU = {
    "scout": "Скаут", "devastator": "Опустошитель", "stormtrooper": "Штурмовик",
    "tactical": "Тактик", "sergeant": "Сержант", "terminator": "Терминатор",
    "guard": "Сангвинарная гвардия", "death_company": "Рота Смерти",
    "dread_furioso": "Дредноут Фуриозо", "dread_lib": "Дредноут Библиарий",
}
MAP_ORDER = ["tut3", "cm1", "orig4", "cmp01", "cmp03", "cm5"]


def pct(x):
    return "%.1f" % x


def secs(ms):
    return "%.0f" % (ms / 1000.0) if ms else "—"


def table_group(rows, key):
    out = []
    hdr = ("| Ранг | N | Успех % | Гибель % | Таймаут % | Блок двери % | "
           "Медиана, с | HP на выходе % | AR % | Волн старт/пусто/зачист | "
           "Фраги | Объекты | Реквизиция |" if key == "rank" else
           "| Карта | N | Успех % | Гибель % | Таймаут % | Блок двери % | "
           "Медиана, с | HP на выходе % | AR % | Волн старт/пусто/зачист | "
           "Фраги | Объекты | Реквизиция |")
    out.append(hdr)
    out.append("|---|---|---|---|---|---|---|---|---|---|---|---|---|")
    for r in rows:
        name = RANK_RU.get(r["rank"], r["rank"]) if key == "rank" else r["map"]
        out.append(
            "| %s | %d | %s | %s | %s | %s | %s | %s | %s | %.2f/%.2f/%.2f | %s | %s | %s |"
            % (name, r["n"], pct(r["success_pct"]), pct(r["died_pct"]),
               pct(100.0 * r["timeout"] / r["n"]), pct(r["blocked_pct"]),
               secs(r["time_med_ms"]), pct(r["hp_pct"]), pct(r["ar_pct"]),
               r["waves_started"], r["waves_empty"], r["waves_cleared"],
               ("%.2f" % r["kills"]), ("%.2f" % r["objects"]),
               ("%.2f" % r["req"])))
    return "\n".join(out)


def matrix(combos, field, fmt):
    out = ["| Ранг \\ Карта | " + " | ".join(MAP_ORDER) + " |",
           "|---|" + "---|" * len(MAP_ORDER)]
    for rank in RANK_RU:
        cells = []
        for mp in MAP_ORDER:
            c = next(x for x in combos if x["rank"] == rank and x["map"] == mp)
            cells.append(fmt(c, field))
        out.append("| %s | %s |" % (RANK_RU[rank], " | ".join(cells)))
    return "\n".join(out)


def combo_table(combos):
    out = ["| Ранг | Карта | Успех % | Гибель % | Таймаут % | Блок % | Мед. с | "
           "HP % | AR % | Волны s/e/c | Фраги | Объекты |",
           "|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for c in combos:
        out.append(
            "| %s | %s | %s | %s | %s | %s | %s | %s | %s | %.2f/%.2f/%.2f | %.2f | %.2f |"
            % (RANK_RU.get(c["rank"], c["rank"]), c["map"], pct(c["success_pct"]),
               pct(c["died_pct"]), pct(100.0 * c["timeout"] / c["n"]),
               pct(100.0 * c["blocked"] / c["n"]), secs(c["time_med_ms"]),
               pct(c["hp_pct"]), pct(c["ar_pct"]), c["waves_started"],
               c["waves_empty"], c["waves_cleared"], c["kills"], c["objects"]))
    return "\n".join(out)


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    if not args:
        print(__doc__)
        return 2
    d = json.load(open(args[0], encoding="utf-8"))
    m = d["meta"]
    print("<!-- meta: door_mode=%s seeds=%d runs=%d dt=%.0f timeout=%.0f -->"
          % (m["door_mode"], m["seeds"], m["runs"], m["dt_ms"], m["timeout_ms"]))
    if "--combo" in sys.argv:
        print(combo_table(d["combos"]))
        return 0
    print("### По рангам\n")
    print(table_group(d["by_rank"], "rank"))
    print("\n### По картам\n")
    print(table_group(d["by_map"], "map"))
    print("\n### Успех % (ранг × карта)\n")
    print(matrix(d["combos"], "success_pct", lambda c, f: pct(c[f])))
    print("\n### Медиана времени успеха, с (ранг × карта)\n")
    print(matrix(d["combos"], "time_med_ms", lambda c, f: secs(c[f])))
    return 0


if __name__ == "__main__":
    sys.exit(main())
