# Wald um die Talstation Mittelberg (1.740 m): verschneite Fichten bis zur Baumgrenze (~2.050 m), nur auf Hängen
# flacher als 38°, nicht auf Parkplatz/Gebäude. Positionen aus dem Geländemodell (Höhen wie build_terrain.py).
# Ausgabe: SM_Conifer (ein Baum, 1 m hoch, Ursprung am Stammfuß) und Source/Gletscherexpress/Game/GEForestData.h
# (Blender-Koordinaten ab Haltepunkt Berg [m], Höhe, Drehung). Aufruf: blender -b --factory-startup -P build_forest.py -- <Ordner>
import math
import os
import sys

import numpy as np
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
import build_terrain as bt  # noqa: E402
import gx_blender as gx  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")
HEADER = os.path.join(bt.ROOT, "Source", "Gletscherexpress", "Game", "GEForestData.h")
TREELINE = 2050.0          # m ü. A.
RADIUS = 650.0             # m um die Talstation
SPACING = 6.5              # m Raster (mit Zufallsversatz)


def cone(b, base, r, h, mat, segs=10, droop=0.0, phase=0.0):
    """Kegel; droop senkt den Rand in jedem zweiten Punkt ab (hängende Astspitzen)."""
    ring = []
    for i in range(segs):
        a = 2 * math.pi * i / segs + phase
        rr = r * (1.0 if i % 2 == 0 else 0.82)
        ring.append(base + Vector((rr * math.cos(a), rr * math.sin(a), -droop if i % 2 == 0 else 0.0)))
    apex = base + Vector((0, 0, h))
    for i in range(segs):
        b.face([ring[i], ring[(i + 1) % segs], apex], mat)
    b.face(list(reversed(ring)), mat)


def tree_mesh():
    """Fichte, Höhe 1 m (Unreal skaliert): Stamm, sieben Astkränze (gezackt, verdreht, Spitzen hängen) mit
    Schneekappen; nach oben schmaler, Wipfel spitz."""
    b = gx.Builder("SM_Conifer")
    b.cylinder((0, 0, -0.05), (0, 0, 0.3), 0.022, "MI_Wood", segs=8)
    n = 7
    for k in range(n):
        t = k / (n - 1)
        z0 = 0.1 + t * 0.74
        r = 0.3 * (1.0 - t * 0.85)
        h = 0.2 + 0.06 * t
        ph = k * 0.45
        cone(b, Vector((0, 0, z0)), r, h, "MI_PineNeedles", 14, droop=0.035 * (1 - t), phase=ph)
        cone(b, Vector((0, 0, z0 + h * 0.38)), r * 0.66, h * 0.62 + 0.003, "MI_SnowPile", 14, droop=0.02 * (1 - t), phase=ph)
    cone(b, Vector((0, 0, 0.93)), 0.04, 0.09, "MI_PineNeedles", 8)
    return b.finish()


def main():
    gx.reset_scene()
    dem = bt.load_dem()
    f, left = bt.frame()
    tx, ty = bt.XC, bt.EXIT_Y1 + 7.0
    e = bt.BERG[0] + tx * f[0] + ty * left[0]
    n = bt.BERG[1] + tx * f[1] + ty * left[1]
    href = float(bt.sample(dem, np.array([e]), np.array([n]))[0]) - bt.ZF
    rng = np.random.default_rng(1740)
    cx, cy = bt.TAL_XE - 10.0, 0.0
    xs = np.arange(cx - RADIUS, cx + RADIUS, SPACING)
    ys = np.arange(cy - RADIUS, cy + RADIUS, SPACING)
    gx_, gy_ = np.meshgrid(xs, ys)
    gx_ = (gx_ + rng.uniform(-SPACING * 0.45, SPACING * 0.45, gx_.shape)).ravel()
    gy_ = (gy_ + rng.uniform(-SPACING * 0.45, SPACING * 0.45, gy_.shape)).ravel()
    keep = np.hypot(gx_ - cx, gy_ - cy) < RADIUS
    gx_, gy_ = gx_[keep], gy_[keep]
    inner = (np.abs(gx_ - bt.TAL_PATCH_C) < bt.TAL_PATCH_HALF) & (np.abs(gy_) < bt.TAL_PATCH_HALF)
    z = np.where(inner, bt.heights(dem, gx_, gy_, href, False), bt.heights(dem, gx_, gy_, href, True))
    # Neigung aus Nachbarhöhen (3 m)
    zx = np.where(inner, bt.heights(dem, gx_ + 3.0, gy_, href, False), bt.heights(dem, gx_ + 3.0, gy_, href, True))
    zy = np.where(inner, bt.heights(dem, gx_, gy_ + 3.0, href, False), bt.heights(dem, gx_, gy_ + 3.0, href, True))
    slope = np.degrees(np.arctan(np.hypot(zx - z, zy - z) / 3.0))
    alt = z + href
    # Lichtungen: Parkplatz, Gebäude, Hallen, ein Streifen entlang des Tals (Straße/Pitze), zufällige Lücken
    px0, px1, py0, py1 = bt.PARK
    clear = (gx_ > px0 - 25) & (gx_ < bt.TAL_X0 + 60) & (gy_ > py0 - 25) & (gy_ < py1 + 25)
    clear |= (gx_ > bt.TAL_X0 - 40) & (np.abs(gy_) < 40)          # Talhalle/Maschinenhalle bis ins Portal
    clear |= np.abs(gy_ - 0.0) < 18.0                               # Zufahrt
    dens = 0.5 + 0.5 * np.sin(gx_ * 0.021 + 1.3) * np.sin(gy_ * 0.017)   # Waldflecken
    ok = (alt < TREELINE + rng.normal(0, 40, alt.shape)) & (slope < 38.0) & ~clear & (rng.random(alt.shape) < 0.25 + 0.75 * dens)
    gx_, gy_, z = gx_[ok], gy_[ok], z[ok]
    h = rng.uniform(9.0, 22.0, gx_.shape) * np.clip(1.0 - (alt[ok] - 1800.0) / 600.0, 0.45, 1.0)   # kleiner zur Baumgrenze
    yaw = rng.uniform(0, 360, gx_.shape)
    print("Wald: %d Bäume" % len(gx_))
    obj = tree_mesh()
    gx.export_fbx(obj, OUT)
    lines = ["// Erzeugt von Scripts/blender/build_forest.py - nicht von Hand ändern.",
             "// Bäume um die Talstation: Blender-Koordinaten ab Haltepunkt Berg [m] (Y -> Unreal -Y), Höhe [m], Drehung [°].",
             "#pragma once", "", "namespace GEForestData", "{", "\tinline constexpr float Trees[][5] = {"]
    for x, y, zz, hh, yw in zip(gx_, gy_, z, h, yaw):
        lines.append("\t\t{%.1ff, %.1ff, %.2ff, %.1ff, %.1ff}," % (x, y, zz - 0.3, hh, yw))
    lines += ["\t};", "}", ""]
    with open(HEADER, "w", encoding="utf-8", newline="\r\n") as fh:
        fh.write("\n".join(lines))
    print("Header:", HEADER)


main()
