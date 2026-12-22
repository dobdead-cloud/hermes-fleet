#!/usr/bin/env python3
"""Проверка данных карт кампании (T-0093): spawn-точки волн, старт, цели.

Печатает по каждой карте: старт (и не дверь ли это), достижимость exit/ROOM/
объектов и сколько spawn-точек лежит в стенах/недостижимых тайлах.
  python3 tools/sim/map_spawn_check.py
"""
import json
import os
from collections import deque

IDS = ["tut3", "cm1", "orig4", "cmp01", "cmp03", "cm5"]
ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "maps")


def reach(rows, W, H, start):
    seen = {start}
    q = deque([start])
    while q:
        x, y = q.popleft()
        for dx, dy in ((0, -1), (1, 0), (0, 1), (-1, 0)):
            nx, ny = x + dx, y + dy
            if 0 <= nx < W and 0 <= ny < H and (nx, ny) not in seen:
                if rows[ny][nx] == '#':
                    continue
                seen.add((nx, ny))
                q.append((nx, ny))
    return seen


def main():
    for mid in IDS:
        with open(os.path.join(ROOT, mid + ".map.json"), encoding="utf-8") as f:
            d = json.load(f)
        rows = d["rows"]
        W, H = len(rows[0]), len(rows)
        m0 = d["marines"][0]
        start = (m0["x"], m0["y"])
        all_r = reach(rows, W, H, start)
        spawns = [(s["x"], s["y"]) for s in d.get("spawns", [])]
        bad = [s for s in spawns if rows[s[1]][s[0]] == '#'
               or s not in all_r]
        zones = [(z["kind"], z["x"], z["y"], z["w"], z["h"])
                 for z in d.get("zones", [])
                 if z.get("campaign") and z.get("spatial", True)]
        zok = []
        for k, x, y, w, h in zones:
            hit = any((xx, yy) in all_r for yy in range(y, y + h)
                      for xx in range(x, x + w))
            zok.append("%s:%s" % (k, "ok" if hit else "NO"))
        objs = [(o["x"], o["y"]) for o in d.get("objects", [])]
        ook = sum(1 for o in objs if o in all_r)
        print("%-6s start=(%d,%d) tile=%r doors=%d passable=%d | spawns %d/%d "
              "bad(wall/unreachable) | zones %s | objects %d/%d reachable"
              % (mid, start[0], start[1], rows[start[1]][start[0]],
                 sum(r.count('+') for r in rows), len(all_r),
                 len(bad), len(spawns), ",".join(zok) if zok else "-",
                 ook, len(objs)))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
