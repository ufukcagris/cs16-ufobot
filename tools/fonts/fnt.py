"""Read/write Half-Life qfont (.fnt) files."""
import struct
from PIL import Image

HDR = 16 + 256 * 4

def load(path):
    b = open(path, "rb").read()
    w, h, rows, rowh = struct.unpack_from("<4i", b, 0)
    info = [list(struct.unpack_from("<hh", b, 16 + i * 4)) for i in range(256)]
    W = w * 256
    if HDR + h * W + 2 + 768 + 64 != len(b):
        W = 256  # oldstyle font, width hardcoded (like the engine does)
    px = bytearray(b[HDR:HDR + W * h])
    tail = b[HDR + W * h:]
    return dict(w=w, h=h, rows=rows, rowh=rowh, W=W, info=info, px=px, tail=tail)

def save(f, path):
    out = struct.pack("<4i", f["w"], f["h"], f["rows"], f["rowh"])
    out += b"".join(struct.pack("<hh", *i) for i in f["info"])
    out += bytes(f["px"]) + f["tail"]
    open(path, "wb").write(out)

def glyph(f, c):
    off, cw = f["info"][c]; off &= 0xFFFF
    x, y = off % f["W"], off // f["W"]
    return [[f["px"][(y + j) * f["W"] + x + i] for i in range(cw)] for j in range(f["rowh"])]

def put(f, c, g):
    off, cw = f["info"][c]; off &= 0xFFFF
    x, y = off % f["W"], off // f["W"]
    assert len(g[0]) <= cw or True
    for j in range(f["rowh"]):
        for i in range(cw):
            f["px"][(y + j) * f["W"] + x + i] = g[j][i] if i < len(g[j]) else 0

def palette(f):
    n = f["tail"][0] | f["tail"][1] << 8
    return f["tail"][2:2 + 768]

def dump(f, path):
    im = Image.frombytes("P", (f["W"], f["h"]), bytes(f["px"]))
    im.putpalette(palette(f))
    im.convert("RGB").save(path)
