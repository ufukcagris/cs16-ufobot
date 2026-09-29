"""font%i_cp1252.fnt -> font%i_cp1254.fnt: Turkish letters built from the font's own glyphs.

cp1254 differs from cp1252 only at D0 DD DE F0 FD FE (Ğ İ Ş ğ ı ş).
Fill pixels = 192, outline = 32 (8-neighbour ring around fill), transparent = 255.
"""
import sys, fnt
FILL, EDGE, CLEAR = 192, 32, 255

def fills(f, c):
    return {(x, y) for y, row in enumerate(fnt.glyph(f, c)) for x, v in enumerate(row) if v == FILL}

def render(pts, w, h):
    g = [[CLEAR] * w for _ in range(h)]
    for x, y in pts:
        for dx in (-1, 0, 1):
            for dy in (-1, 0, 1):
                if 0 <= x + dx < w and 0 <= y + dy < h:
                    g[y + dy][x + dx] = EDGE
    for x, y in pts:
        if 0 <= x < w and 0 <= y < h:
            g[y][x] = FILL
    return g

def center(pts):
    xs = [x for x, _ in pts]
    return (min(xs) + max(xs)) / 2

def moved(pts, dx):
    return {(x + dx, y) for x, y in pts}

def accent_dots(f, acc, base):
    """dot pixels of an umlaut glyph (acc minus its base letter)"""
    d = fills(f, acc) - fills(f, base)
    top = min(y for _, y in d)
    return sorted(x for x, y in d if y == top), top

def breve(f, acc, base, target):
    xs, row = accent_dots(f, acc, base)
    dx = round(center(fills(f, target)) - center(fills(f, base)))
    x1, x2 = xs[0] + dx, xs[-1] + dx
    return {(x1, row - 1), (x2, row - 1)} | {(x, row) for x in range(x1 + 1, x2)}

def cedilla(f, acc, base, target):
    d = fills(f, acc) - fills(f, base)
    return moved(d, round(center(fills(f, target)) - center(fills(f, base))))

def build(src, dst):
    f = fnt.load(src)
    o = ord
    new = {
        0xF0: ("g", fills(f, o("g")) | breve(f, 0xF6, o("o"), o("g"))),          # ğ
        0xD0: ("G", fills(f, o("G")) | breve(f, 0xD6, o("O"), o("G"))),          # Ğ
        0xFE: ("s", fills(f, o("s")) | cedilla(f, 0xE7, o("c"), o("s"))),        # ş
        0xDE: ("S", fills(f, o("S")) | cedilla(f, 0xC7, o("C"), o("S"))),        # Ş
    }
    # ı: i without its dot (fill rows above the first empty row)
    i = fills(f, o("i"))
    ys = sorted({y for _, y in i})
    gap = next(y for a, y in zip(ys, ys[1:]) if y != a + 1)
    new[0xFD] = ("i", {(x, y) for x, y in i if y >= gap})
    # İ: I with the Ö dot row, one dot centred
    xs, row = accent_dots(f, 0xD6, o("O"))
    I = fills(f, o("I"))
    new[0xDD] = ("I", I | {(round(center(I)), row)})

    for slot, (base, pts) in new.items():
        w = f["info"][o(base)][1]
        fnt.put(f, slot, render(pts, f["info"][slot][1], f["rowh"]))
        f["info"][slot][1] = w
    fnt.save(f, dst)
    return f

if __name__ == "__main__":
    for n in (0, 1, 2):
        f = build(f"font{n}_cp1252.fnt", f"font{n}_cp1254.fnt")
        for c in (0xF0, 0xFE, 0xFD, 0xD0, 0xDE, 0xDD):
            print(hex(c)); print("\n".join("".join("#" if v == 255 else "+" if v == 192 else "." for v in r) for r in fnt.glyph(f, c)))
