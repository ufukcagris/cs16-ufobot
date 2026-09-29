import re, sys, pathlib
G = pathlib.Path.home()/"Games/xash3d"
TR = str.maketrans("ğĞşŞıİ", "gGsSiI")  # ponytail: HUD bitmap font is cp1252, lacks these 6 letters

def lang_rw(path, enc):
    p = G/path
    t = p.read_bytes().decode(enc)
    p.write_bytes(t.translate(TR).encode(enc))
    return t

# 1. HUD-facing files: transliterate the 6 missing letters
tr = lang_rw("cstrike/resource/cstrike_turkish.txt", "utf-16")
lang_rw("valve/resource/valve_turkish.txt", "utf-16")
for f in ("tr_chat.cfg", "tr_names.cfg", "tr_lang.cfg"):
    lang_rw(f"cstrike/addons/yapb/conf/lang/{f}", "utf-8")

# 2. titles.txt from Cstrike_TitlesTXT_* values
d = dict(re.findall(r'^"Cstrike_TitlesTXT_([^"]+)"\s+"((?:[^"\\]|\\.)*)"', tr.translate(TR), re.M))
src = (G/"cstrike/titles.txt.orig").read_text("latin-1")
done, skipped = 0, []
def sub(m):
    global done
    name, body = m.group(1), m.group(2)
    v = d.get(name)
    if v is None: return m.group(0)
    nums = re.findall(r"%s(\d)", v)
    if nums != sorted(nums):  # reordered placeholders can't map to positional %s
        skipped.append(name); return m.group(0)
    v = re.sub(r"%s\d", "%s", v).replace("\\n", "\n").replace('\\"', '"')
    done += 1
    return f"{name}\n{{\n{v}\n}}"
out = re.sub(r"^([A-Za-z0-9_]+)\r?\n\{\r?\n(.*?)\r?\n\}", sub, src, flags=re.M|re.S)
(G/"cstrike/titles.txt").write_text(out, "utf-8")
print("titles translated:", done, "skipped(reordered):", skipped)
