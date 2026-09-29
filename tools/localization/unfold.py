import re, pathlib
S = pathlib.Path("/private/tmp/claude-501/-Users-ufukcagris/5fc3ef93-e000-4ee8-b865-eeb36d1fb105/scratchpad")
G = pathlib.Path.home()/"Games/xash3d"
A = str.maketrans("çÇöÖüÜğĞşŞıİâÂîÎûÛ", "cCoOuUgGsSiIaAiIuU")
KV = re.compile(r'^"([^"]+)"\s+"((?:[^"\\]|\\.)*)"', re.M)

def report(name, src_text, cur_text):
    src, cur = dict(KV.findall(src_text)), dict(KV.findall(cur_text))
    same = [k for k in cur if k in src and src[k] != cur[k] and src[k].translate(A) == cur[k]]
    diff = [k for k in cur if k in src and src[k].translate(A) != cur[k] and src[k] != cur[k]]
    print(name, "restorable:", len(same), "edited later:", len(diff))
    for k in diff: print("   ", k, "| src:", src[k][:60], "| cur:", cur[k][:60])
    return src, cur, same

tr = (S/"tr.txt").read_text("utf-8")
cur = (G/"cstrike/resource/cstrike_turkish.txt").read_bytes().decode("utf-16")
report("cstrike", tr, cur)
vtr = (S/"valve_tr_utf8.txt").read_text("utf-8")
vcur = (G/"valve/resource/valve_turkish.txt").read_bytes().decode("utf-16")
report("valve", vtr, vcur)

def restore(path, src_text):
    raw = (G/path).read_bytes().decode("utf-16")
    src = {k: v.replace("\r\n", "\n") for k, v in KV.findall(src_text.replace("\r\n", "\n"))}
    n, kept = 0, []
    def fix(m):
        nonlocal n
        k, v = m.group(1), m.group(2)
        s = src.get(k)
        vn = v.replace("\r\n", "\n")
        if s is None or s == vn:
            return m.group(0)
        if s.translate(A) != vn:
            kept.append((k, vn)); return m.group(0)
        n += 1
        new = s.replace("\n", "\r\n") if "\r\n" in v else s
        return m.group(0).replace(v, new, 1) if m.group(0).count(v) == 1 else m.group(0)
    out = KV.sub(fix, raw)
    (G/path).write_bytes(b"\xff\xfe" + out.lstrip("﻿").encode("utf-16-le"))
    print(path, "restored", n, "kept (edited later):", kept)

print("----")
restore("cstrike/resource/cstrike_turkish.txt", tr)
restore("valve/resource/valve_turkish.txt", vtr)
