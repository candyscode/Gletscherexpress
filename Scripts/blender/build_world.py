# Erzeugt Tunnel-, Gleis- und Stationsmodule für den Gletscherexpress.
# Streckenmodule (Tunnel/Gleis/Treppe) sind im geneigten Streckensystem gebaut (X entlang Gleis, Z senkrecht
# zur Gleisebene), Länge 10 m, Ursprung in der Mitte auf der Schienenlinie. Unreal neigt sie um die Steigung.
# Stationsteile (Bahnsteigtreppe, Halle, Sperren) sind waagrecht gebaut; die Halle/Kaverne nutzen gescherte bzw.
# geneigte Koordinaten mit Ursprung am Haltepunkt.
# Aufruf: blender -b --factory-startup -P build_world.py -- <Ausgabeordner>
import math
import os
import sys

from mathutils import Matrix, Vector, noise

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gx_blender as gx  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")
SA, CA = gx.SIN_A, gx.COS_A
T = gx.track_point
SEG = 10.0
FLOOR_H = -0.35

# Querschnitte (müssen zur Unreal-Seite passen, siehe GERailwayActor.cpp)
BORED_C = (0.6, 1.3)
BORED_R = 2.55
CORR_C = (0.35, 1.6)
CORR_R = 2.45
LOOP_C = (0.0, 2.0)
LOOP_AB = (4.6, 3.4)


def periodic_noise(x, theta, period=SEG, scale=1.0, seed=0.0):
    a = 2 * math.pi * x / period
    p = Vector((math.cos(a) * 1.3 * scale + math.cos(theta) * 1.6 * scale + seed,
                math.sin(a) * 1.3 * scale + seed * 0.37,
                math.sin(theta) * 1.6 * scale))
    return noise.noise(p) + 0.5 * noise.noise(p * 2.7) + 0.25 * noise.noise(p * 6.1)


def tube_rows(x0, x1, nx, center, radii, segs, amp, theta0=0.0, theta1=2 * math.pi, closed=True, corrugate=0.0,
              corr_period=0.15, seed=0.0):
    rows = []
    count = segs if closed else segs + 1
    for i in range(nx + 1):
        x = x0 + (x1 - x0) * i / nx
        row = []
        for j in range(count):
            th = theta0 + (theta1 - theta0) * j / segs
            rad = 1.0 + amp * periodic_noise(x, th, seed=seed)
            if corrugate:
                rad += corrugate * math.cos(2 * math.pi * x / corr_period)
            y = center[0] + radii[0] * rad * math.cos(th)
            h = center[1] + radii[1] * rad * math.sin(th)
            row.append(T(x, y, h))
        rows.append(row)
    return rows


def lamp(b, x, y, h):
    b.box(T(x, y, h), (0.55, 0.16, 0.10), "MI_GalvSteel")
    b.box(T(x, y, h - 0.055), (0.48, 0.11, 0.012), "MI_LampTunnel")


def cables(b, x0, x1, y, h, count=5):
    for i in range(count):
        b.cylinder(T(x0, y, h + i * 0.06), T(x1, y, h + i * 0.06), 0.022, "MI_Cable", segs=6, caps=False)
    for x in (x0 + 1.25, x0 + 3.75, x0 + 6.25, x0 + 8.75):
        b.box(T(x, y - 0.05, h + 0.12), (0.05, 0.16, 0.4), "MI_GalvSteel")


def build_bored():
    b = gx.Builder("SM_TunnelBored")
    rows = tube_rows(-SEG / 2, SEG / 2, 40, BORED_C, (BORED_R, BORED_R), 72, 0.03, seed=1.0)
    b.grid(rows, lambda i, j: "MI_Shotcrete", smooth=True, close=True)
    b.track_box(-SEG / 2, SEG / 2, -1.9, 2.6, FLOOR_H - 0.3, FLOOR_H, "MI_TrackBed")
    # Feuerlöschleitung links unten, Kabel rechts, Lampe rechts oben
    b.cylinder(T(-SEG / 2, -1.55, 0.35), T(SEG / 2, -1.55, 0.35), 0.07, "MI_GalvSteel", segs=10, caps=False)
    cables(b, -SEG / 2, SEG / 2, 2.95, 1.45)
    lamp(b, 0.0, 1.95, 3.2)
    return b.finish()


def build_corrugated():
    b = gx.Builder("SM_TunnelCorrugated")
    rows = tube_rows(-SEG / 2, SEG / 2, 268, CORR_C, (CORR_R, CORR_R), 32, 0.0, theta0=0.0, theta1=math.pi,
                     closed=False, corrugate=0.014)
    b.grid(rows, lambda i, j: "MI_Corrugated", smooth=True)
    yl = CORR_C[0] - CORR_R
    yr = CORR_C[0] + CORR_R
    b.track_box(-SEG / 2, SEG / 2, yl - 0.3, yl, FLOOR_H - 0.3, CORR_C[1], "MI_Concrete")
    b.track_box(-SEG / 2, SEG / 2, yr, yr + 0.3, FLOOR_H - 0.3, CORR_C[1], "MI_Concrete")
    b.track_box(-SEG / 2, SEG / 2, yl, yl + 0.35, FLOOR_H, 0.9, "MI_Concrete")  # Sockel/Bankett links
    b.track_box(-SEG / 2, SEG / 2, yl - 0.3, yr + 0.3, FLOOR_H - 0.3, FLOOR_H, "MI_TrackBed")
    for x in (-SEG / 2 + 0.05, SEG / 2 - 0.05):  # Stoßringe
        rows_r = tube_rows(x - 0.04, x + 0.04, 1, CORR_C, (CORR_R - 0.03, CORR_R - 0.03), 32, 0.0, 0.0, math.pi,
                           closed=False)
        b.grid(rows_r, lambda i, j: "MI_GalvSteel")
    b.cylinder(T(-SEG / 2, yl + 0.5, 1.05), T(SEG / 2, yl + 0.5, 1.05), 0.07, "MI_GalvSteel", segs=10, caps=False)
    cables(b, -SEG / 2, SEG / 2, yr - 0.12, 1.2)
    lamp(b, 0.0, 1.6, 3.55)
    return b.finish()


def build_loop():
    b = gx.Builder("SM_TunnelLoop")
    rows = tube_rows(-SEG / 2, SEG / 2, 40, LOOP_C, LOOP_AB, 96, 0.06, seed=7.0)
    b.grid(rows, lambda i, j: "MI_Rock", smooth=True, close=True)
    b.track_box(-SEG / 2, SEG / 2, -4.4, 4.4, FLOOR_H - 0.3, FLOOR_H, "MI_TrackBed")
    cables(b, -SEG / 2, SEG / 2, 4.2, 1.6)
    lamp(b, 0.0, 3.2, 4.2)
    lamp(b, 5.0, -3.2, 4.2)
    return b.finish()


def build_loop_portal():
    """Ringwand zwischen Ausweichkaverne und Einzelröhre, beidseitig sichtbar."""
    b = gx.Builder("SM_LoopPortal")
    n = 64
    for j in range(n):
        th0 = 2 * math.pi * j / n
        th1 = 2 * math.pi * (j + 1) / n
        eo = [T(0, LOOP_C[0] + LOOP_AB[0] * 1.08 * math.cos(t), LOOP_C[1] + LOOP_AB[1] * 1.08 * math.sin(t)) for t in (th0, th1)]
        ci = [T(0, BORED_C[0] + BORED_R * math.cos(t), BORED_C[1] + BORED_R * math.sin(t)) for t in (th0, th1)]
        b.quad_both([eo[0], ci[0], ci[1], eo[1]], "MI_Rock")
    return b.finish()


def build_track():
    b = gx.Builder("SM_TrackSingle")
    x0, x1 = -SEG / 2, SEG / 2
    for yr in (-0.6, 0.6):
        b.track_box(x0, x1, yr - 0.036, yr + 0.036, -0.045, 0.0, "MI_GalvSteel")    # Schienenkopf
        b.track_box(x0, x1, yr - 0.009, yr + 0.009, -0.13, -0.045, "MI_RustySteel")  # Steg
        b.track_box(x0, x1, yr - 0.07, yr + 0.07, -0.145, -0.13, "MI_RustySteel")    # Fuß
        b.track_box(x0, x1, yr - 0.13, yr + 0.13, -0.40, -0.145, "MI_RustySteel")    # Längsträger
    x = x0 + 0.625
    while x < x1:
        b.track_box(x - 0.06, x + 0.06, -0.78, 0.78, -0.46, -0.36, "MI_RustySteel")
        x += 1.25
    b.track_box(x0, x1, -0.47, 0.47, -0.35, -0.32, "MI_Grating")
    # Seilrollenstation (mehrere Rillenscheiben) in der Modulmitte
    b.track_box(-0.45, 0.45, -0.36, 0.36, -0.34, -0.26, "MI_RustySteel")
    for dx in (-0.24, 0.24):
        for dy in (-0.06, 0.06):
            b.cylinder(T(dx, dy - 0.022, -0.10), T(dx, dy + 0.022, -0.10), 0.16, "MI_GalvSteel", segs=24)
        b.cylinder(T(dx, -0.2, -0.10), T(dx, 0.2, -0.10), 0.03, "MI_RustySteel", segs=8)
    return b.finish()


def build_stair():
    """Wartungstreppe aus Gitterrost-Stufen auf Wangen, waagrechte Stufen, Handlauf zur Gleisseite."""
    b = gx.Builder("SM_StairRun")
    x0, x1 = -SEG / 2, SEG / 2
    y_in, y_out = 1.45, 2.3
    tread_rot = Matrix.Rotation(gx.ALPHA, 3, "Y")
    x = x0 + 0.16
    while x < x1:
        b.box(T(x, 0.5 * (y_in + y_out), 0.32), (0.30, y_out - y_in - 0.06, 0.035), "MI_Grating", tread_rot)
        x += 0.32
    for yw in (y_in, y_out):
        b.track_box(x0, x1, yw - 0.03, yw + 0.03, 0.12, 0.30, "MI_GalvSteel")
    for xl in (x0 + 1.25, x0 + 3.75, x0 + 6.25, x0 + 8.75):
        for yw in (y_in, y_out):
            b.box(T(xl, yw, -0.15), (0.06, 0.06, 0.55), "MI_GalvSteel", tread_rot)
    for xp in (x0 + 1.0, x0 + 3.0, x0 + 5.0, x0 + 7.0, x0 + 9.0):
        p0 = T(xp, y_in, 0.3)
        p1 = p0 + Vector((0, 0, 1.0))
        b.cylinder(p0, p1, 0.022, "MI_GalvSteel", segs=8)
    b.cylinder(T(x0, y_in, 0.3) + Vector((0, 0, 1.0)), T(x1, y_in, 0.3) + Vector((0, 0, 1.0)), 0.025, "MI_GalvSteel",
               segs=8, caps=False)
    b.cylinder(T(x0, y_in, 0.3) + Vector((0, 0, 0.55)), T(x1, y_in, 0.3) + Vector((0, 0, 0.55)), 0.018, "MI_GalvSteel",
               segs=8, caps=False)
    return b.finish()


# ---------------------------------------------------------------------------
# Stationen
# ---------------------------------------------------------------------------
FLIGHT_W = 6.9
STEP_ABOVE_RAIL = 1.28


def build_platform_flight():
    """10 m Bahnsteigtreppe (waagrechte Stufen), y = 0 an der Bahnsteigkante, Breite FLIGHT_W."""
    b = gx.Builder("SM_PlatformFlight")
    n = 17
    going = SEG * CA / n
    rise = SEG * SA / n
    for k in range(n):
        x0 = -SEG / 2 * CA + k * going
        top = -SEG / 2 * SA + (k + 0.5) * rise + STEP_ABOVE_RAIL
        b.box((x0 + going / 2, FLIGHT_W / 2, top - 1.6), (going + 0.002, FLIGHT_W, 3.2), "MI_ConcreteSteps")
        b.box((x0 + 0.05, 0.2, top + 0.004), (0.10, 0.4, 0.012), "MI_YellowMark")
        b.box((x0 + 0.003, 0.2, top - rise / 2), (0.01, 0.4, rise * 0.9), "MI_YellowMark")
        if False:
            b.box((x0 + going / 2, 0.06, top + 0.004), (going * 0.9, 0.12, 0.012), "MI_YellowMark")
    # Handlauf in Bahnsteigmitte
    ya = 3.6
    a = Vector((-SEG / 2 * CA, ya, -SEG / 2 * SA + STEP_ABOVE_RAIL + 1.0))
    c = Vector((SEG / 2 * CA, ya, SEG / 2 * SA + STEP_ABOVE_RAIL + 1.0))
    b.cylinder(a, c, 0.025, "MI_Stainless", segs=10, caps=False)
    for k in range(0, n, 4):
        x = -SEG / 2 * CA + (k + 0.5) * going
        top = -SEG / 2 * SA + (k + 0.5) * rise + STEP_ABOVE_RAIL
        b.cylinder((x, ya, top), (x, ya, top + 1.0), 0.022, "MI_Stainless", segs=8)
    return b.finish()


def build_gate():
    """Bahnsteigsperre: grauer Sockel mit weißem Antriebskopf (zur Gleisseite), LED-Kopf separat."""
    b = gx.Builder("SM_GatePedestal")
    b.box((0, 0, 0.49), (0.24, 0.26, 0.98), "MI_GatePedestal")
    b.box((0, 0.131, 0.49), (0.20, 0.004, 0.90), "MI_FrameBlack")          # Revisionsklappe
    b.box((0, 0, 0.0075), (0.30, 0.32, 0.015), "MI_FrameBlack")
    # Antriebskopf (weiße Kappe), schräg zur Schranke hin, Blender -Y = Gleisseite in Unreal
    b.cylinder((-0.05, -0.18, 0.80), (0.18, -0.18, 0.93), 0.075, "MI_Plaster", segs=20)
    b.cylinder((0.18, -0.18, 0.93), (0.21, -0.18, 0.947), 0.062, "MI_Plaster", segs=20)
    b.box((0.06, -0.255, 0.86), (0.12, 0.006, 0.05), "MI_YellowMark")
    return b.finish()


def build_gate_led():
    b = gx.Builder("SM_GateLed")
    b.box((0, 0, 0.995), (0.245, 0.265, 0.025), "MI_LedGreen")
    b.box((0, -0.131, 0.90), (0.20, 0.006, 0.02), "MI_LedGreen")
    return b.finish()


def build_gate_boom():
    """Schrankenbaum, Drehpunkt im Ursprung, Länge 1.35 m entlang +X."""
    b = gx.Builder("SM_GateBoom")
    b.cylinder((0, 0, 0), (1.35, 0, 0), 0.032, "MI_FrameBlack", segs=14)
    b.cylinder((1.35, 0, 0), (1.40, 0, 0), 0.034, "MI_LedRed", segs=14)
    for i in range(5):
        x = 0.2 + i * 0.25
        b.box((x, 0, 0.033), (0.05, 0.01, 0.006), "MI_WhiteLine")
    return b.finish()


def build_gate_picket():
    b = gx.Builder("SM_GatePicket")
    b.cylinder((0, 0, 0), (0, 0, -0.80), 0.011, "MI_Stainless", segs=8)
    b.box((0, 0, -0.01), (0.03, 0.03, 0.03), "MI_Stainless")
    return b.finish()


def build_fence():
    """1 m Zaunfeld an der Bahnsteigkante, folgt der Treppenneigung, Ursprung auf der Stufenlinie."""
    b = gx.Builder("SM_Fence")
    def z(u):
        return u * SA
    x0, x1 = -0.5 * CA, 0.5 * CA
    b.cylinder((x0, 0, z(-0.5) + 1.05), (x1, 0, z(0.5) + 1.05), 0.022, "MI_Stainless", segs=10, caps=False)
    b.cylinder((x0, 0, z(-0.5) + 0.10), (x1, 0, z(0.5) + 0.10), 0.012, "MI_Stainless", segs=8, caps=False)
    b.cylinder((x0, 0, z(-0.5) - 0.05), (x0, 0, z(-0.5) + 1.07), 0.024, "MI_Stainless", segs=10)
    u = -0.5 + 0.125
    while u < 0.5:
        b.cylinder((u * CA, 0, z(u) + 0.10), (u * CA, 0, z(u) + 1.05), 0.008, "MI_Stainless", segs=6, caps=False)
        u += 0.125
    return b.finish()


def sheared(b, u0, u1, y0, y1, z0, z1, mat):
    b.sheared_box(u0, u1, y0, y1, z0, z1, mat)


def plate_with_hole(b, u, outer, inner, mat, facing):
    """Ringplatte im Streckensystem bei Position u; outer/inner: (y, h)-Punktlisten gleicher Länge."""
    n = len(outer)
    for j in range(n):
        jn = (j + 1) % n
        quad = [T(u, *outer[j]), T(u, *inner[j]), T(u, *inner[jn]), T(u, *outer[jn])]
        normal = (quad[1] - quad[0]).cross(quad[2] - quad[0])
        if normal.dot(facing) < 0:
            quad.reverse()
        b.face(quad, mat)


def rect_perimeter(y0, y1, h0, h1, n):
    """n Punkte auf dem Rechteckumfang, Winkel-sortiert wie ein Kreis um die Bohrungsmitte."""
    cy, ch = BORED_C
    pts = []
    for j in range(n):
        th = 2 * math.pi * j / n
        dy, dh = math.cos(th), math.sin(th)
        ts = []
        if dy > 1e-6:
            ts.append((y1 - cy) / dy)
        if dy < -1e-6:
            ts.append((y0 - cy) / dy)
        if dh > 1e-6:
            ts.append((h1 - ch) / dh)
        if dh < -1e-6:
            ts.append((h0 - ch) / dh)
        t = min(ts)
        pts.append((cy + dy * t, ch + dh * t))
    return pts


def circle(n, scale=1.0):
    return [(BORED_C[0] + BORED_R * scale * math.cos(2 * math.pi * j / n),
             BORED_C[1] + BORED_R * scale * math.sin(2 * math.pi * j / n)) for j in range(n)]


TAL_U0, TAL_U1 = -24.0, 36.0
HALL_L, HALL_R = -3.6, 8.2
HALL_H = 6.6


def build_tal_hall():
    b = gx.Builder("SM_TalHall")
    u0, u1 = TAL_U0, TAL_U1
    sheared(b, u0, u1, HALL_L - 0.3, HALL_L, -3.5, HALL_H + 0.4, "MI_Plaster")
    sheared(b, u0, u1, HALL_R, HALL_R + 0.3, -3.5, HALL_H + 0.4, "MI_Plaster")
    sheared(b, u0, u1, HALL_L - 0.3, HALL_R + 0.3, HALL_H + 0.1, HALL_H + 0.4, "MI_Plaster")
    sheared(b, u0, u1, HALL_L, HALL_R, HALL_H - 0.02, HALL_H + 0.1, "MI_Wood")
    sheared(b, u0, u1, -1.25, 1.25, -1.0, -0.65, "MI_TrackBed")
    # Holzraster-Decke: Querlatten
    u = u0 + 0.4
    while u < u1:
        sheared(b, u, u + 0.1, HALL_L, HALL_R, HALL_H - 0.35, HALL_H - 0.02, "MI_Wood")
        u += 0.9
    for y in range(int(HALL_L) + 1, int(HALL_R)):
        sheared(b, u0, u1, y - 0.05, y + 0.05, HALL_H - 0.35, HALL_H - 0.02, "MI_Wood")
    # Unterzüge
    u = u0 + 4
    while u < u1:
        sheared(b, u - 0.2, u + 0.2, HALL_L, HALL_R, HALL_H - 0.8, HALL_H - 0.02, "MI_Plaster")
        u += 8
    # Holzverkleidung unten an den Wänden
    sheared(b, u0, u1, HALL_R - 0.04, HALL_R, STEP_ABOVE_RAIL, STEP_ABOVE_RAIL + 1.3, "MI_Wood")
    sheared(b, u0, u1, HALL_L, HALL_L + 0.04, STEP_ABOVE_RAIL - 0.3, STEP_ABOVE_RAIL + 1.0, "MI_Wood")
    # Stirnwand talseitig (lotrecht)
    sheared(b, u0 - 0.4, u0, HALL_L - 0.3, HALL_R + 0.3, -3.5, HALL_H + 0.4, "MI_Plaster")
    # Säulen
    u = -18.0
    while u < u1 - 4:
        p = gx.shear_point(u, 6.4, STEP_ABOVE_RAIL - 0.2)
        q = gx.shear_point(u, 6.4, HALL_H - 0.8)
        b.cylinder((p.x, 6.4, p.z), (p.x, 6.4, p.z + (q.z - p.z)), 0.3, "MI_Concrete", segs=20)
        u += 8
    # Pendelleuchten
    for y in (-1.6, 2.8, 5.8):
        u = u0 + 3
        while u < u1 - 2:
            top = gx.shear_point(u, y, HALL_H - 0.35)
            lamp_z = top.z - 1.4
            b.cylinder((top.x, y, top.z), (top.x, y, lamp_z + 0.25), 0.008, "MI_Cable", segs=5, caps=False)
            b.cylinder((top.x, y, lamp_z + 0.25), (top.x, y, lamp_z), 0.24, "MI_GalvSteel", segs=16)
            b.cylinder((top.x, y, lamp_z - 0.005), (top.x, y, lamp_z - 0.02), 0.2, "MI_LedWhite", segs=16)
            u += 7.5
    # Portalwand bergseitig mit Tunnelöffnung
    n = 64
    plate_with_hole(b, u1, rect_perimeter(HALL_L, HALL_R, -3.5, HALL_H + 0.3, n), circle(n), "MI_Plaster",
                    Vector((-1, 0, 0)))
    return b.finish()


BERG_U0, BERG_U1 = -36.0, 26.0
EXIT_U = 15.75        # Ausgangsstollen ab oberem Bahnsteigende (Gleiskoordinate ab Haltepunkt Berg)
EXIT_W = 3.5          # lichte Breite
EXIT_H = 2.8          # lichte Höhe
EXIT_Y0, EXIT_Y1 = 7.0, 27.0   # Blender-Y (= Unreal -Y): vom Bahnsteig durch den Fels bis zur Glastür
CAV_C = (2.0, 3.2)
CAV_AB = (7.5, 5.5)


def build_berg_cavern():
    b = gx.Builder("SM_BergCavern")
    u0, u1 = BERG_U0, BERG_U1
    nx, segs = 124, 120
    rows = []
    for i in range(nx + 1):
        x = u0 + (u1 - u0) * i / nx
        row = []
        for j in range(segs):
            th = 2 * math.pi * j / segs
            rad = 1.0 + 0.07 * periodic_noise(x, th, period=(u1 - u0), scale=2.0, seed=3.0)
            row.append(T(x, CAV_C[0] + CAV_AB[0] * rad * math.cos(th), CAV_C[1] + CAV_AB[1] * rad * math.sin(th)))
        rows.append(row)

    def mat(i, j):
        # weiße Kalk-/Spritzbetonflecken wie in der echten Bergstation
        x = u0 + (u1 - u0) * i / nx
        th = 2 * math.pi * j / segs
        v = noise.noise(Vector((x * 0.45, math.cos(th) * 3.5, math.sin(th) * 3.5 + 11.0)))
        # Wandöffnung zum Ausgangsstollen (Bahnsteigseite, oberes Bahnsteigende); Ränder deckt der Portalrahmen ab
        # Prüfung in waagrechten Weltkoordinaten (die Kaverne ist geneigt: x verschiebt sich mit der Höhe)
        xm = u0 + (u1 - u0) * (i + 0.5) / nx
        thm = 2 * math.pi * (j + 0.5) / segs
        ym = CAV_C[0] + CAV_AB[0] * math.cos(thm)
        hm = CAV_C[1] + CAV_AB[1] * math.sin(thm)
        pw = T(xm, ym, hm)
        zf_exit, xc_exit = exit_floor()
        if abs(pw.x - xc_exit) <= EXIT_W / 2 + 0.25 and ym > 5.5 and zf_exit - 0.4 <= pw.z <= zf_exit + EXIT_H + 0.5:
            return None
        return "MI_RockWhitewash"

    verts = b.grid(rows, mat, smooth=True, close=True)
    # Abschluss bergseitig (Maschinenraumwand) und Portal talseitig
    end = rows[-1]
    centre = T(u1, CAV_C[0], CAV_C[1])
    # Stirnwand als eine ebene Fläche (gleiche Texturprojektion überall, kein Sternmuster), beidseitig sichtbar
    end_pts = [Vector(v) for v in end]
    b.face(end_pts, "MI_Concrete")
    b.face(list(reversed(end_pts)), "MI_Concrete")
    _ = centre
    start = rows[0]
    inner = [T(u0, *p) for p in circle(segs)]
    for j in range(segs):
        jn = (j + 1) % segs
        quad = [start[j], inner[j], inner[jn], start[jn]]
        normal = (quad[1] - quad[0]).cross(quad[2] - quad[0])
        if normal.dot(Vector((1, 0, 0))) < 0:
            quad.reverse()
        b.face(quad, "MI_Rock")
    _ = verts
    b.track_box(u0, u1, -5.0, 9.0, FLOOR_H - 0.3, FLOOR_H, "MI_Concrete")
    # Lüfter (Brandschutz) unter der Firste
    for uf in (2.0, 12.0):
        p0 = T(uf, -2.6, 6.2)
        p1 = T(uf + 1.0, -2.6, 6.2)
        b.cylinder(p0, p1, 0.65, "MI_Plaster", segs=28)
        b.cylinder(p0 - (p1 - p0) * 0.02, p0, 0.55, "MI_FrameBlack", segs=28)
        b.track_box(uf + 1.0, uf + 2.6, -3.3, -1.9, 5.7, 6.7, "MI_Plaster")
    # Industrie-Pendelleuchten
    for y in (0.0, 3.5):
        u = u0 + 6
        while u < u1 - 3:
            top = T(u, y, 7.6)
            lamp_z = top.z - 1.6
            b.cylinder(top, (top.x, top.y, lamp_z + 0.3), 0.01, "MI_Cable", segs=5, caps=False)
            b.cylinder((top.x, top.y, lamp_z + 0.3), (top.x, top.y, lamp_z), 0.28, "MI_GalvSteel", segs=16)
            b.cylinder((top.x, top.y, lamp_z - 0.005), (top.x, top.y, lamp_z - 0.02), 0.24, "MI_LedWhite", segs=16)
            u += 8
    return b.finish()


# ---------------------------------------------------------------------------
# Ausgang Bergstation und Gletscher (Ursprung = Haltepunkt Berg auf der Schienenlinie, waagrechte Koordinaten)
# ---------------------------------------------------------------------------
def exit_floor():
    """Fußbodenhöhe des Ausgangsstollens = Bahnsteigstufe am oberen Bahnsteigende; x-Mitte des Stollens."""
    return EXIT_U * SA + STEP_ABOVE_RAIL, EXIT_U * CA


def build_berg_exit():
    """Ausgangsstollen: Portalrahmen in der Kavernenwand, waagrechter Gang mit Licht, Glastüren ins Freie."""
    b = gx.Builder("SM_BergExit")
    zf, xc = exit_floor()
    w2 = EXIT_W / 2
    y0, y1 = EXIT_Y0, EXIT_Y1
    # Boden (unter dem Portal tiefer, damit die Kavernenöffnung unten geschlossen ist), Wände, Decke
    b.box((xc, (y0 + y1) / 2, zf - 0.15), (EXIT_W + 0.6, y1 - y0, 0.3), "MI_ConcreteSteps")
    b.box((xc, 9.0, zf - 0.9), (EXIT_W + 1.6, 3.0, 1.5), "MI_Concrete")
    for s in (-1, 1):
        b.box((xc + s * (w2 + 0.15), (y0 + y1) / 2, zf + EXIT_H / 2), (0.3, y1 - y0, EXIT_H), "MI_Plaster")
        b.box((xc + s * (w2 - 0.03), (y0 + y1) / 2 + 1.0, zf + 0.95), (0.05, y1 - y0 - 3.0, 0.05), "MI_Stainless")  # Handlauf
        b.box((xc + s * (w2 - 0.01), (y0 + y1) / 2, zf + 0.06), (0.02, y1 - y0, 0.12), "MI_KnobBlack")            # Sockelleiste
    b.box((xc, (y0 + y1) / 2, zf + EXIT_H + 0.15), (EXIT_W + 0.6, y1 - y0, 0.3), "MI_Concrete")
    y = y0 + 1.5
    while y < y1 - 1.0:
        b.box((xc, y, zf + EXIT_H - 0.02), (0.18, 1.4, 0.04), "MI_GalvSteel")
        b.box((xc, y, zf + EXIT_H - 0.045), (0.12, 1.3, 0.01), "MI_LedWhite")
        y += 3.0
    # Portalrahmen in der Kavernenwand (deckt die gezackten Ränder der Wandöffnung ab)
    for s in (-1, 1):
        b.box((xc + s * (w2 + 0.45), 9.0, zf + 1.6), (0.9, 1.8, 4.8), "MI_Concrete")
    b.box((xc, 9.0, zf + EXIT_H + 0.6), (EXIT_W + 1.8, 1.8, 1.2), "MI_Concrete")
    b.box((xc, 8.08, zf + EXIT_H + 0.45), (1.6, 0.04, 0.32), "MI_SignGreen")                    # Ausgangsschild
    # Glastür-Anlage am Ende: geschlossene Milchglasflügel, dahinter Tageslicht (Außenbereich wird nicht gezeigt)
    b.box((xc, y1 - 0.05, zf + EXIT_H - 0.1), (EXIT_W, 0.15, 0.2), "MI_FrameBlack")
    b.box((xc, y1 + 0.25, zf + EXIT_H / 2), (EXIT_W + 0.4, 0.1, EXIT_H + 0.4), "MI_Daylight")
    for s_ in (-1, 1):
        b.box((xc + s_ * (w2 - 0.05), y1 - 0.05, zf + EXIT_H / 2), (0.1, 0.15, EXIT_H), "MI_FrameBlack")
        leaf_x = xc + s_ * (w2 / 2)
        b.box((leaf_x, y1 - 0.12, zf + 1.3), (w2 - 0.1, 0.02, 2.5), "MI_FrostedGlass")
        b.box((leaf_x, y1 - 0.12, zf + 2.58), (w2 - 0.06, 0.06, 0.06), "MI_FrameBlack")
        b.box((leaf_x, y1 - 0.12, zf + 0.03), (w2 - 0.06, 0.06, 0.06), "MI_FrameBlack")
        b.box((xc + s_ * 0.12, y1 - 0.17, zf + 1.05), (0.03, 0.04, 0.5), "MI_Stainless")   # Griffstangen
    return b.finish()


# ---------------------------------------------------------------------------
# Tunnelausstattung (in Unreal entlang der Strecke verteilt)
# ---------------------------------------------------------------------------
def build_escape_sign():
    """Fluchtwegschild, hinterleuchtet grün, flach an der Wand (Front zeigt nach Unreal +Y = Blender -Y).
    Breite 0,64 m entlang X, Höhe 0,30 m; Ursprung Mitte Rückseite. Text setzt Unreal."""
    b = gx.Builder("SM_EscapeSign")
    b.box((0.0, -0.015, 0.0), (0.66, 0.03, 0.32), "MI_GalvSteel")
    b.box((0.0, -0.031, 0.0), (0.62, 0.004, 0.28), "MI_SignGreen")
    return b.finish()


def build_hm_plate():
    """Hektometertafel, weiß mit schwarzem Rand, flach an der Wand (Front nach Unreal +Y)."""
    b = gx.Builder("SM_HmPlate")
    b.box((0.0, -0.01, 0.0), (0.30, 0.02, 0.20), "MI_KnobBlack")
    b.box((0.0, -0.021, 0.0), (0.27, 0.004, 0.17), "MI_LegendWhite")
    return b.finish()


def build_marker_light():
    """Orientierungsleuchte am Treppenholm (grün), leuchtet nach Unreal +Y."""
    b = gx.Builder("SM_MarkerLight")
    b.box((0.0, -0.012, 0.0), (0.09, 0.024, 0.045), "MI_GalvSteel")
    b.box((0.0, -0.026, 0.0), (0.07, 0.006, 0.028), "MI_LedGreen")
    return b.finish()


def build_station_light():
    """Lichtband der Bahnsteighallen: 1,6 m Aluprofil mit opalem Diffusor, an zwei Pendeln abgehängt.
    Ursprung = Lichtpunkt (2 cm unter dem Diffusor), Längsachse X (Unreal dreht nur um die Hochachse)."""
    b = gx.Builder("SM_StationLight")
    length = 1.60
    b.box((0.0, 0.0, 0.065), (length, 0.11, 0.07), "MI_BrushedAlu")            # Profil
    b.box((0.0, 0.0, 0.026), (length - 0.04, 0.085, 0.012), "MI_LampTunnel")  # Diffusor (leuchtet)
    for x in (-length / 2 - 0.004, length / 2 + 0.004):
        b.box((x, 0.0, 0.06), (0.012, 0.115, 0.075), "MI_FrameBlack")         # Endkappen
    for x in (-0.55, 0.55):
        b.cylinder((x, 0.0, 0.10), (x, 0.0, 1.45), 0.006, "MI_GalvSteel", segs=8)  # Pendel
        b.cylinder((x, 0.0, 1.43), (x, 0.0, 1.47), 0.035, "MI_GalvSteel", segs=12)  # Deckenrosette
    b.cylinder((0.0, 0.03, 0.10), (0.0, 0.03, 1.45), 0.004, "MI_Cable", segs=6)   # Zuleitung
    return b.finish()


def main():
    gx.reset_scene()
    objs = {
        "bored": build_bored(),
        "corr": build_corrugated(),
        "loop": build_loop(),
        "portal": build_loop_portal(),
        "track": build_track(),
        "stair": build_stair(),
        "flight": build_platform_flight(),
        "gate": build_gate(),
        "gateled": build_gate_led(),
        "boom": build_gate_boom(),
        "picket": build_gate_picket(),
        "fence": build_fence(),
        "tal": build_tal_hall(),
        "berg": build_berg_cavern(),
        "escape": build_escape_sign(),
        "hm": build_hm_plate(),
        "marker": build_marker_light(),
        "stlight": build_station_light(),
        "exit": build_berg_exit(),
    }
    for o in objs.values():
        gx.export_fbx(o, OUT)
    prev = os.path.join(OUT, "preview")
    os.makedirs(prev, exist_ok=True)
    tunnel = [objs["bored"], objs["track"], objs["stair"]]
    gx.render_preview(tunnel, T(-5.0, 0.3, 1.8), T(5.0, 0.6, 1.2), os.path.join(prev, "tunnel_bored.png"), lens=16)
    gx.render_preview([objs["corr"], objs["track"], objs["stair"]], T(-5.0, 0.3, 1.8), T(5.0, 0.6, 1.4),
                      os.path.join(prev, "tunnel_corr.png"), lens=16)
    gx.render_preview([objs["tal"], objs["flight"]], (-20, 5.0, 4.0), (10, 0, 4), os.path.join(prev, "tal_hall.png"),
                      lens=16)
    gx.render_preview([objs["berg"]], T(-30, 2.0, 3.5), T(10, 1.0, 3.0), os.path.join(prev, "berg.png"), lens=16)
    zf, xc = exit_floor()
    gx.render_preview([objs["berg"], objs["exit"]], Vector((xc, 2.0, zf + 1.7)), Vector((xc, 60.0, zf + 8.0)),
                      os.path.join(prev, "berg_exit.png"), lens=20)


main()
