#!/usr/bin/env python3
"""Voice lines that make no sense: after round end, or while the speaker's enemies are all dead.
usage: roundend.py <log.jsonl>..."""
import sys, json, collections
CELEBRATE = {60, 75, 83, 84, 85, 79, 94}  # WonTheRound QuickWonRound BarelyDefused NiceShot* NoEnemiesLeft OnARoll
for path in sys.argv[1:]:
    rows = [json.loads(l) for l in open(path)]
    team = {}
    for r in rows:
        if "b" in r and "tm" in r and "ev" not in r:
            team[r["b"]] = r["tm"]
    alive, over = None, False
    after_end, no_enemy, total = collections.Counter(), collections.Counter(), 0
    for e in rows:
        if "ev" not in e:
            continue
        if e["ev"] == "round_start":
            over = False
            alive = collections.Counter(team.values())
        elif e["ev"] == "round_end":
            over = True
        elif e["ev"] == "death" and alive is not None:
            alive[e["tm"]] -= 1
        elif e["ev"] in ("chatter", "callout") and alive is not None:
            total += 1
            key = e.get("id", e.get("kind"))
            enemy = 1 - team.get(e["b"], 0)
            if over and key not in CELEBRATE:
                after_end[key] += 1
            elif not over and alive[enemy] <= 0 and key not in CELEBRATE:
                no_enemy[key] += 1
    print(path.split("/")[-1], "lines:", total, "| after end:", dict(after_end), "| no enemy alive:", dict(no_enemy))
