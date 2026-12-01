# Skigebiet Pitztaler Gletscher an der Bergstation: Lifte (Stützen, Seile, Stationen) nach OpenStreetMap
# (© OpenStreetMap-Mitwirkende, ODbL; Abfrage per Scripts/fetch_skiarea.ps1 -> SourceArt/Terrain/osm/skiarea.json),
# auf das Geländemodell gesetzt (Höhen wie build_terrain.py). Ausgabe:
#   SM_SkiLifts        Stützen, Seile mit Durchhang, Stationen (Ursprung = Haltepunkt Berg wie das Gelände)
#   SM_SkiGondola / SM_SkiChair / SM_SkiTbar / SM_SkiPlatter / SM_SkiHanger   Fahrbetriebsmittel (Ursprung = Klemme)
#   Source/Gletscherexpress/Game/GESkiLiftData.h   Seilschleifen je Lift (Blender-Koordinaten in m, + Bodenhöhe)
# Aufruf: blender -b --factory-startup -P build_skiarea.py -- <Ausgabeordner>
import json
import math
import os
import sys

import numpy as np
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import build_terrain as bt  # noqa: E402
import gx_blender as gx  # noqa: E402
from terrain_coords import wgs84_to_m28  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")
ROOT = bt.ROOT
OSM = os.path.join(ROOT, "SourceArt", "Terrain", "osm", "skiarea.json")
HEADER = os.path.join(ROOT, "Source", "Gletscherexpress", "Game", "GESkiLiftData.h")

# Lifttypen: Spurweite (Abstand Berg-/Talseil), Seilhöhe Station, Mindest-Stützenhöhe, Bodenfreiheit des Seils,
# größtes Stützenfeld, Durchhang je m Spannweite, Fahrgeschwindigkeit, Abstand der Fahrbetriebsmittel
KINDS = {
    "gondola": dict(kind=0, gauge=6.2, h_station=7.6, h_min=12.0, clear=10.5, span=320.0, sag=0.022, speed=6.0, spacing=72.0),
    "chair_lift": dict(kind=1, gauge=5.4, h_station=4.4, h_min=9.0, clear=6.8, span=220.0, sag=0.018, speed=4.0, spacing=30.0),
    "t-bar": dict(kind=2, gauge=2.6, h_station=6.0, h_min=7.0, clear=5.2, span=110.0, sag=0.008, speed=3.0, spacing=15.0),
    "platter": dict(kind=3, gauge=2.2, h_station=5.2, h_min=6.0, clear=4.6, span=80.0, sag=0.008, speed=2.5, spacing=11.0),
}
MAX_DIST = 2600.0        # Lifte mit einem Punkt näher als das an der Bergstation
FAR_HALF = 4300.0        # Geländemodell reicht ±4,4 km


def load_osm():
    with open(OSM, encoding="utf-8") as fh:
        data = json.load(fh)
    nodes = {e["id"]: e for e in data["elements"] if e["type"] == "node"}
    return data, nodes


def make_local(f, left):
    def local(lat, lon):
        e, n = wgs84_to_m28(lat, lon)
        d = np.array([e - bt.BERG[0], n - bt.BERG[1]])
        return float(d @ f), float(d @ left)
    return local


def ground(dem, href, x, y):
    x = np.atleast_1d(np.asarray(x, dtype=np.float64))
    y = np.atleast_1d(np.asarray(y, dtype=np.float64))
    coarse = (np.abs(x) > 1500.0) | (np.abs(y) > 1500.0)
    z_fine = bt.heights(dem, x, y, href, False)
    z_coarse = bt.heights(dem, x, y, href, True)
    return np.where(coarse, z_coarse, z_fine)


def compute_href(dem):
    f, left = bt.frame()
    tx, ty = bt.XC, bt.EXIT_Y1 + 7.0
    e = bt.BERG[0] + tx * f[0] + ty * left[0]
    n = bt.BERG[1] + tx * f[1] + ty * left[1]
    return float(bt.sample(dem, np.array([e]), np.array([n]))[0]) - bt.ZF


def densify(pts, max_span):
    """Zusätzliche Stützen in zu langen Feldern (OSM hat nicht bei jedem Lift alle Stützen)."""
    out = [pts[0]]
    for a, b in zip(pts[:-1], pts[1:]):
        d = math.hypot(b[0] - a[0], b[1] - a[1])
        n = max(1, int(math.ceil(d / max_span)))
        for i in range(1, n + 1):
            t = i / n
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
    # fast doppelte Punkte (Stationsgebäude in OSM) entfernen
    clean = [out[0]]
    for p in out[1:]:
        if math.hypot(p[0] - clean[-1][0], p[1] - clean[-1][1]) > 8.0:
            clean.append(p)
    return clean


def rope_span(a, b, sag, steps):
    """Seilpunkte zwischen zwei Auflagen (x, y, z) mit parabelförmigem Durchhang."""
    d = math.hypot(b[0] - a[0], b[1] - a[1])
    out = []
    for i in range(steps + 1):
        t = i / steps
        out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t,
                    a[2] + (b[2] - a[2]) * t - 4.0 * sag * d * t * (1.0 - t)))
    return out


def plan_lift(dem, href, pts, k):
    """Stützenhöhen so, dass das Seil überall die Bodenfreiheit hat. Rückgabe: Auflagepunkte (x, y, z, Höhe über Boden)."""
    g = ground(dem, href, [p[0] for p in pts], [p[1] for p in pts])
    h = np.full(len(pts), k["h_min"])
    h[0] = h[-1] = k["h_station"]
    for _ in range(12):
        changed = False
        for i in range(len(pts) - 1):
            a = (pts[i][0], pts[i][1], g[i] + h[i])
            b = (pts[i + 1][0], pts[i + 1][1], g[i + 1] + h[i + 1])
            span = math.hypot(b[0] - a[0], b[1] - a[1])
            steps = max(4, int(span / 5.0))
            r = rope_span(a, b, k["sag"], steps)
            gr = ground(dem, href, [p[0] for p in r], [p[1] for p in r])
            # nur das Feldinnere prüfen (an Stationen liegt das Seil tief)
            lack = 0.0
            for j in range(1, steps):
                tt = j / steps
                need = k["clear"] if 0.08 < tt < 0.92 else k["clear"] * 0.5
                lack = max(lack, need - (r[j][2] - gr[j]))
            if lack > 0.05:
                for idx in (i, i + 1):
                    if 0 < idx < len(pts) - 1:
                        h[idx] = min(h[idx] + lack + 0.3, 45.0)
                        changed = True
        if not changed:
            break
    return [(p[0], p[1], float(g[i] + h[i]), float(h[i])) for i, p in enumerate(pts)], g


def perp_at(pts, i):
    """Waagrechte Querrichtung (links) an Punkt i, gemittelt über die angrenzenden Felder."""
    ds = []
    if i > 0:
        ds.append(Vector((pts[i][0] - pts[i - 1][0], pts[i][1] - pts[i - 1][1], 0)).normalized())
    if i < len(pts) - 1:
        ds.append(Vector((pts[i + 1][0] - pts[i][0], pts[i + 1][1] - pts[i][1], 0)).normalized())
    d = sum(ds, Vector((0, 0, 0))).normalized()
    return d, Vector((-d.y, d.x, 0))


def build_tower(b, base, top, d, left, k):
    """Stütze: Rohrmast auf Betonfundament, Querjoch, Rollenbatterien unter beiden Seilen."""
    kind = k["kind"]
    half = k["gauge"] / 2
    r = (0.55, 0.36, 0.2, 0.17)[kind]
    foot = Vector((base[0], base[1], base[2]))
    head = Vector((top[0], top[1], top[2] - (0.9, 0.6, 0.35, 0.3)[kind]))
    rot = Matrix((d, left, Vector((0, 0, 1)))).transposed()
    fs = (2.6, 1.8, 1.0, 0.9)[kind]
    b.box(foot + Vector((0, 0, -0.6)), (fs, fs, 2.4), "MI_Concrete", rot)
    b.cylinder(foot + Vector((0, 0, 0.6)), head, r, "MI_GalvSteel", segs=14)
    # Steigleiter (nur Gondel/Sessel)
    if kind <= 1:
        for s in (-0.25, 0.25):
            p0 = foot + left * s - d * (r + 0.25) + Vector((0, 0, 1.5))
            p1 = head + left * s - d * (r + 0.25)
            b.cylinder(p0, p1, 0.025, "MI_GalvSteel", segs=6, caps=False)
    # Querjoch
    yoke = (0.6, 0.45, 0.25, 0.22)[kind]
    b.box(head + Vector((0, 0, yoke / 2)), (yoke, k["gauge"] + (1.6, 1.2, 0.5, 0.4)[kind], yoke), "MI_GalvSteel", rot)
    # Rollenbatterien (Balancier mit Rollen) unter beiden Seilen
    ln = (4.2, 2.8, 1.3, 1.0)[kind]
    for s in (-half, half):
        c = Vector((top[0], top[1], top[2])) + left * s
        b.box(c + Vector((0, 0, -0.32)), (ln, 0.18, 0.28), "MI_GalvSteel", rot)
        b.cylinder(c + Vector((0, 0, -0.32)), head + left * s + Vector((0, 0, yoke)), 0.07, "MI_GalvSteel", segs=6)
        n = (8, 6, 4, 3)[kind]
        for i in range(n):
            o = (i - (n - 1) / 2) * ln / n
            p = c + d * o + Vector((0, 0, -0.17))
            b.cylinder(p - left * 0.07, p + left * 0.07, 0.15, "MI_PanelDark", segs=10)


def build_station(b, end, d, left, k, g_end, top):
    """Station am Linienende: Gondel als Gebäude, sonst Antriebs-/Umlenkgestell mit Hütte.
    d zeigt von der Station in die Linie."""
    kind = k["kind"]
    half = k["gauge"] / 2
    e = Vector((end[0], end[1], g_end))
    rot = Matrix((d, left, Vector((0, 0, 1)))).transposed()
    rope_z = g_end + k["h_station"]
    wheel = e - d * (6.0 if kind == 0 else 1.5)
    if kind == 0:
        # Halle: 30 m lang, 15 m breit, Sockel Beton, Glasband, Flachdach; Seileinfahrt offen zur Linie
        c = e - d * 9.0
        b.box(c + Vector((0, 0, -1.0)), (30.0, 15.0, 4.0), "MI_Concrete", rot)          # Sockel bis unter das Gelände
        b.box(c + Vector((0, 0, 2.2)), (30.0, 15.0, 2.4), "MI_TrainGrey", rot)
        b.box(c + Vector((0, 0, 5.2)) - d * 0.3, (29.4, 14.4, 3.6), "MI_TrainGlass", rot)
        b.box(c + Vector((0, 0, 7.4)), (30.0, 15.0, 0.8), "MI_TrainGrey", rot)
        b.box(c + Vector((0, 0, 9.4)), (31.5, 16.5, 0.5), "MI_WhitePaint", rot)       # Dachkante
        for s in (-1, 1):
            b.box(c + left * s * 7.2 + Vector((0, 0, 8.6)), (30.0, 0.4, 1.8), "MI_TrainGrey", rot)
        # Stirnseite zur Linie: Rahmen um die Seileinfahrt
        f0 = c + d * 15.0
        b.box(f0 + Vector((0, 0, 8.6)), (0.4, 15.0, 1.8), "MI_TrainGrey", rot)
        for s in (-1, 1):
            b.box(f0 + left * s * 6.0 + Vector((0, 0, 4.0)), (0.4, 3.0, 8.0), "MI_TrainGrey", rot)
        b.cylinder(wheel + Vector((0, 0, k["h_station"] - 0.3)), wheel + Vector((0, 0, k["h_station"] + 0.3)), half,
                   "MI_PanelDark", segs=24)
    else:
        # Antriebs-/Umlenkscheibe auf Stahlgestell, Bedienhütte daneben
        wz = rope_z
        b.cylinder(wheel + Vector((0, 0, wz - g_end - 0.15)), wheel + Vector((0, 0, wz - g_end + 0.15)), half, "MI_RedPaint", segs=24)
        for s in (-1, 1):
            b.cylinder(wheel + left * s * 0.6 + Vector((0, 0, -1.0)), wheel + left * s * 0.3 + Vector((0, 0, wz - g_end - 0.2)),
                       0.16 if kind == 1 else 0.11, "MI_GalvSteel", segs=10)
        b.box(wheel + Vector((0, 0, wz - g_end + 0.55)), (1.2, 1.2, 0.8), "MI_TrainGrey", rot)    # Antrieb/Spanngewicht
        hut = e - d * 2.5 + left * (half + 3.2)
        b.box(hut + Vector((0, 0, 0.3)), (3.0, 2.6, 3.4), "MI_Wood", rot)
        b.box(hut + Vector((0, 0, 2.15)), (3.4, 3.0, 0.3), "MI_TrainGrey", rot)
        b.box(hut + Vector((0, 0, 1.0)) + left * -1.31, (2.0, 0.02, 0.9), "MI_TrainGlass", rot)
        if kind == 1:
            # Einstiegsbereich mit Überdachung (Sessellift)
            b.box(e - d * 1.0 + Vector((0, 0, wz - g_end + 1.2)), (6.0, k["gauge"] + 3.0, 0.3), "MI_TrainGrey", rot)
    return wheel + Vector((0, 0, k["h_station"]))


def piste_poles(b, data, nodes, local, dem, href):
    """Pistenmarkierungen: Stangen alle 40 m entlang der Pistenränder (OSM-Pistenflächen), Farbe nach Schwierigkeit
    (blau leicht, rot mittel, schwarz schwer), mit Reflektorkappe; nur im Nahbereich (±1,4 km)."""
    color = {"novice": "MI_SignBlue", "easy": "MI_SignBlue", "intermediate": "MI_RedPaint", "advanced": "MI_KnobBlack"}
    count = 0
    for e in data["elements"]:
        t = e.get("tags", {})
        if e["type"] != "way" or t.get("piste:type") != "downhill" or t.get("piste:difficulty") not in color:
            continue
        closed = e["nodes"][0] == e["nodes"][-1] or t.get("area") == "yes"
        if not closed:
            continue
        pts = [local(nodes[n]["lat"], nodes[n]["lon"]) for n in e["nodes"] if n in nodes]
        mat = color[t["piste:difficulty"]]
        carry = 0.0
        for (ax, ay), (bx_, by_) in zip(pts[:-1], pts[1:]):
            seg = math.hypot(bx_ - ax, by_ - ay)
            d = 40.0 - carry
            while d <= seg:
                x = ax + (bx_ - ax) * d / seg
                y = ay + (by_ - ay) * d / seg
                if max(abs(x), abs(y)) < 1400.0 and math.hypot(x - 15.0, y - 35.0) > 25.0:   # nicht auf der Terrasse
                    z = float(ground(dem, href, [x], [y])[0])
                    b.cylinder((x, y, z - 0.3), (x, y, z + 1.6), 0.03, mat, segs=6)
                    b.cylinder((x, y, z + 1.6), (x, y, z + 1.75), 0.032, "MI_YellowMark", segs=6)
                    count += 1
                d += 40.0
            carry = (carry + seg) % 40.0
    print("Pistenmarkierungen:", count)


def gondola_mesh():
    """8er-Kabine (Ursprung Klemme): Gehänge, gewölbtes Dach mit Lüftungshutze, Fensterband ringsum, bauchiger
    Kabinenkörper (unten eingezogen), Türfugen beidseitig, Bodenwanne."""
    b = gx.Builder("SM_SkiGondola")
    b.box((0, 0, 0), (0.6, 0.3, 0.35), "MI_GalvSteel")                         # Klemme
    b.cylinder((0, 0, -0.1), (0.3, 0, -1.0), 0.06, "MI_GalvSteel", segs=8)
    b.cylinder((0.3, 0, -1.0), (0.3, 0, -2.85), 0.06, "MI_GalvSteel", segs=8)
    b.box((0.3, 0, -2.9), (1.4, 0.18, 0.1), "MI_GalvSteel")                    # Gehänge-Joch

    def ring(z, hx, hy, ch):
        """Rechteck mit abgeschrägten Ecken (8 Punkte) in Höhe z."""
        return [Vector(p) for p in ((hx, hy - ch, z), (hx - ch, hy, z), (-hx + ch, hy, z), (-hx, hy - ch, z),
                                    (-hx, -hy + ch, z), (-hx + ch, -hy, z), (hx - ch, -hy, z), (hx, -hy + ch, z))]
    # Querschnittsstufen von unten nach oben: (z, halbe Länge, halbe Breite, Fase, Material des Bands darüber)
    stations = [(-5.3, 0.82, 0.74, 0.25, "MI_RedPaint"), (-4.95, 1.02, 0.94, 0.28, "MI_RedPaint"),
                (-4.25, 1.06, 0.98, 0.3, "MI_TrainGlass"), (-3.3, 1.02, 0.94, 0.3, "MI_RedPaint"),
                (-3.12, 0.92, 0.84, 0.28, "MI_TrainGrey"), (-2.98, 0.6, 0.5, 0.18, None)]
    rings = [ring(z, hx, hy, ch) for z, hx, hy, ch, _ in stations]
    for k in range(len(rings) - 1):
        mat = stations[k][4]
        for i in range(8):
            j = (i + 1) % 8
            b.face([rings[k][i], rings[k][j], rings[k + 1][j], rings[k + 1][i]], mat)
    b.face(list(reversed(rings[0])), "MI_PanelDark")                              # Boden
    b.face(rings[-1], "MI_TrainGrey")                                             # Dach
    b.box((0.0, 0, -2.93), (0.5, 0.36, 0.1), "MI_TrainGrey")                      # Lüftungshutze
    for sy in (-1, 1):                                                            # Türfugen + Griffleiste
        for dx in (-0.42, 0.0, 0.42):
            b.box((dx, sy * 0.985, -4.1), (0.012, 0.012, 1.6), "MI_KnobBlack")
        b.box((0.0, sy * 0.99, -4.35), (0.3, 0.01, 0.03), "MI_Stainless")
    b.box((0.0, 0, -4.27), (2.14, 2.0, 0.04), "MI_KnobBlack")                    # Fensterrahmen unten
    return b.finish()


def chair_mesh():
    b = gx.Builder("SM_SkiChair")
    b.box((0, 0, 0), (0.5, 0.25, 0.3), "MI_GalvSteel")
    b.cylinder((0, 0, -0.1), (0, 0, -2.6), 0.05, "MI_GalvSteel", segs=8)
    b.cylinder((0, 0, -2.6), (-0.35, 0, -3.0), 0.05, "MI_GalvSteel", segs=8)
    b.box((-0.35, 0, -3.02), (0.1, 2.5, 0.08), "MI_GalvSteel")                 # Querträger
    b.box((-0.05, 0, -3.35), (0.55, 2.5, 0.1), "MI_PanelDark")                 # Sitzfläche
    b.box((-0.36, 0, -3.0), (0.08, 2.5, 0.65), "MI_PanelDark")                 # Lehne
    for y in (-1.27, 1.27):
        b.box((-0.05, y, -3.15), (0.55, 0.05, 0.05), "MI_GalvSteel")           # Armlehnen
    b.cylinder((0.5, -1.25, -2.6), (0.5, 1.25, -2.6), 0.025, "MI_GalvSteel", segs=6, caps=False)   # Schließbügel (offen)
    b.cylinder((-0.3, -1.25, -2.6), (0.5, -1.25, -2.6), 0.025, "MI_GalvSteel", segs=6, caps=False)
    b.cylinder((-0.3, 1.25, -2.6), (0.5, 1.25, -2.6), 0.025, "MI_GalvSteel", segs=6, caps=False)
    return b.finish()


def tbar_mesh(name, platter):
    """Federkasten + Ende (T-Bügel oder Teller); die Zugleine dazwischen ist SM_SkiHanger (Einheitslänge 1 m)."""
    b = gx.Builder(name)
    b.box((0, 0, 0), (0.3, 0.16, 0.2), "MI_GalvSteel")
    b.cylinder((0, 0, -0.1), (0, 0, -0.75), 0.09 if platter else 0.11, "MI_RedPaint" if not platter else "MI_YellowMark", segs=10)
    return b.finish()


def tbar_end_mesh(name, platter):
    b = gx.Builder(name)
    if platter:
        b.cylinder((0, 0, 0), (0, 0, -0.7), 0.02, "MI_PanelDark", segs=6, caps=False)
        b.cylinder((0, 0, -0.7), (0, 0, -0.76), 0.1, "MI_PanelDark", segs=16)
    else:
        b.cylinder((0, 0, 0), (0, 0, -0.35), 0.025, "MI_GalvSteel", segs=6, caps=False)
        b.cylinder((0, -0.5, -0.35), (0, 0.5, -0.35), 0.035, "MI_PanelDark", segs=8)
    return b.finish()


def hanger_mesh():
    b = gx.Builder("SM_SkiHanger")
    b.cylinder((0, 0, 0), (0, 0, -1.0), 0.008, "MI_Cable", segs=6, caps=False)
    return b.finish()


def main():
    gx.reset_scene()
    dem = bt.load_dem()
    href = compute_href(dem)
    f, left2 = bt.frame()
    local = make_local(f, left2)
    data, nodes = load_osm()
    b = gx.Builder("SM_SkiLifts")
    lifts = []
    for e in data["elements"]:
        t = e.get("tags", {})
        if e["type"] != "way" or t.get("aerialway") not in KINDS:
            continue
        pts = [local(nodes[n]["lat"], nodes[n]["lon"]) for n in e["nodes"] if n in nodes]
        if len(pts) < 2:
            continue
        if min(math.hypot(x, y) for x, y in pts) > MAX_DIST or max(max(abs(x), abs(y)) for x, y in pts) > FAR_HALF:
            continue
        k = KINDS[t["aerialway"]]
        pts = densify(pts, k["span"])
        g0 = ground(dem, href, [pts[0][0], pts[-1][0]], [pts[0][1], pts[-1][1]])
        if g0[0] > g0[1]:
            pts.reverse()                     # immer von der Talstation zur Bergstation
        sup, g = plan_lift(dem, href, pts, k)
        name = t.get("name", "Lift")
        print("Lift %-22s %-10s %5.0f m, %2d Stützen, Höhen %s" % (
            name, t["aerialway"], sum(math.hypot(b2[0] - a[0], b2[1] - a[1]) for a, b2 in zip(pts[:-1], pts[1:])),
            len(pts) - 2, " ".join("%.0f" % s[3] for s in sup[1:-1])))
        half = k["gauge"] / 2
        # Stützen
        for i in range(1, len(sup) - 1):
            d, lf = perp_at(pts, i)
            build_tower(b, (sup[i][0], sup[i][1], float(g[i])), sup[i], d, lf, k)
        # Stationen (d zeigt in die Linie); Seil läuft in der Station auf Stationshöhe um die Scheibe
        d0, l0 = perp_at(pts, 0)
        dn, ln_ = perp_at(pts, len(pts) - 1)
        w0 = build_station(b, pts[0], d0, l0, k, float(g[0]), sup[0])
        w1 = build_station(b, pts[-1], -dn, -ln_, k, float(g[-1]), sup[-1])
        # Seilschleife: Bergseil rechts (bergwärts gesehen) hinauf, Talseil links hinunter
        nodes_up = [Vector((w0.x, w0.y, w0.z))] + [Vector(s[:3]) for s in sup] + [Vector((w1.x, w1.y, w1.z))]
        perps = [l0] + [perp_at(pts, i)[1] for i in range(len(pts))] + [ln_]

        def side(sign):
            line = []
            for i in range(len(nodes_up) - 1):
                a = nodes_up[i] + perps[i] * sign * half
                c = nodes_up[i + 1] + perps[i + 1] * sign * half
                span = (c - a).xy.length
                sag = 0.0 if i == 0 or i == len(nodes_up) - 2 else k["sag"]
                seg = rope_span(tuple(a), tuple(c), sag, max(2, int(span / 8.0)))
                line.extend(seg if not line else seg[1:])
            return line
        up = side(-1.0)
        down = list(reversed(side(1.0)))

        def arc(center, p_from, p_to, outward):
            out = []
            for j in range(1, 8):
                a = math.pi * j / 8
                v = (Vector(p_from) - center) * math.cos(a) + outward * half * math.sin(a)
                out.append(tuple(center + v))
            return out
        loop = up + arc(w1, up[-1], down[0], -(-dn)) + down + arc(w0, down[-1], up[0], -d0)
        for line in (up, down):
            b.polyline_tube([Vector(p) for p in line], 0.028 if k["kind"] <= 1 else 0.018, "MI_RopeSteel", segs=6)
        gl = ground(dem, href, [p[0] for p in loop], [p[1] for p in loop])
        lifts.append((name, k, loop, gl, len(up)))
    piste_poles(b, data, nodes, local, dem, href)
    obj = b.finish()
    objs = [obj, gondola_mesh(), chair_mesh(), tbar_mesh("SM_SkiTbar", False), tbar_mesh("SM_SkiPlatter", True),
            tbar_end_mesh("SM_SkiTbarEnd", False), tbar_end_mesh("SM_SkiPlatterEnd", True), hanger_mesh()]
    for o in objs:
        gx.export_fbx(o, OUT)
    write_header(lifts)


def write_header(lifts):
    lines = [
        "// Erzeugt von Scripts/blender/build_skiarea.py – nicht von Hand ändern.",
        "// Seilschleifen der Lifte am Pitztaler Gletscher (OpenStreetMap, ODbL) in Blender-Koordinaten [m]:",
        "// Ursprung Haltepunkt Berg, X waagrecht bergwärts, Y links (Unreal -Y), Z lotrecht; vierter Wert = Bodenhöhe.",
        "#pragma once",
        "",
        "namespace GESkiLiftData",
        "{",
        "\tstruct FLift",
        "\t{",
        "\t\tconst char* Name;",
        "\t\tint Kind;            // 0 Gondel, 1 Sessel, 2 Schlepplift (T-Bügel), 3 Tellerlift",
        "\t\tdouble Speed;        // m/s",
        "\t\tdouble Spacing;      // m zwischen den Fahrbetriebsmitteln",
        "\t\tint First;           // erster Punkt in Points",
        "\t\tint Count;           // Punkte der geschlossenen Schleife",
        "\t\tint UpCount;         // davon Bergfahrt (Bügel gespannt)",
        "\t};",
        "",
        "\tinline constexpr double Points[][4] = {",
    ]
    first = 0
    defs = []
    for name, k, loop, gl, n_up in lifts:
        for p, gz in zip(loop, gl):
            lines.append("\t\t{%.2f, %.2f, %.2f, %.2f}," % (p[0], p[1], p[2], gz))
        safe = name.replace('"', "'").encode("ascii", "replace").decode("ascii")
        defs.append('\t\t{"%s", %d, %.1f, %.1f, %d, %d, %d},' % (safe, k["kind"], k["speed"], k["spacing"], first, len(loop), n_up))
        first += len(loop)
    lines += ["\t};", "", "\tinline constexpr FLift Lifts[] = {"] + defs + ["\t};", "}", ""]
    with open(HEADER, "w", encoding="utf-8", newline="\r\n") as fh:
        fh.write("\n".join(lines))
    print("Header geschrieben:", HEADER, "Lifte:", len(lifts), "Punkte:", first)


main()
