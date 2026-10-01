#!/usr/bin/env python3
# Draws the DMG window background: drag arrow between the app and Applications icons,
# and the three first-run steps for an unsigned app (Gatekeeper "could not verify" dialog).
#
# usage: dmg_background.py <out.png> <scale>   (scale 1 = 640x480 points, 2 = retina)
import sys
from PIL import Image, ImageDraw, ImageFont

W, H = 640, 480
APP_X, APPS_X, ICON_Y = 170, 470, 150  # icon centers, keep in sync with build.sh
STEPS = [
    ("Counter-Strike'ı Uygulamalar klasörüne sürükle.", None),
    ("Açarken “Açılmadı” uyarısı çıkarsa", "Bitti'ye bas."),
    ("Sistem Ayarları › Gizlilik ve Güvenlik", "en alttaki Yine de Aç'a bas. Sadece ilk sefer."),
]
INK, MUTED, ACCENT, BG, CARD = (28, 30, 33), (95, 99, 105), (232, 140, 20), (246, 245, 242), (255, 255, 255)

out, s = sys.argv[1], int(sys.argv[2])
font = lambda size, bold=False: ImageFont.truetype(
    "/System/Library/Fonts/Supplemental/Arial Bold.ttf" if bold else "/System/Library/Fonts/Supplemental/Arial.ttf", size * s)
S = lambda *v: tuple(int(x * s) for x in v)

img = Image.new("RGB", S(W, H), BG)
d = ImageDraw.Draw(img)

d.text(S(W / 2, 34), "Counter-Strike 1.6  ·  ufoBot Türkçe", font=font(20, True), fill=INK, anchor="mm")

# drag arrow between the two icons
y = ICON_Y
d.line(S(APP_X + 70, y, APPS_X - 82, y), fill=ACCENT, width=6 * s)
d.polygon([S(APPS_X - 66, y), S(APPS_X - 86, y - 13), S(APPS_X - 86, y + 13)], fill=ACCENT)

# steps
top = 262
for i, (line1, line2) in enumerate(STEPS):
    y0 = top + i * 70
    d.rounded_rectangle(S(40, y0, W - 40, y0 + 58), radius=12 * s, fill=CARD, outline=(226, 224, 219), width=s)
    d.ellipse(S(56, y0 + 13, 88, y0 + 45), fill=ACCENT)
    d.text(S(72, y0 + 29), str(i + 1), font=font(17, True), fill=(255, 255, 255), anchor="mm")
    if line2:
        d.text(S(104, y0 + 19), line1, font=font(15, True), fill=INK, anchor="lm")
        d.text(S(104, y0 + 40), line2, font=font(14), fill=MUTED, anchor="lm")
    else:
        d.text(S(104, y0 + 29), line1, font=font(15, True), fill=INK, anchor="lm")

img.save(out, dpi=(72 * s, 72 * s))
