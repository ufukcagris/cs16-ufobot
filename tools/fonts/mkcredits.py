"""creditsfont_cp1251.fnt -> creditsfont_cp1254.fnt (anti-aliased HUD font).

ASCII half is kept. Turkish/Latin letters are composed from the font's own glyphs
(accents taken from Cyrillic ones: breve from й/Й, umlaut from ë/Ë) and packed into
the unused bottom part of the atlas; the cp1254 slots point there.
"""
import fnt

f = fnt.load("creditsfont_cp1251.fnt")
H = f["rowh"]

def g(c):
    return fnt.glyph(f, c)

def rows_with_ink(gl):
    return [y for y, r in enumerate(gl) if any(r)]

def ink_cols(gl, ys):
    return [x for x in range(len(gl[0])) if any(gl[y][x] for y in ys)]

def accent_above(acc, base):
    """accent pixels of acc lying above base's top ink row, as {(x,y): v}"""
    a, b = g(acc), g(base)
    top = rows_with_ink(b)[0]
    return {(x, y): a[y][x] for y in range(top) for x in range(len(a[0])) if a[y][x]}

def center_x(pts):
    xs = [x for x, _ in pts]
    return (min(xs) + max(xs)) / 2

def base_center(gl):
    cols = ink_cols(gl, rows_with_ink(gl))
    return (cols[0] + cols[-1]) / 2

def compose(base, acc):
    gl = [row[:] for row in g(base)]
    dx = round(base_center(gl) - center_x(acc))
    for (x, y), v in acc.items():
        if 0 <= x + dx < len(gl[0]):
            gl[y][x + dx] = max(gl[y][x + dx], v)
    return gl

def cedilla(base):
    gl = [row[:] for row in g(base)]
    ys = rows_with_ink(gl)
    bottom = ys[-1]
    cx = round(base_center(gl))
    for x, y, v in ((cx, bottom + 1, 16), (cx, bottom + 2, 12), (cx - 1, bottom + 3, 14), (cx, bottom + 3, 8)):
        if 0 <= x < len(gl[0]) and y < H:
            gl[y][x] = max(gl[y][x], v)
    return gl

o = ord
umlaut_lo, umlaut_hi = accent_above(0xB8, o("e")), accent_above(0xA8, o("E"))  # ë Ë
breve_lo, breve_hi = accent_above(0xE9, 0xE8), accent_above(0xC9, 0xC8)          # й-и, Й-И
# single dot: left component of the capital umlaut
dot_hi = {p: v for p, v in umlaut_hi.items() if p[0] <= center_x(umlaut_hi)}

i = g(o("i"))
iy = rows_with_ink(i)
gap = next(y for y in iy if max(i[y]) < 6)  # faint row between dot and stem
dotless = [[v if y > gap else 0 for v in row] for y, row in enumerate(i)]

new = {
    0xE7: cedilla(o("c")), 0xC7: cedilla(o("C")),
    0xFE: cedilla(o("s")), 0xDE: cedilla(o("S")),
    0xF6: compose(o("o"), umlaut_lo), 0xD6: compose(o("O"), umlaut_hi),
    0xFC: compose(o("u"), umlaut_lo), 0xDC: compose(o("U"), umlaut_hi),
    0xF0: compose(o("g"), breve_lo), 0xD0: compose(o("G"), breve_hi),
    0xDD: compose(o("I"), dot_hi), 0xFD: dotless,
}

# clear every non-ASCII slot so leftover Cyrillic glyphs never show up as wrong letters
qmark = f["info"][o("?")][:]
for c in range(0x80, 0x100):
    f["info"][c] = qmark[:]

used = max(((i[0] & 0xFFFF) // 256) + H for i in f["info"])
x, y = 0, used + 2
for c, gl in new.items():
    w = len(gl[0])
    if x + w > 256:
        x, y = 0, y + H + 1
    assert y + H <= f["h"]
    for j in range(H):
        for k in range(w):
            f["px"][(y + j) * 256 + x + k] = gl[j][k]
    f["info"][c] = [(y * 256 + x) - (65536 if y * 256 + x > 32767 else 0), w]
    x += w + 1

fnt.save(f, "creditsfont_cp1254.fnt")

# preview
from PIL import Image
f2 = fnt.load("creditsfont_cp1254.fnt")
text = "Ölüm Gecikme Para Skor Çıkış ŞAHİN ĞÜÇ ığdır çağrı Öldü İstatistik"
b = text.encode("cp1254")
W = sum(f2["info"][c][1] for c in b)
im = Image.new("L", (W, H)); px = 0
for c in b:
    gl = fnt.glyph(f2, c)
    for j, row in enumerate(gl):
        for k, v in enumerate(row):
            if v: im.putpixel((px + k, j), min(255, v * 16))
    px += f2["info"][c][1]
im.resize((W * 4, H * 4), Image.NEAREST).save("credits_preview.png")
print("ok", y)
