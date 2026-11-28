# Erzeugt das Fahrzeug des Gletscherexpress (Carvatech-Design 2022):
#   SM_TrainBody  (opak, Nanite)  – Wagenkasten, Innenraum, Kanzel, Trennwände, Fahrwerk, Beschriftung
#   SM_TrainGlass (transluzent)   – alle Scheiben
#   SM_TrainDoor  (eine Fahrgast-Schiebetür, wird pro Abteil instanziert, Ursprung: Türmitte auf Abteilboden)
#
# Koordinaten: u entlang Zug (bergwärts +), y seitlich (Blender +Y = Bahnsteigseite), z lotrecht.
# Der Wagenkasten ist "gestuft": Fenster, Türen und Unterkante sind je Abteil waagrecht (folgen dem
# waagrechten Abteilboden), nur das Dach läuft mit der Strecke schräg - wie beim Vorbild.
# Ursprung: Schienenlinie in Zugmitte. Aufruf: blender -b --factory-startup -P build_train.py -- <Ausgabeordner>
import math
import os
import sys

import bmesh
import bpy
from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gx_blender as gx  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")

LENGTH = 29.0
HALF = LENGTH / 2
N = 8
CL = LENGTH / N
SA, CA = gx.SIN_A, gx.COS_A
P = gx.shear_point           # (u, y, zr) -> Welt; zr = Höhe über der Schienenlinie

FLOOR_OFF = 0.75             # Abteilboden über Schienenlinie am bergseitigen Abteilende
CAB_LEN = 2.15               # Länge des Kommandostands (eigener Raum) ab Zugende
NOSE = 1.36                  # Kanzel bis zur Vorderkante der Fahrertür
UE = HALF - NOSE             # Schulter der Kanzel
CAB_DOOR = (HALF - 2.12, HALF - 1.36)   # Fahrertür (beide Seiten), |u|; Bahnsteigseite als echte Drehtür
WALL = 0.06

PAINT, GLASS, BLACK, INTERIOR = "MI_TrainPaint", "MI_TrainGlass", "MI_FrameBlack", "MI_Interior"
GREY, ROOF = "MI_TrainGrey", "MI_TrainRoof"

# Querschnitt: (y, Typ, Wert). Typ "h" = über Abteilboden (waagrecht), "r" = über Schienenlinie (geneigt)
PROFILE = [(-0.88, "h", -0.30), (-1.05, "h", -0.05), (-1.05, "h", 0.95), (-1.05, "h", 1.86),
           (-0.97, "r", 3.72), (-0.68, "r", 4.02), (0.68, "r", 4.02), (0.97, "r", 3.72),
           (1.05, "h", 1.86), (1.05, "h", 0.95), (1.05, "h", -0.05), (0.88, "h", -0.30)]
NP = len(PROFILE)
# Kanzel-Schulter: fester Querschnitt (für beide Enden gleich)
NOSE_PROFILE = [(-0.88, 0.42), (-1.05, 0.70), (-1.05, 1.55), (-1.05, 3.40), (-0.97, 3.72), (-0.68, 4.02),
                (0.68, 4.02), (0.97, 3.72), (1.05, 3.40), (1.05, 1.55), (1.05, 0.70), (0.88, 0.42)]


def boundaries():
    return [-HALF + k * CL for k in range(N + 1)]


def floor_of(k):
    return boundaries()[k + 1] * SA + FLOOR_OFF


CAB_FLOOR_UP = floor_of(N - 1)
CAB_FLOOR_DN = floor_of(0)          # wie Abteil 1: Fahrertür und erste Fahrgasttür ebenerdig von einem Podest


def floor_at(u):
    if u >= HALF - CAB_LEN:
        return CAB_FLOOR_UP
    if u <= -HALF + CAB_LEN:
        return CAB_FLOOR_DN
    k = max(0, min(N - 1, int((u + HALF) // CL)))
    return floor_of(k)


def ring(u, floor_abs=None):
    fl = floor_at(u) if floor_abs is None else floor_abs
    return [(u, y, (fl + v - u * SA) if t == "h" else v) for (y, t, v) in PROFILE]


def door_center(k):
    c = -HALF + (k + 0.5) * CL
    if k == 0:
        c += 0.92   # zur Kanzel hin (Bahnsteigtreppe zum Nachbarpodest sonst zu steil), Türzarge vor der Trennwand
    elif k == N - 1:
        c -= 0.92
    return c


def door_range(k):
    c = door_center(k)
    return c - 0.45, c + 0.45


def inset_2d(poly, d):
    """2D-Polygon (y, z), im Uhrzeigersinn, um d nach innen versetzen."""
    res = []
    n = len(poly)
    for i in range(n):
        p_prev, p, p_next = Vector(poly[i - 1]), Vector(poly[i]), Vector(poly[(i + 1) % n])
        d1 = (p - p_prev).normalized()
        d2 = (p_next - p).normalized()
        n1 = Vector((d1.y, -d1.x))
        n2 = Vector((d2.y, -d2.x))
        m = (n1 + n2) / (1.0 + n1.dot(n2))
        q = p + m * d
        res.append((q.x, q.y))
    return res


def inner_ring(r):
    u = r[0][0]
    poly = inset_2d([(y, z) for (_, y, z) in r], WALL)
    return [(u, y, z) for (y, z) in poly]


def inset(pts, d):
    """Ebenes, konvexes Polygon (3D-Punkte) um d nach innen versetzen."""
    vs = [Vector(p) for p in pts]
    c = sum(vs, Vector()) / len(vs)
    n = Vector()
    for i in range(len(vs)):
        n += (vs[i] - c).cross(vs[(i + 1) % len(vs)] - c)
    n.normalize()
    out = []
    for i in range(len(vs)):
        p0, p1, p2 = vs[i - 1], vs[i], vs[(i + 1) % len(vs)]
        e1 = (p1 - p0).normalized()
        e2 = (p2 - p1).normalized()
        n1 = n.cross(e1)
        n2 = n.cross(e2)
        if n1.dot(c - p1) < 0:
            n1 = -n1
        if n2.dot(c - p1) < 0:
            n2 = -n2
        m = (n1 + n2) / (1.0 + n1.dot(n2))
        out.append(Vector(p1 + m * d))
    return out


def framed_world(body, glass, quad, d, frame_mat=BLACK):
    """Fenster: schwarzer Gummirahmen (Breite d) + Scheibe, beidseitig sichtbar."""
    inner = inset(quad, d)
    k = len(quad)
    for i in range(k):
        q = [quad[i], quad[(i + 1) % k], inner[(i + 1) % k], inner[i]]
        body.face(q, frame_mat)
        body.face_rev(q, frame_mat)
    glass.face(inner, GLASS)
    glass.face_rev(inner, GLASS)


# ---------------------------------------------------------------------------
# Wagenkasten
# ---------------------------------------------------------------------------
def ring_positions():
    us = {-(UE - 0.12), UE - 0.12, HALF - CAB_LEN - 0.05, HALF - CAB_LEN + 0.05,
          -(HALF - CAB_LEN) - 0.05, -(HALF - CAB_LEN) + 0.05}
    for b in boundaries()[1:-1]:
        us.update((b - 0.08, b + 0.08))
    for k in range(N):
        d0, d1 = door_range(k)
        us.update((d0 - 0.08, d0, d1, d1 + 0.08))
    for s in (1, -1):
        us.update((s * CAB_DOOR[0], s * CAB_DOOR[1]))
    lim = UE - 0.12
    us = sorted(u for u in us if -lim <= u <= lim)
    out = []
    for u in us:
        if not out or abs(u - out[-1]) > 1e-4:
            out.append(u)
    return out


def segment_kind(um):
    """Klassifiziert einen Wagenkastenabschnitt anhand seiner Mitte."""
    au = abs(um)
    cab = au > HALF - CAB_LEN
    pillar = any(abs(um - b) < 0.08 for b in boundaries()[1:-1]) or abs(au - (HALF - CAB_LEN)) < 0.05
    door = frame = False
    for k in range(N):
        d0, d1 = door_range(k)
        if d0 < um < d1:
            door = True
        elif d0 - 0.08 < um < d0 or d1 < um < d1 + 0.08:
            frame = True
    cab_door = CAB_DOOR[0] < au < CAB_DOOR[1]
    return cab, pillar, door, frame, cab_door


def body_material(um, j):
    cab, pillar, door, frame, cab_door = segment_kind(um)
    right = j in (7, 8, 9, 10)
    if j in (0, 10, 11):
        return BLACK
    if j in (4, 5, 6):
        return ROOF
    if j in (1, 2, 8, 9) and door:
        return None                      # Türöffnungen beidseitig (getrennter Aus- und Einstieg)
    if j in (1, 2) and frame:
        return BLACK
    if right and j in (8, 9) and cab_door:
        return None                      # Fahrertür Bahnsteigseite (eigenes Türblatt SM_CabDoor)
    if right and j in (8, 9) and frame:
        return BLACK
    if pillar:
        return BLACK
    if cab:
        return GREY
    if j in (2, 8):
        return GLASS
    return PAINT


def build_body(body, glass):
    us = ring_positions()
    rings = [ring(u) for u in us]
    rings_in = [inner_ring(r) for r in rings]
    for i in range(len(rings) - 1):
        a, b = rings[i], rings[i + 1]
        ai, bi = rings_in[i], rings_in[i + 1]
        um = 0.5 * (a[0][0] + b[0][0])
        for j in range(NP):
            jn = (j + 1) % NP
            m = body_material(um, j)
            if m is None:
                continue
            quad = [P(*a[j]), P(*b[j]), P(*b[jn]), P(*a[jn])]
            quad_in = [P(*ai[j]), P(*bi[j]), P(*bi[jn]), P(*ai[jn])]
            if m == GLASS:
                framed_world(body, glass, quad, 0.045)
            else:
                body.face(quad, m)
                if j != 11:
                    body.face_rev(quad_in, INTERIOR)

    # Übergang Wagenkasten -> Kanzelschulter (fester Querschnitt), unten zum Bug abfallend
    for s in (1, -1):
        r_body = ring(s * (UE - 0.12))
        r_sh = [(s * UE, y, z) for (y, z) in NOSE_PROFILE]
        a, b = (r_body, r_sh) if s > 0 else (r_sh, r_body)
        for j in range(NP):
            jn = (j + 1) % NP
            m = BLACK if j in (0, 10, 11) else (ROOF if j in (4, 5, 6) else GREY)
            quad = [P(*a[j]), P(*b[j]), P(*b[jn]), P(*a[jn])]
            body.face(quad, m)
            body.face_rev(quad, INTERIOR)
        build_nose(body, glass, s)
        build_cab_door(body, glass, s)

    # Grüne LED-Leisten über den Fahrgasttüren, Logo-Schriftzüge
    for k in range(N):
        c = door_center(k)
        fl = floor_of(k)
        for sd in (1, -1):
            body.box((c * CA, sd * 1.07, fl + 1.95), (0.62 * CA, 0.03, 0.035), "MI_LedGreen")
            body.box((c * CA, sd * 1.064, fl + 1.95), (0.70 * CA, 0.02, 0.07), BLACK)


def build_cab_door(body, glass, s):
    """Fahrertür an beiden Seiten der Kanzelzone: graue Füllung, Fenster mit abgeschrägter Ecke, Hebelgriff."""
    fl = CAB_FLOOR_UP if s > 0 else CAB_FLOOR_DN
    u0, u1 = CAB_DOOR
    # Bahnsteigseite: Türzarge um die Öffnung (Türblatt ist SM_CabDoor und dreht in Unreal)
    for (ua, ub, za, zb) in ((u0 - 0.04, u0, -0.06, 1.90), (u1, u1 + 0.04, -0.06, 1.90), (u0 - 0.04, u1 + 0.04, 1.86, 1.92)):
        xa, xb = sorted((s * ua * CA, s * ub * CA))
        body.box(((xa + xb) / 2, 1.05, fl + (za + zb) / 2), (xb - xa, 0.08, zb - za), BLACK)
    body.box((s * (u0 + u1) / 2 * CA, 0.98, fl - 0.07), ((u1 - u0) * CA, 0.16, 0.04), "MI_GalvSteel")   # Trittkante
    for side in (-1,):
        y = side * (1.05 + 0.012)
        def W(u, z):
            return Vector((s * u * CA, y, fl + z))
        # Türfuge (schwarze Kontur)
        for (ua, ub, za, zb) in ((u0, u0 + 0.025, -0.02, 1.95), (u1 - 0.025, u1, -0.02, 1.95),
                                 (u0, u1, 1.93, 1.96), (u0, u1, -0.03, -0.0)):
            xa, xb = sorted((s * ua * CA, s * ub * CA))
            body.box(((xa + xb) / 2, y, fl + (za + zb) / 2), (xb - xa, 0.012, zb - za), BLACK)
        # Fenster mit abgeschrägter oberer Ecke (zur Kanzel hin)
        uw0, uw1 = u0 + 0.09, u1 - 0.08
        zw0, zw1 = 1.0, 1.82
        pts = [W(uw0, zw0), W(uw1, zw0), W(uw1, zw1 - 0.16), W(uw1 - 0.16, zw1), W(uw0, zw1)]
        if (s > 0) != (side > 0):
            pts.reverse()
        framed_world(body, glass, pts, 0.035)
        # Griff
        hx = s * (u0 + 0.10) * CA
        body.box((hx, y + side * 0.03, fl + 1.0), (0.03, 0.03, 0.03), BLACK)
        body.box((hx + s * 0.07, y + side * 0.05, fl + 1.0), (0.16, 0.025, 0.025), BLACK)


# ---------------------------------------------------------------------------
# Kanzel (Kommandostand-Haube)
# ---------------------------------------------------------------------------
SILL_U = HALF - 0.20
SILL_Z = 1.30
WS_SLOPE = 0.42
NOSE_C = (HALF - 0.9, 0.0, 1.9)


def ws_u(z):
    if z <= SILL_Z + 1e-6:
        return SILL_U - 0.25
    return SILL_U - (z - SILL_Z) * WS_SLOPE


def ws_scale(z):
    if z <= SILL_Z + 1e-6:
        return 0.93
    t = (z - SILL_Z) / (4.02 - SILL_Z)
    return 0.95 - 0.24 * t


def to_world(p, sign):
    u, y, z = p
    return P(sign * u, y, z)


def emit(builder, pts, mat, sign, center=NOSE_C, both=False, inner_mat=None):
    w = [to_world(p, sign) for p in pts]
    c = to_world(center, sign)
    n = Vector()
    centroid = sum(w, Vector()) / len(w)
    for i in range(len(w)):
        n += (w[i] - centroid).cross(w[(i + 1) % len(w)] - centroid)
    if n.dot(centroid - c) < 0:
        w.reverse()
    builder.face(w, mat)
    if both:
        builder.face_rev(w, mat)
    elif inner_mat:
        builder.face_rev(w, inner_mat)


def framed_nose(body, glass, pts, d, sign):
    world = [to_world(p, sign) for p in pts]
    framed_world(body, glass, world, d)


def build_nose(body, glass, sign):
    """Kanzel nach Fotos (References/2022_06_02_..._35_, ..._12_, Screenshot 170116) und Carvatech-Visualisierung:
    facettierter Bug, Frontscheibe ~25° zurückgeneigt und nach oben schmaler, große Eckscheiben mit schwarzen
    A-Säulen, Seitenfenster bis zur Fahrertür, flache Dachhaube mit leichtem Schirm, vorstehender Frontkragen mit
    abgefasten Ecken und zwei eingelassenen LED-Leisten, darunter zurückgesetzte Bugschürze und schwarze Schürze.
    Koordinaten (u, y, z): u entlang Zug ab Zugmitte, z über der Schienenlinie (geschert wie der Wagenkasten)."""
    H = HALF
    zc, zt, ze, zr = 1.55, 3.88, 3.72, 4.02          # Scheibenunterkante, -oberkante, Dachkante, Dach
    cen = (H - 1.0, 0.0, 2.0)
    S = {k: (UE, y, z) for k, (y, z) in enumerate(NOSE_PROFILE)}
    WB = {-1: (H - 0.05, -0.84, zc), 1: (H - 0.05, 0.84, zc)}        # Frontscheibe unten
    WT = {-1: (H - 1.00, -0.66, zt), 1: (H - 1.00, 0.66, zt)}        # Frontscheibe oben
    SB = {-1: (H - 0.34, -1.05, zc), 1: (H - 0.34, 1.05, zc)}        # Eckscheibe hinten unten
    ST = {-1: (H - 1.25, -0.97, ze), 1: (H - 1.25, 0.97, ze)}        # Eckscheibe hinten oben
    RT = {-1: (H - 0.93, -0.66, zr), 1: (H - 0.93, 0.66, zr)}        # Dach-Vorderkante (Schirm)

    def em(pts, mat, inner=INTERIOR, both=False):
        emit(body, pts, mat, sign, center=cen, both=both, inner_mat=None if both else inner)

    # --- Verglasung: Frontscheibe, Eckscheiben, Seitenfenster (schwarze Rahmen = A-Säulen) ---
    framed_nose(body, glass, [WB[-1], WB[1], WT[1], WT[-1]], 0.085, sign)
    for sd in (-1, 1):
        framed_nose(body, glass, [SB[sd], WB[sd], WT[sd], ST[sd]], 0.075, sign)
        k2, k3, k4 = (2, 3, 4) if sd < 0 else (9, 8, 7)
        framed_nose(body, glass, [S[k2], SB[sd], ST[sd], S[k4], S[k3]], 0.06, sign)
    # Schirm über der Frontscheibe, Dach, Dachkanten
    em([WT[-1], WT[1], RT[1], RT[-1]], ROOF)
    em([S[5], S[6], RT[1], RT[-1]], ROOF)
    em([S[4], ST[-1], WT[-1], RT[-1], S[5]], ROOF)
    em([S[7], ST[1], WT[1], RT[1], S[6]], ROOF)

    # --- Frontkragen und Bugschürze: Grundrisse je Höhe (von links hinten nach rechts hinten) ---
    def ring_at(z, front_u, front_y, side_y, chamfer_u):
        return [(UE, -side_y, z), (front_u - chamfer_u, -side_y, z), (front_u, -front_y, z),
                (front_u, front_y, z), (front_u - chamfer_u, side_y, z), (UE, side_y, z)]
    r_top = ring_at(zc, H + 0.04, 0.86, 1.05, 0.38)      # Oberkante Kragen (steht 9 cm vor der Scheibe)
    r_mid = ring_at(0.95, H + 0.04, 0.86, 1.05, 0.38)    # Unterkante Kragen
    r_low = ring_at(0.70, H - 0.24, 0.78, 1.05, 0.30)
    r_bot = ring_at(0.42, H - 0.62, 0.70, 0.88, 0.25)
    for ra, rb, mat in ((r_top, r_mid, GREY), (r_mid, r_low, GREY), (r_low, r_bot, BLACK)):
        for j in range(len(ra) - 1):
            em([ra[j], ra[j + 1], rb[j + 1], rb[j]], mat)
    em(list(reversed(r_bot)), BLACK)                       # Boden der Kanzel
    # Kragen-Oberseite zwischen Kragenkante und Scheibe/Eckscheiben
    em([r_top[2], r_top[3], WB[1], WB[-1]], BLACK)
    em([r_top[1], r_top[2], WB[-1], SB[-1]], BLACK)
    em([r_top[3], r_top[4], SB[1], WB[1]], BLACK)

    # --- LED-Leisten im Kragen (schwarze Mulde, 4 Module je Seite) ---
    uf = H + 0.045
    for ys in (-1, 1):
        yc = ys * 0.50
        body.box(to_world((uf - 0.012, yc, 1.17), sign), (0.03, 0.62, 0.11), BLACK)
        for i in range(4):
            yy = yc + (-0.21 + i * 0.14)
            # eigener Slot je Zugende: Unreal schaltet weiß (Abblend/Fern) bzw. rot (Schlusslicht) per MID
            body.box(to_world((uf + 0.004, yy, 1.17), sign), (0.012, 0.10, 0.045),
                     "MI_HeadlampUp" if sign > 0 else "MI_HeadlampDown")
    # Fahrzeugnummer-Feld und Kupplung unter der Schürze
    body.box(to_world((H - 0.70, 0.0, 0.30), sign), (0.40, 0.46, 0.20), "MI_Bogie")
    body.box(to_world((H - 0.48, 0.0, 0.27), sign), (0.18, 0.16, 0.10), "MI_GalvSteel")
    body.cylinder(to_world((H - 0.40, 0.0, 0.27), sign), to_world((H - 0.30, 0.0, 0.27), sign), 0.045, "MI_GalvSteel", segs=10)

    # --- Scheibenwischer in Parkstellung: Achse unten rechts (von vorn) auf dem Rahmen unter der Scheibe, Arm liegt
    #     flach an der Scheibenunterkante zur Mitte, Wischblatt am Armende parallel zur Unterkante (wie bei
    #     Straßenbahnen/Standseilbahnen mit großer, flacher Frontscheibe). Motorabdeckung und Waschdüse am Kragen.
    def on_glass(y, t, off=0.035):
        a, b = Vector(WB[1]), Vector(WT[1])
        u = a.x + (b.x - a.x) * t
        z = a.z + (b.z - a.z) * t
        n = Vector((b.z - a.z, 0.0, -(b.x - a.x))).normalized()   # Scheibennormale nach vorn/oben
        return (u + n.x * off, y, z + n.z * off)
    W = lambda p: to_world(p, sign)
    py = 0.60 * sign                                           # Achse rechts außen (von vorn gesehen)
    tip_y = -0.18 * sign                                       # Armende Richtung Mitte
    body.box(W(on_glass(py, -0.035, 0.03)), (0.07, 0.10, 0.05), BLACK)                       # Motorabdeckung
    body.cylinder(W(on_glass(py, -0.02, 0.0)), W(on_glass(py, -0.02, 0.065)), 0.022, "MI_GalvSteel", segs=14)  # Achse
    body.cylinder(W(on_glass(py, -0.02, 0.065)), W(on_glass(py, -0.02, 0.075)), 0.028, BLACK, segs=14)       # Mutterkappe
    # Armfuß mit Feder (kurz abgewinkelt), dann flacher Arm
    knee = on_glass(py - 0.16 * sign, 0.03, 0.045)
    body.cylinder(W(on_glass(py, -0.02, 0.07)), W(knee), 0.014, BLACK, segs=10)
    body.cylinder(W(knee), W(on_glass(tip_y, 0.045, 0.032)), 0.009, BLACK, segs=8)
    body.cylinder(W(on_glass(py - 0.05 * sign, 0.0, 0.06)), W(on_glass(py - 0.13 * sign, 0.02, 0.05)), 0.006, "MI_GalvSteel", segs=6)  # Feder
    # Wischblatt: Tragbügel + Gummi, 0,85 m, parallel zur Unterkante, Mitte am Armende
    clip = on_glass(tip_y, 0.05, 0.028)
    body.box(W(clip), (0.03, 0.05, 0.025), BLACK)
    b0, b1 = on_glass(tip_y + 0.40 * sign, 0.055, 0.020), on_glass(tip_y - 0.45 * sign, 0.055, 0.020)
    body.cylinder(W(b0), W(b1), 0.008, BLACK, segs=8)
    body.cylinder(W(on_glass(tip_y + 0.40 * sign, 0.055, 0.008)), W(on_glass(tip_y - 0.45 * sign, 0.055, 0.008)), 0.005, "MI_Rubber", segs=6)
    body.cylinder(W(on_glass(-0.45 * sign, -0.03, 0.0)), W(on_glass(-0.45 * sign, -0.03, 0.03)), 0.008, "MI_GalvSteel", segs=8)  # Waschdüse


def build_cab_door_leaf():
    """Türblatt der Fahrertür (Bahnsteigseite). Ursprung: Scharnierachse unten an der Außenfläche;
    +X = zur Kanzel hin, -Y (Blender) = nach außen, Unreal dreht es um Z (öffnet nach außen)."""
    d = gx.Builder("SM_CabDoor")
    u0, u1 = CAB_DOOR
    w = (u1 - u0) * CA - 0.01
    t = 0.05
    # Blatt (grau), innen Verkleidung
    d.box((w / 2, -t / 2, 0.92), (w, t, 1.90), GREY)
    # Fenster mit abgeschrägter oberer Ecke zur Kanzel hin (beidseitig gerahmt)
    pts = [Vector((0.09, -t - 0.002, 1.00)), Vector((w - 0.08, -t - 0.002, 1.00)), Vector((w - 0.08, -t - 0.002, 1.62)),
           Vector((w - 0.24, -t - 0.002, 1.80)), Vector((0.09, -t - 0.002, 1.80))]
    framed_world(d, d, pts, 0.035)
    # Griff außen (Hebel) und innen, Gummidichtung an der Schließkante, Fahrzeugnummer
    d.box((w - 0.10, -t - 0.03, 1.02), (0.03, 0.03, 0.03), BLACK)
    d.box((w - 0.17, -t - 0.05, 1.02), (0.16, 0.025, 0.025), BLACK)
    d.box((w - 0.10, 0.02, 1.02), (0.14, 0.025, 0.025), "MI_Stainless")
    d.box((w - 0.005, -t / 2, 0.92), (0.012, t + 0.01, 1.88), "MI_Rubber")
    return d.finish()


# ---------------------------------------------------------------------------
# Innenraum
# ---------------------------------------------------------------------------
def strap_handle(b, top):
    """Haltegriff wie in Bahnen üblich: Klemmschelle um die Haltestange, Gurtband, D-Griff aus rundem Kunststoff."""
    x, y, z = top.x, top.y, top.z
    b.cylinder((x - 0.025, y, z), (x + 0.025, y, z), 0.026, "MI_Stainless", segs=14)     # Schelle
    b.box((x, y, z - 0.035), (0.03, 0.012, 0.03), "MI_Stainless")                         # Schellenfuß
    b.box((x, y, z - 0.13), (0.032, 0.006, 0.17), "MI_Rubber")                             # Gurtband
    b.box((x, y, z - 0.22), (0.05, 0.02, 0.03), "MI_Rubber")                               # Gurtschlaufe
    # D-Griff: oben gerade Querstange, unten Bogen (Ring aus Segmenten), Ebene entlang der Stange
    zc, r = z - 0.29, 0.06
    pts = []
    for i in range(13):
        a = math.radians(180 + 15 * i)                         # unterer Halbbogen
        pts.append((x + r * math.cos(a), y, zc + 0.6 * r * math.sin(a)))
    pts.append((x + r, y, zc + 0.045))
    pts.append((x - r, y, zc + 0.045))
    pts.append(pts[0])
    for pa, pb in zip(pts, pts[1:]):
        b.cylinder(pa, pb, 0.011, "MI_KnobBlack", segs=8)


def build_interior(body):
    st = "MI_Stainless"
    bnds = boundaries()
    cab_u = HALF - CAB_LEN
    for k in range(N):
        b0, b1 = bnds[k], bnds[k + 1]
        zf = floor_of(k)
        u_lo, u_hi = b0, b1
        if k == 0:
            u_lo = -cab_u
        if k == N - 1:
            u_hi = cab_u
        body.box(((u_lo + u_hi) * 0.5 * CA, 0, zf - 0.04), ((u_hi - u_lo) * CA - 0.02, 1.98, 0.08), "MI_InteriorFloor")
        if k > 0:
            zl = floor_of(k - 1)
            x = b0 * CA
            top = zf + 0.85
            body.box((x, 0, (zl + top) * 0.5), (0.06, 1.98, top - zl), INTERIOR)
            # Riffelblech an der Trennwand
            body.box((x - 0.035, 0, zl + 0.55), (0.012, 1.9, 1.0), "MI_GalvSteel")
            body.cylinder((x + 0.06, -0.92, zf + 0.95), (x + 0.06, 0.92, zf + 0.95), 0.02, st)
            for ys in (-0.92, 0.0, 0.92):
                body.cylinder((x + 0.06, ys, zf), (x + 0.06, ys, zf + 0.95), 0.018, st)
            # Klappsitzbank
            body.box((x - 0.24, 0, zl + 0.46), (0.40, 1.80, 0.05), INTERIOR)
            body.box((x - 0.05, 0, zl + 0.75), (0.04, 1.80, 0.50), INTERIOR)
            body.cylinder((x - 0.46, -0.9, zl + 0.49), (x - 0.46, 0.9, zl + 0.49), 0.02, st)
            zc = P(b0 + 0.35, 0, 3.85).z - 0.45
            body.box(((b0 + 0.35) * CA, 0.0, zc), (0.05, 0.62, 0.36), BLACK)
            body.box(((b0 + 0.35) * CA + 0.03, 0.0, zc), (0.012, 0.56, 0.31), "MI_Screen")
        um = (max(b0, -cab_u) + min(b1, cab_u)) * 0.5 + 0.4      # nur im Fahrgastraum
        xm = um * CA
        body.cylinder((xm, 0.0, zf), (xm, 0.0, P(um, 0, 3.95).z), 0.02, st)

    # Kommandostände: Riffelblechboden, Alu-Wandverkleidung mit Sicken, Ablage mit Feuerlöscher und Verbandkasten
    for s, fl in ((1, CAB_FLOOR_UP), (-1, CAB_FLOOR_DN)):
        u_lo, u_hi = cab_u, HALF - 0.35
        body.box((s * (u_lo + u_hi) * 0.5 * CA, 0, fl - 0.04), ((u_hi - u_lo) * CA, 1.98, 0.08), "MI_TreadPlate")
        # Wandverkleidung Gegenseite (unter dem Seitenfenster), senkrechte Sicken
        ua, ub = cab_u + 0.06, HALF - 1.42
        xa, xb = sorted((s * ua * CA, s * ub * CA))
        body.box(((xa + xb) / 2, -0.975, fl + 0.55), (xb - xa, 0.012, 0.95), "MI_BrushedAlu")
        x = xa + 0.06
        while x < xb - 0.04:
            body.box((x, -0.966, fl + 0.55), (0.018, 0.006, 0.93), "MI_BrushedAlu")
            x += 0.09
        body.box(((xa + xb) / 2, -0.962, fl + 1.035), (xb - xa, 0.03, 0.025), "MI_Stainless")   # Abschlussleiste
        body.box(((xa + xb) / 2, -0.975, fl + 0.05), (xb - xa, 0.02, 0.10), "MI_Rubber")       # Fußleiste
        # an der Trennwand (Kabinenseite): Feuerlöscher in Halterung, Verbandkasten, Kleiderhaken
        xw = s * (cab_u * CA + 0.05)
        body.cylinder((xw + s * 0.10, -0.62, fl + 0.12), (xw + s * 0.10, -0.62, fl + 0.58), 0.075, "MI_RedPaint", segs=24)
        body.cylinder((xw + s * 0.10, -0.62, fl + 0.58), (xw + s * 0.10, -0.62, fl + 0.66), 0.03, "MI_KnobBlack", segs=12)
        body.box((xw + s * 0.10, -0.55, fl + 0.66), (0.04, 0.12, 0.02), "MI_KnobBlack")
        body.box((xw + s * 0.02, -0.62, fl + 0.38), (0.04, 0.16, 0.05), "MI_GalvSteel")
        body.box((xw + s * 0.05, -0.66, fl + 1.45), (0.10, 0.34, 0.24), "MI_FirstAidGreen")   # Kunststoffkasten, leuchtet nicht
        body.box((xw + s * 0.101, -0.66, fl + 1.45), (0.004, 0.10, 0.03), "MI_LegendWhite")
        body.box((xw + s * 0.101, -0.66, fl + 1.45), (0.004, 0.03, 0.10), "MI_LegendWhite")
        body.box((xw + s * 0.03, 0.40, fl + 1.65), (0.06, 0.02, 0.08), "MI_Stainless")
    # Trennwand Fahrgastraum / Kommandostand mit verschlossener Tür und Fenster
    for s, fl in ((1, CAB_FLOOR_UP), (-1, CAB_FLOOR_DN)):
        x = s * cab_u * CA
        top = P(s * cab_u, 0, 3.90).z
        zt = top - fl
        body.box((x, -0.67, fl + zt / 2), (0.06, 0.66, zt), INTERIOR)
        body.box((x, 0.67, fl + zt / 2), (0.06, 0.66, zt), INTERIOR)
        body.box((x, 0.0, fl + 2.0 + (zt - 2.0) / 2), (0.06, 0.70, zt - 2.0), INTERIOR)
        body.box((x, 0.0, fl + 1.0), (0.05, 0.68, 2.0), GREY)                     # Tür
        body.box((x - s * 0.03, 0.22, fl + 1.0), (0.03, 0.12, 0.03), st)          # Griff
        body.box((x - s * 0.04, 0.0, fl + 2.3), (0.01, 0.40, 0.18), "MI_YellowMark")  # Schild "Kein Zutritt"
        body.box((x - s * 0.046, 0.0, fl + 2.3), (0.01, 0.30, 0.04), BLACK)

    # LED-Lichtbänder, Haltestangen und Griffe unter der Decke (folgen der Dachneigung)
    for ys in (-0.86, 0.86):
        body.sheared_box(-cab_u + 0.2, cab_u - 0.2, ys - 0.05, ys + 0.05, 3.70, 3.74, "MI_LedWarm")
    for ys in (-0.42, 0.42):
        body.cylinder(P(-cab_u + 0.3, ys, 3.62), P(cab_u - 0.3, ys, 3.62), 0.018, st, segs=10)
        u = -cab_u + 0.6
        while u < cab_u - 0.5:
            strap_handle(body, P(u, ys, 3.62))
            u += 0.75
    # Deckenleuchte im Kommandostand
    for s in (1, -1):
        p = P(s * (HALF - 1.2), 0, 3.85)
        body.box((p.x, 0, p.z - 0.04), (0.5, 0.25, 0.02), "MI_LedPanel")   # weich, sonst überstrahlt die Kanzel von außen


def build_running_gear(body):
    body.track_box(-13.6, 13.6, -0.75, 0.75, 0.22, 0.40, "MI_Bogie")
    for uc in (-10.5, 10.5):
        body.track_box(uc - 1.3, uc + 1.3, -0.82, 0.82, 0.16, 0.32, "MI_Bogie")
        for du in (-0.9, 0.9):
            for ys in (-0.6, 0.6):
                body.cylinder(gx.track_point(uc + du, ys - 0.06, 0.33), gx.track_point(uc + du, ys + 0.06, 0.33), 0.33,
                              "MI_Bogie", segs=24)
                body.cylinder(gx.track_point(uc + du, ys - 0.07, 0.33), gx.track_point(uc + du, ys + 0.07, 0.33), 0.12,
                              "MI_GalvSteel", segs=16)
            body.cylinder(gx.track_point(uc + du, -0.7, 0.33), gx.track_point(uc + du, 0.7, 0.33), 0.06, "MI_GalvSteel")
        for ys in (-0.6, 0.6):
            body.track_box(uc - 0.35, uc + 0.35, ys - 0.12, ys + 0.12, 0.02, 0.16, "MI_RustySteel")
    # Gerätekästen zwischen den Drehgestellen
    for uc in (-6.0, -2.0, 2.0, 6.0):
        body.track_box(uc - 1.2, uc + 1.2, -0.85, 0.85, 0.28, 0.42, "MI_Bogie")


# ---------------------------------------------------------------------------
# Beschriftung: EXPRESS-Umrisse, Steinbock, Logos
# ---------------------------------------------------------------------------
def font():
    path = "C:/Windows/Fonts/arialbd.ttf"
    return bpy.data.fonts.load(path) if os.path.exists(path) else None


def add_text_side(body, text, size, u_start, side, z0, width_target=None, outline=True, depth=0.018):
    curve = bpy.data.curves.new("txt", type="FONT")
    f = font()
    if f:
        curve.font = f
    curve.body = text
    curve.size = size
    curve.space_character = 1.25 if outline else 1.0
    if outline:
        curve.fill_mode = "NONE"
        curve.bevel_depth = depth
        curve.bevel_resolution = 1
    else:
        curve.fill_mode = "BOTH"
        curve.extrude = 0.002
    curve.resolution_u = 4
    obj = bpy.data.objects.new("txt", curve)
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.view_layer.update()
    xs = [v[0] for v in obj.bound_box]
    scale = (width_target / (max(xs) - min(xs))) if width_target else 1.0
    y_side = side * (1.05 + 0.0025)

    def tf(co):
        # Linie flach wie Lackierung: Rohrtiefe (co.z) auf 3 % gestaucht -> ~1 mm, keine plastischen Wülste
        tx = (co.x - min(xs)) * scale
        if side > 0:
            return P(u_start - tx, y_side + co.z * 0.03, z0 + co.y)
        return P(u_start + tx, y_side - co.z * 0.03, z0 + co.y)

    body.add_object_mesh(obj, tf, "MI_WhiteLine")
    bpy.data.objects.remove(obj)


IBEX = [
    # Kopf mit Hals und Bart (geschlossen)
    [(0.0, 1.0), (0.18, 0.78), (0.35, 0.55), (0.50, 0.38), (0.58, 0.27), (0.55, 0.19), (0.46, 0.16),
     (0.30, 0.15), (0.24, -0.05), (0.18, -0.30), (0.10, -0.38), (0.06, -0.12), (-0.10, 0.02), (-0.35, -0.30),
     (-0.55, -0.75), (-0.62, -1.00), (-1.30, -1.00), (-1.20, -0.30), (-1.02, 0.25), (-0.72, 0.78),
     (-0.40, 1.04), (0.0, 1.0)],
    # Horn, groß nach hinten geschwungen (Außenkante, Spitze, Innenkante)
    [(-0.05, 1.04), (-0.02, 1.55), (-0.25, 2.05), (-0.72, 2.42), (-1.35, 2.52), (-1.88, 2.25),
     (-2.12, 1.75), (-2.05, 1.25), (-1.78, 0.98), (-1.80, 1.35), (-1.62, 1.82), (-1.20, 2.06),
     (-0.74, 1.98), (-0.42, 1.62), (-0.36, 1.12)],
    # Hornringe
    [(-0.30, 1.55), (-0.05, 1.70)], [(-0.62, 1.90), (-0.48, 2.20)], [(-1.05, 2.05), (-1.05, 2.42)],
    [(-1.50, 1.98), (-1.68, 2.32)], [(-1.75, 1.55), (-2.05, 1.65)],
    # Auge
    [(0.12, 0.72), (0.20, 0.74), (0.22, 0.68), (0.14, 0.66), (0.12, 0.72)],
]


def add_ibex(body, u_center, side, z0, scale=0.72):
    curve = bpy.data.curves.new("ibex", type="CURVE")
    curve.dimensions = "3D"
    curve.bevel_depth = 0.018
    curve.bevel_resolution = 1
    for pts in IBEX:
        sp = curve.splines.new("NURBS" if len(pts) > 2 else "POLY")
        sp.points.add(len(pts) - 1)
        for p, (x, y) in zip(sp.points, pts):
            p.co = (x, y, 0.0, 1.0)
        if len(pts) > 2:
            sp.order_u = 3
            sp.use_endpoint_u = True
            sp.resolution_u = 10
    obj = bpy.data.objects.new("ibex", curve)
    bpy.context.scene.collection.objects.link(obj)
    y_side = side * (1.05 + 0.0025)

    def tf(co):
        if side > 0:
            return P(u_center + co.x * scale, y_side + co.z * 0.03, z0 + co.y * scale)
        return P(u_center - co.x * scale, y_side - co.z * 0.03, z0 + co.y * scale)

    body.add_object_mesh(obj, tf, "MI_WhiteLine")
    bpy.data.objects.remove(obj)


DOOR_OUT = 0.038      # Türblatt steht 3,8 cm vor der Wagenhaut (build_door: y0..y1 = 1,05..1,088)


def build_livery(body):
    """Schriftzug EXPRESS und Steinbock als flache Lackierungslinien. Die Geometrie wird an allen Türkanten
    geschnitten; Stücke innerhalb einer Türöffnung gehören zum Türblatt (fahren mit), der Rest zum Wagenkasten.
    Rückgabe: {(Seite, Abteil): [(Punkte in Türkoordinaten, Material)]}."""
    liv = gx.Builder("liv")
    # Höhenband mit Wagenkasten über die ganze Länge (gestufte Unterkante): 1,75 .. 3,7 m über der Schienenlinie
    add_ibex(liv, 9.6, 1, 2.30, scale=0.55)
    add_text_side(liv, "EXPRESS", 2.4, 7.0, 1, 1.82, width_target=18.0)
    add_ibex(liv, -9.6, -1, 2.30, scale=0.55)
    add_text_side(liv, "EXPRESS", 2.4, -7.0, -1, 1.82, width_target=18.0)
    bm = liv.bm
    bm.normal_update()
    cuts = []
    for k in range(N):
        d0, d1 = door_range(k)
        cuts += [((d0 * CA, 0, 0), (1, 0, 0)), ((d1 * CA, 0, 0), (1, 0, 0))]
        fl = floor_of(k)
        cuts += [((0, 0, fl - 0.05), (0, 0, 1)), ((0, 0, fl + 1.86), (0, 0, 1))]
    for bu in boundaries()[1:-1] + [HALF - CAB_LEN, -(HALF - CAB_LEN)]:
        cuts.append(((bu * CA, 0, 0), (1, 0, 0)))              # Abteilgrenzen: Unterkante springt dort
    for fl in (CAB_FLOOR_UP, CAB_FLOOR_DN):
        cuts.append(((0, 0, fl - 0.05), (0, 0, 1)))
    for co, no in cuts:
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=geom, plane_co=co, plane_no=no)
    bm.normal_update()
    doors = {}
    for f in bm.faces:
        c = f.calc_center_median()
        mat = liv.mats[f.material_index] if f.material_index < len(liv.mats) else "MI_WhiteLine"
        pts = [v.co.copy() for v in f.verts]
        side = 1 if c.y > 0 else -1
        if c.z < floor_at(c.x / CA) - 0.05:
            continue                     # unterhalb der (gestuften) Wagenkasten-Unterkante: nicht malen
        if f.normal.y * side < 0.2:
            continue                     # nur die Außenseite (wie Folie): von innen durchs Fenster unsichtbar
        target = None
        for k in range(N):
            d0, d1 = door_range(k)
            fl = floor_of(k)
            if d0 * CA < c.x < d1 * CA and fl - 0.05 < c.z < fl + 1.86:
                target = (side, k)
                break
        if target is None:
            body.face(pts, mat)
        else:
            sd, k = target
            cx = door_center(k) * CA
            fl = floor_of(k)
            doors.setdefault(target, []).append(
                ([Vector((v.x - cx, v.y + sd * DOOR_OUT, v.z - fl)) for v in pts], mat))
    bm.free()
    return doors


# ---------------------------------------------------------------------------
# Fahrgasttür (waagrechte Kanten, Ursprung Türmitte auf Abteilboden)
# ---------------------------------------------------------------------------
def build_door(name="SM_TrainDoor", parts=(), side=1):
    door = gx.Builder(name)
    glass = door
    hw = 0.45 * CA
    y0, y1 = 1.05, 1.088
    z0, z1 = -0.05, 1.86
    door.box((0, (y0 + y1) / 2, (z0 + z1) / 2), (2 * hw, y1 - y0, z1 - z0), PAINT)
    # Fensterausschnitt mit Rahmen
    wq = [Vector((-hw + 0.08, y1 + 0.001, 0.95)), Vector((hw - 0.08, y1 + 0.001, 0.95)),
          Vector((hw - 0.08, y1 + 0.001, 1.70)), Vector((-hw + 0.08, y1 + 0.001, 1.70))]
    wq.reverse()
    framed_world(door, glass, wq, 0.03)
    # Kantenschutz (Gummi) und Griffleiste
    door.box((-hw + 0.01, y1 + 0.004, (z0 + z1) / 2), (0.02, 0.01, z1 - z0), "MI_Rubber")
    door.box((hw - 0.01, y1 + 0.004, (z0 + z1) / 2), (0.02, 0.01, z1 - z0), "MI_Rubber")
    door.box((-hw + 0.12, y1 + 0.02, 0.95), (0.025, 0.03, 0.45), "MI_Stainless")
    # kleines Logo auf dem unteren Türfeld
    curve = bpy.data.curves.new("logo", type="FONT")
    f = font()
    if f:
        curve.font = f
    curve.body = "GLETSCHER\nEXPRESS"
    curve.size = 0.085
    curve.fill_mode = "BOTH"
    curve.extrude = 0.001
    obj = bpy.data.objects.new("logo", curve)
    bpy.context.scene.collection.objects.link(obj)
    bpy.context.view_layer.update()
    door.add_object_mesh(obj, lambda co: Vector((0.18 - co.x, y1 + 0.003 + co.z, 0.55 + co.y)), "MI_WhiteLine")
    bpy.data.objects.remove(obj)
    # Lackierungsstück dieser Tür (in Türkoordinaten, schon auf der richtigen Seite) - vorher rechts aufbauen
    if side < 0:
        bmesh.ops.scale(door.bm, vec=(1, -1, 1), verts=door.bm.verts)        # Türblatt auf die linke Seite spiegeln
        bmesh.ops.reverse_faces(door.bm, faces=door.bm.faces)
    for pts, mat in parts:
        door.face(pts, mat)
    return door.finish()


def main():
    gx.reset_scene()
    body = gx.Builder("SM_TrainBody")
    glass = gx.Builder("SM_TrainGlass")
    build_body(body, glass)
    build_interior(body)
    build_running_gear(body)
    door_parts = build_livery(body)
    body_obj = body.finish()
    glass_obj = glass.finish()
    door_objs = []
    for sd, tag in ((1, "R"), (-1, "L")):
        for k in range(N):
            door_objs.append(build_door("SM_TrainDoor%s%d" % (tag, k), door_parts.get((sd, k), []), sd))
    cab_door_obj = build_cab_door_leaf()
    for obj in [body_obj, glass_obj, cab_door_obj] + door_objs:
        gx.export_fbx(obj, OUT)

    prev = os.path.join(OUT, "preview")
    os.makedirs(prev, exist_ok=True)
    gx.render_preview([body_obj, glass_obj], (-6, 24, 6.5), (3, 0, 1.5), os.path.join(prev, "train_side.png"))
    gx.render_preview([body_obj, glass_obj], (20.5, 6.5, 7.2), (12.6, 0, 5.4), os.path.join(prev, "train_front.png"), lens=28)
    gx.render_preview([body_obj, glass_obj], (-19.5, -4.5, -2.4), (-13.0, 0, -2.4), os.path.join(prev, "train_rear.png"), lens=28)
    gx.render_preview([body_obj, glass_obj], (8.0, 6.5, 4.5), (11.5, 0, 4.0), os.path.join(prev, "train_cabside.png"), lens=24)


main()
