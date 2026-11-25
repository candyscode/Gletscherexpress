# Erzeugt das Fahrzeug des Gletscherexpress (Carvatech-Design 2022):
#   SM_TrainBody  (opak, Nanite)  – Wagenkasten, Innenraum, Fahrwerk, Beschriftung
#   SM_TrainGlass (transluzent)   – alle Scheiben
#   SM_TrainDoor  (eine Schiebetür, wird pro Abteil instanziert)
# Ursprung: Schienenlinie in Zugmitte. Wagenkasten geschert (Abteile waagrecht, Strecke geneigt).
# Aufruf: blender -b --factory-startup -P build_train.py -- <Ausgabeordner>
import math
import os
import sys

import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gx_blender as gx  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")

LENGTH = 29.0
HALF = LENGTH / 2
N = 8
CL = LENGTH / N
NOSE = 1.5
UE = HALF - NOSE
SA, CA = gx.SIN_A, gx.COS_A
P = gx.shear_point

PROFILE = [(-0.88, 0.42), (-1.05, 0.70), (-1.05, 1.30), (-1.05, 2.95), (-0.95, 3.25), (-0.65, 3.55),
           (0.65, 3.55), (0.95, 3.25), (1.05, 2.95), (1.05, 1.30), (1.05, 0.70), (0.88, 0.42)]
NP = len(PROFILE)
WALL = 0.06

PAINT, GLASS, BLACK, INTERIOR = "MI_TrainPaint", "MI_TrainGlass", "MI_FrameBlack", "MI_Interior"


def inner_profile():
    """Polygon nach innen versetzen (Profil ist im Uhrzeigersinn -> Innenseite rechts der Kanten)."""
    res = []
    for i in range(NP):
        p_prev = Vector(PROFILE[i - 1])
        p = Vector(PROFILE[i])
        p_next = Vector(PROFILE[(i + 1) % NP])
        d1 = (p - p_prev).normalized()
        d2 = (p_next - p).normalized()
        n1 = Vector((d1.y, -d1.x))
        n2 = Vector((d2.y, -d2.x))
        m = (n1 + n2) / (1.0 + n1.dot(n2))
        q = p + m * WALL
        res.append((q.x, q.y))
    return res


INNER = inner_profile()


def boundaries():
    return [-HALF + k * CL for k in range(N + 1)]


def door_range(k):
    c = -HALF + (k + 0.5) * CL
    if k == 0:
        c += 0.35
    elif k == N - 1:
        c -= 0.35
    return c - 0.45, c + 0.45


def ring_positions():
    us = {-UE, UE}
    for b in boundaries()[1:-1]:
        us.update((b - 0.08, b + 0.08))
    for k in range(N):
        d0, d1 = door_range(k)
        us.update((d0 - 0.08, d0, d1, d1 + 0.08))
    us = sorted(u for u in us if -UE <= u <= UE)
    out = []
    for u in us:
        if not out or abs(u - out[-1]) > 1e-4:
            out.append(u)
    return out


def classify(um):
    pillar = any(abs(um - b) < 0.08 for b in boundaries()[1:-1])
    door = frame = False
    for k in range(N):
        d0, d1 = door_range(k)
        if d0 < um < d1:
            door = True
        elif d0 - 0.08 < um < d0 or d1 < um < d1 + 0.08:
            frame = True
    return pillar, door, frame


def body_material(um, j):
    pillar, door, frame = classify(um)
    if j in (8, 9) and door:
        return None  # Türöffnung rechts (+Y)
    if j in (8, 9) and frame:
        return BLACK
    if j in (2, 8):
        return BLACK if pillar else GLASS
    if j in (1, 9):
        return BLACK if pillar else PAINT
    if j in (0, 10, 11):
        return BLACK
    return PAINT


def nose_material(j):
    if j in (2, 3, 7, 8):
        return GLASS
    if j in (0, 10, 11):
        return BLACK
    return PAINT


def front_ring(sign, prof):
    """Stirnring: Frontscheibe nach hinten geneigt, oben schmaler (facettierte Kanzel)."""
    ring = []
    for (y, z) in prof:
        if z <= 1.30:
            uf = HALF
        else:
            uf = HALF - 0.12 - (z - 1.30) / (3.55 - 1.30) * 1.18
        s = 1.0 - 0.16 * max(0.0, min(1.0, (z - 0.42) / 3.13))
        ring.append((sign * uf, y * s, z))
    return ring


def build_body(body, glass):
    us = ring_positions()
    # Ringliste in aufsteigender u-Reihenfolge: Front hinten, Hauptteil, Front vorn
    rings_out = [front_ring(-1, PROFILE)] + [[(u, y, z) for (y, z) in PROFILE] for u in us] + [front_ring(1, PROFILE)]
    rings_in = [[(u + (WALL if i == 0 else -WALL if i == len(rings_out) - 1 else 0), y, z) for (u, y, z) in r]
                for i, r in enumerate([front_ring(-1, INNER)] + [[(u, y, z) for (y, z) in INNER] for u in us] + [front_ring(1, INNER)])]

    for i in range(len(rings_out) - 1):
        a, b = rings_out[i], rings_out[i + 1]
        ai, bi = rings_in[i], rings_in[i + 1]
        nose = i == 0 or i == len(rings_out) - 2
        um = 0.5 * (a[0][0] + b[0][0])
        for j in range(NP):
            jn = (j + 1) % NP
            m = nose_material(j) if nose else body_material(um, j)
            if m is None:
                continue
            quad = [P(*a[j]), P(*b[j]), P(*b[jn]), P(*a[jn])]
            quad_in = [P(*ai[j]), P(*bi[j]), P(*bi[jn]), P(*ai[jn])]
            if m == GLASS:
                glass.face(quad, GLASS)
                glass.face_rev(quad, GLASS)
            else:
                body.face(quad, m)
                if j != 11:
                    body.face_rev(quad_in, INTERIOR)

    # Stirnflächen: unten Frontblech, oben Frontscheibe
    lower = [0, 1, 2, 9, 10, 11]
    upper = [2, 3, 4, 5, 6, 7, 8, 9]
    for ring, ring_in, sign in ((rings_out[-1], rings_in[-1], 1), (rings_out[0], rings_in[0], -1)):
        lo = [P(*ring[k]) for k in lower]
        lo_in = [P(*ring_in[k]) for k in lower]
        up = [P(*ring[k]) for k in upper]
        if sign > 0:
            body.face_rev(lo, PAINT)
            body.face(lo_in, INTERIOR)
        else:
            body.face(lo, PAINT)
            body.face_rev(lo_in, INTERIOR)
        glass.face(up, GLASS)
        glass.face_rev(up, GLASS)
        # LED-Scheinwerferleisten und Frontrahmen
        uf = sign * (HALF + 0.012)
        for ys in (-0.55, 0.55):
            body.box(P(uf, ys, 0.62), (0.03, 0.62, 0.07), "MI_LedWhite")
        body.box(P(uf, 0.0, 1.28), (0.03, 2.0, 0.05), BLACK)


def build_interior(body):
    st = "MI_Stainless"
    bnds = boundaries()
    floors = [bnds[k + 1] * SA + 0.5 for k in range(N)]
    for k in range(N):
        b0, b1 = bnds[k], bnds[k + 1]
        zf = floors[k]
        # Fußboden (waagrecht)
        body.box(((b0 + b1) * 0.5 * CA, 0, zf - 0.04), (CL * CA - 0.02, 1.98, 0.08), "MI_InteriorFloor")
        if k > 0:
            zl = floors[k - 1]
            x = b0 * CA
            top = zf + 0.85
            # Trennwand (Stufe + Brüstung) mit Riffelblech-Optik
            body.box((x, 0, (zl + top) * 0.5), (0.06, 1.98, top - zl), INTERIOR)
            body.box((x - 0.035, 0, zl + 0.5), (0.012, 1.9, 0.9), "MI_GalvSteel")
            # Handlauf oben und Pfosten
            body.cylinder((x + 0.06, -0.92, zf + 0.95), (x + 0.06, 0.92, zf + 0.95), 0.02, st)
            for ys in (-0.92, 0.0, 0.92):
                body.cylinder((x + 0.06, ys, zf), (x + 0.06, ys, zf + 0.95), 0.018, st)
            # Sitzbank an der Wand (Blick talwärts)
            body.box((x - 0.24, 0, zl + 0.46), (0.40, 1.80, 0.05), INTERIOR)
            body.box((x - 0.05, 0, zl + 0.75), (0.04, 1.80, 0.50), INTERIOR)
            body.cylinder((x - 0.46, -0.9, zl + 0.49), (x - 0.46, 0.9, zl + 0.49), 0.02, st)
            # Info-Bildschirm unter der Decke
            ys_screen = 0.0
            zc = P(b0 + 0.35, 0, 3.55).z - 0.42
            body.box(((b0 + 0.35) * CA, ys_screen, zc), (0.05, 0.62, 0.36), BLACK)
            body.box(((b0 + 0.35) * CA + 0.03, ys_screen, zc), (0.012, 0.56, 0.31), "MI_Screen")
        # senkrechte Haltestange Mitte
        xm = ((b0 + b1) * 0.5 + 0.4) * CA
        top_z = P((b0 + b1) * 0.5 + 0.4, 0, 3.49).z
        body.cylinder((xm, 0.0, zf), (xm, 0.0, top_z), 0.02, st)

    # LED-Lichtbänder und Haltestangen unter der Decke (folgen der Dachneigung)
    for ys in (-0.86, 0.86):
        u0, u1 = -HALF + 1.3, HALF - 1.3
        body.sheared_box(u0, u1, ys - 0.05, ys + 0.05, 3.12, 3.16, "MI_LedWarm")
    for ys in (-0.42, 0.42):
        a = P(-HALF + 1.6, ys, 3.30)
        b = P(HALF - 1.6, ys, 3.30)
        body.cylinder(a, b, 0.018, st, segs=10)
        u = -HALF + 2.0
        while u < HALF - 2.0:
            p = P(u, ys, 3.30)
            body.box((p.x, ys, p.z - 0.11), (0.03, 0.008, 0.2), "MI_Rubber")
            body.box((p.x, ys, p.z - 0.23), (0.13, 0.025, 0.035), "MI_Rubber")
            u += 0.75

    # Kommandostände an beiden Enden (Pult mit Tastern, Touchpanel, Monitor)
    for sign, k in ((1, N - 1), (-1, 0)):
        zf = floors[k]
        x = sign * (HALF - 1.05) * CA
        rot = Matrix.Rotation(sign * math.radians(-22), 3, "Y")
        body.box((x, 0.1, zf + 0.92), (0.62, 1.55, 0.06), "MI_Interior", rot)
        body.box((x - sign * 0.08, 0.1, zf + 0.45), (0.45, 1.55, 0.9), BLACK)
        for i in range(12):
            for r in range(2):
                col = ("MI_LedGreen", "MI_LedWhite", "MI_Screen")[(i + r) % 3]
                p = Vector((x + sign * (r * 0.12 - 0.06), -0.5 + i * 0.08, zf + 0.96 + r * 0.05 * -sign * 0.0))
                body.box(p, (0.035, 0.035, 0.03), col, rot)
        body.box((x + sign * 0.02, 0.55, zf + 0.99), (0.18, 0.28, 0.03), "MI_Screen", rot)
        body.box((x - sign * 0.2, -0.75, zf + 1.35), (0.03, 0.42, 0.28), "MI_Screen")


def build_running_gear(body):
    rot = Matrix.Rotation(-gx.ALPHA, 3, "Y")
    body.track_box(-13.6, 13.6, -0.75, 0.75, 0.22, 0.40, "MI_Bogie")
    for uc in (-10.5, 10.5):
        body.track_box(uc - 1.3, uc + 1.3, -0.82, 0.82, 0.16, 0.32, "MI_Bogie")
        for du in (-0.9, 0.9):
            for ys in (-0.6, 0.6):
                a = gx.track_point(uc + du, ys - 0.06, 0.33)
                b = gx.track_point(uc + du, ys + 0.06, 0.33)
                body.cylinder(a, b, 0.33, "MI_Bogie", segs=20)
            body.cylinder(gx.track_point(uc + du, -0.7, 0.33), gx.track_point(uc + du, 0.7, 0.33), 0.06, "MI_GalvSteel")
        # Schienenzangenbremsen
        for ys in (-0.6, 0.6):
            body.track_box(uc - 0.35, uc + 0.35, ys - 0.12, ys + 0.12, 0.02, 0.16, "MI_RustySteel")
    # Seilkopf an der Bergseite
    body.track_box(HALF - 0.2, HALF + 0.5, -0.2, 0.2, 0.05, 0.3, "MI_GalvSteel")
    _ = rot


def add_text_side(body, text, size, u_start, side, z0, width_target=None):
    curve = bpy.data.curves.new("txt", type="FONT")
    font_path = "C:/Windows/Fonts/arialbd.ttf"
    if os.path.exists(font_path):
        curve.font = bpy.data.fonts.load(font_path)
    curve.body = text
    curve.size = size
    curve.space_character = 1.25
    curve.fill_mode = "NONE"
    curve.bevel_depth = 0.022
    curve.bevel_resolution = 1
    curve.resolution_u = 4
    obj = bpy.data.objects.new("txt", curve)
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.view_layer.update()
    xs = [v[0] for v in obj.bound_box]
    width = max(xs) - min(xs)
    scale = (width_target / width) if width_target else 1.0
    y_side = side * (1.05 + 0.025)

    def tf(co):
        tx = (co.x - min(xs)) * scale
        if side > 0:
            return P(u_start - tx, y_side + co.z, z0 + co.y)
        return P(u_start + tx, y_side - co.z, z0 + co.y)

    body.add_object_mesh(obj, tf, "MI_WhiteLine")
    bpy.data.objects.remove(obj)


IBEX = [
    # Kopf/Hals (geschlossen), Einheiten ~ m
    [(0.0, 1.2), (0.25, 0.8), (0.42, 0.45), (0.38, 0.28), (0.22, 0.2), (0.1, 0.24), (0.06, -0.12),
     (-0.12, 0.25), (-0.5, 0.18), (-0.8, -0.7), (-1.25, -0.7), (-1.15, 0.55), (-0.65, 1.35), (0.0, 1.2)],
    # Horn
    [(-0.05, 1.25), (-0.25, 1.9), (-0.65, 2.4), (-1.2, 2.6), (-1.7, 2.35), (-1.95, 1.75), (-1.75, 1.2),
     (-1.35, 1.0), (-1.5, 1.5), (-1.3, 2.0), (-0.85, 2.12), (-0.5, 1.65), (-0.62, 1.38)],
]


def add_ibex(body, u_center, side, z0, scale=1.05):
    curve = bpy.data.curves.new("ibex", type="CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = 0.022
    curve.bevel_resolution = 1
    for pts in IBEX:
        sp = curve.splines.new("NURBS")
        sp.points.add(len(pts) - 1)
        for p, (x, y) in zip(sp.points, pts):
            p.co = (x, y, 0.0, 1.0)
        sp.order_u = 3
        sp.use_endpoint_u = True
        sp.resolution_u = 8
    obj = bpy.data.objects.new("ibex", curve)
    bpy.context.scene.collection.objects.link(obj)
    y_side = side * (1.05 + 0.025)

    def tf(co):
        # Kopf schaut zur Fahrzeugmitte
        if side > 0:
            return P(u_center + co.x * scale, y_side + co.z, z0 + co.y * scale)
        return P(u_center - co.x * scale, y_side - co.z, z0 + co.y * scale)

    body.add_object_mesh(obj, tf, "MI_WhiteLine")
    bpy.data.objects.remove(obj)


def build_livery(body):
    # Rechte Seite (+Y): Steinbock bergseitig, EXPRESS läuft talwärts (liest sich von außen links->rechts)
    add_ibex(body, 10.4, 1, 0.95)
    add_text_side(body, "EXPRESS", 2.7, 7.6, 1, 0.75, width_target=19.5)
    add_ibex(body, -10.4, -1, 0.95)
    add_text_side(body, "EXPRESS", 2.7, -7.6, -1, 0.75, width_target=19.5)


def build_door():
    door = gx.Builder("SM_TrainDoor")
    y0, y1 = 1.05, 1.085
    # Rahmen schwarz, unten Lackfeld, oben Fenster
    door.sheared_box(-0.45, 0.45, y0, y1, 0.70, 0.78, BLACK)
    door.sheared_box(-0.45, 0.45, y0, y1, 2.87, 2.95, BLACK)
    door.sheared_box(-0.45, -0.38, y0, y1, 0.78, 2.87, BLACK)
    door.sheared_box(0.38, 0.45, y0, y1, 0.78, 2.87, BLACK)
    door.sheared_box(-0.38, 0.38, y0, y1, 0.78, 1.55, PAINT)
    door.sheared_box(-0.38, 0.38, y0, y1, 1.55, 1.62, BLACK)
    pts = [P(-0.38, y1 - 0.01, 1.62), P(0.38, y1 - 0.01, 1.62), P(0.38, y1 - 0.01, 2.87), P(-0.38, y1 - 0.01, 2.87)]
    door.face_rev(pts, GLASS)
    door.face(pts, GLASS)
    return door.finish()


def main():
    gx.reset_scene()
    body = gx.Builder("SM_TrainBody")
    glass = gx.Builder("SM_TrainGlass")
    build_body(body, glass)
    build_interior(body)
    build_running_gear(body)
    build_livery(body)
    body_obj = body.finish()
    glass_obj = glass.finish()
    door_obj = build_door()
    for obj in (body_obj, glass_obj, door_obj):
        gx.export_fbx(obj, OUT)

    prev = os.path.join(OUT, "preview")
    os.makedirs(prev, exist_ok=True)
    gx.render_preview([body_obj, glass_obj], (-9, 22, 6), (2, 0, 1), os.path.join(prev, "train_side.png"))
    gx.render_preview([body_obj, glass_obj], (24, -9, 10), (12, 0, 4), os.path.join(prev, "train_front.png"))
    gx.render_preview([body_obj], (2.2, 0.35, 2.8), (6, 0.0, 3.2), os.path.join(prev, "train_inside.png"), lens=18)


main()
