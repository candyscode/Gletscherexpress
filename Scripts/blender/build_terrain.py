# Gelände um die Bergstation aus dem Laserscan-Geländemodell des Landes Tirol (DGM 5 m, CC BY 4.0 AT,
# Quelle: Land Tirol - data.tirol.gv.at, WCS gis.tirol.gv.at Service_Public/terrain, Coverage Gelaendemodell_5m_M28).
# Rohdaten: SourceArt/Terrain/dgm5_pitztal.tif (2000 x 2000, 5 m, MGI GK M28, Ursprung Süd-West E 36625 / N 193800).
# Ausgabe: SM_TerrainNear (±1,5 km, 5 m) und SM_TerrainFar (±4,4 km, 20 m, unter dem Nahbereich 2 m abgesenkt).
# Koordinaten wie build_world.py: Ursprung = Haltepunkt Berg (Schienenhöhe), X = waagrecht bergwärts entlang der
# Strecke, Blender +Y = Unreal -Y (Bahnsteigseite, links bergwärts), Z = lotrecht.
# Aufruf: blender -b --factory-startup -P build_terrain.py -- <Ausgabeordner>
import math
import os
import sys

import bmesh
import bpy
import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import gx_blender as gx  # noqa: E402
from terrain_coords import wgs84_to_m28  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")
ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
DEM = os.path.join(ROOT, "SourceArt", "Terrain", "dgm5_pitztal.tif")
DEM_E0, DEM_N0, DEM_RES = 36625.0, 193800.0, 5.0
SA, CA = gx.SIN_A, gx.COS_A

# Stationen (OpenStreetMap, Weg 29006128 "Gletscherexpress"): Endpunkte der Standseilbahn
BERG = wgs84_to_m28(46.9269601, 10.8796103)
TAL = wgs84_to_m28(46.9583193, 10.8714481)

# Bergstation-Ausgang (wie build_world.py): Stollen bis Blender-Y 27, Terrasse davor
EXIT_U, EXIT_Y1, EXIT_H = 15.75, 27.0, 2.8
STEP_ABOVE_RAIL = 1.28
ZF = EXIT_U * SA + STEP_ABOVE_RAIL            # Fußboden Stollen/Terrasse über Schiene Berg
XC = EXIT_U * CA
TERRACE = (XC - 9.0, XC + 9.0, EXIT_Y1, EXIT_Y1 + 14.0)   # x0, x1, y0, y1
# Feines Geländestück um Ausgang und Terrasse (0,5 m): eine Rasterzeile liegt genau an der Fassadenaußenseite
# (Blender-Y 27,4), die nächste 0,5 m dahinter - der Sprung von der Stollenüberdeckung auf die Terrasse liegt so in
# der Fassade statt im Gehbereich (5-m-Raster: Schräge bis 1,7 m hoch hinter der Glastür, Prüflauf Laufwege).
EXIT_PATCH_C, EXIT_PATCH_HALF, EXIT_PATCH_STEP = (XC, EXIT_Y1 + 0.4), 40.0, 0.5
EXIT_DOOR_HALF = 3.5 / 2 + 0.3                # Türdurchgang in der Fassade (build_world.py EXIT_W/2 + 0,3)

# Talstation im Spiel (SimParams: Schräglänge 3786 m, 1100 m Höhe) relativ zum Haltepunkt Berg
L_GAME = 3786.0
TAL_X = -L_GAME * CA
TAL_Z = -L_GAME * SA
TAL_HALL_U0 = -24.0                       # Stirnwand Talhalle (build_world.py TAL_U0)
TAL_ENTR_D = 26.0                         # Eingangsgebäude (build_world.py)
TAL_ENTR_Y = (-4.2, 14.0)
TAL_FLOOR = TAL_Z + TAL_HALL_U0 * SA + STEP_ABOVE_RAIL
TAL_X0 = TAL_X + TAL_HALL_U0 * CA         # Stirnwand
TAL_XE = TAL_X0 - TAL_ENTR_D              # Fassade
PARK = (TAL_XE - 48.6, TAL_XE, -30.0, 40.0)
TAL_PATCH_C, TAL_PATCH_HALF = TAL_XE - 10.0, 350.0
MH_U1 = 40.0                              # Tunnelportal am Ende der Maschinenhalle (build_world.py)
TAL_PORTAL_X = TAL_X + MH_U1 * CA
HALL_Y = (-6.15, 9.15)                    # Talhalle/Maschinenhalle samt Außenhülle (Blender-Y)


def load_dem():
    img = bpy.data.images.load(DEM)
    img.colorspace_settings.name = "Non-Color"
    w, h = img.size
    px = np.empty(w * h * 4, dtype=np.float32)
    img.pixels.foreach_get(px)
    return px.reshape(h, w, 4)[:, :, 0].astype(np.float64)   # Zeile 0 = Süden


def sample(dem, e, n):
    """Bilineare Höhe [m] an Rechts-/Hochwerten (Arrays)."""
    h, w = dem.shape
    c = np.clip((e - DEM_E0) / DEM_RES - 0.5, 0, w - 1.001)
    r = np.clip((n - DEM_N0) / DEM_RES - 0.5, 0, h - 1.001)
    c0, r0 = np.floor(c).astype(int), np.floor(r).astype(int)
    fc, fr = c - c0, r - r0
    return (dem[r0, c0] * (1 - fc) * (1 - fr) + dem[r0, c0 + 1] * fc * (1 - fr) +
            dem[r0 + 1, c0] * (1 - fc) * fr + dem[r0 + 1, c0 + 1] * fc * fr)


def frame():
    f = np.array([BERG[0] - TAL[0], BERG[1] - TAL[1]])
    f /= np.linalg.norm(f)
    left = np.array([-f[1], f[0]])
    return f, left


def tal_shift(gx_, gy_):
    """Im Spiel liegt die Talstation 'd' m weiter talwärts als real -> im Talbereich versetzt abtasten
    (volle Verschiebung im Tal-Ausschnitt, nach außen auf 0 auslaufend)."""
    d = np.linalg.norm(np.array(BERG) - np.array(TAL)) + TAL_X           # real - Spiel (positiv: Spiel weiter weg)
    r = np.maximum(np.abs(gx_ - TAL_PATCH_C), np.abs(gy_))
    w = np.clip((TAL_PATCH_HALF + 150.0 - r) / 150.0, 0.0, 1.0)
    return -d * w


def rect_dist_xy(gx_, gy_, x0, x1, y0, y1):
    ddx = np.maximum(np.maximum(x0 - gx_, gx_ - x1), 0.0)
    ddy = np.maximum(np.maximum(y0 - gy_, gy_ - y1), 0.0)
    return np.hypot(ddx, ddy)


def blur2d(z, n):
    """n-mal [1 2 1]/4 in beiden Richtungen (Gauß, Sigma ~ sqrt(n/2) Rasterpunkte), Rand fortgesetzt."""
    for _ in range(n):
        zp = np.pad(z, 1, mode="edge")
        z = (zp[1:-1, :-2] + 2 * zp[1:-1, 1:-1] + zp[1:-1, 2:]) / 4.0
        zp = np.pad(z, 1, mode="edge")
        z = (zp[:-2, 1:-1] + 2 * zp[1:-1, 1:-1] + zp[2:, 1:-1]) / 4.0
    return z


def heights(dem, gx_, gy_, href, coarse, fine_exit=False, blur=0):
    f, left = frame()
    gs = gx_ + tal_shift(gx_, gy_)
    e = BERG[0] + gs * f[0] + gy_ * left[0]
    n = BERG[1] + gs * f[1] + gy_ * left[1]
    z = sample(dem, e, n) - href
    if blur and np.ndim(z) == 2:
        # feine Raster: die Knicke der bilinearen Interpolation des 5-m-Modells glätten (sonst Terrassen im Streiflicht)
        z = blur2d(z, blur)
    # Terrasse vor dem Ausgang eben, weicher Übergang ins Gelände (50 m)
    x0, x1, y0, y1 = TERRACE
    dx = np.maximum(np.maximum(x0 - gx_, gx_ - x1), 0.0)
    dy = np.maximum(np.maximum(y0 - gy_, gy_ - y1), 0.0)
    d = np.hypot(dx, dy)
    t = np.clip(d / 50.0, 0.0, 1.0)
    t = t * t * (3 - 2 * t)
    z = (ZF - 0.08) * (1 - t) + z * t
    # Über Kaverne, Stollen und Tunnel immer Fels (Gelände nie in die Hohlräume)
    # Talstation (vor den Mindesthöhen, damit der Übergang nicht in die Talhalle zieht): Parkplatz eben (unter dem Asphalt), Gebäude freigeschnitten, weicher Übergang 40 m
    px0, px1, py0, py1 = PARK
    dp = rect_dist_xy(gx_, gy_, px0, px1, py0, py1)
    tp = np.clip(dp / 40.0, 0.0, 1.0)
    tp = tp * tp * (3 - 2 * tp)
    z = (TAL_FLOOR - 0.4) * (1 - tp) + z * tp
    # Mindesthöhe über den Bauwerken, nach außen mit natürlicher Böschung (~40°) auslaufend
    u = gx_ / CA
    band = 25.0 if coarse else 9.0

    def rect_dist(x0, x1, y0, y1):
        ddx = np.maximum(np.maximum(x0 - gx_, gx_ - x1), 0.0)
        ddy = np.maximum(np.maximum(y0 - gy_, gy_ - y1), 0.0)
        return np.hypot(ddx, ddy)
    slope = 0.85
    z = np.maximum(z, u * SA + 12.0 - slope * rect_dist(-40 * CA, 30 * CA, -9, 13))
    # Tunnel und Talhalle: Mindesthöhe nur zwischen Talhalle und Kaverne, Böschung nach außen
    u_lo = TAL_PORTAL_X / CA                 # Überdeckung erst ab dem Tunnelportal (davor steht das Stationsgebäude)
    uc = np.clip(u, u_lo, -40.0)
    dt = np.maximum(np.abs(gy_) - band, 0.0)            # Böschung nur seitlich; talwärts des Portals keine Zunge
    dt = np.where(u < u_lo, 1e6, dt)
    # Maschinenhalle (waagrechte Decke 7,2 m über der Schiene am Portal) braucht im Tal mehr Überdeckung
    cover0 = np.where(uc < -L_GAME + 70.0, 16.0, 10.0)
    z = np.where(u <= -40.0, np.maximum(z, uc * SA + cover0 - slope * dt), z)
    # Talhalle und Maschinenhalle verschwinden im Berg: ab der Rückwand des Eingangsgebäudes Fels über dem Hallendach
    # (geneigtes Dach HALL_H 6,6 m + Außenhülle bzw. waagrechte Decke der Maschinenhalle) + 1,8 m, Böschung seitlich
    ur = (gx_ - TAL_X) / CA                                   # Gleiskoordinate ab Haltepunkt Tal
    mh_roof = TAL_Z + MH_U1 * SA + 7.2 + 1.0                  # Flachdach der Maschinenhalle samt Attika
    roof = np.where(ur < 20.0, np.maximum(TAL_Z + ur * SA + (6.6 + 0.75) / CA, mh_roof - 0.6 * (20.0 - ur)), mh_roof)
    dh = np.maximum(np.maximum(HALL_Y[0] - gy_, gy_ - HALL_Y[1]), 0.0)
    # hinter dem Kassengebäude: Gelände steigt vom Dach weg an (Hallenstirnwand + Hülle eingeschüttet), danach Dach + 1,8 m
    behind = (TAL_Z + 0.8) + 0.6 * np.maximum(gx_ - TAL_X0, 0.0)
    hall_cover = np.minimum(roof + 1.8, behind) - 0.35 * dh       # flache, verschneite Seitenböschung (~19°)
    z = np.where((gx_ >= TAL_X0 - 0.2) & (gx_ <= TAL_PORTAL_X + 2.0), np.maximum(z, hall_cover), z)
    # Gebäude freischneiden: unter dem Fußboden, nach außen höchstens mit 45° ansteigend (kein Dreieck durch die Wände)
    dfoot = rect_dist_xy(gx_, gy_, TAL_XE - 0.6, TAL_X0, TAL_ENTR_Y[0] - 0.6, TAL_ENTR_Y[1] + 0.6)
    z = np.where(gx_ < TAL_X0, np.minimum(z, TAL_FLOOR - 0.5 + 1.0 * dfoot), z)   # bergseitig liegt die Talhalle
    # Über dem Stollen: Böschung nur seitlich/rückwärts, zur Terrasse hin schließt die Fassade ab
    dc = rect_dist(XC - 5, XC + 5, 5, EXIT_Y1 - 0.5)
    cover = (ZF + EXIT_H + 1.5) - slope * dc
    # feines Stück: Überdeckung nur bis zur Rasterzeile hinter der Fassade (Y < 27,0); grob wie bisher
    z = np.where(gy_ < (EXIT_Y1 - 0.05 if fine_exit else EXIT_Y1 + 0.3), np.maximum(z, cover), z)
    return z


def in_exit_patch(x, y, margin):
    return (np.abs(x - EXIT_PATCH_C[0]) < EXIT_PATCH_HALF - margin) & (np.abs(y - EXIT_PATCH_C[1]) < EXIT_PATCH_HALF - margin)


def exit_patch_mesh(dem, href):
    """Feines Gelände am Bergausgang; im Türdurchgang (Schräge zwischen Überdeckung und Terrasse) ausgeschnitten,
    dort liegt die Bodenplatte des Stollens (build_world.py build_berg_exit)."""
    n = int(EXIT_PATCH_HALF / EXIT_PATCH_STEP)
    xs = EXIT_PATCH_C[0] + np.arange(-n, n + 1) * EXIT_PATCH_STEP
    ys = EXIT_PATCH_C[1] + np.arange(-n, n + 1) * EXIT_PATCH_STEP
    gx_, gy_ = np.meshgrid(xs, ys)
    z = heights(dem, gx_, gy_, href, False, fine_exit=True, blur=30)
    nv = len(xs)
    verts = np.stack([gx_.ravel(), gy_.ravel(), z.ravel()], axis=1)
    ii, jj = np.meshgrid(np.arange(nv - 1), np.arange(nv - 1))
    a = (jj * nv + ii).ravel()
    faces = np.stack([a, a + 1, a + nv + 1, a + nv], axis=1)
    cxs = (gx_.ravel()[faces[:, 0]] + gx_.ravel()[faces[:, 2]]) * 0.5
    cys = (gy_.ravel()[faces[:, 0]] + gy_.ravel()[faces[:, 2]]) * 0.5
    door = (np.abs(cxs - XC) < EXIT_DOOR_HALF) & (cys > EXIT_Y1 - 0.6) & (cys < EXIT_Y1 + 0.4)
    faces = faces[~door]
    return finish_terrain("SM_TerrainExit", verts, faces, z, rock_mask(z, EXIT_PATCH_STEP, ridges=False).ravel())


def grid_mesh(name, half, step, dem, href, coarse, sink_half=None, cx=0.0, sink_tal=False, cut_exit=False):
    xs = np.arange(-half, half + 1e-6, step)
    gx_, gy_ = np.meshgrid(xs + cx, xs)
    z = heights(dem, gx_, gy_, href, coarse, blur=3 if step < 5.0 else 0)
    if sink_half is not None:
        inner = (np.abs(gx_) < sink_half - step) & (np.abs(gy_) < sink_half - step)
        z = np.where(inner, z - 2.0, z)
    if sink_tal:
        # Fernbereich unter dem Tal-Ausschnitt nur leicht absenken (Randstreifen) und innen ganz ausschneiden (s. u.):
        # früher 80 m tiefer -> schnitt den flachen Tunnel (Prüflauf: Lichtraum bei 292 m)
        inner = (np.abs(gx_ - TAL_PATCH_C) < TAL_PATCH_HALF - step) & (np.abs(gy_) < TAL_PATCH_HALF - step)
        z = np.where(inner, z - 2.0, z)
    if cut_exit and not coarse:
        # unter dem feinen Ausgangsstück: Nahbereich 2 m tiefer (Randstreifen am Lochrand)
        z = np.where(in_exit_patch(gx_, gy_, step), z - 2.0, z)
    nv = len(xs)
    rock = rock_mask(z, step)
    verts = np.stack([gx_.ravel(), gy_.ravel(), z.ravel()], axis=1)
    ii, jj = np.meshgrid(np.arange(nv - 1), np.arange(nv - 1))
    a = (jj * nv + ii).ravel()
    faces = np.stack([a, a + 1, a + nv + 1, a + nv], axis=1)
    # Loch über dem Eingangsgebäude und dem unteren Ende der Talhalle: dort schließen die Bauwerke selbst ab.
    # (Ein Raster kann den Sprung vom Gebäudeboden auf die Überdeckung der Halle nicht in der Wanddicke abbilden.)
    cxs = (gx_.ravel()[faces[:, 0]] + gx_.ravel()[faces[:, 2]]) * 0.5
    cys = (gy_.ravel()[faces[:, 0]] + gy_.ravel()[faces[:, 2]]) * 0.5
    # (nur über dem Eingangsgebäude; Talhalle und Maschinenhalle liegen unter Fels)
    hole = ((cxs > TAL_XE - 0.6) & (cxs < TAL_X0 + 0.6) &
            (cys > TAL_ENTR_Y[0] - 0.6) & (cys < TAL_ENTR_Y[1] + 0.6))
    if sink_tal:
        hole |= (np.abs(cxs - TAL_PATCH_C) < TAL_PATCH_HALF - 1.5 * step) & (np.abs(cys) < TAL_PATCH_HALF - 1.5 * step)
    if cut_exit and not coarse:
        hole |= in_exit_patch(cxs, cys, 1.5 * step)
    if cut_exit and coarse:
        # Fernbereich (2 m unter dem Nahbereich) ragte mit seinem 20-m-Raster in den Ausgangsstollen: über Stollen und
        # Terrasse ganz ausschneiden (dort liegt das feine Stück; nicht tiefer legen, sonst ragt er in die Kaverne)
        hole |= (np.abs(cxs - XC) < 25.0) & (cys > -5.0) & (cys < 60.0)
    faces = faces[~hole]
    return finish_terrain(name, verts, faces, z, rock.ravel())


_PISTES = None


def load_pistes():
    """Pisten aus OpenStreetMap (© OpenStreetMap-Mitwirkende, ODbL; SourceArt/Terrain/osm/skiarea.json, siehe
    Scripts/fetch_skiarea.ps1): Flächen als Polygon, Linien mit 24 m Breite. Lokale Koordinaten wie das Gelände."""
    global _PISTES
    if _PISTES is not None:
        return _PISTES
    _PISTES = []
    path = os.path.join(ROOT, "SourceArt", "Terrain", "osm", "skiarea.json")
    if not os.path.exists(path):
        print("Keine Pistendaten (%s) - Gelände ohne Pisten" % path)
        return _PISTES
    import json
    with open(path, encoding="utf-8") as fh:
        data = json.load(fh)
    nodes = {e["id"]: e for e in data["elements"] if e["type"] == "node"}
    f, left = frame()
    for e in data["elements"]:
        t = e.get("tags", {})
        if e["type"] != "way" or t.get("piste:type") != "downhill":
            continue
        if t.get("piste:difficulty") not in ("novice", "easy", "intermediate", "advanced"):
            continue
        if t.get("piste:grooming") == "backcountry":
            continue
        pts = []
        for n in e["nodes"]:
            if n in nodes:
                en = wgs84_to_m28(nodes[n]["lat"], nodes[n]["lon"])
                d = np.array([en[0] - BERG[0], en[1] - BERG[1]])
                pts.append((float(d @ f), float(d @ left)))
        if len(pts) < 2:
            continue
        pts = np.array(pts)
        area = t.get("area") == "yes" or (e["nodes"][0] == e["nodes"][-1] and len(pts) > 3)
        _PISTES.append(("area" if area else "line", pts))
    print("Pisten: %d Flächen, %d Linien" % (sum(1 for k, _ in _PISTES if k == "area"), sum(1 for k, _ in _PISTES if k == "line")))
    return _PISTES


def piste_mask(x, y):
    """1 auf präparierten Pisten, sonst 0 (nur im Gletscherbereich, nicht im Tal-Ausschnitt)."""
    m = np.zeros(x.shape, dtype=bool)
    for kind, pts in load_pistes():
        x0, y0 = pts.min(axis=0) - 15.0
        x1, y1 = pts.max(axis=0) + 15.0
        sel = (x > x0) & (x < x1) & (y > y0) & (y < y1)
        if not sel.any():
            continue
        xs, ys = x[sel], y[sel]
        if kind == "area":
            inside = np.zeros(xs.shape, dtype=bool)
            for (ax, ay), (bx, by) in zip(pts, np.roll(pts, -1, axis=0)):
                cond = (ay > ys) != (by > ys)
                xc = ax + (ys - ay) * (bx - ax) / np.where(by != ay, by - ay, 1e-9)
                inside ^= cond & (xs < xc)
        else:
            dmin = np.full(xs.shape, 1e9)
            for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
                vx, vy = bx - ax, by - ay
                tt = np.clip(((xs - ax) * vx + (ys - ay) * vy) / max(vx * vx + vy * vy, 1e-9), 0.0, 1.0)
                dmin = np.minimum(dmin, np.hypot(xs - ax - tt * vx, ys - ay - tt * vy))
            inside = dmin < 12.0
        m[sel] |= inside
    tal = (np.abs(x - TAL_PATCH_C) < TAL_PATCH_HALF + 200.0) & (np.abs(y) < TAL_PATCH_HALF + 200.0)
    return m & ~tal


def rock_mask(z, step, ridges=True):
    """Felsanteil 0..1 aus dem Raster: Hangneigung über ~30° (dort hält kein Schnee) und Grate (konvexe Krümmung,
    dort bläst der Wind den Schnee weg). Rand mit Nachbarwerten aufgefüllt."""
    zp = np.pad(z, 1, mode="edge")
    dzdx = (zp[1:-1, 2:] - zp[1:-1, :-2]) / (2 * step)
    dzdy = (zp[2:, 1:-1] - zp[:-2, 1:-1]) / (2 * step)
    slope = np.degrees(np.arctan(np.hypot(dzdx, dzdy)))
    lap = (zp[1:-1, 2:] + zp[1:-1, :-2] + zp[2:, 1:-1] + zp[:-2, 1:-1] - 4 * zp[1:-1, 1:-1]) / (step * step)
    ridge_k = 0.012 * (5.0 / step) ** 0.5                       # gröberes Raster glättet Grate
    r = np.clip((slope - 35.0) / 9.0, 0.0, 1.0)
    r = blur2d(r, 2)                                            # weiche Felsränder statt Dreiecksflecken
    if ridges and step >= 5.0:                                  # feines Raster: Interpolationsknicke wären "Grate"
        r = np.maximum(r, blur2d(np.clip((-lap - ridge_k) / (2 * ridge_k), 0.0, 1.0) * np.clip((slope - 12.0) / 10.0, 0.0, 1.0), 2))
    return r


_GLACIERS = None


def load_glaciers():
    """Gletscherflächen aus OpenStreetMap (natural=glacier, Wege und Multipolygone; innere Ringe = Felsinseln).
    Datei SourceArt/Terrain/osm/glacier.json (Scripts/fetch_skiarea.ps1). Rückgabe [(äußere Ringe, innere Ringe)]."""
    global _GLACIERS
    if _GLACIERS is not None:
        return _GLACIERS
    _GLACIERS = []
    path = os.path.join(ROOT, "SourceArt", "Terrain", "osm", "glacier.json")
    if not os.path.exists(path):
        print("Keine Gletscherdaten (%s)" % path)
        return _GLACIERS
    import json
    with open(path, encoding="utf-8") as fh:
        data = json.load(fh)
    nodes = {e["id"]: e for e in data["elements"] if e["type"] == "node"}
    ways = {e["id"]: e for e in data["elements"] if e["type"] == "way"}
    f, left = frame()

    def loc(ids):
        out = []
        for n in ids:
            if n in nodes:
                en = wgs84_to_m28(nodes[n]["lat"], nodes[n]["lon"])
                d = np.array([en[0] - BERG[0], en[1] - BERG[1]])
                out.append((float(d @ f), float(d @ left)))
        return np.array(out)

    def rings(way_ids):
        """Wege zu geschlossenen Ringen verbinden (Endpunkte gleich)."""
        segs = [list(ways[w]["nodes"]) for w in way_ids if w in ways]
        out = []
        while segs:
            ring = segs.pop(0)
            changed = True
            while ring[0] != ring[-1] and changed:
                changed = False
                for i, sg in enumerate(segs):
                    if sg[0] == ring[-1]:
                        ring += sg[1:]
                    elif sg[-1] == ring[-1]:
                        ring += sg[::-1][1:]
                    elif sg[-1] == ring[0]:
                        ring = sg[:-1] + ring
                    elif sg[0] == ring[0]:
                        ring = sg[::-1][:-1] + ring
                    else:
                        continue
                    segs.pop(i)
                    changed = True
                    break
            if len(ring) > 3:
                out.append(loc(ring))
        return out
    for e in data["elements"]:
        t = e.get("tags", {})
        if t.get("natural") != "glacier":
            continue
        if e["type"] == "way":
            _GLACIERS.append((rings([e["id"]]), []))
        elif e["type"] == "relation":
            outer = [m["ref"] for m in e["members"] if m["type"] == "way" and m.get("role") in ("outer", "")]
            inner = [m["ref"] for m in e["members"] if m["type"] == "way" and m.get("role") == "inner"]
            _GLACIERS.append((rings(outer), rings(inner)))
    print("Gletscher: %d Flächen" % len(_GLACIERS))
    return _GLACIERS


def in_poly(xs, ys, pts):
    inside = np.zeros(xs.shape, dtype=bool)
    for (ax, ay), (bx, by) in zip(pts, np.roll(pts, -1, axis=0)):
        cond = (ay > ys) != (by > ys)
        xc = ax + (ys - ay) * (bx - ax) / np.where(by != ay, by - ay, 1e-9)
        inside ^= cond & (xs < xc)
    return inside


def glacier_mask(x, y):
    m = np.zeros(x.shape, dtype=bool)
    for outer, inner in load_glaciers():
        for ring in outer:
            x0, y0 = ring.min(axis=0)
            x1, y1 = ring.max(axis=0)
            sel = (x > x0) & (x < x1) & (y > y0) & (y < y1)
            if not sel.any():
                continue
            ins = in_poly(x[sel], y[sel], ring)
            for hole in inner:
                ins &= ~in_poly(x[sel], y[sel], hole)
            m[sel] |= ins
    tal = (np.abs(x - TAL_PATCH_C) < TAL_PATCH_HALF + 200.0) & (np.abs(y) < TAL_PATCH_HALF + 200.0)
    return m & ~tal


def finish_terrain(name, verts, faces, z, rock=None):
    mesh = bpy.data.meshes.new(name)
    mesh.vertices.add(len(verts))
    mesh.vertices.foreach_set("co", verts.astype(np.float32).ravel())
    mesh.loops.add(faces.size)
    mesh.loops.foreach_set("vertex_index", faces.astype(np.int32).ravel())
    mesh.polygons.add(len(faces))
    mesh.polygons.foreach_set("loop_start", (np.arange(len(faces)) * 4).astype(np.int32))
    mesh.polygons.foreach_set("loop_total", np.full(len(faces), 4, dtype=np.int32))
    mesh.update(calc_edges=True)
    mesh.validate()
    # UV = Weltlage in m (Material kachelt selbst), weich schattiert
    uv = mesh.uv_layers.new(name="UVMap")
    loop_v = np.empty(len(mesh.loops), dtype=np.int32)
    mesh.loops.foreach_get("vertex_index", loop_v)
    uvs = verts[loop_v][:, :2] / 100.0
    uv.data.foreach_set("uv", uvs.astype(np.float32).ravel())
    mesh.polygons.foreach_set("use_smooth", np.ones(len(faces), dtype=bool))
    # Vertex-Farbe R = präparierte Piste (Geländematerial M_Terrain4)
    pm = piste_mask(verts[:, 0], verts[:, 1]).astype(np.float32)
    col = mesh.color_attributes.new(name="Col", type="BYTE_COLOR", domain="POINT")
    rgba = np.zeros((len(verts), 4), dtype=np.float32)
    rgba[:, 0] = pm
    gm = glacier_mask(verts[:, 0], verts[:, 1]).astype(np.float32)
    rgba[:, 1] = gm
    if rock is not None:
        rgba[:, 2] = np.clip(rock, 0.0, 1.0) * (1.0 - pm)            # präparierte Piste bleibt Schnee
    rgba[:, 3] = 1.0
    col.data.foreach_set("color", rgba.ravel())
    print("Gelände %s: %d Pistenpunkte, %d Gletscherpunkte, Fels %.1f %%" % (
        name, int(pm.sum()), int(gm.sum()), 100.0 * float(rgba[:, 2].mean())))
    mat = bpy.data.materials.get("MI_Terrain") or bpy.data.materials.new("MI_Terrain")
    mesh.materials.append(mat)
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    print("Gelände %s: %d Dreiecke, z %.0f..%.0f m" % (name, 2 * len(faces), z.min(), z.max()))
    return obj


def main():
    gx.reset_scene()
    dem = load_dem()
    f, left = frame()
    # Bezugshöhe: Gelände an der Terrassenmitte = Terrassenboden
    tx, ty = XC, EXIT_Y1 + 7.0
    e = BERG[0] + tx * f[0] + ty * left[0]
    n = BERG[1] + tx * f[1] + ty * left[1]
    href = float(sample(dem, np.array([e]), np.array([n]))[0]) - ZF
    print("Bezug: Gelände an der Terrasse %.1f m ü. A., Schiene Berg entspricht %.1f m ü. A." % (href + ZF, href))
    near = grid_mesh("SM_TerrainNear", 1500.0, 5.0, dem, href, False, cut_exit=True)
    far = grid_mesh("SM_TerrainFar", 4400.0, 20.0, dem, href, True, sink_half=1500.0, sink_tal=True, cut_exit=True)
    tal = grid_mesh("SM_TerrainTal", TAL_PATCH_HALF, 2.5, dem, href, False, cx=TAL_PATCH_C)
    exitp = exit_patch_mesh(dem, href)
    for obj in (near, far, tal, exitp):
        gx.export_fbx(obj, OUT)
    with open(os.path.join(OUT, "terrain_ref.txt"), "w", encoding="utf-8") as fh:
        fh.write("href=%.2f\n" % href)


if __name__ == "__main__":   # build_skiarea.py importiert die Höhenfunktionen
    main()
