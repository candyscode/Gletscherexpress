# Felsen, Eisklippen und Schneehaufen im Gelände um die Bergstation (Fab-Modelle, setzt Unreal in GEProps.cpp).
# Plätze aus dem Geländemodell wie build_terrain.py (Nahbereich ±1,5 km, 5-m-Raster):
#  - Felsabbrüche/Felsrippen (Quarry Cliff, Rock Assembly, Outcrop) im Fels (rock_mask hoch, steil), Stirn hangabwärts
#  - Einzelblöcke (Megascans-Felsen) am Übergang Fels -> Schnee und am Hangfuß
#  - Eisklippen (Ice Cliff) in steilen Gletscherzonen (Eisbrüche), Stirn hangabwärts
#  - Schneehaufen/-wälle an Pistenrändern (Räumwälle) und rund um die Terrasse
# Frei bleiben: Pisten, Liftlinien (±15 m), Terrasse/Ausgang, Bauwerke, Tal-Ausschnitt.
# Ausgabe: Source/Gletscherexpress/Game/GERockData.h (Blender-Koordinaten ab Haltepunkt Berg [m], Y -> Unreal -Y).
# Aufruf: blender -b --factory-startup -P build_rocks.py
import json
import math
import os
import sys

import numpy as np

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import build_terrain as bt  # noqa: E402
from terrain_coords import wgs84_to_m28  # noqa: E402

HEADER = os.path.join(bt.ROOT, "Source", "Gletscherexpress", "Game", "GERockData.h")
OSM = os.path.join(bt.ROOT, "SourceArt", "Terrain", "osm", "skiarea.json")
HALF = 1500.0
STEP = 5.0
REACH = 1300.0           # m um die Terrasse

# Modellgruppen (Index = Eintrag in GEProps.cpp RockMeshes)
CLIFFS = [0, 1, 2, 3]                # Quarry_Cliff_01/02/03, Rock_Assembly_01 (4/5 Outcrops: flach, von oben nur graue Flecken)
BOULDERS = [6, 7, 8, 9, 10]          # Granite pjEr1, Icelandic skjsL, Icelandic sjbv4, Rock_Assembly_02/03
ICE = [11, 12, 13, 14]               # Ice_Cliff_01/02/03, Megascans Ice Cliff
SNOW = [15, 16, 17, 18, 19]          # Megascans Snow Pile x4, Snow Embankment


def lift_lines(f, left):
    """Liftachsen (OSM) im Stationssystem als Liste von Punktfolgen."""
    with open(OSM, encoding="utf-8") as fh:
        data = json.load(fh)
    nodes = {e["id"]: e for e in data["elements"] if e["type"] == "node"}
    lines = []
    for e in data["elements"]:
        if e["type"] != "way" or "aerialway" not in e.get("tags", {}):
            continue
        pts = []
        for nid in e["nodes"]:
            if nid in nodes:
                ee, nn = wgs84_to_m28(nodes[nid]["lat"], nodes[nid]["lon"])
                d = np.array([ee - bt.BERG[0], nn - bt.BERG[1]])
                pts.append((float(d @ f), float(d @ left)))
        if len(pts) >= 2:
            lines.append(np.array(pts))
    return lines


def dist_to_lines(x, y, lines):
    dmin = np.full(x.shape, 1e9)
    for pts in lines:
        for (ax, ay), (bx, by) in zip(pts[:-1], pts[1:]):
            vx, vy = bx - ax, by - ay
            tt = np.clip(((x - ax) * vx + (y - ay) * vy) / max(vx * vx + vy * vy, 1e-9), 0.0, 1.0)
            dmin = np.minimum(dmin, np.hypot(x - ax - tt * vx, y - ay - tt * vy))
    return dmin


def main():
    dem = bt.load_dem()
    f, left = bt.frame()
    tx, ty = bt.XC, bt.EXIT_Y1 + 7.0
    e = bt.BERG[0] + tx * f[0] + ty * left[0]
    n = bt.BERG[1] + tx * f[1] + ty * left[1]
    href = float(bt.sample(dem, np.array([e]), np.array([n]))[0]) - bt.ZF
    # Raster genau wie SM_TerrainNear (gleiche Stützpunkte -> Höhen passen zum Mesh)
    xs = np.arange(-HALF, HALF + 1e-6, STEP)
    gx_, gy_ = np.meshgrid(xs, xs)
    z = bt.heights(dem, gx_, gy_, href, False)
    rock = bt.rock_mask(z, STEP)
    zp = np.pad(z, 1, mode="edge")
    dzdx = (zp[1:-1, 2:] - zp[1:-1, :-2]) / (2 * STEP)
    dzdy = (zp[2:, 1:-1] - zp[:-2, 1:-1]) / (2 * STEP)
    slope = np.degrees(np.arctan(np.hypot(dzdx, dzdy)))

    def ground(x, y):
        """Höhe auf dem Mesh (bilinear im 5-m-Raster) und Normale."""
        fi = (x + HALF) / STEP
        fj = (y + HALF) / STEP
        i0 = np.clip(np.floor(fi).astype(int), 0, len(xs) - 2)
        j0 = np.clip(np.floor(fj).astype(int), 0, len(xs) - 2)
        u = fi - i0
        v = fj - j0
        zz = (z[j0, i0] * (1 - u) * (1 - v) + z[j0, i0 + 1] * u * (1 - v) + z[j0 + 1, i0] * (1 - u) * v
              + z[j0 + 1, i0 + 1] * u * v)
        gxv = dzdx[j0, i0]
        gyv = dzdy[j0, i0]
        nrm = np.stack([-gxv, -gyv, np.ones_like(gxv)], axis=-1)
        nrm /= np.linalg.norm(nrm, axis=-1, keepdims=True)
        return zz, nrm, gxv, gyv

    rng = np.random.default_rng(2840)
    px = gx_.ravel() + rng.uniform(-STEP * 0.5, STEP * 0.5, gx_.size)
    py = gy_.ravel() + rng.uniform(-STEP * 0.5, STEP * 0.5, gy_.size)
    rk = rock.ravel()
    sl = slope.ravel()
    dterr = np.hypot(px - bt.XC, py - (bt.EXIT_Y1 + 7.0))
    near = dterr < REACH
    lines = lift_lines(f, left)
    # Sperrflächen
    blocked = (np.abs(px - bt.XC) < 45.0) & (py > -15.0) & (py < 75.0)                 # Terrasse, Ausgang, Böschung
    blocked |= (px > -40 * bt.CA - 20) & (px < 30 * bt.CA + 20) & (py > -30) & (py < 35)  # Kaverne/Stollen
    blocked |= (px < 0) & (np.abs(py) < 25.0)                                           # über dem Tunnel
    blocked |= bt.in_exit_patch(px, py, -5.0)
    sel = near & ~blocked
    px, py, rk, sl, dterr = px[sel], py[sel], rk[sel], sl[sel], dterr[sel]
    dlift = dist_to_lines(px, py, lines)
    piste = bt.piste_mask(px, py)
    glac = bt.glacier_mask(px, py)
    free = (dlift > 15.0) & ~piste
    # Dichte nimmt mit der Entfernung ab (nah mehr Details, fern genügt das Gelände)
    fall = np.clip(1.0 - dterr / REACH, 0.15, 1.0)
    out = []

    def add(kinds, mask, prob, scale_rng, tilt, face_downhill, sink):
        idx = np.nonzero(mask & (rng.random(mask.shape) < prob * fall))[0]
        for k in idx:
            x, y = float(px[k]), float(py[k])
            zz, nrm, gxv, gyv = ground(np.array([x]), np.array([y]))
            if face_downhill and (gxv[0] ** 2 + gyv[0] ** 2) > 1e-6:
                yaw = math.degrees(math.atan2(-gyv[0], -gxv[0])) + rng.normal(0, 12)
            else:
                yaw = rng.uniform(0, 360)
            s = rng.uniform(*scale_rng)
            nx, ny = nrm[0][0] * tilt, nrm[0][1] * tilt
            kind = int(rng.choice(kinds))
            out.append((kind, x, y, float(zz[0]), yaw, s, nx, ny, sink))

    # Felsabbrüche: im Fels und steil (groß, damit sie aus der Ferne als Felsbänder lesbar sind)
    add(CLIFFS, free & (rk > 0.7) & (sl > 36.0), 0.07, (1.6, 3.6), 0.35, True, 0.3)
    # Blöcke: Übergang Fels/Schnee, Hangfuß; größere Blöcke im Fels selbst
    add(BOULDERS, free & (rk > 0.25) & (rk < 0.8) & ~glac, 0.05, (1.5, 4.0), 0.8, False, 0.3)
    add(BOULDERS, free & (rk >= 0.8) & ~glac, 0.03, (3.0, 7.0), 0.6, False, 0.35)
    # Eisklippen: steile Gletscherzonen (Eisbrüche) und steile Gletscherränder
    add(ICE, free & glac & (sl > 17.0), 0.12, (0.8, 1.5), 0.3, True, 0.55)
    # Räumwälle an Pistenrändern: knapp außerhalb der Piste (8–20 m vom Rand), nicht auf Fels
    pd = bt.piste_mask(px + 12.0, py) | bt.piste_mask(px - 12.0, py) | bt.piste_mask(px, py + 12.0) | bt.piste_mask(px, py - 12.0)
    add(SNOW, (dlift > 12.0) & ~piste & pd & (rk < 0.3), 0.08, (0.8, 1.6), 1.0, False, 0.35)
    # Schneehaufen um die Terrasse (Räumschnee), fest gewählt
    x0, x1, y0, y1 = bt.TERRACE
    for (x, y, k, s, yw) in ((x0 - 4.0, y0 + 5.0, 16, 0.7, 20.0), (x1 + 4.5, y0 + 4.0, 17, 0.8, 75.0),
                             (x0 - 3.0, y1 + 3.5, 15, 1.6, 140.0), (x1 + 3.0, y1 + 4.0, 18, 1.8, 210.0),
                             (x0 + 4.0, y1 + 6.0, 19, 0.9, 5.0)):
        zz, nrm, _, _ = ground(np.array([x]), np.array([y]))
        out.append((k, x, y, float(zz[0]), yw, s, float(nrm[0][0]), float(nrm[0][1]), 0.35))
    counts = {}
    for o in out:
        counts[o[0]] = counts.get(o[0], 0) + 1
    print("Felsen/Eis/Schnee: %d (je Modell %s)" % (len(out), dict(sorted(counts.items()))))
    lines_h = ["// Erzeugt von Scripts/blender/build_rocks.py - nicht von Hand ändern.",
               "// Felsen, Eisklippen, Schneehaufen: Modell (Index in GEProps.cpp RockMeshes), Ort in Blender-Koordinaten ab",
               "// Haltepunkt Berg [m] (Y -> Unreal -Y), Gierwinkel Blender [°], Maßstab, Neigung (Normale x/y, Blender),",
               "// Einsinken (Anteil der Modellhöhe).",
               "#pragma once", "", "namespace GERockData", "{", "\tinline constexpr float Rocks[][9] = {"]
    for k, x, y, zz, yw, s, nx, ny, sk in out:
        lines_h.append("\t\t{%d.0f, %.1ff, %.1ff, %.2ff, %.1ff, %.2ff, %.3ff, %.3ff, %.2ff}," % (k, x, y, zz, yw % 360.0, s, nx, ny, sk))
    lines_h += ["\t};", "}", ""]
    with open(HEADER, "w", encoding="utf-8", newline="\r\n") as fh:
        fh.write("\n".join(lines_h))
    print("Header:", HEADER)


main()
