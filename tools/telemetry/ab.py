#!/usr/bin/env python3
"""A/B compare telemetry logs grouped by a cvar value from the log header.

usage: ab.py <logdir> <cvar>   e.g. ab.py _telemetry/ab1 ufo_nav_lookahead
"""
import sys, os, glob, json, collections
sys.path.insert(0, os.path.expanduser("~/Games/xash3d"))
import analyze

logdir, cvar = sys.argv[1], sys.argv[2]
groups = collections.defaultdict(lambda: {"mins": 0.0, "kills": 0, "rounds": 0, "stuck": 0, "issues": collections.Counter()})
for f in sorted(glob.glob(os.path.join(logdir, "telemetry_*.jsonl"))):
    if f.endswith("_nodes.jsonl"):
        continue
    hdr = json.loads(open(f).readline())
    r = analyze.analyze_file(f)
    if not r or r[0]["game_minutes"] < 2:
        continue
    st, iss = r
    g = groups[(st["map"], hdr["cvars"].get(cvar))]
    g["mins"] += st["game_minutes"]; g["kills"] += st["kills"]; g["rounds"] += st["rounds"]; g["stuck"] += st["stuck_episodes"]
    g["issues"].update(i["kind"] for i in iss)

for (m, v), g in sorted(groups.items()):
    per = {k: round(n / g["mins"], 2) for k, n in g["issues"].most_common()}
    print(f"{m:10s} {cvar}={v}: {g['mins']:.0f} min | kills/round {g['kills'] / max(1, g['rounds']):.1f} | stuck eps/min {g['stuck'] / g['mins']:.1f} | {per}")
