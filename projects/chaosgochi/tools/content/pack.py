#!/usr/bin/env python3
"""Пакер контента Chaosgochi v1: JSON → core/content.h + core/content_data.c.

Запуск:
  python tools/content/pack.py            # перезаписать core/content.*
  python tools/content/pack.py --check    # сверить, ничего не писать
Только stdlib. JSON не парсится прошивкой: ядро видит готовые C-таблицы.
"""
from __future__ import annotations

import argparse
import hashlib
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
if str(HERE) not in sys.path:
    sys.path.insert(0, str(HERE))

import validate as content_validate  # noqa: E402

GEN_NOTE = "/* Сгенерировано tools/content/pack.py из JSON-файлов tools/content/ — руками не править. */"

PATH_PARAM_ORDER = {
    "blood": ("need_wins", "bonus_rage"),
    "plague": ("need_healed", "heart_hp"),
    "abyss": ("need_wins", "bonus_favor"),
    "pride": ("need_perfect", "bonus_xp"),
    "undivided": ("need_wins_each", "bonus_will"),
}


def cstr(value) -> str:
    s = str(value)
    s = s.replace("\\", "\\\\").replace('"', '\\"').replace("\n", " ")
    return f'"{s}"'


def enum_id(prefix: str, ident: str) -> str:
    return prefix + ident.upper()


def expand_rule_keys(games: list[dict]):
    """Список ключей правил (массивы разворачиваются в <key>_<i>), сортировка."""
    keys: set[str] = set()
    per_game: dict[str, dict[str, int]] = {}
    for g in games:
        flat: dict[str, int] = {}
        for k, v in (g.get("rules") or {}).items():
            if isinstance(v, list):
                for i, item in enumerate(v):
                    flat[f"{k}_{i}"] = int(item)
            else:
                flat[k] = int(v)
        per_game[g["id"]] = flat
        keys.update(flat)
    ordered = sorted(keys)
    return ordered, {gid: flat for gid, flat in per_game.items()}


def content_hash() -> int:
    names = ["ranks", "items", "games", "paths", "rules", "texts"]
    h = hashlib.sha256()
    for name in names:
        h.update(name.encode("utf-8"))
        h.update(b"\0")
        h.update((HERE / f"{name}.json").read_bytes())
        h.update(b"\0")
    return int.from_bytes(h.digest()[:4], "big")


def emit_header(data: dict, rule_keys: list[str], chash: int) -> str:
    L: list[str] = []
    a = L.append
    a(GEN_NOTE)
    a("#ifndef CGI_CONTENT_H")
    a("#define CGI_CONTENT_H")
    a("")
    a("#include <stddef.h>")
    a("#include <stdint.h>")
    a("")
    a("#define CGI_CONTENT_SCHEMA_VERSION 1u")
    a(f"#define CGI_CONTENT_HASH 0x{chash:08X}u")
    a("")
    a(f"#define CGI_RANK_COUNT {len(data['ranks'])}")
    a(f"#define CGI_VISIBLE_RANK_COUNT {sum(1 for r in data['ranks'] if r['visible'])}")
    a(f"#define CGI_GAME_COUNT {len(data['games'])}")
    a(f"#define CGI_ITEM_COUNT {len(data['items'])}")
    a(f"#define CGI_PATH_COUNT {len(data['paths'])}")
    a(f"#define CGI_HIDDEN_DELTA_COUNT {len(data['rules']['hidden']['deltas'])}")
    a(f"#define CGI_TEXT_COUNT {len(data['texts'])}")
    a(f"#define CGI_RULE_KEY_COUNT {len(rule_keys)}")
    a("#define CGI_RANK_XP_NONE 0xFFFFu")
    floors = list(data["rules"]["relic_floor_at_boss"].items())
    a(f"#define CGI_RELIC_FLOOR_COUNT {len(floors)}")
    a("")

    a("/* Ранги: индексы = порядок ranks.json (8 видимых + 1 тайный). */")
    a("enum {")
    for i, r in enumerate(data["ranks"]):
        comma = "," if i + 1 < len(data["ranks"]) else ""
        a(f"    {enum_id('CGI_RANK_', r['id'])} = {i}{comma}")
    a("};")
    a("")
    a("/* Игры: индексы = порядок games.json. */")
    a("enum {")
    for i, g in enumerate(data["games"]):
        comma = "," if i + 1 < len(data["games"]) else ""
        a(f"    {enum_id('CGI_GAME_', g['id'])} = {i}{comma}")
    a("};")
    a("")
    a("/* Ресурсы: индексы = порядок items.json (энергия, душа, эссенция, сердце, кристалл, реликвия). */")
    a("enum {")
    for i, it in enumerate(data["items"]):
        comma = "," if i + 1 < len(data["items"]) else ""
        a(f"    {enum_id('CGI_ITEM_', it['id'])} = {i}{comma}")
    a("};")
    a("")
    a("/* Путь героя: 0 = нет пути; значения = id пути (индекс в таблице cgi_paths = путь−1). */")
    a("enum {")
    a("    CGI_PATH_NONE = 0,")
    for i, p in enumerate(data["paths"]):
        comma = "," if i + 1 < len(data["paths"]) else ""
        a(f"    {enum_id('CGI_PATH_', p['id'])} = {i + 1}{comma}")
    a("};")
    a("#define CGI_PATH_TABLE_INDEX(p) ((size_t)((p) - 1u))")
    a("")
    a("/* События скрытых шкал (индекс = порядок в rules.json hidden.deltas). */")
    a("enum {")
    delta_ids = list(data["rules"]["hidden"]["deltas"].keys())
    for i, did in enumerate(delta_ids):
        comma = "," if i + 1 < len(delta_ids) else ""
        a(f"    {enum_id('CGI_HEV_', did)} = {i}{comma}")
    a("};")
    a("")
    a("/* Тексты интерфейса (индекс = порядок texts.json). */")
    a("enum {")
    for i, t in enumerate(data["texts"]):
        comma = "," if i + 1 < len(data["texts"]) else ""
        a(f"    {enum_id('CGI_TXT_', t['id'])} = {i}{comma}")
    a("};")
    a("")
    a("/* Ключи правил мини-игр (индекс в cgi_game.rules). */")
    a("enum {")
    for i, k in enumerate(rule_keys):
        comma = "," if i + 1 < len(rule_keys) else ""
        a(f"    {enum_id('CGI_RULE_', k)} = {i}{comma}")
    a("};")
    a("")
    a("typedef struct {")
    a("    const char *id;")
    a("    const char *name;")
    a("    uint16_t xp;            /* CGI_RANK_XP_NONE = тайный ранг без порога */")
    a("    uint8_t visible;")
    a("} cgi_rank;")
    a("")
    a("typedef struct {")
    a("    const char *id;")
    a("    const char *title;")
    a("    const char *objective;")
    a("    uint16_t seconds;")
    a("    uint8_t chaos_cost;")
    a("    uint8_t xp_win;")
    a("    uint8_t xp_loss;")
    a("    uint8_t loss_damage;")
    a("    uint8_t win_rage;")
    a("    uint8_t win_will;")
    a("    uint8_t win_shield;")
    a("    uint8_t min_rank;       /* 1..8 = номер ранга (1 = Отступник) */")
    a("    uint8_t drop[CGI_ITEM_COUNT];   /* проценты, сумма 100 */")
    a("    int16_t rules[CGI_RULE_KEY_COUNT];")
    a("} cgi_game;")
    a("")
    a("typedef struct {")
    a("    const char *id;")
    a("    const char *name;")
    a("    const char *desc;")
    a("    uint8_t start;")
    a("    int8_t hp;")
    a("    int8_t shield;")
    a("    int8_t chaos;")
    a("    int8_t rage;")
    a("    int8_t will;")
    a("} cgi_item;")
    a("")
    a("typedef struct {")
    a("    const char *id;")
    a("    const char *name;")
    a("    const char *condition;")
    a("    const char *effect;")
    a("    int16_t need;           /* условие открытия (порог счётчика) */")
    a("    int16_t bonus;          /* величина бонуса пути */")
    a("} cgi_path;")
    a("")
    a("typedef struct {")
    a("    const char *id;")
    a("    int8_t favor;")
    a("    int8_t corruption;")
    a("    int8_t glory;")
    a("    int8_t essence;")
    a("} cgi_hidden_delta;")
    a("")
    a("typedef struct {")
    a("    const char *id;")
    a("    const char *text;")
    a("} cgi_text;")
    a("")
    a("typedef struct {")
    a("    uint8_t daily_xp_cap;")
    a("    uint8_t sleep_from_hour;")
    a("    uint8_t sleep_to_hour;")
    a("    int8_t hour_chaos;")
    a("    int8_t hour_rage;")
    a("    uint8_t hour_low_threshold;")
    a("    int8_t hour_low_hp;")
    a("    uint8_t hour_will_from;")
    a("    uint8_t hour_will_to;")
    a("    int8_t hour_will_bonus;")
    a("    uint8_t offline_max_hours;")
    a("    uint8_t offline_hp_floor;")
    a("    uint8_t help_cooldown_hours;")
    a("    uint8_t help_chaos_under;")
    a("    uint8_t help_chaos_to;")
    a("    uint8_t help_hp_under;")
    a("    uint8_t help_hp_to;")
    a("    uint8_t emergency_trigger;")
    a("    uint8_t emergency_win_chaos;")
    a("    uint8_t emergency_loss_chaos;")
    a("    uint8_t emergency_loss_damage;")
    a("    uint8_t emergency_win_will;")
    a("    uint8_t rage_save_min;")
    a("    uint8_t rage_save_cost;")
    a("    uint8_t rage_save_max_per_run;")
    a("    uint8_t hidden_start[4];        /* favor, corruption, glory, essence */")
    a("    uint16_t fate_roll_min;")
    a("    uint16_t fate_roll_max;")
    a("    uint8_t vision_mod;")
    a("    uint16_t path_min_xp;")
    a("    uint16_t path_change_hours;")
    a("    uint8_t path_change_soul;")
    a("    uint16_t asc_min_days;")
    a("    uint8_t asc_bosses;")
    a("    uint8_t asc_favor;")
    a("    uint8_t asc_glory;")
    a("    uint8_t asc_chaos_min;")
    a("    uint8_t asc_chaos_max;")
    a("    uint8_t asc_will;")
    a("    uint8_t asc_corruption_max;")
    a("    uint8_t asc_essence;")
    a("    uint8_t asc_relics;")
    a("    uint8_t asc_cooldown_hours;")
    a("    uint16_t asc_hold_ms;")
    a("    uint16_t asc_show_ms;")
    a("    uint16_t asc_input_ms;")
    a("    uint8_t asc_signs;")
    a("    uint8_t asc_success_roll_max;")
    a("    uint8_t asc_consume_relics;")
    a("    uint8_t asc_fail_chaos;")
    a("    uint8_t asc_roll_max;")
    a("} cgi_tuning;")
    a("")
    a("typedef struct {")
    a("    uint32_t hash;")
    a("    const cgi_rank *ranks;")
    a("    size_t rank_count;")
    a("    const cgi_game *games;")
    a("    size_t game_count;")
    a("    const cgi_item *items;")
    a("    size_t item_count;")
    a("    const cgi_path *paths;")
    a("    size_t path_count;")
    a("    const cgi_hidden_delta *hidden_deltas;")
    a("    size_t hidden_delta_count;")
    a("    const cgi_text *texts;")
    a("    size_t text_count;")
    a("    const cgi_tuning *tuning;")
    a("    const uint8_t *relic_floor_boss;    /* номера боссов: 10, 20, 30 */")
    a("    const uint8_t *relic_floor_relics;  /* до какого запаса доводить реликвии */")
    a("    size_t relic_floor_count;")
    a("} cgi_content;")
    a("")
    a("extern const cgi_rank cgi_ranks[CGI_RANK_COUNT];")
    a("extern const cgi_game cgi_games[CGI_GAME_COUNT];")
    a("extern const cgi_item cgi_items[CGI_ITEM_COUNT];")
    a("extern const cgi_path cgi_paths[CGI_PATH_COUNT];")
    a("extern const cgi_hidden_delta cgi_hidden_deltas[CGI_HIDDEN_DELTA_COUNT];")
    a("extern const cgi_text cgi_texts[CGI_TEXT_COUNT];")
    a("")
    a("const cgi_content *cgi_content_get(void);")
    a("")
    a("#endif /* CGI_CONTENT_H */")
    return "\n".join(L) + "\n"


def emit_data_full(data: dict, rule_keys: list[str], chash: int) -> str:
    _, per_game = expand_rule_keys(data["games"])
    L: list[str] = []
    a = L.append
    a(GEN_NOTE)
    a('#include "content.h"')
    a("")
    a("const cgi_rank cgi_ranks[CGI_RANK_COUNT] = {")
    for r in data["ranks"]:
        xp = "CGI_RANK_XP_NONE" if r["xp"] is None else str(int(r["xp"]))
        a(f"    {{ {cstr(r['id'])}, {cstr(r['name'])}, {xp}, {1 if r['visible'] else 0} }},")
    a("};")
    a("")
    a("const cgi_game cgi_games[CGI_GAME_COUNT] = {")
    for g in data["games"]:
        flat = per_game[g["id"]]
        vals = [str(flat.get(k, 0)) for k in rule_keys]
        drops = ", ".join(str(int(x)) for x in g["drop_pct"])
        a("    {")
        a(f"        {cstr(g['id'])}, {cstr(g['title'])}, {cstr(g['objective'])},")
        a(f"        {int(g['seconds'])}, {int(g['chaos_cost'])}, {int(g['xp_win'])}, "
          f"{int(g['xp_loss'])}, {int(g['loss_damage'])},")
        a(f"        {int(g['win_rage'])}, {int(g['win_will'])}, {int(g['win_shield'])}, {int(g['min_rank'])},")
        a(f"        {{ {drops} }},")
        # правила: по 12 значений в строке; первая строка с открывающей скобкой
        first = True
        for off in range(0, len(vals), 12):
            chunk = ", ".join(vals[off:off + 12])
            last = off + 12 >= len(vals)
            if first:
                prefix = "        { "
                first = False
            else:
                prefix = "          "
            a(prefix + chunk + (" }," if last else ","))
        a("    },")
    a("};")
    a("")
    a("const cgi_item cgi_items[CGI_ITEM_COUNT] = {")
    for it in data["items"]:
        a(f"    {{ {cstr(it['id'])}, {cstr(it['name'])}, {cstr(it['desc'])}, {int(it['start'])}, "
          f"{int(it['hp'])}, {int(it['shield'])}, {int(it['chaos'])}, {int(it['rage'])}, {int(it['will'])} }},")
    a("};")
    a("")
    a("const cgi_path cgi_paths[CGI_PATH_COUNT] = {")
    for p in data["paths"]:
        k1, k2 = PATH_PARAM_ORDER[p["id"]]
        params = p["params"]
        a(f"    {{ {cstr(p['id'])}, {cstr(p['name'])}, {cstr(p['condition'])}, {cstr(p['effect'])}, "
          f"{int(params[k1])}, {int(params[k2])} }},")
    a("};")
    a("")
    a("const cgi_hidden_delta cgi_hidden_deltas[CGI_HIDDEN_DELTA_COUNT] = {")
    for did, d in data["rules"]["hidden"]["deltas"].items():
        a(f"    {{ {cstr(did)}, {int(d[0])}, {int(d[1])}, {int(d[2])}, {int(d[3])} }},")
    a("};")
    a("")
    a("const cgi_text cgi_texts[CGI_TEXT_COUNT] = {")
    for t in data["texts"]:
        a(f"    {{ {cstr(t['id'])}, {cstr(t['text'])} }},")
    a("};")
    a("")
    r = data["rules"]
    h = r["hourly"]
    hp = r["help"]
    em = r["emergency"]
    rs = r["rage_save"]
    hd = r["hidden"]
    pth = r["paths"]
    asc = r["ascension"]
    rit = asc["ritual"]
    a("static const cgi_tuning g_cgi_tuning = {")
    a(f"    {int(r['daily_xp_cap'])}, {int(r['sleep_hours'][0])}, {int(r['sleep_hours'][1])},")
    a(f"    {int(h['chaos'])}, {int(h['rage'])}, {int(h['low_threshold'])}, {int(h['hp_if_low'])},")
    a(f"    {int(h['will_range'][0])}, {int(h['will_range'][1])}, {int(h['will_bonus'])},")
    a(f"    {int(h['max_offline_active_hours'])}, {int(h['offline_hp_floor'])}, {int(hp['cooldown_hours'])},")
    a(f"    {int(hp['chaos_under'])}, {int(hp['chaos_to'])}, {int(hp['hp_under'])}, {int(hp['hp_to'])},")
    a(f"    {int(em['trigger'])}, {int(em['win_chaos'])}, {int(em['loss_chaos'])}, "
      f"{int(em['loss_damage'])}, {int(em['win_will'])},")
    a(f"    {int(rs['min_rage'])}, {int(rs['cost'])}, {int(rs['max_per_run'])},")
    starts = ", ".join(str(int(x)) for x in hd["start"])
    a(f"    {{ {starts} }}, {int(hd['fate_roll'][0])}, {int(hd['fate_roll'][1])}, {int(hd['vision_mod'])},")
    a(f"    {int(pth['min_xp'])}, {int(pth['change_hours'])}, {int(pth['change_soul'])},")
    a(f"    {int(asc['min_days'])}, {int(asc['bosses'])}, {int(asc['favor'])}, {int(asc['glory'])}, "
      f"{int(asc['chaos_min'])}, {int(asc['chaos_max'])}, {int(asc['will'])}, {int(asc['corruption_max'])}, "
      f"{int(asc['essence'])}, {int(asc['relics'])}, {int(asc['cooldown_hours'])},")
    a(f"    {int(rit['hold_ms'])}, {int(rit['show_ms'])}, {int(rit['input_ms'])}, {int(rit['signs'])}, "
      f"{int(rit['success_roll_max'])}, {int(rit['consume_relics'])}, {int(rit['fail_chaos'])}, {int(rit['roll_max'])}")
    a("};")
    a("")
    floors = list(r["relic_floor_at_boss"].items())
    a(f"static const uint8_t g_cgi_relic_boss[CGI_RELIC_FLOOR_COUNT] = {{ "
      + ", ".join(str(int(k)) for k, _ in floors) + " };")
    a(f"static const uint8_t g_cgi_relic_to[CGI_RELIC_FLOOR_COUNT] = {{ "
      + ", ".join(str(int(v)) for _, v in floors) + " };")
    a("")
    a("static const cgi_content g_cgi_content = {")
    a(f"    0x{chash:08X}u,")
    a("    cgi_ranks, CGI_RANK_COUNT,")
    a("    cgi_games, CGI_GAME_COUNT,")
    a("    cgi_items, CGI_ITEM_COUNT,")
    a("    cgi_paths, CGI_PATH_COUNT,")
    a("    cgi_hidden_deltas, CGI_HIDDEN_DELTA_COUNT,")
    a("    cgi_texts, CGI_TEXT_COUNT,")
    a("    &g_cgi_tuning,")
    a("    g_cgi_relic_boss, g_cgi_relic_to, CGI_RELIC_FLOOR_COUNT")
    a("};")
    a("")
    a("const cgi_content *cgi_content_get(void)")
    a("{")
    a("    return &g_cgi_content;")
    a("}")
    return "\n".join(L) + "\n"


def generate():
    data, errors = content_validate.validate_dir(HERE, HERE / "schema", quiet=True)
    if errors:
        for e in errors:
            print(e)
        raise SystemExit(f"pack: контент не прошёл валидатор ({len(errors)} ошибок)")
    rule_keys, _ = expand_rule_keys(data["games"])
    chash = content_hash()
    return {
        "core/content.h": emit_header(data, rule_keys, chash),
        "core/content_data.c": emit_data_full(data, rule_keys, chash),
    }


def main(argv=None) -> int:
    ap = argparse.ArgumentParser(description="Пакер контента Chaosgochi v1")
    ap.add_argument("--check", action="store_true", help="сверить сгенерированное с файлами, не писать")
    ap.add_argument("--out", default=str(ROOT), help="корень проекта (по умолчанию корень chaosgochi)")
    args = ap.parse_args(argv)
    files = generate()
    out = pathlib.Path(args.out)
    changed = []
    for rel, text in files.items():
        path = out / rel
        if args.check:
            if not path.exists():
                print(f"MISSING {rel}")
                return 1
            if path.read_bytes() != text.encode("utf-8"):
                print(f"DIFF {rel}")
                return 1
        else:
            path.parent.mkdir(parents=True, exist_ok=True)
            path.write_bytes(text.encode("utf-8"))
            changed.append(rel)
    if args.check:
        print("pack --check OK")
        return 0
    print("pack OK: " + ", ".join(f"{rel} ({len(files[rel].encode('utf-8'))} Б)" for rel in changed))
    return 0


if __name__ == "__main__":
    sys.exit(main())
