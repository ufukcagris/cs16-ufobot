#!/usr/bin/env python3
"""Scan ufoBot telemetry logs and report bots that move badly.

usage: analyze.py [logdir] [--json out.json]
Each detector yields issues {kind, map, bot, t, p, node, dur, detail}; hotspots group them by map+node.
"""
import json, math, sys, glob, os, collections

LOGDIR = sys.argv[1] if len(sys.argv) > 1 and not sys.argv[1].startswith("--") else \
    os.path.expanduser("~/Games/xash3d/cstrike/addons/ufobot/data/logs")
PASSIVE_TASKS = {"Camp", "Pause", "Hide", "Blind", "PlantBomb", "DefuseBomb", "SeekCover", "Spraypaint",
                 "ThrowExplosive", "ThrowFlashbang", "ThrowSmoke", "ShootBreakable", "PickupItem"}


def dist2(a, b):
    return math.hypot(a[0] - b[0], a[1] - b[1])


def load(path):
    hdr, samples, events = None, collections.defaultdict(list), []
    for line in open(path, encoding="utf-8", errors="replace"):
        try:
            o = json.loads(line)
        except ValueError:
            continue
        if "hdr" in o:
            hdr = o
        elif "ev" in o:
            events.append(o)
        elif "b" in o:
            samples[o["b"]].append(o)
    return hdr, samples, events


def freeze_windows(events, freeze):
    """Game-time spans at round start where standing still is legit."""
    return [(e["t"], e["t"] + freeze + 1.0) for e in events if e["ev"] == "round_start"]


def in_windows(t, wins):
    return any(a <= t <= b for a, b in wins)


def analyze_file(path):
    hdr, samples, events = load(path)
    if not hdr:
        return None
    m = hdr["map"]
    freeze = float(hdr.get("cvars", {}).get("mp_freezetime", 3) or 3)
    wins = freeze_windows(events, freeze)
    issues = []

    def add(kind, s, dur=0.0, **detail):
        issues.append({"kind": kind, "map": m, "bot": s.get("n", s.get("b")), "t": s["t"],
                       "p": s.get("p"), "node": s.get("node"), "dur": round(dur, 1), "detail": detail})

    # --- event based ---
    for e in events:
        ev = e["ev"]
        if ev == "stuck_end" and e.get("dur", 0) >= 3.0:
            add("stuck_long", e, e["dur"], why=e.get("why"), acts=e.get("acts"), act=e.get("act"))
        elif ev == "death" and e.get("fall"):
            add("fall_death", e)
        elif ev == "damage_taken" and e.get("fall"):
            add("fall_damage", e, dmg=e.get("dmg"))
        elif ev in ("ladder_wait_end", "door_wait_end") and e.get("timeout"):
            add(ev.replace("_end", "_timeout"), e, e.get("dur", 0))
        elif ev == "link_blocked":
            add("link_blocked", e, why=e.get("why"), frm=e.get("from"), to=e.get("to"))
        elif ev == "path_fail":
            add("path_fail", e, frm=e.get("from"), to=e.get("to"), err=e.get("err"))

    # path spam: path computations per bot per game-minute
    per_bot_paths = collections.Counter(e["b"] for e in events if e["ev"] in ("path_found", "path_fail"))

    # --- sample based, per bot ---
    for b, ss in samples.items():
        ss.sort(key=lambda s: s["t"])
        dt = hdr.get("interval", 0.25)
        # oscillation: node sequence A,B,A,B within 12s
        nodes = [(s["t"], s["node"], s) for s in ss if s.get("node", -1) >= 0]
        seq = []
        for t, n, s in nodes:
            if not seq or seq[-1][1] != n:
                seq.append((t, n, s))
        i = 0
        while i + 4 < len(seq):
            a, bb, c, d, e5 = seq[i:i + 5]
            if a[1] == c[1] == e5[1] and bb[1] == d[1] and e5[0] - a[0] < 12 and not a[2].get("seen"):
                add("oscillation", a[2], e5[0] - a[0], nodes=[a[1], bb[1]], task=a[2].get("task"))
                i += 4
            else:
                i += 1

        # sliding windows of ~10s
        win = max(1, int(10 / dt))
        j = 0
        last_flag = {}
        for k, s in enumerate(ss):
            while ss[j]["t"] < s["t"] - 10:
                j += 1
            w = ss[j:k + 1]
            if len(w) < win * 0.8 or s["t"] - w[0]["t"] < 9:
                continue
            if in_windows(w[0]["t"], wins) or any(x.get("enemy", -1) > 0 or x.get("seen") for x in w):
                continue
            tasks = {x.get("task") for x in w}
            if tasks & PASSIVE_TASKS or any(x.get("navHold") or x.get("ladder") for x in w):
                continue
            speeds = [math.hypot(x["v"][0], x["v"][1]) for x in w]
            avg = sum(speeds) / len(speeds)
            disp = dist2(w[0]["p"], w[-1]["p"])
            span = max(dist2(w[0]["p"], x["p"]) for x in w)
            wants_move = sum(1 for x in w if abs(x.get("moveSpd", 0)) > 50 or abs(x.get("strafeSpd", 0)) > 50) > len(w) * 0.7

            def flag(kind, **d):
                if last_flag.get(kind, -99) < w[0]["t"]:     # don't report overlapping windows twice
                    add(kind, w[0], s["t"] - w[0]["t"], **d)
                    last_flag[kind] = s["t"]

            if avg > 120 and span < 180:
                flag("circling", avg_speed=round(avg), span=round(span), task=w[0].get("task"))
            elif wants_move and avg < 25 and not any(x.get("stuck") for x in w):
                flag("stuck_undetected", avg_speed=round(avg), task=w[0].get("task"))
            elif not wants_move and avg < 10 and disp < 32 and tasks <= {"Normal", "MoveToPosition", "Hunt"}:
                flag("idle", task=w[0].get("task"), path=w[-1].get("path"))

        # facing: yaw vs travel direction when running with no enemy
        run = 0.0
        for s in ss:
            vx, vy = s["v"][0], s["v"][1]
            sp = math.hypot(vx, vy)
            if sp > 150 and s.get("enemy", -1) <= 0 and not s.get("ladder") and s.get("yaw") is not None:
                head = math.degrees(math.atan2(vy, vx))
                diff = abs((s["yaw"] - head + 180) % 360 - 180)
                run = run + dt if diff > 100 else 0.0
                if abs(run - 2.0) < dt / 2:
                    add("backwards_run", s, 2.0, diff=round(diff), task=s.get("task"))
            else:
                run = 0.0

    # moving with no path while a task needs one (the async path livelock symptom)
    need = [x for ss in samples.values() for x in ss
            if x.get("task") in ("Hunt", "MoveToPosition", "FollowUser", "PickupItem") and not x.get("seen")]
    nopath = sum(1 for x in need if x.get("path", 0) == 0 and abs(x.get("moveSpd", 0)) > 50)

    # round stats
    rounds = [e for e in events if e["ev"] == "round_end"]
    kills = sum(1 for e in events if e["ev"] == "death" and e.get("att", -1) > 0 and not e.get("tk"))
    span = (max((s["t"] for ss in samples.values() for s in ss), default=0) -
            min((s["t"] for ss in samples.values() for s in ss), default=0))
    stats = {"map": m, "game_minutes": round(span / 60, 1), "rounds": len(rounds),
             "round_end_msgs": dict(collections.Counter(r.get("msg") for r in rounds)),
             "kills": kills, "kills_per_round": round(kills / max(1, len(rounds)), 1),
             "paths_per_bot_min": round(sum(per_bot_paths.values()) / max(1, len(per_bot_paths)) / max(0.1, span / 60), 1),
             "stuck_episodes": sum(1 for e in events if e["ev"] == "stuck_begin"),
             "team_kills": sum(1 for e in events if e["ev"] == "team_kill"),
             "no_path_pct": round(100 * nopath / max(1, len(need)))}
    return stats, issues


def main():
    files = sorted(f for f in glob.glob(os.path.join(LOGDIR, "telemetry_*.jsonl")) if not f.endswith("_nodes.jsonl"))
    all_stats, all_issues = [], []
    for f in files:
        r = analyze_file(f)
        if r:
            all_stats.append(r[0])
            all_issues += r[1]
    print(f"{len(files)} logs\n\n== per map ==")
    for s in all_stats:
        print(json.dumps(s, ensure_ascii=False))
    kinds = collections.Counter(i["kind"] for i in all_issues)
    print("\n== issue counts ==")
    for k, n in kinds.most_common():
        mins = sum(s["game_minutes"] for s in all_stats) or 1
        print(f"{k:20s} {n:6d}  ({n / mins:.2f}/game-min)")
    print("\n== hotspots (map,node) ==")
    hot = collections.Counter((i["map"], i["kind"], i["node"]) for i in all_issues if i["kind"] not in ("path_fail",))
    for (m, k, n), c in hot.most_common(40):
        ex = next(i for i in all_issues if (i["map"], i["kind"], i["node"]) == (m, k, n))
        print(f"{c:4d}  {m:12s} {k:18s} node={n} p={ex['p']} detail={ex['detail']}")
    if "--json" in sys.argv:
        out = sys.argv[sys.argv.index("--json") + 1]
        json.dump({"stats": all_stats, "issues": all_issues}, open(out, "w"), ensure_ascii=False)


if __name__ == "__main__":
    main()
