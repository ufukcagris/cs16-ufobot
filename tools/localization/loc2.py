import re, pathlib
S = pathlib.Path("/private/tmp/claude-501/-Users-ufukcagris/5fc3ef93-e000-4ee8-b865-eeb36d1fb105/scratchpad")
G = pathlib.Path.home()/"Games/xash3d"
# ponytail: HUD bitmap font is ASCII-only; menus use FreeType and keep full Turkish
A = str.maketrans("çÇöÖüÜğĞşŞıİâÂîÎûÛ", "cCoOuUgGsSiIaAiIuU")
HUD = re.compile(r'^"(Cstrike_TitlesTXT_|Cstrike_Chat_|Cstrike_Name_Change|Cstrike_Tutor_|Cstrike_Spec|Spec_)', re.I)

def utf16(path, text):  # BOM + CRLF, like the originals
    text = text.lstrip("﻿").replace("\r\n", "\n").replace("\n", "\r\n")
    (G/path).write_bytes(b"\xff\xfe" + text.encode("utf-16-le"))

def fold_hud(text):
    out, hud = [], False
    for line in text.splitlines(keepends=True):
        if re.match(r'^"[^"]+"\s+"', line): hud = bool(HUD.match(line))
        out.append(line.translate(A) if hud else line)
    return "".join(out)

utf16("cstrike/resource/cstrike_turkish.txt", fold_hud((S/"tr.txt").read_text("utf-8")))
utf16("valve/resource/valve_turkish.txt", fold_hud((S/"valve_tr_utf8.txt").read_text("utf-8")))
for f in ["cstrike/titles.txt"] + [f"cstrike/addons/yapb/conf/lang/tr_{n}.cfg" for n in ("chat", "names", "lang")]:
    p = G/f; p.write_text(p.read_text("utf-8").translate(A), "utf-8")
print("ok")
