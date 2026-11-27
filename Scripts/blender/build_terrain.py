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


def heights(dem, gx_, gy_, href, coarse):
    f, left = frame()
    e = BERG[0] + gx_ * f[0] + gy_ * left[0]
    n = BERG[1] + gx_ * f[1] + gy_ * left[1]
    z = sample(dem, e, n) - href
    # Terrasse vor dem Ausgang eben, weicher Übergang ins Gelände (50 m)
    x0, x1, y0, y1 = TERRACE
    dx = np.maximum(np.maximum(x0 - gx_, gx_ - x1), 0.0)
    dy = np.maximum(np.maximum(y0 - gy_, gy_ - y1), 0.0)
    d = np.hypot(dx, dy)
    t = np.clip(d / 50.0, 0.0, 1.0)
    t = t * t * (3 - 2 * t)
    z = (ZF - 0.08) * (1 - t) + z * t
    # Über Kaverne, Stollen und Tunnel immer Fels (Gelände nie in die Hohlräume)
    # Mindesthöhe über den Bauwerken, nach außen mit natürlicher Böschung (~40°) auslaufend
    u = gx_ / CA
    band = 25.0 if coarse else 9.0

    def rect_dist(x0, x1, y0, y1):
        ddx = np.maximum(np.maximum(x0 - gx_, gx_ - x1), 0.0)
        ddy = np.maximum(np.maximum(y0 - gy_, gy_ - y1), 0.0)
        return np.hypot(ddx, ddy)
    slope = 0.85
    z = np.maximum(z, u * SA + 12.0 - slope * rect_dist(-40 * CA, 30 * CA, -9, 13))
    tun = (u <= -40) & (np.abs(gy_) < band)
    z = np.where(tun, np.maximum(z, u * SA + 10.0), z)
    # Über dem Stollen: Böschung nur seitlich/rückwärts, zur Terrasse hin schließt die Fassade ab
    dc = rect_dist(XC - 5, XC + 5, 5, EXIT_Y1 - 0.5)
    cover = (ZF + EXIT_H + 1.5) - slope * dc
    z = np.where(gy_ < EXIT_Y1 + 0.3, np.maximum(z, cover), z)
    return z


def grid_mesh(name, half, step, dem, href, coarse, sink_half=None):
    xs = np.arange(-half, half + 1e-6, step)
    gx_, gy_ = np.meshgrid(xs, xs)
    z = heights(dem, gx_, gy_, href, coarse)
    if sink_half is not None:
        inner = (np.abs(gx_) < sink_half - step) & (np.abs(gy_) < sink_half - step)
        z = np.where(inner, z - 2.0, z)
    nv = len(xs)
    mesh = bpy.data.meshes.new(name)
    verts = np.stack([gx_.ravel(), gy_.ravel(), z.ravel()], axis=1)
    ii, jj = np.meshgrid(np.arange(nv - 1), np.arange(nv - 1))
    a = (jj * nv + ii).ravel()
    faces = np.stack([a, a + 1, a + nv + 1, a + nv], axis=1)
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
    near = grid_mesh("SM_TerrainNear", 1500.0, 5.0, dem, href, False)
    far = grid_mesh("SM_TerrainFar", 4400.0, 20.0, dem, href, True, sink_half=1500.0)
    for obj in (near, far):
        gx.export_fbx(obj, OUT)
    with open(os.path.join(OUT, "terrain_ref.txt"), "w", encoding="utf-8") as fh:
        fh.write("href=%.2f\n" % href)


main()
