# Schilder-Atlas für die Stationen (Pillow): Leuchtplakate (Bilder aus dem Spiel, Scripts/poster_src), Wegweiser,
# Stationsnamen, Fluchtweg, Feuerlöscher, Zifferblatt der Bahnhofsuhr, Abfahrtsanzeige.
# Ausgabe: SourceArt/Textures/T_signs_diff.jpg (4096 x 4096) und SourceArt/Textures/signs_layout.json (UV-Rechtecke je
# Schild, von build_world.py gelesen). Aufruf: python Scripts/make_signs.py
import json
import math
import os

from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Scripts", "poster_src")
OUT = os.path.join(ROOT, "SourceArt", "Textures")
N = 4096
BLUE = (24, 62, 122)
GREEN = (0, 128, 72)
RED = (190, 24, 30)
WHITE = (245, 247, 250)
AMBER = (255, 176, 40)
FONT = "C:/Windows/Fonts/bahnschrift.ttf"
FONT_B = "C:/Windows/Fonts/arialbd.ttf"

atlas = Image.new("RGB", (N, N), (20, 22, 26))
draw = ImageDraw.Draw(atlas)
layout = {}


def font(size, bold=False):
    try:
        return ImageFont.truetype(FONT_B if bold else FONT, size)
    except OSError:
        return ImageFont.load_default()


def put(name, x, y, w, h):
    layout[name] = [x / N, y / N, (x + w) / N, (y + h) / N]


def arrow(d, cx, cy, s, color, direction=0.0):
    """Pfeil (Wegweiser): direction in Grad, 0 = nach rechts."""
    pts = [(-0.5, -0.12), (0.1, -0.12), (0.1, -0.35), (0.5, 0.0), (0.1, 0.35), (0.1, 0.12), (-0.5, 0.12)]
    a = math.radians(direction)
    out = [(cx + s * (px * math.cos(a) - py * math.sin(a)), cy + s * (px * math.sin(a) + py * math.cos(a))) for px, py in pts]
    d.polygon(out, fill=color)


def runner(d, cx, cy, s, color):
    """Laufende Figur (Fluchtweg), stark vereinfacht."""
    w = max(3, int(s * 0.09))
    d.ellipse([cx + 0.05 * s - 0.09 * s, cy - 0.42 * s - 0.09 * s, cx + 0.05 * s + 0.09 * s, cy - 0.42 * s + 0.09 * s], fill=color)
    for a, b in (((0.0, -0.3), (-0.1, 0.05)), ((-0.1, 0.05), (0.15, 0.4)), ((-0.1, 0.05), (-0.35, 0.3)),
                 ((-0.05, -0.2), (0.25, -0.05)), ((-0.05, -0.2), (-0.3, -0.15)), ((-0.35, 0.3), (-0.45, 0.25))):
        d.line([(cx + a[0] * s, cy + a[1] * s), (cx + b[0] * s, cy + b[1] * s)], fill=color, width=w)


def sign(name, x, y, w, h, text, bg=BLUE, fg=WHITE, arrow_dir=None, size=None, pict=None):
    draw.rectangle([x, y, x + w - 1, y + h - 1], fill=bg)
    draw.rectangle([x + 6, y + 6, x + w - 7, y + h - 7], outline=fg, width=4)
    tx = x + 40
    if arrow_dir is not None:
        arrow(draw, x + h * 0.55, y + h / 2, h * 0.7, fg, arrow_dir)
        tx = x + h * 1.1
    if pict == "runner":
        runner(draw, x + w - h * 0.6, y + h / 2, h * 0.75, fg)
    avail = (x + w - (h * 1.2 if pict else 40)) - tx
    sz = size or int(h * 0.36)
    f = font(sz)
    tb = draw.textbbox((0, 0), text, font=f)
    while tb[2] - tb[0] > avail and sz > 20:                  # Schrift einpassen
        sz -= 2
        f = font(sz)
        tb = draw.textbbox((0, 0), text, font=f)
    draw.text((tx, y + (h - (tb[3] - tb[1])) / 2 - tb[1]), text, font=f, fill=fg)
    put(name, x, y, w, h)


def poster(name, x, y, w, h, src, title, sub):
    img = Image.open(os.path.join(SRC, src + ".jpg")).convert("RGB")
    ih = int(h * 0.78)
    s = max(w / img.width, ih / img.height)
    img = img.resize((int(img.width * s) + 1, int(img.height * s) + 1), Image.LANCZOS)
    ox, oy = (img.width - w) // 2, (img.height - ih) // 2
    atlas.paste(img.crop((ox, oy, ox + w, oy + ih)), (x, y))
    draw.rectangle([x, y + ih, x + w - 1, y + h - 1], fill=BLUE)
    draw.text((x + 34, y + ih + 18), title, font=font(int(h * 0.085)), fill=WHITE)
    draw.text((x + 36, y + ih + 18 + int(h * 0.1)), sub, font=font(int(h * 0.045)), fill=(190, 205, 230))
    # Logo-Streifen oben
    draw.rectangle([x, y, x + w - 1, y + 46], fill=(14, 20, 32))
    draw.text((x + 24, y + 8), "PITZTALER GLETSCHERBAHN", font=font(30), fill=WHITE)
    put(name, x, y, w, h)


def clock(name, x, y, s):
    draw.rectangle([x, y, x + s - 1, y + s - 1], fill=(30, 32, 36))
    c = s / 2
    draw.ellipse([x + 8, y + 8, x + s - 9, y + s - 9], fill=WHITE)
    for i in range(60):
        a = math.radians(i * 6)
        r0 = c * (0.78 if i % 5 == 0 else 0.86)
        r1 = c * 0.92
        wdt = 14 if i % 5 == 0 else 5
        draw.line([(x + c + r0 * math.sin(a), y + c - r0 * math.cos(a)), (x + c + r1 * math.sin(a), y + c - r1 * math.cos(a))],
                  fill=(10, 10, 12), width=wdt)
    put(name, x, y, s, s)


def board(name, x, y, w, h):
    """Abfahrtsanzeige (LED-Matrix, statisch): Ziel, Fahrzeit."""
    draw.rectangle([x, y, x + w - 1, y + h - 1], fill=(6, 6, 8))
    f = font(int(h * 0.26))
    draw.text((x + 30, y + 22), "Gletscherexpress", font=f, fill=AMBER)
    draw.text((x + 30, y + 22 + int(h * 0.36)), "Gletscher 2.840 m  ·  Fahrzeit 7 Min.", font=font(int(h * 0.19)), fill=AMBER)
    for i in range(0, w, 6):                                     # LED-Raster
        draw.line([(x + i, y), (x + i, y + h)], fill=(0, 0, 0), width=1)
    put(name, x, y, w, h)


# Leuchtplakate 1024 x 640 (16:10)
P = [("poster_ski", "skigebiet", "Skigebiet Pitztaler Gletscher", "Lifte und Pisten direkt an der Bergstation"),
     ("poster_wildspitz", "wildspitzbahn", "Wildspitzbahn", "Vom Gletscher auf 3.440 m"),
     ("poster_sessel", "sessellift", "Gletschersee", "Sessellift direkt an der Bergstation"),
     ("poster_terrasse", "terrasse", "Willkommen am Gletscher", "2.840 m über dem Meer"),
     ("poster_halle", "halle", "Gletscherexpress", "3,8 km im Tunnel · 1.100 Höhenmeter · 7 Minuten")]
for i, (n, src, t, s) in enumerate(P):
    poster(n, (i % 4) * 1024, (i // 4) * 640, 1024, 640, src, t, s)
# Wegweiser und Hinweise 1024 x 256
S = [("sign_ausgang_tal", "Ausgang · Kassa · Parkplatz", 0, None),
     ("sign_ausgang_berg", "Ausgang · Gletscher · Skigebiet", 0, None),
     ("sign_ausgang_berg_l", "Ausgang · Gletscher · Skigebiet", 180, None),
     ("sign_einstieg", "Einstieg Gletscherexpress", 90, None),
     ("sign_ausstieg", "Ausstieg · bitte Ausgang folgen", 90, None),
     ("sign_name_tal", "Talstation Mittelberg  1.740 m", None, None),
     ("sign_name_berg", "Bergstation Gletscher  2.840 m", None, None),
     ("sign_linie", "Bitte hinter der gelben Linie warten", None, None),
     ("sign_leitstand", "Leitstand · Kein Zutritt", None, None),
     ("sign_ausgang_tal_l", "Ausgang · Kassa · Parkplatz", 180, None)]
y0 = 1280
for i, (n, t, a, p) in enumerate(S):                           # 2048 x 256 (8:1, z. B. 2,4 x 0,3 m)
    sign(n, (i % 2) * 2048, y0 + (i // 2) * 256, 2048, 256, t, arrow_dir=a, size=130)
y1 = y0 + 5 * 256
sign("sign_notausgang", 0, y1, 1024, 256, "Notausgang", bg=GREEN, arrow_dir=0, pict="runner", size=90)
sign("sign_notausgang_l", 1024, y1, 1024, 256, "Notausgang", bg=GREEN, arrow_dir=180, pict="runner", size=90)
sign("sign_feuer", 2048, y1, 512, 256, "Feuerlöscher", bg=RED, size=64)
sign("sign_notruf", 2560, y1, 512, 256, "Notruf  SOS", bg=RED, size=70)
clock("clock_face", 3072, y1, 512)
board("board", 0, y1 + 512, 2048, 384)
# gelbe Wegweiser im Skigebiet (Bergstation außen), 2048 x 192, Pfeil nach rechts bzw. links
YEL = (250, 204, 20)
BLK = (20, 20, 20)
W = [("way_wildspitz", "Wildspitzbahn  3.440 m", 0), ("way_gletschersee", "Gletschersee-Sessellift", 180),
     ("way_brunnenkogel", "Brunnenkogellift", 0), ("way_mittagskogel", "Mittagskogel", 180),
     ("way_talabfahrt", "Talabfahrt (nur bei Freigabe)", 180)]
for i, (n, t, a_) in enumerate(W):
    sign(n, 2048, 3072 + i * 192, 2048, 192, t, bg=YEL, fg=BLK, arrow_dir=a_, size=110)
os.makedirs(OUT, exist_ok=True)
atlas.save(os.path.join(OUT, "T_signs_diff.jpg"), quality=92)
with open(os.path.join(OUT, "signs_layout.json"), "w", encoding="utf-8") as fh:
    json.dump(layout, fh, indent=1)
print("Schilder-Atlas:", len(layout), "Einträge")
