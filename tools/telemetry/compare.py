import json,sys
MAPS=("de_dust2","de_inferno","de_nuke","de_train")
for tag in sys.argv[1:]:
    d=json.load(open(f"/Users/ufukcagris/Games/xash3d/_telemetry/{tag}.json"))
    st=[s for s in d["stats"] if s["game_minutes"]>2 and s["map"] in MAPS]
    mins=sum(s["game_minutes"] for s in st)
    agg=lambda k: sum(s[k]*s["game_minutes"] for s in st)/mins
    kinds={}
    for i in d["issues"]:
        if i["map"] in MAPS: kinds[i["kind"]]=kinds.get(i["kind"],0)+1
    print(f"== {tag}: {mins:.0f} game-min | no_path {agg('no_path_pct'):.0f}% | paths/bot/min {agg('paths_per_bot_min'):.1f} | kills/round {sum(s['kills'] for s in st)/max(1,sum(s['rounds'] for s in st)):.1f} | stuck eps/min {sum(s['stuck_episodes'] for s in st)/mins:.1f}")
    print("   ", {k: round(v/mins,2) for k,v in sorted(kinds.items(), key=lambda x:-x[1])})
