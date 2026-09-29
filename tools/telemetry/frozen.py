import json,glob,sys,collections
def scan(tag):
    tot=collections.Counter(); ex=[]
    for f in glob.glob(f"/Users/ufukcagris/Games/xash3d/_telemetry/{tag}/telemetry_*.jsonl"):
        m=f.split("telemetry_")[1].rsplit("_",1)[0]; rs=[]; hdr=None
        run=collections.defaultdict(float); rounds=0
        for l in open(f):
            try:o=json.loads(l)
            except: continue
            if "hdr" in o: hdr=o; continue
            if o.get("ev")=="round_start": rs.append(o["t"]); rounds+=1; run.clear(); continue
            if "ev" in o or "b" not in o or not rs: continue
            since=o["t"]-rs[-1]
            frozen = o["p"][0]==int(o["p"][0]) and o["p"][1]==int(o["p"][1]) and o["v"][0]==0 and o["v"][1]==0 and abs(o["moveSpd"])>50 and since>5
            if frozen:
                run[o["b"]]+=0.25
                if abs(run[o["b"]]-5)<0.01: tot[m]+=1; ex.append((m,o["b"],o["t"],o["p"],o["task"],o["weapon"]))
            else: run[o["b"]]=0
        tot[m+"_rounds"]+=rounds
    return tot,ex
for tag in sys.argv[1:]:
    t,ex=scan(tag); print(tag, dict(t)); print("  e.g.",ex[:4])
