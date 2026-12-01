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
# Lichtraum: Zug ±1,05 m breit, Dach 4,02 m (senkrecht ~3,85 m) über der Schiene -> Röhre mit ≥ 0,3 m Abstand
BORED_C = (0.55, 1.55)
BORED_R = 2.95
CORR_C = (0.5, 1.7)
CORR_R = 2.85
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


def wall_y(center, radii, h, side=1):
    """Wand der Röhre/Kaverne (Ellipse) in Höhe h, Seite +1/-1 (Blender-Y)."""
    cy, ch = center
    ry, rh = radii
    t = max(0.0, 1.0 - ((h - ch) / rh) ** 2)
    return cy + side * ry * math.sqrt(t)


def lamp(b, x, y, h, wall=None):
    """Tunnelleuchte; mit 'wall' (Blender-Y der Wand) an einem Wandarm befestigt."""
    b.box(T(x, y, h), (0.55, 0.16, 0.10), "MI_GalvSteel")
    b.box(T(x, y, h - 0.055), (0.48, 0.11, 0.012), "MI_LampTunnel")
    if wall is not None:
        for dx in (-0.2, 0.2):
            b.box(T(x + dx, (y + wall) / 2, h + 0.02), (0.05, abs(wall - y) + 0.22, 0.05), "MI_GalvSteel")   # reicht in die (verrauschte) Wand


def cables(b, x0, x1, y, h, count=5, wall=None):
    for i in range(count):
        b.cylinder(T(x0, y, h + i * 0.06), T(x1, y, h + i * 0.06), 0.022, "MI_Cable", segs=6, caps=False)
    for x in (x0 + 1.25, x0 + 3.75, x0 + 6.25, x0 + 8.75):
        w = y + 0.03 if wall is None else wall + 0.1
        b.box(T(x, (y - 0.13 + w) / 2, h + 0.12), (0.05, w - (y - 0.13), 0.4), "MI_GalvSteel")


def build_bored():
    b = gx.Builder("SM_TunnelBored")
    rows = tube_rows(-SEG / 2, SEG / 2, 40, BORED_C, (BORED_R, BORED_R), 72, 0.03, seed=1.0)
    b.grid(rows, lambda i, j: "MI_Shotcrete", smooth=True, close=True)
    b.track_box(-SEG / 2, SEG / 2, -1.9, 2.6, FLOOR_H - 0.3, FLOOR_H, "MI_TrackBed")
    # Feuerlöschleitung links unten, Kabel rechts, Lampe rechts oben
    b.cylinder(T(-SEG / 2, -1.55, 0.35), T(SEG / 2, -1.55, 0.35), 0.07, "MI_GalvSteel", segs=10, caps=False)
    for xs in (-3.75, -1.25, 1.25, 3.75):                                        # Rohrstützen auf der Sohle
        b.box(T(xs, -1.55, (FLOOR_H + 0.28) / 2), (0.06, 0.06, 0.28 - FLOOR_H), "MI_GalvSteel")
        b.box(T(xs, -1.55, 0.35), (0.04, 0.17, 0.17), "MI_GalvSteel")
    wc = wall_y(BORED_C, (BORED_R, BORED_R), 1.45)
    cables(b, -SEG / 2, SEG / 2, wc - 0.1, 1.45, wall=wc)
    wl = wall_y(BORED_C, (BORED_R, BORED_R), 3.6)
    lamp(b, 0.0, wl - 0.25, 3.6, wall=wl)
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
    for xs in (-3.75, -1.25, 1.25, 3.75):                                        # Rohrkonsolen an der Wand
        b.box(T(xs, yl + 0.25, 1.05), (0.05, 0.5, 0.05), "MI_GalvSteel")
    cables(b, -SEG / 2, SEG / 2, yr - 0.1, 1.2, wall=yr)
    wl = wall_y(CORR_C, (CORR_R, CORR_R), 3.9)
    lamp(b, 0.0, wl - 0.25, 3.9, wall=wl)
    return b.finish()


def build_loop():
    b = gx.Builder("SM_TunnelLoop")
    rows = tube_rows(-SEG / 2, SEG / 2, 40, LOOP_C, LOOP_AB, 96, 0.06, seed=7.0)
    b.grid(rows, lambda i, j: "MI_Rock", smooth=True, close=True)
    b.track_box(-SEG / 2, SEG / 2, -4.4, 4.4, FLOOR_H - 0.3, FLOOR_H, "MI_TrackBed")
    wc = wall_y(LOOP_C, LOOP_AB, 1.6)
    cables(b, -SEG / 2, SEG / 2, wc - 0.1, 1.6, wall=wc)
    wl = wall_y(LOOP_C, LOOP_AB, 4.2)
    lamp(b, 0.0, wl - 0.25, 4.2, wall=wl)
    lamp(b, 5.0, -(wl - 0.25), 4.2, wall=-wl)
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
    """Wartungstreppe aus Gitterrost-Stufen auf Wangen, waagrechte Stufen. Handlauf an der Wandseite wie im Original
    (Fotos Tunnel): zur Gleisseite offen, damit Fahrgäste im Notfall aus den Zugtüren auf die Treppe steigen können."""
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
    yr = y_out - 0.04
    for xp in (x0 + 1.0, x0 + 3.0, x0 + 5.0, x0 + 7.0, x0 + 9.0):
        p0 = T(xp, yr, 0.3)
        p1 = p0 + Vector((0, 0, 1.0))
        b.cylinder(p0, p1, 0.022, "MI_GalvSteel", segs=8)
    b.cylinder(T(x0, yr, 0.3) + Vector((0, 0, 1.0)), T(x1, yr, 0.3) + Vector((0, 0, 1.0)), 0.025, "MI_GalvSteel",
               segs=8, caps=False)
    b.cylinder(T(x0, yr, 0.3) + Vector((0, 0, 0.55)), T(x1, yr, 0.3) + Vector((0, 0, 0.55)), 0.018, "MI_GalvSteel",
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


# Zuggeometrie (wie build_train.py) für ebenerdige Podeste vor den Türen
TRAIN_HALF, TRAIN_N, TRAIN_FLOOR_OFF = 14.5, 8, 0.75
TRAIN_CL = 2 * TRAIN_HALF / TRAIN_N
STRIP = 1.3                  # Podest-Streifen an der Bahnsteigkante (Rest der Breite = Gehtreppe)
PLATFORM_EDGE, FENCE_LINE = 1.30, 1.42    # Bahnsteigkante / Zaunlinie ab Gleismitte (wie GERailwayActor.cpp)


def train_floor(k):
    return (-TRAIN_HALF + (k + 1) * TRAIN_CL) * SA + TRAIN_FLOOR_OFF


DOOR_END_OFF = 0.92          # Endtüren zur Kanzel hin versetzt (build_train.py door_center, GERailwayActor DoorCenter)


def train_door(k):
    c = -TRAIN_HALF + (k + 0.5) * TRAIN_CL
    return c + DOOR_END_OFF if k == 0 else (c - DOOR_END_OFF if k == TRAIN_N - 1 else c)


def platform_landings():
    """Ebene Podeste (u0, u1, Höhe) vor den Türen über die ganze Bahnsteigbreite; Endabteil und Fahrertür teilen
    sich ein Podest. Höhe = Türschwelle (Abteilboden)."""
    lo = train_door(0) + 0.45 + 0.07
    hi = train_door(TRAIN_N - 1) - 0.45 - 0.07
    out = [(-13.30, lo, train_floor(0))]
    for k in range(1, TRAIN_N - 1):
        c = train_door(k)
        out.append((c - 0.54, c + 0.54, train_floor(k)))
    out.append((hi, 13.30, train_floor(TRAIN_N - 1)))
    return out


def best_flight(length, dz):
    """Stufenzahl (Steigungen) für einen Lauf zwischen zwei ebenen Flächen: Steigung <= 0,19 m, Auftritt >= 0,28 m,
    Schrittmaß 2s + a möglichst nahe 0,63 m. Rückgabe (n, Steigung, Auftritt)."""
    best = None
    for n in range(1, 60):
        r = abs(dz) / n
        g = length / (n - 1) if n > 1 else 9.9
        if r > 0.19 or g < 0.28:
            continue
        score = abs(2 * r + g - 0.63)
        if best is None or score < best[0]:
            best = (score, n, r, g)
    if best is None:                       # zu steil: so flach wie möglich
        n = max(1, int(length / 0.28) + 1)
        return n, abs(dz) / n, length / max(1, n - 1)
    return best[1], best[2], best[3]


def platform_profile(u_start, u_end, z_bottom=None, z_top=None):
    """Bahnsteigprofil als Liste (xa, xb, z) ebener Flächen (Podeste und Auftritte) über die ganze Breite.
    z_bottom/z_top: Anschlusshöhe am unteren/oberen Ende (eigenes Podest bis zum Ende); None = Treppe läuft mit
    Regelstufen (0,165/0,32 m) bis zum Ende weiter."""
    lands = [(la * CA, lb * CA, z) for (la, lb, z) in platform_landings()]
    x_s, x_e = u_start * CA, u_end * CA
    segs = []

    def run_between(xa, za, xb, zb):
        n, r, g = best_flight(xb - xa, zb - za)
        sgn = 1 if zb > za else -1
        for i in range(1, n):                       # n Steigungen -> n-1 Auftritte zwischen den Flächen
            segs.append((xa + (i - 1) * g, xa + i * g, za + sgn * i * r))

    # unteres Ende
    x0, z0 = lands[0][0], lands[0][2]
    if z_bottom is not None:
        n = max(1, int(round((z0 - z_bottom) / 0.165)))
        r = (z0 - z_bottom) / n
        xb = x0 - (n - 1) * 0.32
        segs.append((x_s, xb, z_bottom))
        for i in range(1, n):
            segs.append((xb + (i - 1) * 0.32, xb + i * 0.32, z_bottom + i * r))
    else:
        x, z = x0, z0
        while x - 0.32 > x_s + 1e-6:
            z -= 0.165
            segs.append((max(x_s, x - 0.32), x, z))
            x -= 0.32
        if x > x_s + 0.01:
            segs.append((x_s, x, z - 0.165))
    # Podeste und Läufe dazwischen
    for i, (la, lb, z) in enumerate(lands):
        segs.append((la, lb, z))
        if i + 1 < len(lands):
            run_between(lb, z, lands[i + 1][0], lands[i + 1][2])
    # oberes Ende
    x1, z1 = lands[-1][1], lands[-1][2]
    if z_top is not None:
        n = max(1, int(round((z_top - z1) / 0.165)))
        r = (z_top - z1) / n
        for i in range(1, n):
            segs.append((x1 + (i - 1) * 0.32, x1 + i * 0.32, z1 + i * r))
        segs.append((x1 + (n - 1) * 0.32, x_e, z_top))
    else:
        x, z = x1, z1
        while x + 0.32 < x_e - 1e-6:
            z += 0.165
            segs.append((x, min(x_e, x + 0.32), z))
            x += 0.32
        if x < x_e - 0.01:
            segs.append((x, x_e, z + 0.165))
    segs.sort()
    return segs


def level_areas(segs):
    """Flächen, die länger als ein Auftritt sind (Podeste, Endpodeste) - Stützpunkte der Handlauflinie."""
    return [sg for sg in segs if sg[1] - sg[0] > 0.6]


def handrail_ref(segs):
    """Bezugslinie für Geländer/Handläufe: auf Podesten waagrecht, auf Läufen linear zwischen den Podestkanten."""
    lv = level_areas(segs)

    def ref(x):
        for (xa, xb, z) in lv:
            if xa - 1e-6 <= x <= xb + 1e-6:
                return z
        for (a0, a1, za), (b0, b1, zb) in zip(lv, lv[1:]):
            if a1 < x < b0:
                return za + (zb - za) * (x - a1) / (b0 - a1)
        return seg_z(segs, x)
    return ref, [x for (xa, xb, _) in lv for x in (xa, xb)]


def seg_z(segs, x):
    for (xa, xb, z) in segs:
        if xa - 1e-6 <= x <= xb + 1e-6:
            return z
    return segs[0][2] if x < segs[0][0] else segs[-1][2]


def railing(b, y, runs, floor_fn, ref_fn, h=1.05):
    """Geländer mit senkrechten Pfosten (≤ 1,25 m), Handlauf/Mittel-/Fußstab folgen der Bezugslinie (auf Podesten
    waagrecht, auf Treppen in Stufenneigung), Füllstäbe alle 12,5 cm; an jedem Laufende ein Endpfosten.
    runs = [(x0, x1, [Zwischenpunkte])]."""
    for (x0, x1, extra) in runs:
        if x1 - x0 < 0.15:
            continue
        pts = sorted(set([x0, x1] + [x for x in extra if x0 < x < x1]))
        full = []
        for xa, xb in zip(pts, pts[1:]):
            k = max(1, int(math.ceil((xb - xa) / 1.25)))
            full += [xa + (xb - xa) * i / k for i in range(k)]
        full.append(pts[-1])
        for x in full:
            zf = floor_fn(x)
            zr = ref_fn(x)
            b.cylinder((x, y, zf - 0.02), (x, y, zr + h), 0.024, "MI_Stainless", segs=10)
            b.box((x, y, zf + 0.005), (0.09, 0.09, 0.01), "MI_Stainless")
        for xa, xb in zip(full, full[1:]):
            za, zb = ref_fn(xa), ref_fn(xb)
            for dz, r in ((h, 0.022), (0.55, 0.012), (0.12, 0.012)):
                b.cylinder((xa, y, za + dz), (xb, y, zb + dz), r, "MI_Stainless", segs=8, caps=False)
            m = max(1, int((xb - xa) / 0.125))
            for i in range(1, m):
                x = xa + (xb - xa) * i / m
                z = za + (zb - za) * i / m
                b.cylinder((x, y, z + 0.12), (x, y, z + h), 0.008, "MI_Stainless", segs=6, caps=False)


def platform_gaps():
    """Lücken im Bahnsteigzaun (Stationssystem u): Sperren vor den Fahrgasttüren und Fahrertür-Felder."""
    gaps = [(train_door(k) - 0.74, train_door(k) + 0.72) for k in range(TRAIN_N)]
    gaps += [(TRAIN_HALF - 2.15, TRAIN_HALF - 1.30), (-TRAIN_HALF + 1.30, -TRAIN_HALF + 2.15)]
    return sorted(gaps)


def flag(b, top, along, kind):
    """Fahne am Mast (Mastspitze top), hängt in Richtung along: Österreich rot-weiß-rot, Tirol weiß-rot."""
    stripes = ("MI_RedPaint", "MI_WhitePaint", "MI_RedPaint") if kind == "AT" else ("MI_WhitePaint", "MI_RedPaint")
    h, w = 1.8, 1.2
    n = len(stripes)
    rot = Matrix((along.normalized(), Vector((0, 0, 1)).cross(along.normalized()), Vector((0, 0, 1)))).transposed()
    for i, m in enumerate(stripes):
        c = top + along.normalized() * (w / 2 + 0.06) + Vector((0, 0, -0.2 - (i + 0.5) * h / n))
        b.box(c, (w, 0.015, h / n), m, rot)


def conifer(b, base, height, radius):
    """Nadelbaum aus vier übereinander gesetzten Kegeln (Fichte/Zirbe)."""
    for k in range(4):
        z0 = base.z + k * height * 0.22
        r = radius * (1.0 - k * 0.22)
        cone(b, Vector((base.x, base.y, z0)), r, height * 0.4, "MI_PineNeedles", 12)


def cone(b, base, r, h, mat, segs=12):
    ring = [base + Vector((r * math.cos(2 * math.pi * i / segs), r * math.sin(2 * math.pi * i / segs), 0.0)) for i in range(segs)]
    apex = base + Vector((0, 0, h))
    for i in range(segs):
        b.face([ring[i], ring[(i + 1) % segs], apex], mat)
    b.face(list(reversed(ring)), mat)


def car(b, cx, cy, z0, mat, wagon):
    """Pkw (Länge 4,3 m, x-Achse): Karosserie mit Motorhaube, schräger Front- und Heckscheibe, Stoßstangen,
    Scheinwerfern, Rädern; Schnee auf dem Dach."""
    L, W = 4.3, 1.8
    xa, xb = cx - L / 2, cx + L / 2
    ya, yb = cy - W / 2, cy + W / 2
    zs, zt = z0 + 0.35, z0 + 0.9                                       # Schweller .. Gürtellinie
    b.hexa([[[Vector((x, y, z)) for z in (zs, zt - (0.08 if x == xb else 0.0))] for y in (ya, yb)] for x in (xa, xb)], mat)
    zr = z0 + 1.45                                                     # Dach
    rear = xa + (0.3 if wagon else 0.75)
    front_low, front_up = xb - 1.35, xb - 1.95
    gl = [[[Vector((x, y, z)) for z in (zt, zr)] for y in (ya + 0.12, yb - 0.12)] for x in (rear, front_low)]
    for i in range(2):                                                 # oben eingezogen: Dach kürzer und schmaler
        for j in range(2):
            gl[1][j][1] = Vector((front_up, gl[1][j][1].y, zr))
            gl[0][j][1] = Vector((rear + (0.05 if wagon else 0.35), gl[0][j][1].y, zr))
            gl[i][0][1].y = ya + 0.22
            gl[i][1][1].y = yb - 0.22
    b.hexa(gl, "MI_TrainGlass")
    b.box(((rear + front_up) / 2 + (0.03 if wagon else 0.17), cy, zr + 0.03), (front_up - rear - 0.1, W - 0.5, 0.06), mat)
    b.box(((rear + front_up) / 2 + (0.03 if wagon else 0.17), cy, zr + 0.09), (front_up - rear - 0.3, W - 0.6, 0.06), "MI_SnowPile")
    for x in (xa - 0.03, xb + 0.03):                                   # Stoßstangen
        b.box((x, cy, zs + 0.12), (0.12, W - 0.05, 0.18), "MI_KnobBlack")
    for y in (ya + 0.25, yb - 0.25):
        b.box((xb + 0.005, y, zt - 0.2), (0.02, 0.3, 0.1), "MI_LedWhite")       # Scheinwerfer
        b.box((xa - 0.005, y, zt - 0.15), (0.02, 0.3, 0.08), "MI_LedRed")       # Rückleuchten
    for wx in (xa + 0.8, xb - 0.8):
        for wy in (ya + 0.05, yb - 0.05):
            b.cylinder((wx, wy - 0.11, z0 + 0.32), (wx, wy + 0.11, z0 + 0.32), 0.32, "MI_KnobBlack", segs=16)


_GROUND = None


def ground_at(x, y):
    """Geländehöhe [m] im Bergstations-System (wie build_terrain.py, inkl. Terrassen-Einebnung)."""
    global _GROUND
    if _GROUND is None:
        try:
            import build_terrain as bt
            dem = bt.load_dem()
            f, left = bt.frame()
            tx, ty = bt.XC, bt.EXIT_Y1 + 7.0
            import numpy as np
            e = bt.BERG[0] + tx * f[0] + ty * left[0]
            n = bt.BERG[1] + tx * f[1] + ty * left[1]
            href = float(bt.sample(dem, np.array([e]), np.array([n]))[0]) - bt.ZF
            _GROUND = (bt, dem, href)
        except Exception as exc:                                   # ohne Geländedaten: Terrassenhöhe
            print("Gelände nicht verfügbar (%s)" % exc)
            _GROUND = False
    if not _GROUND:
        return exit_floor()[0] - 0.08
    import numpy as np
    bt, dem, href = _GROUND
    return float(bt.heights(dem, np.array([x]), np.array([y]), href, False, fine_exit=True)[0])


_SIGN_LAYOUT = None
CLOCKS = []          # Bahnhofsuhren (Bahnsteig-Index, x, y, z der Zifferblattmitte, Blickrichtung y) -> GEStationClocks.h


def clock_box(b, quads, x, y_face, z, normal_y, idx, r_vec):
    """Bahnhofsuhr: dunkles Gehäuse, Zifferblatt aus dem Atlas; die Zeiger setzt Unreal (GEStationClocks.h)."""
    b.box((x, y_face - normal_y * 0.035, z), (0.66, 0.06, 0.66), "MI_FrameBlack")
    quads.append(((x, y_face + normal_y * 0.0005, z), r_vec, (0, 0, 1), 0.6, 0.6, "clock_face"))
    CLOCKS.append((idx, x, y_face + normal_y * 0.0005, z, normal_y))


def write_clock_header():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Gletscherexpress", "Game",
                        "GEStationClocks.h")
    lines = ["// Erzeugt von Scripts/blender/build_world.py - nicht von Hand ändern.",
             "// Bahnhofsuhren: Bahnsteig-Index (Station * 2 + Seite, wie Platforms in GERailwayActor), Mitte des",
             "// Zifferblatts in Blender-Koordinaten des Bahnsteig-Meshes [m], Blickrichtung (Blender-y-Vorzeichen).",
             "#pragma once", "", "namespace GEStationClocks", "{",
             "\tstruct FClock { int Platform; double X, Y, Z; double FacingY; };",
             "\tinline constexpr FClock Clocks[] = {"]
    for idx, x, y, z, ny in CLOCKS:
        lines.append("\t\t{%d, %.4f, %.4f, %.4f, %.1f}," % (idx, x, y, z, ny))
    lines += ["\t};", "}", ""]
    with open(path, "w", encoding="utf-8", newline="\r\n") as fh:
        fh.write("\n".join(lines))
    print("Uhren:", len(CLOCKS), "->", path)


# Aufstellpunkte für Fab-Modelle (Autos, Bus, Fichten, Motorschlitten): Unreal setzt dort die Modelle
# (Game/GEProps.cpp). Rahmen 0 = Haltepunkt Tal, 1 = Haltepunkt Berg, 2 + i = Bahnsteig-Mesh i (Station * 2 + Seite);
# Blender-Koordinaten [m], Gierwinkel in
# Blender (gegen den Uhrzeigersinn ab +x) [°]; Param: Auto-Variante, Baumhöhe [m] usw.
PROP_SPOTS = []
PROP_KINDS = {"car": 0, "spruce": 1, "snowmobile": 2, "bus": 3, "bench_outdoor": 4, "bench_nelson": 5,
              "sign_snow": 6, "pallet_tarp": 7, "fusebox": 8}


def prop_spot(frame, kind, x, y, z, yaw=0.0, param=0.0):
    PROP_SPOTS.append((frame, PROP_KINDS[kind], x, y, z, yaw, param))


def write_prop_header():
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "Source", "Gletscherexpress", "Game",
                        "GEPropSpots.h")
    lines = ["// Erzeugt von Scripts/blender/build_world.py - nicht von Hand ändern.",
             "// Aufstellpunkte für Fab-Modelle: Rahmen (0 Haltepunkt Tal, 1 Haltepunkt Berg, 2+i Bahnsteig i), Art (0 Auto,",
             "// 1 Fichte, 2 Motorschlitten, 3 Bus, 4 Parkbank, 5 Bahnsteigbank, 6 Schild, 7 Palette, 8 Schaltkasten), Ort in Blender-Koordinaten [m] (Y -> Unreal -Y), Gierwinkel Blender [°], Param.",
             "#pragma once", "", "namespace GEPropSpots", "{",
             "\tstruct FSpot { int Frame; int Kind; double X, Y, Z; double Yaw; double Param; };",
             "\tinline constexpr FSpot Spots[] = {"]
    for fr, k, x, y, z, yaw, prm in PROP_SPOTS:
        lines.append("\t\t{%d, %d, %.3f, %.3f, %.3f, %.1f, %.2f}," % (fr, k, x, y, z, yaw, prm))
    lines += ["\t};", "}", ""]
    with open(path, "w", encoding="utf-8", newline="\r\n") as fh:
        fh.write("\n".join(lines))
    print("Aufstellpunkte:", len(PROP_SPOTS), "->", path)


def sign_rect(name):
    """UV-Rechteck (u0, v0, u1, v1, Bildkoordinaten oben-links) eines Schilds im Atlas (Scripts/make_signs.py)."""
    global _SIGN_LAYOUT
    if _SIGN_LAYOUT is None:
        import json
        path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "SourceArt", "Textures", "signs_layout.json")
        try:
            with open(path, encoding="utf-8") as fh:
                _SIGN_LAYOUT = json.load(fh)
        except OSError:
            print("Kein Schilder-Atlas (Scripts/make_signs.py ausführen) - Schilder ohne Bild")
            _SIGN_LAYOUT = {}
    return _SIGN_LAYOUT.get(name, [0.0, 0.0, 0.01, 0.01])


def attach_signs(obj, quads, mat="MI_SignAtlas"):
    """Bildflächen mit Atlas-UVs an ein fertiges Objekt anhängen (der Builder projiziert UVs planar).
    quads: (Mitte, Rechts-Vektor, Oben-Vektor, Breite, Höhe, Schildname). Der FBX-Import spiegelt Blender-Y; damit das
    Bild richtig herum steht: rechts-Vektor = Blickrichtung x oben (Rundgang geprüft: ohne Spiegelung lesbar)."""
    if not quads:
        return
    import bmesh as _bm
    mesh = obj.data
    mesh.materials.append(gx.get_material(mat))
    mi = len(mesh.materials) - 1
    bm = _bm.new()
    bm.from_mesh(mesh)
    uv = bm.loops.layers.uv.verify()
    for c, r, up, w, h, name in quads:
        c, r, up = Vector(c), Vector(r).normalized(), Vector(up).normalized()
        u0, v0, u1, v1 = sign_rect(name)
        corners = [c - r * w / 2 - up * h / 2, c + r * w / 2 - up * h / 2, c + r * w / 2 + up * h / 2, c - r * w / 2 + up * h / 2]
        uvs = [(u0, 1 - v1), (u1, 1 - v1), (u1, 1 - v0), (u0, 1 - v0)]
        f = bm.faces.new([bm.verts.new(p) for p in corners])
        f.material_index = mi
        for loop, t in zip(f.loops, uvs):
            loop[uv].uv = t
    bm.to_mesh(mesh)
    bm.free()


def platform_dressing(b, segs, width, side, wall, station, ref, floor, gaps_x):
    pidx = (0 if station == "tal" else 2) + (0 if side == 1 else 1)
    """Ausstattung eines Bahnsteigs: LED-Lichtband an der Kante, Alu-Wandpaneele und Leuchtplakate (Wand), Stelen mit
    Wegweisern, Feuerlöscherschrank, Mülleimer, Bank, Kameras. Rückgabe: Bildflächen für attach_signs."""
    Y = lambda y: side * y                                            # noqa: E731
    quads = []
    x_s, x_e = segs[0][0], segs[-1][1]
    # LED-Lichtband in der Bahnsteigkante (Stirnseite zum Gleis, 6 cm unter der Oberkante)
    for (xa, xb, z) in segs:
        b.box(((xa + xb) / 2, Y(-0.004), z - 0.07), (xb - xa - 0.004, 0.008, 0.022), "MI_LedWarm")
    level = level_areas(segs)
    top = max(level, key=lambda s: s[2])                              # oberes Endpodest
    bot = min(level, key=lambda s: s[2])
    mid = (x_s + x_e) / 2
    exit_name = {("tal", 1): "sign_ausgang_tal", ("tal", -1): "sign_ausgang_tal_l",
                 ("berg", 1): "sign_ausgang_berg", ("berg", -1): "sign_ausgang_berg_l"}[(station, side)]
    board_name = "sign_einstieg" if (station == "tal") == (side == 1) else "sign_ausstieg"
    name_sign = "sign_name_tal" if station == "tal" else "sign_name_berg"
    # Blickrichtung der Wandschilder: zur Bahnsteigmitte (weg von der Wand); "rechts" so, dass das Bild lesbar ist
    n_in = Vector((0.0, -side, 0.0))
    r_vec = Vector((side * 1.0, 0.0, 0.0))
    if wall:
        yw = width - 0.012
        # Alu-Paneele 1,5 m, Fugen 2 cm, folgen der Bezugslinie (auf Treppen geneigt)
        xp = x_s + 0.35
        while xp + 1.5 < x_e - 0.3:
            xa, xb = xp + 0.01, xp + 1.49
            za, zb = ref(xa) + 0.12, ref(xb) + 0.12
            corners = [[[Vector((x, Y(y), z0 + dz)) for dz in (0.0, 2.45)] for y in (yw - 0.01, yw)]
                       for x, z0 in ((xa, za), (xb, zb))]
            b.hexa(corners, "MI_AluPanel")
            xp += 1.5
        # Sockelleiste
        for (xa, xb, z) in segs:
            b.box(((xa + xb) / 2, Y(width - 0.015), z + 0.06), (xb - xa, 0.03, 0.12), "MI_PanelDark")
        # Leuchtplakate alle ~7 m (Rahmen + Bildfläche), Stationsname, Wegweiser an beiden Enden
        posters = ["poster_ski", "poster_wildspitz", "poster_sessel", "poster_terrasse", "poster_halle"]
        k = 0
        x = x_s + 5.0
        while x < x_e - 4.0:
            if abs(x - mid) > 2.5:
                zc = ref(x) + 1.75
                b.box((x, Y(width - 0.05), zc), (2.1, 0.07, 1.35), "MI_FrameBlack")
                quads.append(((x, Y(width - 0.0855), zc), r_vec, (0, 0, 1), 1.96, 1.225, posters[k % len(posters)]))
                k += 1
            x += 7.0
        zc = ref(mid) + 2.75
        b.box((mid, Y(width - 0.04), zc), (2.5, 0.05, 0.34), "MI_FrameBlack")
        quads.append(((mid, Y(width - 0.0655), zc), r_vec, (0, 0, 1), 2.4, 0.3, name_sign))
        clock_box(b, quads, mid + 2.2, Y(width - 0.075), ref(mid + 2.2) + 2.75, -side, pidx, r_vec)
        for xe in (x_s + 2.0, x_e - 2.0):
            zc = ref(xe) + 2.35
            b.box((xe, Y(width - 0.04), zc), (2.5, 0.05, 0.34), "MI_FrameBlack")
            quads.append(((xe, Y(width - 0.0655), zc), r_vec, (0, 0, 1), 2.4, 0.3, exit_name))
        # Feuerlöscherschrank (rot) mit Schild, Notrufsäule am oberen Podest
        xf = top[0] + 0.6
        zf = top[2]
        b.box((xf, Y(width - 0.13), zf + 1.0), (0.6, 0.24, 0.9), "MI_RedPaint")
        b.box((xf, Y(width - 0.255), zf + 1.0), (0.5, 0.01, 0.75), "MI_TrainGlass")
        quads.append(((xf, Y(width - 0.0255), zf + 1.75), r_vec, (0, 0, 1), 0.6, 0.3, "sign_feuer"))
        xn = bot[1] - 0.5
        zn = bot[2]
        b.box((xn, Y(width - 0.15), zn + 0.75), (0.3, 0.25, 1.5), "MI_YellowMark")
        b.box((xn, Y(width - 0.276), zn + 1.25), (0.22, 0.01, 0.22), "MI_PanelDark")
        b.cylinder((xn, Y(width - 0.28), zn + 1.05), (xn, Y(width - 0.31), zn + 1.05), 0.05, "MI_RedPaint", segs=16)
        quads.append(((xn, Y(width - 0.2755), zn + 1.4), r_vec, (0, 0, 1), 0.24, 0.12, "sign_notruf"))
        # Kameras an der Wand (Blick zum Gleis)
        for xc in (x_s + 3.0, x_e - 3.0):
            zc = ref(xc) + 3.1
            b.box((xc, Y(width - 0.15), zc), (0.06, 0.3, 0.06), "MI_GalvSteel")
            b.box((xc, Y(width - 0.38), zc - 0.06), (0.32, 0.16, 0.13), "MI_WhitePaint")
            b.cylinder((xc, Y(width - 0.46), zc - 0.06), (xc, Y(width - 0.47), zc - 0.06), 0.04, "MI_PanelDark", segs=12)
    # Stelen (freistehend, mittig auf den Endpodesten): Wegweiser zum Ausgang und Ein-/Ausstieg
    # Nur ohne Wand (Bergstation): an der Wand hängen die Wegweiser schon. Stele direkt am Außengeländer, auf dem
    # oberen Podest am bergseitigen Ende (der Stollendurchgang liegt am talseitigen Ende) - Laufwege bleiben frei
    for (area, sname) in (() if wall else ((top, exit_name), (bot, board_name))):
        xa, xb, z = area
        if xb - xa < 3.0:
            continue
        xs_ = xb - 1.6 if area is top else (xa + xb) / 2
        ys = width - 0.25
        for dx in (-1.15, 1.15):
            b.box((xs_ + dx, Y(ys), z + 1.25), (0.08, 0.08, 2.5), "MI_GalvSteel")
            b.box((xs_ + dx, Y(ys), z + 0.01), (0.2, 0.2, 0.02), "MI_GalvSteel")
        b.box((xs_, Y(ys), z + 2.3), (2.5, 0.06, 0.36), "MI_FrameBlack")
        for face in (1, -1):                                          # beidseitig bedruckt
            quads.append(((xs_, Y(ys) - face * 0.0305, z + 2.3), r_vec * (face * side), (0, 0, 1), 2.4, 0.3, sname))
        if not wall and area is top:
            # Doppeluhr auf der Stele (Bergstation ohne Wand)
            b.box((xs_, Y(ys), z + 2.62), (0.08, 0.06, 0.28), "MI_GalvSteel")
            for face in (1, -1):
                clock_box(b, quads, xs_, Y(ys) - face * 0.07, z + 3.05, -face, pidx, r_vec * (face * side))
    # Mülleimer und Bank auf dem oberen Endpodest an der Außenseite
    # (am bergseitigen Ende des Podests: talseitig liegt an der Bergstation der Durchgang zum Ausgangsstollen)
    xa, xb, z = top
    if xb - xa > 2.2:
        yb_ = width - 0.35
        xbin = xb - 0.5 if wall else xb - 3.3                          # an der Bergstation neben der Stele
        b.cylinder((xbin, Y(yb_), z), (xbin, Y(yb_), z + 0.8), 0.2, "MI_GalvSteel", segs=16)
        b.cylinder((xbin, Y(yb_), z + 0.8), (xbin, Y(yb_), z + 0.83), 0.22, "MI_PanelDark", segs=16)
        if wall and xb - xa > 3.4:
            bx0 = xb - 3.2                                             # Bank (Fab „Nelson Bench“, setzt Unreal)
            prop_spot(2 + pidx, "bench_nelson", bx0 + 0.9, Y(yb_ - 0.02), z, 0.0)
    return quads


def build_platform(name, u_start, u_end, width, side=1, z_bottom=None, z_top=None, end_rail=False,
                   cab_gaps=True, wall=True, edge_u0=None, edge_u1=None, outer_gap=None, station="tal"):
    """Bahnsteig einer Station und Seite (Ursprung Haltepunkt, y = 0 an der Bahnsteigkante, Breite width; side = +1
    Bahnsteigseite (Blender +Y), -1 Gegenseite). Profil über die ganze Breite: Tür-Podeste auf Schwellenhöhe,
    dazwischen gleichmäßige Läufe (platform_profile). Geländer nur an der Gleiskante (Lücken für Sperren und
    Fahrertür-Felder), außen Handlauf an der Wand bzw. Geländer zur Kaverne; keine Geländer in der Mitte."""
    b = gx.Builder(name)
    segs = platform_profile(u_start, u_end, z_bottom, z_top)
    Y = lambda y: side * y                                            # noqa: E731
    lands = [(la * CA, lb * CA) for (la, lb, _) in platform_landings()]

    def on_landing(x):
        return any(xa - 1e-6 <= x <= xb + 1e-6 for (xa, xb) in lands)

    prev = None
    for (xa, xb, z) in segs:
        b.box(((xa + xb) / 2, Y(width / 2), z - 1.6), (xb - xa + 0.002, width, 3.2), "MI_GraniteFloor")
        if prev is not None and abs(z - prev) > 0.01:
            up = z > prev
            xn = xa if up else xa                                    # Vorderkante liegt an der unteren Fläche
            if up:
                # Stufenkante (Nase) der höheren Fläche: gelbe Markierung an der Gleiskante und an der Außenkante
                for (ya, yb) in ((0.0, 0.45), (width - 0.45, width)):
                    b.box((xn + 0.04, Y((ya + yb) / 2), z + 0.004), (0.08, yb - ya, 0.012), "MI_YellowMark")
            else:
                for (ya, yb) in ((0.0, 0.45), (width - 0.45, width)):
                    b.box((xa - 0.04, Y((ya + yb) / 2), prev + 0.004), (0.08, yb - ya, 0.012), "MI_YellowMark")
        prev = z
    # gelbe Sicherheitslinie an der Bahnsteigkante (Podeste und Stufen)
    for (xa, xb, z) in segs:
        b.box(((xa + xb) / 2, Y(0.06), z + 0.004), (xb - xa, 0.12, 0.012), "MI_YellowMark")

    ref, breaks = handrail_ref(segs)
    floor = lambda x: seg_z(segs, x)                                 # noqa: E731
    x_s, x_e = segs[0][0], segs[-1][1]
    # Gleiskante: Läufe zwischen den Lücken (Sperren vor jeder Fahrgasttür, Fahrertür-Felder nur Bahnsteigseite)
    gaps = [(train_door(k) - 0.74, train_door(k) + 0.72) for k in range(TRAIN_N)]
    if cab_gaps:
        gaps += [(TRAIN_HALF - 2.15, TRAIN_HALF - 1.30), (-TRAIN_HALF + 1.30, -TRAIN_HALF + 2.15)]
    # Kantengeländer endet an der Querung über dem Gleisende (edge_u0/edge_u1), dort ist die Kante offen
    ex0 = x_s + 0.05 if edge_u0 is None else edge_u0 * CA + 0.03
    ex1 = x_e - 0.05 if edge_u1 is None else edge_u1 * CA - 0.03
    runs, cur = [], ex0
    for (ga, gb) in sorted(gaps):
        xa, xb = ga * CA, gb * CA
        if xb < ex0 or xa > ex1:
            continue
        runs.append((cur, xa, breaks))
        cur = xb
    runs.append((cur, ex1, breaks))
    yf = FENCE_LINE - PLATFORM_EDGE
    railing(b, Y(yf), runs, floor, ref)
    if wall:
        # Wandhandlauf: Rohr auf Konsolen an der Hallenwand, folgt der Bezugslinie
        yw = Y(width - 0.07)
        xs = [x_s + 0.3 + i * 1.5 for i in range(int((x_e - x_s - 0.6) / 1.5) + 1)]
        for xa, xb in zip(xs, xs[1:]):
            b.cylinder((xa, yw, ref(xa) + 0.9), (xb, yw, ref(xb) + 0.9), 0.022, "MI_Stainless", segs=10, caps=False)
        for x in xs:
            b.cylinder((x, yw, ref(x) + 0.9), (x, Y(width), ref(x) + 0.9), 0.012, "MI_Stainless", segs=8)
            b.box((x, Y(width - 0.005), ref(x) + 0.9), (0.06, 0.01, 0.08), "MI_Stainless")
    else:
        # Geländer zur Kaverne; Durchgang zum Ausgangsstollen (outer_gap = x-Bereich) bleibt offen
        if outer_gap:
            railing(b, Y(width - 0.05), [(x_s + 0.05, outer_gap[0], breaks), (outer_gap[1], x_e - 0.05, breaks)], floor, ref)
        else:
            railing(b, Y(width - 0.05), [(x_s + 0.05, x_e - 0.05, breaks)], floor, ref)
    if end_rail:
        # geschlossenes unteres Ende (Bergstation): Quergeländer über die ganze Breite
        x0 = x_s + 0.05
        zf = floor(x0)
        for yy in (yf, width - 0.05):
            b.cylinder((x0, Y(yy), zf - 0.02), (x0, Y(yy), zf + 1.05), 0.024, "MI_Stainless", segs=10)
        for dz in (1.05, 0.55, 0.12):
            b.cylinder((x0, Y(yf), zf + dz), (x0, Y(width - 0.05), zf + dz), 0.02, "MI_Stainless", segs=8, caps=False)
        yy = yf + 0.125
        while yy < width - 0.05:
            b.cylinder((x0, Y(yy), zf + 0.12), (x0, Y(yy), zf + 1.05), 0.008, "MI_Stainless", segs=6, caps=False)
            yy += 0.125
    quads = platform_dressing(b, segs, width, side, wall, station, ref, floor, gaps)
    obj = b.finish()
    attach_signs(obj, quads)
    return obj


def tal_cross_u():
    segs = platform_profile(TAL_U0, TAL_U1, TAL_Z0, MH_U0 * SA + STEP_ABOVE_RAIL)
    return segs[0][1] / CA


def sheave_xz(b, c, r, y0, y1, mat="MI_GalvSteel", spokes=6, n=40, groove_mat="MI_RopeSteel"):
    """Seilscheibe in der lotrechten Ebene durch das Gleis (Achse entlang Y): Kranz mit zwei Rillen, Speichen, Nabe.
    c = Mittelpunkt (Welt, Stationssystem)."""
    cx, cz = c[0], c[2]
    rin = r - 0.12

    def pt(a, rr, y):
        return Vector((cx + rr * math.cos(a), y, cz + rr * math.sin(a)))
    for i in range(n):
        a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
        b.face([pt(a0, r, y0), pt(a1, r, y0), pt(a1, r, y1), pt(a0, r, y1)], mat)            # Lauffläche
        b.face([pt(a0, rin, y1), pt(a1, rin, y1), pt(a1, rin, y0), pt(a0, rin, y0)], mat)    # Innenseite Kranz
        for y, rev in ((y0, True), (y1, False)):
            q = [pt(a0, rin, y), pt(a1, rin, y), pt(a1, r + 0.04, y), pt(a0, r + 0.04, y)]  # Bordscheiben
            b.face(list(reversed(q)) if rev else q, mat)
    for yg in (y0 + (y1 - y0) * 0.3, y0 + (y1 - y0) * 0.7):                                   # Seil in den Rillen
        for i in range(n):
            a0, a1 = 2 * math.pi * i / n, 2 * math.pi * (i + 1) / n
            b.cylinder(pt(a0, r + 0.005, yg), pt(a1, r + 0.005, yg), 0.024, groove_mat, segs=6, caps=False)
    for k in range(spokes):
        a = 2 * math.pi * k / spokes + 0.3
        b.cylinder(pt(a, 0.16, (y0 + y1) / 2), pt(a, rin, (y0 + y1) / 2), 0.05, mat, segs=8)
    b.cylinder((cx, y0 - 0.05, cz), (cx, y1 + 0.05, cz), 0.2, mat, segs=20)                  # Nabe
    b.cylinder((cx, y0 - 0.35, cz), (cx, y1 + 0.35, cz), 0.09, "MI_Chrome", segs=16)          # Achse


def rope_line(b, p0, p1):
    b.cylinder(p0, p1, 0.026, "MI_RopeSteel", segs=8, caps=False)


def buffer_stop(b, u_face, sgn):
    """Prellbock: zwei hydraulische Puffer auf Betonsockeln links/rechts der Seilgasse (Mitte frei für das Seil),
    gelb-schwarze Warnmarkierung. sgn = Richtung vom Zug weg (+1 Berg, -1 Tal)."""
    for ys in (-1, 1):
        ya, yb = ys * 0.22, ys * 0.95
        y0, y1 = min(ya, yb), max(ya, yb)
        b.track_box(u_face + sgn * 0.45, u_face + sgn * 1.05, y0, y1, -0.45, 0.55, "MI_Concrete")
        for i in range(5):                                                       # Warnstreifen auf der Stirnfläche
            yy0 = y0 + (y1 - y0) * i / 5
            b.track_box(u_face + sgn * 0.445, u_face + sgn * 0.45, yy0, yy0 + (y1 - y0) / 10, 0.05, 0.50,
                        "MI_YellowMark")
        yc = ys * 0.58
        p_end = T(u_face, yc, 0.30)
        p_mid = T(u_face + sgn * 0.25, yc, 0.30)
        p_base = T(u_face + sgn * 0.45, yc, 0.30)
        b.cylinder(p_base, p_mid, 0.11, "MI_GalvSteel", segs=18)                 # Zylinder
        b.cylinder(p_mid, p_end, 0.07, "MI_Chrome", segs=16)                     # Kolben
        b.cylinder(p_end, T(u_face - sgn * 0.03, yc, 0.30), 0.17, "MI_KnobBlack", segs=20)   # Pufferteller


def build_track_end_tal():
    """Gleisende Tal: Prellbock, offene Seilgrube mit Spannscheibe auf Spannwagen (Hydraulikzylinder) und
    Spanngewicht im Schacht. Stationssystem (Ursprung Haltepunkt Tal)."""
    b = gx.Builder("SM_TrackEndTal")
    buffer_stop(b, -15.0, -1)
    u_a, u_b = -15.8, tal_cross_u()
    b.track_box(u_b, u_a, -1.25, 1.25, -3.3, -3.1, "MI_Concrete")                               # Grubensohle
    for (ya, yb) in ((-1.45, -1.25), (1.25, 1.45)):
        b.track_box(u_b, u_a, ya, yb, -3.3, -0.4, "MI_Concrete")                                # Seitenwände
    b.track_box(u_a, u_a + 0.2, -1.25, 1.25, -3.3, -0.65, "MI_Concrete")                       # Stirnwand bergseitig
    # Spannscheibe auf Spannwagen (Wagen läuft auf zwei Schienen in der Grube, Zylinder zieht talwärts)
    c = T(TAL_SHEAVE_U, 0.0, ROPE_H - TAL_SHEAVE_R)
    sheave_xz(b, c, TAL_SHEAVE_R, -0.16, 0.16)
    for ys in (-0.42, 0.42):
        b.track_box(TAL_SHEAVE_U - 0.5, TAL_SHEAVE_U + 0.5, ys - 0.03, ys + 0.03, -2.4, -0.7, "MI_RedPaint")  # Wagenwangen
        b.track_box(TAL_SHEAVE_U - 0.9, u_a, ys - 0.04, ys + 0.04, -3.1, -3.0, "MI_RustySteel")             # Laufschienen
    b.track_box(TAL_SHEAVE_U - 0.5, TAL_SHEAVE_U + 0.5, -0.45, 0.45, -2.55, -2.4, "MI_RedPaint")
    p_cyl0 = T(TAL_SHEAVE_U - 0.55, 0.0, -2.1)
    p_cyl1 = T(u_b + 0.15, 0.0, -2.1)
    b.cylinder(p_cyl0, p_cyl0.lerp(p_cyl1, 0.55), 0.06, "MI_Chrome", segs=14)                  # Kolbenstange
    b.cylinder(p_cyl0.lerp(p_cyl1, 0.5), p_cyl1, 0.14, "MI_RedPaint", segs=18)                 # Hydraulikzylinder
    # Seil: über den Scheibenscheitel nach hinten, senkrecht hinab zum Spanngewicht
    for yy in (-0.06, 0.06):
        top = T(TAL_SHEAVE_U, yy, ROPE_H)
        rope_line(b, T(-15.0, yy, ROPE_H), top)
        prev = top
        for i in range(1, 9):
            a = math.pi / 2 + (math.pi / 2) * i / 8
            q = Vector((c.x + TAL_SHEAVE_R * math.cos(a), yy, c.z + TAL_SHEAVE_R * math.sin(a)))
            rope_line(b, prev, q)
            prev = q
        rope_line(b, prev, Vector((prev.x, yy, prev.z - 2.6)))
    w = Vector((c.x - TAL_SHEAVE_R, 0.0, c.z - 3.6))
    b.box((w.x, 0.0, w.z), (0.9, 0.9, 1.2), "MI_Concrete")                                       # Spanngewicht
    b.box((w.x, 0.0, w.z + 0.65), (0.3, 0.3, 0.1), "MI_GalvSteel")
    return b.finish()


TRACK_START_U = -15.8           # Gleis beginnt an der Seilgrube Tal (GERailwayActor TrackStartU)


def track_end_berg_u():
    """Ende der 10-m-Gleismodule unterhalb der Bergstation (Rest bis zum Prellbock im Gleisende-Modell)."""
    n = int((3786.0 + 16.05 - TRACK_START_U) // SEG)
    return TRACK_START_U + n * SEG - 3786.0


def add_track_piece(b, u0, u1):
    """Gleisstück wie SM_TrackSingle (Schienen, Längsträger, Querträger, Gitterrost) im Stationssystem."""
    for yr in (-0.6, 0.6):
        b.track_box(u0, u1, yr - 0.036, yr + 0.036, -0.045, 0.0, "MI_GalvSteel")
        b.track_box(u0, u1, yr - 0.009, yr + 0.009, -0.13, -0.045, "MI_RustySteel")
        b.track_box(u0, u1, yr - 0.07, yr + 0.07, -0.145, -0.13, "MI_RustySteel")
        b.track_box(u0, u1, yr - 0.13, yr + 0.13, -0.40, -0.145, "MI_RustySteel")
    u = u0 + 0.625
    while u < u1:
        b.track_box(u - 0.06, u + 0.06, -0.78, 0.78, -0.46, -0.36, "MI_RustySteel")
        u += 1.25
    b.track_box(u0, u1, -0.47, 0.47, -0.35, -0.32, "MI_Grating")


def build_track_end_berg():
    """Gleisende Berg: Prellbock mit Seilgasse, darunter in einer Grube die Umlenkscheibe: das Seil kommt mit der
    Steigung an, läuft über den Scheibenscheitel und waagrecht unter der Querung durch die Stirnwand in die
    Maschinengrube (Treibscheibe)."""
    b = gx.Builder("SM_TrackEndBerg")
    add_track_piece(b, track_end_berg_u(), 16.05)              # Reststück nach dem letzten 10-m-Modul
    buffer_stop(b, 15.0, 1)
    u_a, u_b = 16.1, BERG_SHEAVE_U + BERG_SHEAVE_R + 0.3
    b.track_box(u_a, u_b, -1.25, 1.25, -3.6, -3.4, "MI_Concrete")
    for (ya, yb) in ((-1.45, -1.25), (1.25, 1.45)):
        b.track_box(u_a, u_b, ya, yb, -3.6, -0.4, "MI_Concrete")
    b.track_box(u_a - 0.2, u_a, -1.25, 1.25, -3.6, -0.65, "MI_Concrete")
    c = T(BERG_SHEAVE_U, 0.0, ROPE_H - BERG_SHEAVE_R)
    sheave_xz(b, c, BERG_SHEAVE_R, -0.18, 0.18)
    for ys in (-1, 1):                                                       # Lagerböcke auf der Grubensohle
        y0, y1 = sorted((ys * 0.3, ys * 0.62))
        top = c.z
        bot = T(BERG_SHEAVE_U, 0, -3.4).z
        b.box((c.x, (y0 + y1) / 2, (top + bot) / 2), (0.7, y1 - y0, top - bot), "MI_RedPaint")
        b.cylinder((c.x, ys * 0.18, c.z), (c.x, ys * 0.62, c.z), 0.13, "MI_GalvSteel", segs=16)
    rope_z = rope_z_berg()
    for yy in (-0.06, 0.06):
        top = T(BERG_SHEAVE_U, yy, ROPE_H)
        rope_line(b, T(15.0, yy, ROPE_H), top)
        rope_line(b, top, Vector((MR_U0 * CA + 0.4, yy, rope_z)))
    return b.finish()


def rope_z_berg():
    """Höhe des waagrechten Seils von der Umlenkscheibe zur Treibscheibe (Scheibenscheitel)."""
    return T(BERG_SHEAVE_U, 0.0, ROPE_H).z


def build_machine_room_berg():
    """Maschinenraum hinter der Stirnwand der Bergkaverne, Boden auf Höhe der oberen Querung. Die Antriebstechnik
    steht in einer Maschinengrube (das Seil kommt unter Flurhöhe an): Treibscheibe Ø 4 m mit Gegenscheibe, zwei
    Getriebe mit je zwei Motoren (4 Motoren / 2 Getriebe wie beim Gletscherexpress), Betriebsbremsen an den
    Motorwellen, Sicherheitsbremse am Scheibenkranz. Dazu Schaltschränke, Kranbahn, Geländer um die Grube.
    Stationssystem (Ursprung Haltepunkt Berg), Stirnwand mit Tür auf der Ausstiegsseite und Seildurchführung."""
    b = gx.Builder("SM_MachineRoomBerg")
    zf = exit_floor()[0]
    x0, x1 = MR_U0 * CA, MR_U1 * CA
    ya, yb = -5.5, 9.5
    zt = zf + 7.0

    def bx(xa, xb, y0, y1, za, zb, mat):
        b.box(((xa + xb) / 2, (y0 + y1) / 2, (za + zb) / 2), (xb - xa, y1 - y0, zb - za), mat)
    rope_z = rope_z_berg()
    cx, cz, R = x0 + 4.2, rope_z - 2.0, 2.0
    gx0, gx1, gy = cx - 2.8, cx + 7.4, 4.6                 # Grube
    gs = cz - R - 0.6                                       # Grubensohle
    # Boden rund um die Grube, Grube mit Wänden und Sohle
    bx(x0, gx0, ya, yb, zf - 0.4, zf, "MI_TreadPlate")
    bx(gx1, x1, ya, yb, zf - 0.4, zf, "MI_TreadPlate")
    bx(gx0, gx1, ya, -gy, zf - 0.4, zf, "MI_TreadPlate")
    bx(gx0, gx1, gy, yb, zf - 0.4, zf, "MI_TreadPlate")
    bx(gx0, gx1, -gy, gy, gs - 0.3, gs, "MI_Concrete")
    for (y0, y1) in ((-gy - 0.3, -gy), (gy, gy + 0.3)):
        bx(gx0, gx1, y0, y1, gs - 0.3, zf - 0.4, "MI_Concrete")
    bx(gx1, gx1 + 0.3, -gy, gy, gs - 0.3, zf - 0.4, "MI_Concrete")
    bx(gx0 - 0.3, gx0, -gy, gy, gs - 0.3, rope_z - 0.3, "MI_Concrete")
    bx(gx0 - 0.3, gx0, -gy, gy, rope_z + 0.3, zf - 0.4, "MI_Concrete")
    bx(gx0 - 0.3, gx0, -gy, -0.3, rope_z - 0.3, rope_z + 0.3, "MI_Concrete")
    bx(gx0 - 0.3, gx0, 0.3, gy, rope_z - 0.3, rope_z + 0.3, "MI_Concrete")
    # Hülle (Spritzbeton)
    bx(x0, x1, ya - 0.3, ya, gs - 0.3, zt, "MI_Shotcrete")
    bx(x0, x1, yb, yb + 0.3, gs - 0.3, zt, "MI_Shotcrete")
    bx(x1, x1 + 0.3, ya - 0.3, yb + 0.3, gs - 0.3, zt, "MI_Shotcrete")
    bx(x0, x1 + 0.3, ya - 0.3, yb + 0.3, zt, zt + 0.3, "MI_Shotcrete")
    # Stirnwand zur Kaverne (deckt den Kavernenquerschnitt ab): Tür auf der Ausstiegsseite, Seilöffnung
    door_y0, door_y1 = 4.2, 5.4
    zlo, zhi = zf - 7.0, zt + 3.0
    bx(x0 - 0.3, x0, -9.0, -0.3, zlo, zhi, "MI_Concrete")
    bx(x0 - 0.3, x0, 0.3, door_y0, zlo, zhi, "MI_Concrete")
    bx(x0 - 0.3, x0, door_y1, 13.0, zlo, zhi, "MI_Concrete")
    bx(x0 - 0.3, x0, -0.3, 0.3, zlo, rope_z - 0.25, "MI_Concrete")
    bx(x0 - 0.3, x0, -0.3, 0.3, rope_z + 0.25, zhi, "MI_Concrete")
    bx(x0 - 0.3, x0, door_y0, door_y1, zf + 2.15, zhi, "MI_Concrete")
    bx(x0 - 0.3, x0, door_y0, door_y1, zlo, zf, "MI_Concrete")
    for (y0, y1) in ((door_y0 - 0.06, door_y0), (door_y1, door_y1 + 0.06)):                # Türzarge
        bx(x0 - 0.33, x0 + 0.02, y0, y1, zf, zf + 2.21, "MI_FrameBlack")
    bx(x0 - 0.33, x0 + 0.02, door_y0 - 0.06, door_y1 + 0.06, zf + 2.15, zf + 2.21, "MI_FrameBlack")
    bx(x0 + 0.02, x0 + 1.15, door_y1 - 0.06, door_y1 - 0.01, zf + 0.01, zf + 2.12, "MI_GalvSteel")   # Türblatt offen
    bx(x0 - 0.345, x0 - 0.335, door_y0, door_y1, zf + 2.35, zf + 2.6, "MI_YellowMark")         # Schild
    # Treibscheibe und Gegenscheibe, Seilverlauf
    sheave_xz(b, (cx, 0, cz), R, -0.22, 0.22, mat="MI_RedPaint", spokes=8)
    sheave_xz(b, (cx + 4.6, 0, cz - 0.2), 1.5, -0.2, 0.2, mat="MI_RedPaint", spokes=6)
    for yy in (-0.06, 0.06):
        rope_line(b, (x0 - 0.4, yy, rope_z), (cx, yy, rope_z))
        rope_line(b, (cx, yy, cz - R), (cx + 4.6, yy, cz - 0.2 - 1.5))
        rope_line(b, (cx + 0.3, yy, rope_z - 0.02), (cx + 4.6, yy, cz - 0.2 + 1.5))
    # Antriebswellen, 2 Getriebe, 4 Motoren mit Betriebsbremsen (auf der Grubensohle), Sicherheitsbremse am Kranz
    for ys in (-1, 1):
        b.cylinder((cx, ys * 0.22, cz), (cx, ys * 1.4, cz), 0.16, "MI_Chrome", segs=16)
        g0, g1 = sorted((ys * 1.4, ys * 2.4))
        bx(cx - 0.9, cx + 0.9, g0, g1, gs, cz + 0.8, "MI_RedPaint")                          # Getriebe
        for dx in (-0.5, 0.5):
            ym0, ym1 = ys * 2.45, ys * 4.0
            zm = gs + 0.75
            b.cylinder((cx + dx, ym0, zm), (cx + dx, ym1, zm), 0.36, "MI_GatePedestal", segs=24)          # Motor
            b.cylinder((cx + dx, ym0 + ys * 0.05, zm), (cx + dx, ym0 + ys * 0.22, zm), 0.46, "MI_GalvSteel", segs=28)  # Bremsscheibe
            by0, by1 = sorted((ym0 + ys * 0.08, ym0 + ys * 0.2))
            bx(cx + dx - 0.12, cx + dx + 0.12, by0, by1, zm + 0.38, zm + 0.62, "MI_YellowMark")          # Bremssattel
            b.cylinder((cx + dx, ym1, zm), (cx + dx, ym1 + ys * 0.2, zm), 0.26, "MI_KnobBlack", segs=20)  # Lüfter
            sy0, sy1 = sorted((ym0, ym1))
            bx(cx + dx - 0.32, cx + dx + 0.32, sy0, sy1, gs, zm - 0.36, "MI_RustySteel")                # Sockel
    for sgn in (-1, 1):
        xa = cx + sgn * (R + 0.1)
        bx(min(xa, xa + sgn * 0.5), max(xa, xa + sgn * 0.5), -0.45, 0.45, cz - 0.35, cz + 0.35, "MI_YellowMark")  # Sicherheitsbremse
        bx(min(xa, xa + sgn * 0.5), max(xa, xa + sgn * 0.5), -0.45, 0.45, gs, cz - 0.35, "MI_RustySteel")
    # Geländer um die Grube (gelb), Leiter hinab
    for yy in (-gy + 0.05, gy - 0.05):
        b.cylinder((gx0 + 0.05, yy, zf + 1.05), (gx1 - 0.05, yy, zf + 1.05), 0.025, "MI_YellowMark", segs=8)
        b.cylinder((gx0 + 0.05, yy, zf + 0.55), (gx1 - 0.05, yy, zf + 0.55), 0.02, "MI_YellowMark", segs=8)
        xx = gx0 + 0.05
        while xx <= gx1:
            b.cylinder((xx, yy, zf), (xx, yy, zf + 1.05), 0.025, "MI_YellowMark", segs=8)
            xx += 1.7
    b.cylinder((gx1 - 0.05, -gy, zf + 1.05), (gx1 - 0.05, gy, zf + 1.05), 0.025, "MI_YellowMark", segs=8)
    b.cylinder((gx0 + 0.05, -gy, zf + 1.05), (gx0 + 0.05, gy, zf + 1.05), 0.025, "MI_YellowMark", segs=8)
    for yy in (3.2, 3.6):
        b.cylinder((gx1 - 0.15, yy, gs), (gx1 - 0.15, yy, zf + 1.0), 0.02, "MI_GalvSteel", segs=8)
    zz = gs + 0.3
    while zz < zf:
        b.cylinder((gx1 - 0.15, 3.2, zz), (gx1 - 0.15, 3.6, zz), 0.015, "MI_GalvSteel", segs=6)
        zz += 0.3
    for yy in (-3.2, -2.0, -0.8):                                                          # Schaltkästen (Fab) an der Rückwand
        prop_spot(1, "fusebox", x1 - 0.27, yy, zf, 90.0)
    # Schaltschränke (FREY) an der Seitenwand, Kranbahn mit Laufkatze, Leuchten
    for i in range(8):
        xs = x0 + 1.2 + i * 0.82
        bx(xs, xs + 0.8, yb - 0.6, yb - 0.02, zf, zf + 2.1, "MI_WhitePaint")
        bx(xs + 0.05, xs + 0.75, yb - 0.611, yb - 0.6, zf + 1.4, zf + 1.9, "MI_PanelDark")
        bx(xs + 0.66, xs + 0.7, yb - 0.66, yb - 0.611, zf + 0.9, zf + 1.1, "MI_Chrome")
    for yy in (-3.0, 3.0):
        bx(x0 + 0.5, x1 - 0.5, yy - 0.15, yy + 0.15, zt - 0.6, zt - 0.3, "MI_YellowMark")
    bx(cx - 0.2, cx + 0.2, -3.0, 3.0, zt - 0.9, zt - 0.6, "MI_YellowMark")
    for xx in (x0 + 3, x0 + 8, x0 + 13):
        for yy in (-2.0, 4.0):
            bx(xx - 0.6, xx + 0.6, yy - 0.1, yy + 0.1, zt - 0.25, zt - 0.2, "MI_LedPanel")
    return b.finish()


def build_crossing(name, u0, u1, z, z_low, rail_u=None):
    """Querung zwischen beiden Bahnsteigen über dem Gleisende (Betonplatte über die Gleislücke |y| < Kante) mit
    Geländer zur offenen Gleisseite bei rail_u."""
    b = gx.Builder(name)
    x0, x1 = u0 * CA, u1 * CA
    e = PLATFORM_EDGE
    b.box(((x0 + x1) / 2, 0.0, (z + z_low) / 2), (x1 - x0, 2 * e + 0.02, z - z_low), "MI_ConcreteSteps")
    b.box(((x0 + x1) / 2, 0.0, z + 0.004), (x1 - x0, 2 * e, 0.006), "MI_ConcreteSteps")
    if rail_u is not None:
        xr = rail_u * CA
        xr += -0.06 if rail_u > u0 + 0.01 and rail_u >= u1 - 0.01 else 0.06
        for yy in (-e + 0.05, e - 0.05):
            b.cylinder((xr, yy, z - 0.02), (xr, yy, z + 1.05), 0.024, "MI_Stainless", segs=10)
        for dz in (1.05, 0.55, 0.12):
            b.cylinder((xr, -e + 0.05, z + dz), (xr, e - 0.05, z + dz), 0.02, "MI_Stainless", segs=8, caps=False)
        yy = -e + 0.175
        while yy < e - 0.05:
            b.cylinder((xr, yy, z + 0.12), (xr, yy, z + 1.05), 0.008, "MI_Stainless", segs=6, caps=False)
            yy += 0.125
        b.box((xr, 0.0, z + 0.004), (0.12, 2 * e, 0.012), "MI_YellowMark")
    return b.finish()


def build_cab_gate_panel():
    """Zaunfeld vor der Fahrertür (0,85 m, waagrecht): Unreal blendet es ein, solange kein Zug steht.
    Ursprung = Mitte unten an der Zaunlinie."""
    b = gx.Builder("SM_CabGatePanel")
    railing(b, 0.0, [(-0.42, 0.42, [])], lambda x: 0.0, lambda x: 0.0)
    return b.finish()


def build_service_gate():
    """Tor im Zaun zur Maschinenhalle (1,0 m, Rohrrahmen mit Gitterfüllung, Hinweisschild). Ursprung = Scharnier
    unten, Flügel entlang +X (Unreal dreht um Z)."""
    b = gx.Builder("SM_ServiceGate")
    w, h = 1.0, 1.1
    for (p0, p1) in (((0.02, 0, 0.05), (0.02, 0, h)), ((w - 0.02, 0, 0.05), (w - 0.02, 0, h)),
                     ((0.02, 0, h), (w - 0.02, 0, h)), ((0.02, 0, 0.08), (w - 0.02, 0, 0.08)),
                     ((0.02, 0, 0.6), (w - 0.02, 0, 0.6))):
        b.cylinder(p0, p1, 0.022, "MI_GalvSteel", segs=10)
    x = 0.12
    while x < w - 0.08:
        b.cylinder((x, 0, 0.08), (x, 0, h), 0.008, "MI_GalvSteel", segs=6)
        x += 0.1
    b.box((w / 2, -0.015, 0.85), (0.34, 0.006, 0.22), "MI_YellowMark")              # "Kein Zutritt"
    b.box((w - 0.06, -0.04, 0.95), (0.03, 0.06, 0.12), "MI_KnobBlack")             # Griff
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


TAL_U0, TAL_U1 = -24.0, 20.0        # Talhalle endet kurz über dem Zug (Zug ±14,5 m), dann Maschinenhalle
HALL_L, HALL_R = -5.0, 8.2           # links breiter: zweiter Bahnsteig (Ausstieg Tal)
TAL_Z0 = TAL_U0 * SA + STEP_ABOVE_RAIL                # Boden Eingangsgebäude / unteres Endpodest
BERG_CROSS_U = 18.6                                   # Bergstation: Querung oben hinter Prellbock und Umlenkscheibe
ROPE_H = 0.085                                        # Seil über Schienenoberkante (GERailwayActor RopeHeight)
TAL_SHEAVE_U, TAL_SHEAVE_R = -17.3, 1.0               # Spannscheibe in der Seilgrube Tal
BERG_SHEAVE_U, BERG_SHEAVE_R = 17.6, 1.4              # Umlenkscheibe in der Grube hinter dem Prellbock Berg
MR_U0, MR_U1 = 26.0, 42.0                             # Maschinenraum Berg hinter der Kavernen-Stirnwand
HALL_H = 6.6


def build_tal_hall():
    b = gx.Builder("SM_TalHall")
    u0, u1 = TAL_U0, TAL_U1
    sheared(b, u0, u1, HALL_L - 0.3, HALL_L, -3.5, HALL_H + 0.4, "MI_Plaster")
    sheared(b, u0, u1, HALL_R, HALL_R + 0.3, -3.5, HALL_H + 0.4, "MI_Plaster")
    sheared(b, u0, u1, HALL_L - 0.3, HALL_R + 0.3, HALL_H + 0.1, HALL_H + 0.4, "MI_Plaster")
    sheared(b, u0, u1, HALL_L, HALL_R, HALL_H - 0.02, HALL_H + 0.1, "MI_Wood")
    sheared(b, -15.8, u1, -1.25, 1.25, -1.0, -0.65, "MI_TrackBed")      # darunter talseitig die Seilgrube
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
    # Stirnwand talseitig mit Öffnungen zum Eingangsgebäude (build_tal_entrance): Glasfront zum Warteraum
    # (Bahnsteigseite, Blender-Y 1,45..8,1) und Ausgang auf der Gegenseite (Y -3,3..-1,5), je bis 4,4 m
    zo = STEP_ABOVE_RAIL
    sheared(b, u0 - 0.4, u0, HALL_L - 0.3, HALL_R + 0.3, -3.5, zo, "MI_Plaster")
    sheared(b, u0 - 0.4, u0, HALL_L - 0.3, HALL_R + 0.3, zo + 3.12, HALL_H + 0.4, "MI_Plaster")
    for ya, yb in ((HALL_L - 0.3, 1.45), (8.1, HALL_R + 0.3)):
        sheared(b, u0 - 0.4, u0, ya, yb, zo, zo + 3.12, "MI_Plaster")
    # Säulen
    u = -18.0
    while u < u1 - 4:
        p = gx.shear_point(u, 6.4, STEP_ABOVE_RAIL - 0.2)
        q = gx.shear_point(u, 6.4, HALL_H - 0.8)
        b.cylinder((p.x, 6.4, p.z), (p.x, 6.4, p.z + (q.z - p.z)), 0.3, "MI_Concrete", segs=20)
        u += 8
    # Pendelleuchten: Hallenstrahler SM_StationLight, von Unreal an den Lichtpunkten gesetzt (MakeHighBayLight)
    # Bergseitig offen: dort schließt die Maschinenhalle an (build_machine_hall)
    return b.finish()


MH_U0, MH_U1 = TAL_U1, 40.0          # Maschinenhalle zwischen Talstation und Tunnelportal (Unreal: MachineHallEnd)


def build_machine_hall():
    """Maschinen-/Werkstatthalle oberhalb der Talstation wie im Video (Screenshot 170059): weiß gestrichen,
    waagrechter Betonboden auf Höhe der oberen Bahnsteigstufe, das Gleis steigt auf einer Stahlkonstruktion
    zum Tunnelportal, daneben die Wartungstreppe; Stahlschränke, Elektrokästen, Steigleiter, Rolltor.
    Waagrecht/lotrecht gebaut, Ursprung am Haltepunkt Tal wie SM_TalHall."""
    b = gx.Builder("SM_MachineHall")
    u0, u1 = MH_U0, MH_U1
    x0, x1 = u0 * CA, u1 * CA
    zf = u0 * SA + STEP_ABOVE_RAIL                      # Hallenboden = oberste Bahnsteigstufe
    zt = u1 * SA + 7.2                                  # Decke (Zug passt am Portal darunter durch)
    yl, yr = HALL_L, HALL_R
    xw1 = x1 + 1.8                                      # Wände reichen hinter die geneigte Portalwand

    def bx(xa, xb, ya, yb, za, zb, mat):
        b.box(((xa + xb) / 2, (ya + yb) / 2, (za + zb) / 2), (xb - xa, yb - ya, zb - za), mat)

    # Gleisgraben: dort, wo der Zug die Bodenebene kreuzt (bis die Unterseite über dem Boden liegt)
    ug = (zf + 0.6) / SA                                # ab hier liegt der Zugboden über dem Hallenboden
    xg = ug * CA
    bx(x0, xw1, yl, -1.45, zf - 0.5, zf, "MI_Concrete")              # Boden Gegenseite
    bx(x0, xw1, 1.45, yr, zf - 0.5, zf, "MI_Concrete")               # Boden Bahnsteigseite
    bx(xg, xw1, -1.45, 1.45, zf - 0.5, zf, "MI_Concrete")            # Boden unter dem aufgeständerten Gleis
    for yw in (-1.45, 1.45):                                         # Grabenwände
        bx(x0, xg, yw - 0.15 if yw < 0 else yw, yw if yw < 0 else yw + 0.15, u0 * SA - 1.2, zf, "MI_Concrete")
    # Wände, Decke, Übergang zur (niedrigeren, geneigten) Talhallendecke
    bx(x0, xw1, yl - 0.3, yl, zf - 4.0, zt + 0.3, "MI_WhitePaint")
    bx(x0, xw1, yr, yr + 0.3, zf - 4.0, zt + 0.3, "MI_WhitePaint")
    bx(x0, xw1, yl - 0.3, yr + 0.3, zt, zt + 0.3, "MI_WhitePaint")
    bx(x0 - 0.3, x0, yl - 0.3, yr + 0.3, u0 * SA + HALL_H - 0.4, zt + 0.3, "MI_WhitePaint")
    # Sockelstreifen grau, Deckenunterzüge
    bx(x0, xw1, yr - 0.01, yr, zf, zf + 1.2, "MI_PanelDark")
    bx(x0, xw1, yl, yl + 0.01, zf, zf + 1.2, "MI_PanelDark")
    for xu in (x0 + 4.0, x0 + 9.0):
        bx(xu - 0.2, xu + 0.2, yl, yr, zt - 0.6, zt, "MI_WhitePaint")
    # Portalwand (senkrecht zum Gleis) mit Tunnelöffnung
    n = 64
    plate_with_hole(b, u1, rect_perimeter(yl - 0.3, yr + 0.3, -4.5, 8.2, n), circle(n), "MI_WhitePaint", Vector((-1, 0, 0)))
    # Stahlstützen und Längsträger unter dem aufgeständerten Gleis
    u = ug + 0.8
    while u < u1 - 0.5:
        for yy in (-0.62, 0.62):
            top = gx.shear_point(u, yy, -0.42)
            bx(top.x - 0.09, top.x + 0.09, yy - 0.09, yy + 0.09, zf, top.z, "MI_Bogie")
        u += 2.0
    for yy in (-0.62, 0.62):
        b.track_box(ug, u1 + 0.5, yy - 0.12, yy + 0.12, -0.75, -0.40, "MI_Bogie")
    # Stützen unter der Wartungstreppe (Treppenmodule SM_StairRun haben nur kurze Beine)
    us = u0 + 4.0
    while us < u1 - 0.3:
        for yw in (1.45, 2.3):
            top = T(us, yw, 0.12)
            if top.z > zf + 0.3:
                b.box((top.x, yw, (zf + top.z) / 2), (0.07, 0.07, top.z - zf), "MI_GalvSteel")
                b.box((top.x, yw, zf + 0.01), (0.2, 0.2, 0.02), "MI_GalvSteel")
        us += 2.5
    # Geländer: Gegenseite durchgehend am Gleis, Bahnsteigseite am Graben bis die Wartungstreppe auftaucht
    def rail_line(xa, xb, y):
        for zr in (zf + 1.05, zf + 0.55):
            b.cylinder((xa, y, zr), (xb, y, zr), 0.022, "MI_GalvSteel", segs=8, caps=False)
        xp = xa
        while xp <= xb + 1e-3:
            b.cylinder((xp, y, zf), (xp, y, zf + 1.07), 0.024, "MI_GalvSteel", segs=8)
            xp += 1.5
        b.box(((xa + xb) / 2, y, zf + 0.06), (xb - xa, 0.02, 0.12), "MI_YellowMark")   # Bordbrett
    # Quer-Zaun Bahnsteig -> Maschinenhalle (kein Zutritt für Fahrgäste), Toröffnung Y 6,3..7,3 (Tor setzt Unreal)
    def cross_rail(ya, yb):
        for zr in (zf + 1.05, zf + 0.55):
            b.cylinder((x0 + 0.08, ya, zr), (x0 + 0.08, yb, zr), 0.022, "MI_GalvSteel", segs=8, caps=False)
        yy = ya
        while yy <= yb + 1e-3:
            b.cylinder((x0 + 0.08, yy, zf), (x0 + 0.08, yy, zf + 1.07), 0.024, "MI_GalvSteel", segs=8)
            yy += 1.2
        b.box((x0 + 0.08, (ya + yb) / 2, zf + 0.06), (0.02, yb - ya, 0.12), "MI_YellowMark")
    cross_rail(1.45, 6.28)
    cross_rail(7.32, yr - 0.05)
    cross_rail(yl + 0.05, -1.45)
    rail_line(x0 + 0.05, x1 - 1.2, -1.55)
    rail_line(x0 + 0.05, (zf - 0.35) / SA * CA, 1.55)
    # Ausstattung an der Bahnsteigseite (Fotos): Stahlschränke, Elektrokästen, Steigleiter, Rolltor
    cx = x0 + 2.2
    for k in range(4):
        bx(cx + k * 0.9, cx + k * 0.9 + 0.88, yr - 0.55, yr - 0.02, zf, zf + 1.95, "MI_GatePedestal")
        bx(cx + k * 0.9 + 0.43, cx + k * 0.9 + 0.45, yr - 0.56, yr - 0.55, zf + 0.05, zf + 1.9, "MI_FrameBlack")
        bx(cx + k * 0.9 + 0.38, cx + k * 0.9 + 0.40, yr - 0.58, yr - 0.55, zf + 1.0, zf + 1.12, "MI_FrameBlack")
    for k, (ex, ez, w, h) in enumerate(((x0 + 2.5, zf + 2.6, 0.5, 0.6), (x0 + 3.2, zf + 2.6, 0.5, 0.6),
                                        (x0 + 4.2, zf + 2.5, 0.6, 0.8), (x0 + 7.4, zf + 1.6, 0.8, 1.0))):
        bx(ex, ex + w, yr - 0.22, yr - 0.01, ez, ez + h, "MI_LegendWhite")
        b.cylinder((ex + w / 2, yr - 0.12, ez), (ex + w / 2, yr - 0.12, ez - 0.5), 0.02, "MI_Cable", segs=6)
    # Brückenkran (Wartung der Fahrzeuge, Getriebe): Kranbahnträger auf Konsolen an beiden Längswänden, Kranbrücke
    # mit Kopfträgern, Laufkatze und Hakenflasche; Steigleiter mit Rückenschutz zur Ausstiegsbühne an der Kranbahn
    zr = zt - 1.7                                                      # Schienenoberkante Kranbahn
    kx0, kx1 = x0 + 0.4, x1 - 1.2
    for yw, sgn in ((yl, 1.0), (yr, -1.0)):
        yb = yw + sgn * 0.45                                           # Trägerachse 45 cm vor der Wand
        bx(kx0, kx1, yb - 0.15, yb + 0.15, zr - 0.06, zr - 0.04, "MI_Bogie")            # Obergurt
        bx(kx0, kx1, yb - 0.015, yb + 0.015, zr - 0.56, zr - 0.06, "MI_Bogie")          # Steg
        bx(kx0, kx1, yb - 0.15, yb + 0.15, zr - 0.58, zr - 0.56, "MI_Bogie")            # Untergurt
        bx(kx0, kx1, yb - 0.03, yb + 0.03, zr - 0.04, zr, "MI_GalvSteel")               # Kranschiene
        xk = kx0 + 0.3
        while xk < kx1:                                                # Konsolen alle 3 m
            ya, yz = sorted((yw, yb + sgn * 0.15))
            bx(xk - 0.1, xk + 0.1, ya, yz, zr - 0.62, zr - 0.56, "MI_Bogie")
            bx(xk - 0.1, xk + 0.1, ya if sgn > 0 else yz - 0.12, ya + 0.12 if sgn > 0 else yz, zr - 1.3, zr - 0.56, "MI_Bogie")
            xk += 3.0
    kx = x0 + 8.2                                                      # Parkstellung der Kranbrücke
    ya, yz = yl + 0.3, yr - 0.3
    for dx in (-0.45, 0.45):                                           # zwei Kastenträger, gelb
        bx(kx + dx - 0.18, kx + dx + 0.18, ya + 0.4, yz - 0.4, zr + 0.25, zr + 0.95, "MI_YellowMark")
    for yy in (ya, yz):                                                # Kopfträger mit Laufrädern
        bx(kx - 1.3, kx + 1.3, yy - 0.2 if yy > 0 else yy, yy if yy > 0 else yy + 0.2, zr + 0.05, zr + 0.6, "MI_YellowMark")
        for dx in (-1.0, 1.0):
            b.cylinder((kx + dx, yy - 0.12 if yy > 0 else yy + 0.12, zr + 0.17), (kx + dx, yy if yy > 0 else yy, zr + 0.17),
                       0.16, "MI_PanelDark", segs=16)
        bx(kx - 1.35, kx - 1.25, yy - 0.25 if yy > 0 else yy, yy if yy > 0 else yy + 0.25, zr + 0.05, zr + 0.45, "MI_RedPaint")  # Puffer
    ky = yr - 3.2                                                      # Laufkatze über dem Bahnsteigboden (nicht über dem Gleis)
    bx(kx - 0.75, kx + 0.75, ky - 0.6, ky + 0.6, zr + 0.95, zr + 1.35, "MI_YellowMark")
    b.cylinder((kx, ky - 0.45, zr + 0.6), (kx, ky + 0.45, zr + 0.6), 0.28, "MI_PanelDark", segs=20)   # Seiltrommel
    bx(kx + 0.4, kx + 0.75, ky - 0.3, ky + 0.3, zr + 0.35, zr + 0.85, "MI_PanelDark")                   # Hubmotor
    zh = zf + 3.4                                                      # Hakenflasche in Ruhestellung
    for dy in (-0.12, 0.12):
        b.cylinder((kx, ky + dy, zr + 0.35), (kx, ky + dy, zh + 0.35), 0.008, "MI_Cable", segs=6, caps=False)
    bx(kx - 0.16, kx + 0.16, ky - 0.2, ky + 0.2, zh + 0.05, zh + 0.4, "MI_YellowMark")
    b.cylinder((kx, ky, zh + 0.05), (kx, ky, zh - 0.15), 0.035, "MI_GalvSteel", segs=8)
    b.cylinder((kx - 0.1, ky, zh - 0.2), (kx + 0.1, ky, zh - 0.2), 0.09, "MI_RedPaint", segs=12)     # Haken (vereinfacht)
    # Steigleiter an der Wand Bahnsteigseite bis zur Ausstiegsbühne neben dem Kranbahnträger
    lx = x0 + 6.3
    zp = zr - 0.6                                                      # Bühne auf Höhe Trägerunterkante
    for yy in (yr - 0.10, yr - 0.55):
        b.cylinder((lx, yy, zf), (lx, yy, zp + 1.1), 0.02, "MI_GalvSteel", segs=8)
    z = zf + 0.3
    while z < zp:
        b.cylinder((lx, yr - 0.10, z), (lx, yr - 0.55, z), 0.012, "MI_GalvSteel", segs=6)
        z += 0.3
    z = zf + 2.5                                                       # Rückenschutz ab 2,5 m
    while z < zp + 1.0:
        b.cylinder((lx - 0.36, yr - 0.08, z), (lx - 0.36, yr - 0.62, z), 0.01, "MI_GalvSteel", segs=6, caps=False)
        b.cylinder((lx - 0.36, yr - 0.62, z), (lx + 0.0, yr - 0.62, z), 0.01, "MI_GalvSteel", segs=6, caps=False)
        b.cylinder((lx - 0.36, yr - 0.08, z), (lx + 0.0, yr - 0.08, z), 0.01, "MI_GalvSteel", segs=6, caps=False)
        z += 0.8
    for yy in (yr - 0.08, yr - 0.62):
        b.cylinder((lx - 0.36, yy, zf + 2.5), (lx - 0.36, yy, zp + 1.0), 0.01, "MI_GalvSteel", segs=6, caps=False)
    bx(lx + 0.05, lx + 1.6, yr - 1.0, yr - 0.02, zp - 0.05, zp, "MI_Grating")                         # Bühne
    for y1, y2 in ((yr - 1.0, yr - 1.0),):
        b.cylinder((lx + 0.05, y1, zp + 1.05), (lx + 1.6, y2, zp + 1.05), 0.022, "MI_GalvSteel", segs=8, caps=False)
        b.cylinder((lx + 0.05, y1, zp + 0.55), (lx + 1.6, y2, zp + 0.55), 0.018, "MI_GalvSteel", segs=8, caps=False)
    for xp in (lx + 0.05, lx + 0.8, lx + 1.6):
        b.cylinder((xp, yr - 1.0, zp), (xp, yr - 1.0, zp + 1.07), 0.022, "MI_GalvSteel", segs=8)
    bx(lx + 1.55, lx + 1.6, yr - 1.0, yr - 0.02, zp - 1.0, zp, "MI_GalvSteel")                        # Stütze an der Wand
    rx0, rx1 = x0 + 9.0, x0 + 12.2                                     # Rolltor (geschlossen) mit Führungsschienen
    bx(rx0, rx1, yr - 0.06, yr - 0.01, zf, zf + 3.6, "MI_Corrugated")
    bx(rx0 - 0.12, rx0, yr - 0.14, yr - 0.01, zf, zf + 3.7, "MI_GalvSteel")
    bx(rx1, rx1 + 0.12, yr - 0.14, yr - 0.01, zf, zf + 3.7, "MI_GalvSteel")
    bx(rx0 - 0.15, rx1 + 0.15, yr - 0.55, yr - 0.01, zf + 3.7, zf + 4.2, "MI_GalvSteel")   # Wickelkasten
    bx(rx0, rx1, yr - 0.08, yr - 0.06, zf, zf + 0.06, "MI_Rubber")
    # Kabeltrasse unter der Decke entlang der Gegenseite, Lüftungsrohr
    bx(x0, xw1 - 1.0, yl + 0.1, yl + 0.5, zt - 1.4, zt - 1.36, "MI_GalvSteel")
    b.cylinder((x0, yl + 1.3, zt - 0.9), (xw1 - 1.0, yl + 1.3, zt - 0.9), 0.3, "MI_GalvSteel", segs=24)
    # Werkstatt (2026-11-30): Werkbank mit Lochwand, Regal mit Ersatz-Seilrollen, Gabelstapler (linke Hallenseite),
    # Palette mit Kiste unter dem Kranhaken, gelbe Gehweg- und Gefahrenmarkierungen (Weg zum Leitstand bleibt frei)
    wy = yl + 0.4
    bx(x0 + 3.0, x0 + 5.6, wy - 0.35, wy + 0.35, zf + 0.85, zf + 0.9, "MI_Wood")                 # Werkbankplatte
    for xx in (x0 + 3.1, x0 + 5.5):
        bx(xx - 0.04, xx + 0.04, wy - 0.3, wy + 0.3, zf, zf + 0.85, "MI_SignBlue")
    bx(x0 + 3.05, x0 + 5.55, wy - 0.3, wy + 0.3, zf + 0.15, zf + 0.18, "MI_SignBlue")        # Ablage
    bx(x0 + 3.0, x0 + 5.6, yl + 0.01, yl + 0.03, zf + 1.0, zf + 2.2, "MI_GatePedestal")      # Lochwand
    for k in range(9):                                                                       # Werkzeuge
        xx = x0 + 3.2 + k * 0.26
        bx(xx - 0.02, xx + 0.02, yl + 0.03, yl + 0.06, zf + 1.35 + (k % 3) * 0.25, zf + 1.6 + (k % 3) * 0.25,
           ("MI_RedPaint", "MI_KnobBlack", "MI_GalvSteel")[k % 3])
    bx(x0 + 4.6, x0 + 4.95, wy - 0.12, wy + 0.12, zf + 0.9, zf + 1.05, "MI_RedPaint")         # Werkzeugkasten
    b.cylinder((x0 + 3.5, wy, zf + 0.9), (x0 + 3.5, wy, zf + 1.05), 0.08, "MI_SignBlue", segs=12)  # Schraubstock
    rx_ = x0 + 6.8                                                                           # Regal Seilrollen
    for xx in (rx_, rx_ + 2.4):
        for yy in (yl + 0.1, yl + 0.8):
            bx(xx - 0.03, xx + 0.03, yy - 0.03, yy + 0.03, zf, zf + 2.2, "MI_YellowMark")
    for zz in (0.15, 0.95, 1.75):
        bx(rx_, rx_ + 2.4, yl + 0.07, yl + 0.83, zf + zz, zf + zz + 0.05, "MI_GalvSteel")
        for k in range(4):
            cx_ = rx_ + 0.35 + k * 0.57
            b.cylinder((cx_, yl + 0.45 - 0.05, zf + zz + 0.05 + 0.26), (cx_, yl + 0.45 + 0.05, zf + zz + 0.05 + 0.26), 0.26,
                       "MI_GalvSteel", segs=20)
            b.cylinder((cx_, yl + 0.45 - 0.06, zf + zz + 0.05 + 0.26), (cx_, yl + 0.45 + 0.06, zf + zz + 0.05 + 0.26), 0.07,
                       "MI_RustySteel", segs=12)
    for xx in (x0 + 10.0, x0 + 11.15):                                                       # Schaltkästen (Fab)
        prop_spot(0, "fusebox", xx, yl + 0.27, zf, 0.0)
    prop_spot(0, "pallet_tarp", x0 + 14.2, yl + 0.9, zf, 90.0)                               # Palette mit Plane (Fab)
    fx_, fy_ = x0 + 11.5, -3.3                                                               # Gabelstapler
    bx(fx_ - 0.8, fx_ + 0.8, fy_ - 0.55, fy_ + 0.55, zf + 0.25, zf + 1.1, "MI_YellowMark")
    bx(fx_ - 0.75, fx_ + 0.2, fy_ - 0.5, fy_ + 0.5, zf + 1.1, zf + 1.2, "MI_KnobBlack")        # Sitzbereich
    for xx in (fx_ - 0.7, fx_ + 0.2):                                                        # Schutzdach
        for yy in (fy_ - 0.48, fy_ + 0.48):
            bx(xx - 0.03, xx + 0.03, yy - 0.03, yy + 0.03, zf + 1.1, zf + 2.1, "MI_KnobBlack")
    bx(fx_ - 0.75, fx_ + 0.25, fy_ - 0.52, fy_ + 0.52, zf + 2.1, zf + 2.15, "MI_KnobBlack")
    bx(fx_ + 0.85, fx_ + 0.95, fy_ - 0.4, fy_ + 0.4, zf + 0.1, zf + 2.4, "MI_KnobBlack")       # Hubmast
    for yy in (fy_ - 0.25, fy_ + 0.25):
        bx(fx_ + 0.95, fx_ + 2.1, yy - 0.05, yy + 0.05, zf + 0.05, zf + 0.1, "MI_KnobBlack")  # Gabelzinken
    for xx in (fx_ - 0.55, fx_ + 0.55):
        for yy in (fy_ - 0.56, fy_ + 0.56):
            b.cylinder((xx, yy - 0.1 if yy < fy_ else yy, zf + 0.25), (xx, yy if yy < fy_ else yy + 0.1, zf + 0.25), 0.25,
                       "MI_KnobBlack", segs=16)
    px_, py_ = kx, ky                                                                        # Palette + Kiste
    bx(px_ - 0.6, px_ + 0.6, py_ - 0.4, py_ + 0.4, zf, zf + 0.14, "MI_Wood")
    bx(px_ - 0.5, px_ + 0.5, py_ - 0.35, py_ + 0.35, zf + 0.14, zf + 0.9, "MI_Wood")
    # Bodenmarkierungen: Gehweg zum Leitstand (zwei Linien), gelb-schwarz schraffierte Zone unter dem Kran
    for yy in (6.15, 8.05):
        bx(x0 + 0.3, x0 + 12.5, yy - 0.05, yy + 0.05, zf, zf + 0.003, "MI_YellowMark")
    k = 0
    xx = px_ - 1.5
    while xx < px_ + 1.5:
        bx(xx, xx + 0.15, py_ - 1.2, py_ - 1.1, zf, zf + 0.003, "MI_YellowMark" if k % 2 == 0 else "MI_KnobBlack")
        bx(xx, xx + 0.15, py_ + 1.0, py_ + 1.1, zf, zf + 0.003, "MI_YellowMark" if k % 2 == 0 else "MI_KnobBlack")
        xx += 0.15
        k += 1
    build_leitstand(b, x0, zf)
    return b.finish()


# Leitstand Talstation (Betriebsleitstelle für unbemannten Betrieb): Raum in der Maschinenhalle mit Glasfront zum
# Gleis, Monitorwand (Videoüberwachung, Bilder setzt Unreal), Pult SM_CabConsole (Unreal), Schaltschränke.
# Werte gelten auch in GERailwayActor.cpp (LeitstandX0/X1/Y0/Y1/Floor).
LS_X0, LS_X1 = 12.6, 18.4            # ab Hallenanfang x0 (Hallenboden), waagrecht
LS_Y0, LS_Y1 = 3.2, HALL_R           # Glasfront zum Gleis .. Hallenwand Bahnsteigseite
LS_FLOOR = 0.12                      # Doppelboden über dem Hallenboden
LS_H = 3.0                           # lichte Höhe ab Hallenboden
LS_DOOR = (6.9, 7.9)                 # Tür in der talseitigen Wand


def build_leitstand(b, hx0, zf):
    xa, xb = hx0 + LS_X0, hx0 + LS_X1
    ya, yb = LS_Y0, LS_Y1
    zr = zf + LS_FLOOR
    zc = zf + LS_H
    wt = 0.12

    def bx(x0_, x1_, y0_, y1_, z0_, z1_, mat):
        b.box(((x0_ + x1_) / 2, (y0_ + y1_) / 2, (z0_ + z1_) / 2), (x1_ - x0_, y1_ - y0_, z1_ - z0_), mat)

    # Doppelboden mit Kante, Decke mit LED-Feldern
    bx(xa, xb, ya, yb - 0.005, zf + 0.002, zr, "MI_InteriorFloor")
    bx(xa - wt, xb + wt, ya - 0.1, yb - 0.005, zc, zc + 0.15, "MI_WhitePaint")
    for xl in (xa + 1.6, xb - 1.8):
        bx(xl - 0.6, xl + 0.6, 5.1, 6.3, zc - 0.012, zc - 0.002, "MI_LedPanel")
    # Talseitige Wand mit Tür (Öffnung 1,0 x 2,1 m), Zarge schwarz, Türblatt offen nach innen an der Wand
    d0, d1 = LS_DOOR
    hd = zr + 2.1
    bx(xa - wt, xa, ya - 0.1, d0, zf, zc, "MI_WhitePaint")
    bx(xa - wt, xa, d1, yb - 0.005, zf, zc, "MI_WhitePaint")
    bx(xa - wt, xa, d0, d1, hd, zc, "MI_WhitePaint")
    for (y0_, y1_) in ((d0, d0 + 0.05), (d1 - 0.05, d1)):
        bx(xa - wt - 0.015, xa + 0.015, y0_, y1_, zr, hd, "MI_FrameBlack")
    bx(xa - wt - 0.015, xa + 0.015, d0, d1, hd - 0.05, hd, "MI_FrameBlack")
    bx(xa - wt, xa, d0 + 0.05, d1 - 0.05, zf, zr, "MI_FrameBlack")               # Schwelle
    lx0 = xa + 0.03
    bx(lx0, lx0 + 0.9, d1 - 0.095, d1 - 0.055, zr + 0.01, hd - 0.06, "MI_GatePedestal")
    b.cylinder((lx0 + 0.8, d1 - 0.095, zr + 1.05), (lx0 + 0.8, d1 - 0.15, zr + 1.05), 0.012, "MI_Stainless", segs=10)
    b.cylinder((lx0 + 0.8, d1 - 0.15, zr + 1.05), (lx0 + 0.67, d1 - 0.15, zr + 1.05), 0.011, "MI_Stainless", segs=10)
    # Bergseitige Wand (Monitorwand)
    bx(xb, xb + wt, ya - 0.1, yb - 0.005, zf, zc, "MI_WhitePaint")
    # Glasfront zum Gleis: Brüstung, Scheiben, Pfosten, Sturz
    bx(xa, xb, ya - 0.1, ya, zf, zr + 0.9, "MI_PanelDark")
    bx(xa, xb, ya - 0.12, ya + 0.02, zr + 0.9, zr + 0.93, "MI_BrushedAlu")
    bx(xa, xb, ya - 0.062, ya - 0.048, zr + 0.93, zc - 0.12, "MI_TrainGlass")
    n = 4
    for k in range(n + 1):
        xp = xa + (xb - xa) * k / n
        bx(xp - 0.035, xp + 0.035, ya - 0.09, ya - 0.02, zr + 0.93, zc - 0.12, "MI_FrameBlack")
    bx(xa, xb, ya - 0.1, ya, zc - 0.12, zc, "MI_PanelDark")
    # Monitorwand: Trägerplatte und 2 x 3 Rahmen (Bildflächen 0,80 x 0,45 m setzt Unreal 5 mm davor)
    xm = xb - 0.01
    bx(xm - 0.04, xm, 4.35, 7.45, zr + 1.2, zr + 2.45, "MI_PanelDark")
    for zc_ in (zr + 1.5, zr + 2.06):
        for yc in (5.02, 5.9, 6.78):
            bx(xm - 0.085, xm - 0.04, yc - 0.42, yc + 0.42, zc_ - 0.245, zc_ + 0.245, "MI_FrameBlack")
    # Schaltschränke (19"-Racks) an der Hallenwand, Leuchtmelder auf den Fronten
    for k in range(3):
        rx = xa + 1.25 + k * 0.62
        bx(rx, rx + 0.6, yb - 0.66, yb - 0.06, zr, zr + 2.0, "MI_GatePedestal")
        bx(rx + 0.03, rx + 0.57, yb - 0.665, yb - 0.66, zr + 0.08, zr + 1.95, "MI_FrameBlack")
        for j in range(4):
            bx(rx + 0.08 + j * 0.05, rx + 0.11 + j * 0.05, yb - 0.672, yb - 0.665, zr + 1.7, zr + 1.73,
               "MI_LedGreen" if (j + k) % 3 else "MI_LedWarm")
    # Seitentisch an der Glasfront (Funk, Telefon), Papierkorb
    tz = zr + 0.74
    bx(xa + 0.3, xa + 2.5, ya + 0.05, ya + 0.8, tz - 0.03, tz, "MI_DeskSpeckle")
    for (lx, ly) in ((xa + 0.35, ya + 0.1), (xa + 2.45, ya + 0.1), (xa + 0.35, ya + 0.75), (xa + 2.45, ya + 0.75)):
        b.cylinder((lx, ly, zr), (lx, ly, tz - 0.03), 0.02, "MI_Stainless", segs=10)
    bx(xa + 0.6, xa + 0.9, ya + 0.3, ya + 0.55, tz, tz + 0.08, "MI_KnobBlack")          # Funkgerät
    bx(xa + 0.62, xa + 0.72, ya + 0.32, ya + 0.36, tz + 0.08, tz + 0.081, "MI_Screen")
    bx(xa + 1.3, xa + 1.5, ya + 0.35, ya + 0.6, tz, tz + 0.06, "MI_PanelDark")         # Telefon
    b.cylinder((xa + 2.7, ya + 0.3, zr), (xa + 2.7, ya + 0.3, zr + 0.35), 0.14, "MI_KnobBlack", segs=20)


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
    _ = end                              # Stirnwand mit Tür/Seildurchführung: build_machine_room_berg()
    _ = centre
    start = rows[0]
    inner = [T(u0, *p) for p in circle(segs)]
    for j in range(segs):
        jn = (j + 1) % segs
        quad = [start[j], inner[j], inner[jn], start[jn]]
        normal = (quad[1] - quad[0]).cross(quad[2] - quad[0])
        if normal.dot(Vector((1, 0, 0))) < 0:
            quad.reverse()
        b.face(quad, "MI_RockWhitewash")       # wie die Kaverne (sonst brauner Ring)
    # Betonierter Portalkragen um den Tunnelmund (statt nackter Röhrenkante im Fels): 0,3 m vorstehend
    ui, ring_w = u0 + 0.30, 1.20
    cin, cout = circle(segs), circle(segs, ring_w)
    plate_with_hole(b, ui, cout, cin, "MI_Concrete", Vector((1, 0, 0)))
    for j in range(segs):
        jn = (j + 1) % segs
        for pts, inward in ((cout, False), (cin, True)):
            quad = [T(u0 - 0.02, *pts[j]), T(ui, *pts[j]), T(ui, *pts[jn]), T(u0 - 0.02, *pts[jn])]
            normal = (quad[1] - quad[0]).cross(quad[2] - quad[0])
            mid = (quad[0] + quad[2]) / 2
            out = (mid - T((u0 - 0.02 + ui) / 2, *BORED_C)).normalized()
            if (normal.dot(out) < 0) != inward:
                quad.reverse()
            b.face(quad, "MI_Concrete")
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
    b.box((xc, (y0 + y1) / 2, zf - 0.15), (EXIT_W + 0.6, y1 - y0, 0.3), "MI_AntiSkid")
    quads = []
    # Holzlambris bis 1,1 m, Leuchtplakate darüber (abwechselnd links/rechts), Fußabstreifer-Gitter vor der Glastür
    for s_ in (-1, 1):
        b.box((xc + s_ * (w2 - 0.002), (y0 + y1) / 2, zf + 0.55), (0.004, y1 - y0 - 0.6, 1.1), "MI_LarchWood")
    for k, (yp, s_, name) in enumerate(((y0 + 5.0, -1, "poster_ski"), (y0 + 9.5, 1, "poster_wildspitz"),
                                         (y0 + 14.0, -1, "poster_sessel"), (y0 + 18.5, 1, "poster_terrasse"))):
        xw = xc + s_ * (w2 - 0.035)
        b.box((xw, yp, zf + 1.78), (0.07, 2.1, 1.35), "MI_FrameBlack")
        # Blick zur Gangmitte (-s_ in x): rechts = Blickrichtung x z
        quads.append(((xc + s_ * (w2 - 0.0705), yp, zf + 1.78), (0, -s_, 0), (0, 0, 1), 1.96, 1.225, name))
    b.box((xc, y1 - 1.3, zf + 0.005), (EXIT_W - 0.2, 2.2, 0.01), "MI_Rubber")
    # Boden im Türdurchgang der Fassade (bis zur Terrasse, bündig daneben statt übereinander)
    b.box((xc, y1 + 0.2, zf - 0.15), (EXIT_W + 0.6, 0.4, 0.3), "MI_ConcreteSteps")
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
    # Glastür-Anlage am Ende: Rahmen; die beiden Schiebeflügel (SM_ExitDoorLeaf) bewegt Unreal (öffnen automatisch)
    b.box((xc, y1 - 0.05, zf + EXIT_H - 0.1), (EXIT_W, 0.15, 0.2), "MI_FrameBlack")
    for s_ in (-1, 1):
        b.box((xc + s_ * (w2 - 0.05), y1 - 0.05, zf + EXIT_H / 2), (0.1, 0.15, EXIT_H), "MI_FrameBlack")
    b.box((xc, y1 - 0.05, zf - 0.01), (EXIT_W, 0.15, 0.02), "MI_GalvSteel")           # Bodenschiene
    # Fassade des Ausgangsbauwerks (Sichtbeton) mit Vordach, Terrasse mit Geländer
    fx0, fx1 = xc - 9.0, xc + 9.0
    for xa, xb in ((fx0, xc - w2 - 0.3), (xc + w2 + 0.3, fx1)):
        b.box(((xa + xb) / 2, y1 + 0.2, zf + 2.5), (xb - xa, 0.4, 7.0), "MI_Concrete")
    b.box((xc, y1 + 0.2, zf + EXIT_H + 2.2), (2 * w2 + 0.6, 0.4, 4.4), "MI_Concrete")
    b.box((xc, y1 + 1.6, zf + EXIT_H + 0.45), (EXIT_W + 3.0, 2.8, 0.18), "MI_FrameBlack")     # Vordach
    b.box((xc, y1 + 1.6, zf + EXIT_H + 0.34), (EXIT_W + 2.6, 2.4, 0.03), "MI_LedWhite")
    b.box((xc, y1 + 0.45, zf + EXIT_H + 1.0), (3.2, 0.06, 0.5), "MI_PanelDark")               # Schild
    quads.append(((xc, y1 + 0.4805, zf + EXIT_H + 1.0), (-1, 0, 0), (0, 0, 1), 3.0, 0.375, "sign_name_berg"))
    # Lärchenschalung auf den Fassadenflügeln (senkrechte Bretter über Türhöhe)
    for xa, xb in ((fx0, xc - w2 - 0.3), (xc + w2 + 0.3, fx1)):
        xx = xa
        while xx < xb - 0.1:
            b.box((xx + 0.065, y1 + 0.415, zf + 4.4), (0.13, 0.03, 3.2), "MI_LarchWood")
            xx += 0.15
    ty0, ty1 = y1 + 0.4, y1 + 14.0
    b.box((xc, (ty0 + ty1) / 2, zf - 0.25), (18.0, ty1 - ty0, 0.5), "MI_ConcreteSteps")       # Terrasse
    b.box((xc, (ty0 + ty1) / 2, zf - 2.5), (17.6, ty1 - ty0 - 0.4, 4.0), "MI_Concrete")       # Unterbau
    def railing(p0, p1):
        p0, p1 = Vector(p0), Vector(p1)
        for zr in (1.05, 0.55):
            b.cylinder(p0 + Vector((0, 0, zr)), p1 + Vector((0, 0, zr)), 0.025, "MI_GalvSteel", segs=10, caps=False)
        n = max(1, int((p1 - p0).length / 1.5))
        for k in range(n + 1):
            q = p0 + (p1 - p0) * (k / n)
            b.cylinder(q, q + Vector((0, 0, 1.07)), 0.025, "MI_GalvSteel", segs=10)
    # Terrasse offen zum Skigebiet: das Gelände ist ringsum auf Terrassenhöhe eingeebnet (build_terrain.py), man tritt
    # direkt in den Schnee (vorher Geländer rundum -> Spieler kam nicht hinaus). Nur ein kurzes Windschutz-Geländer
    # an der Fassade, damit niemand seitlich hinter die Böschung läuft.
    railing((xc - 8.9, ty0 + 0.5, zf), (xc - 8.9, ty0 + 3.5, zf))
    railing((xc + 8.9, ty0 + 0.5, zf), (xc + 8.9, ty0 + 3.5, zf))
    # Skiständer an beiden Seiten mit abgestellten Skiern (Paare in verschiedenen Farben)
    import random as _rnd
    rnd = _rnd.Random(2840)
    ski_mats = ("MI_RedPaint", "MI_YellowMark", "MI_WhitePaint", "MI_PanelDark", "MI_TrainGrey")
    for sx in (-1.0, 1.0):
        rx0 = xc + sx * 7.0 - 1.6                                        # an der Fassade, neben den Wartenden vorbei
        ry = ty0 + 1.1
        for zr in (0.35, 0.95):                                          # zwei Querrohre
            b.cylinder((rx0, ry, zf + zr), (rx0 + 3.2, ry, zf + zr), 0.03, "MI_GalvSteel", segs=8, caps=False)
        for xp in (rx0, rx0 + 3.2):
            b.cylinder((xp, ry - 0.25, zf), (xp, ry, zf + 1.0), 0.035, "MI_GalvSteel", segs=8)
            b.cylinder((xp, ry + 0.25, zf), (xp, ry, zf + 1.0), 0.035, "MI_GalvSteel", segs=8)
        k = 0
        xs = rx0 + 0.2
        while xs < rx0 + 3.0:
            if rnd.random() < 0.75:
                mat = ski_mats[k % len(ski_mats)]
                lean = 0.28 + rnd.uniform(-0.05, 0.05)
                for d in (-0.045, 0.045):                                # ein Paar: flache Bretter 7,5 x 2 cm
                    p0 = Vector((xs + d, ry + lean, zf + 0.01))
                    p1 = Vector((xs + d, ry - 0.06, zf + 1.65))
                    ax = (p1 - p0).normalized()
                    ex = Vector((1.0, 0.0, 0.0))
                    ey = ax.cross(ex)
                    rot = Matrix((ex, ey, ax)).transposed()
                    b.box((p0 + p1) / 2, (0.075, 0.02, (p1 - p0).length), mat, rot)
                    b.box(p1 - ax * 0.02 + ey * 0.02, (0.07, 0.03, 0.06), mat, rot)   # aufgebogene Schaufel
                    b.box(p0 + ax * 0.55 + ey * 0.04, (0.08, 0.06, 0.2), "MI_PanelDark", rot)   # Bindung
                k += 1
            xs += 0.22
    # Liegestühle (Holz) auf der Terrasse, rechte vordere Ecke, Blick ins Tal
    for k in range(4):
        cx_, cy_ = xc + 3.0 + k * 1.3, ty1 - 2.6
        for dx in (-0.28, 0.28):
            b.box((cx_ + dx, cy_, zf + 0.2), (0.04, 1.5, 0.04), "MI_Wood")
            b.box((cx_ + dx, cy_ - 0.65, zf + 0.1), (0.04, 0.04, 0.2), "MI_Wood")
            b.box((cx_ + dx, cy_ + 0.65, zf + 0.1), (0.04, 0.04, 0.2), "MI_Wood")
        b.box((cx_, cy_ + 0.2, zf + 0.24), (0.6, 0.9, 0.03), "MI_RedPaint")              # Liegefläche (Stoff)
        rot = Matrix.Rotation(math.radians(-50), 3, "X")
        b.box((cx_, cy_ - 0.55, zf + 0.5), (0.6, 0.03, 0.75), "MI_RedPaint", rot)        # Rückenteil
    # Fahnenmasten an der Terrassenkante
    for k, fxm in enumerate((xc - 8.6, xc - 7.0, xc - 5.4)):
        b.cylinder((fxm, ty1 - 0.4, zf), (fxm, ty1 - 0.4, zf + 7.0), 0.045, "MI_Stainless", segs=12)
        flag(b, Vector((fxm, ty1 - 0.4, zf + 7.0)), Vector((1, 0, 0)), "AT" if k != 1 else "TIROL")
    # Wegweiser zu den Liften (gelbe Tafeln, in Richtung der Talstationen laut OpenStreetMap, build_skiarea.py)
    px_, py_ = xc - 3.2, ty1 - 1.6
    b.cylinder((px_, py_, zf), (px_, py_, zf + 3.3), 0.05, "MI_GalvSteel", segs=12)
    targets = (("way_wildspitz", 112.2, -59.5, 0), ("way_gletschersee", 100.9, 46.7, 180),
               ("way_brunnenkogel", 80.8, -52.8, 0), ("way_mittagskogel", 31.8, -80.0, 180),
               ("way_talabfahrt", -600.0, 30.0, 180))
    for k, (name, tx, ty, arrow_deg) in enumerate(targets):
        d = Vector((tx - px_, ty - py_, 0.0)).normalized()
        zb_ = zf + 3.0 - k * 0.24
        c = Vector((px_, py_, zb_)) + d * 0.9
        n = Vector((-d.y, d.x, 0.0))                                   # Vorderseite links der Zeigerichtung
        rot = Matrix((d, n, Vector((0, 0, 1)))).transposed()
        b.box(c, (1.7, 0.03, 0.18), "MI_YellowMark", rot)
        r = d if arrow_deg == 0 else -d                                # Pfeil im Bild zeigt nach "rechts"
        # Vorderseite muss nach +n zeigen: Normale = r x oben; sonst Seite tauschen
        front = n if r.cross(Vector((0, 0, 1))).dot(n) > 0 else -n
        quads.append((c + front * 0.0155, r, (0, 0, 1), 1.6, 0.15, name))
    # Abstellplatz der Pistenrettung neben der Terrasse (auf dem Gelände)
    gx_, gy_ = xc + 13.5, ty0 + 7.0
    gz = ground_at(gx_, gy_)
    # Motorschlitten der Pistenrettung (Fab-Modell, setzt Unreal) statt der früheren Code-Pistenraupe
    prop_spot(1, "snowmobile", gx_ - 0.8, gy_, gz, 75.0, 0)
    gz2 = ground_at(gx_ + 1.0, gy_ + 1.2)
    prop_spot(1, "snowmobile", gx_ + 1.0, gy_ + 1.2, gz2, 95.0, 1)
    # Pistentafel neben der Tür (Skigebiet, Lifte)
    b.box((xc + 3.2, ty0 + 0.9, zf + 1.55), (2.4, 0.08, 1.5), "MI_LegendWhite")
    b.box((xc + 3.2, ty0 + 0.86, zf + 2.38), (2.4, 0.08, 0.16), "MI_RedPaint")
    for xp in (xc + 2.1, xc + 4.3):
        b.box((xp, ty0 + 0.95, zf + 0.6), (0.08, 0.08, 1.2), "MI_GalvSteel")
    # Infotafel und Sitzbank auf der Terrasse
    b.box((xc - 6.5, ty0 + 3.0, zf + 1.2), (1.6, 0.08, 1.0), "MI_PanelDark")
    for xp in (xc - 7.1, xc - 5.9):
        b.box((xp, ty0 + 3.0, zf + 0.35), (0.06, 0.06, 0.7), "MI_GalvSteel")
    prop_spot(1, "bench_outdoor", xc + 6.0, ty0 + 5.0, zf, 0.0)                        # Parkbank (Fab)
    sx_, sy_ = xc + 9.0, ty0 + 11.0                                                     # verschneites Schild (Fab-Scan)
    prop_spot(1, "sign_snow", sx_, sy_, ground_at(sx_, sy_) - 0.05, 200.0)
    obj = b.finish()
    attach_signs(obj, quads)
    return obj


# ---------------------------------------------------------------------------
# Tunnelausstattung (in Unreal entlang der Strecke verteilt)
# ---------------------------------------------------------------------------
TAL_ENTR_D = 26.0          # Tiefe Eingangsgebäude talwärts ab Stirnwand der Talhalle [m]
TAL_ENTR_Y = (-4.2, 14.0)  # Breite (Blender-Y)
TAL_SPLIT = 4.1            # Trennwand Ausgangsgang | Zugang (Blender-Y)
TAL_GATES_Y = (5.6, 6.4, 7.2, 8.0, 8.8)   # Spurmitten der Zutrittsschranken
TAL_GATE_X = 9.5           # Schrankenlinie ab Stirnwand talwärts


def tal_entrance_frame():
    """Bezugsgrößen Eingangsgebäude: Stirnwand-X (waagrecht), Fußbodenhöhe (= unterste Bahnsteigstufe)."""
    return TAL_U0 * CA, TAL_U0 * SA + STEP_ABOVE_RAIL


def build_tal_entrance():
    """Eingangsgebäude Talstation (waagrecht, Ursprung Haltepunkt Tal): Windfang mit Schiebetür zum Parkplatz,
    Kassenhalle mit Kasse (KASSA) und Warteschlange (Absperrbänder), Zutrittsschranken (Skidata/Axess-Bauart),
    Warteraum mit Bänken, Glasfront mit Schiebetür zum Bahnsteig; getrennter Ausgang auf der Gegenseite.
    Davor der Parkplatz. Schiebetüren und Schrankenflügel setzt/bewegt Unreal."""
    b = gx.Builder("SM_TalEntrance")
    x0, zb = tal_entrance_frame()
    xe = x0 - TAL_ENTR_D
    yl, yr = TAL_ENTR_Y
    zc = zb + 4.6
    xg = x0 - TAL_GATE_X

    def bx(xa, xb, ya, yb, za, zb_, mat):
        b.box(((xa + xb) / 2, (ya + yb) / 2, (za + zb_) / 2), (abs(xb - xa), abs(yb - ya), abs(zb_ - za)), mat)

    # Rohbau: Boden (Fliesen), Decke mit Holzlamellen, Außenwände
    bx(xe, x0 - 0.4, yl, yr, zb - 0.3, zb, "MI_HallTiles")
    quads = []
    bx(xe, x0 - 0.4, yl - 0.3, yr + 0.3, zc, zc + 0.35, "MI_Plaster")
    x = xe + 0.3
    while x < x0 - 0.6:
        bx(x, x + 0.08, yl, yr, zc - 0.25, zc, "MI_Wood")
        x += 0.25
    bx(xe, x0 - 0.4, yl - 0.3, yl, zb - 0.3, zc + 0.35, "MI_WhitePaint")
    bx(xe, x0 - 0.4, yr, yr + 0.3, zb - 0.3, zc + 0.35, "MI_WhitePaint")
    bx(x0 - 0.4, x0, 8.5, yr + 0.3, zb - 0.3, zc + 0.35, "MI_WhitePaint")      # Anschluss neben der Talhalle
    bx(xe, x0 - 0.4, yl, yl + 0.02, zb, zb + 1.2, "MI_Wood")                    # Holzsockel innen
    bx(xe, x0 - 0.4, yr - 0.02, yr, zb, zb + 1.2, "MI_Wood")
    fx = xe - 0.3
    # Grundriss (Blender-Y): Ausgangsgang Y yl..TAL_SPLIT (Ankommende: Bahnsteig -> Ausgangstür -> Gang -> eigene
    # Außentür), rechts davon der Zugang (Eingang -> Kassenhalle/Schlange -> Schranken -> Warteraum -> Bahnsteig).
    ys = TAL_SPLIT
    # Trennwand Glas über die ganze Länge (Windfang bis Glasfront), Pfosten alle 1,5 m
    # Unten endet sie vor den Schiebeflügel-Ebenen (Fassadentür +0,12 m, Bahnsteigtür -0,30 m): die Flügel
    # fahren an ihr vorbei in die Tasche zwischen Wandende und Front (zu schmal zum Durchgehen); oben durchgehend.
    ps0, ps1 = xe + 0.38, x0 - 0.87
    bx(ps0, ps1, ys - 0.03, ys + 0.03, zb, zb + 2.8, "MI_TrainGlass")
    bx(xe, x0 - 0.45, ys - 0.05, ys + 0.05, zb + 2.8, zb + 2.9, "MI_FrameBlack")
    x = ps0
    while x < ps1 - 0.3:
        bx(x, x + 0.06, ys - 0.05, ys + 0.05, zb, zb + 2.8, "MI_FrameBlack")
        x += 1.5
    bx(ps1 - 0.06, ps1, ys - 0.05, ys + 0.05, zb, zb + 2.8, "MI_FrameBlack")
    bx(xe, x0 - 0.45, ys - 0.05, ys + 0.05, zb + 2.9, zc - 0.25, "MI_WhitePaint")
    # Windfang: Glaswand 3 m hinter der Fassade, Durchgänge für Eingang (Y 5..8) und Ausgang (Y 0..3,4)
    xw = xe + 3.0
    for ya, yb_ in ((yl, 0.0), (3.4, ys), (ys, 5.0), (8.0, yr)):
        bx(xw - 0.03, xw + 0.03, ya, yb_, zb, zb + 2.8, "MI_TrainGlass")
        bx(xw - 0.05, xw + 0.05, ya, yb_, zb + 2.8, zb + 2.9, "MI_FrameBlack")
    bx(xw - 0.05, xw + 0.05, yl, yr, zb + 2.9, zc - 0.25, "MI_WhitePaint")
    bx(xe + 0.3, xe + 2.6, 4.6, 7.8, zb, zb + 0.012, "MI_Rubber")               # Schmutzfangmatten
    bx(xe + 0.3, xe + 2.6, 0.0, 3.2, zb, zb + 0.012, "MI_Rubber")

    # Kassenschalter an der rechten Außenwand (Y yr): Tresen 1,4 m vor der Wand, dahinter der Kassenraum für das
    # Personal (Rückwandtisch mit Drucker, Seitenwände, Personaltür), Glasschutz mit Durchreichen, Schild KASSA in Unreal
    kx0, kx1 = xw + 1.5, xw + 8.5
    yc0, yc1 = yr - 2.2, yr - 1.4                                              # Tresen (Kundenseite .. Personalseite)
    bx(kx0, kx1, yc0, yc1, zb, zb + 1.1, "MI_Wood")                             # Tresen
    bx(kx0, kx1, yc0 - 0.05, yc1 + 0.05, zb + 1.1, zb + 1.14, "MI_Stainless")
    bx(kx0, kx1, yc0 + 0.16, yc0 + 0.2, zb + 1.14, zb + 2.4, "MI_TrainGlass")   # Glasschutz
    bx(kx0, kx1, yc0 + 0.14, yc0 + 0.22, zb + 2.4, zb + 2.5, "MI_FrameBlack")
    for xs in (kx0, kx1):                                                      # Seitenwände des Kassenraums
        bx(xs - 0.06, xs + 0.06, yc0, yr, zb, zb + 2.5, "MI_WhitePaint")
    bx(kx0, kx1, yr - 0.6, yr - 0.02, zb, zb + 0.78, "MI_Wood")                  # Rückwandtisch
    bx(kx0, kx1, yr - 0.62, yr - 0.02, zb + 0.78, zb + 0.81, "MI_Stainless")
    for k in range(4):
        xk = kx0 + 0.9 + k * 1.7
        bx(xk - 0.35, xk + 0.35, yc0 + 0.13, yc0 + 0.23, zb + 1.14, zb + 1.30, "MI_FrameBlack")  # Durchreiche
        bx(xk - 0.20, xk + 0.20, yc1 - 0.35, yc1 - 0.32, zb + 1.2, zb + 1.47, "MI_FrameBlack")  # Bildschirm (zum Personal)
        bx(xk - 0.06, xk + 0.06, yc1 - 0.30, yc1 - 0.2, zb + 1.14, zb + 1.2, "MI_FrameBlack")    # Bildschirmfuß
        bx(xk - 0.18, xk + 0.18, yc1 - 0.24, yc1 - 0.06, zb + 1.14, zb + 1.16, "MI_KnobBlack")   # Tastatur
        bx(xk - 0.17, xk + 0.17, yr - 0.45, yr - 0.15, zb + 0.81, zb + 1.0, "MI_PanelDark")      # Ticketdrucker
        bx(xk - 0.16, xk + 0.16, yr - 0.41, yr - 0.405, zb + 1.22, zb + 1.43, "MI_Screen")
        b.cylinder((xk + 0.3, yr - 0.86, zb + 1.14), (xk + 0.3, yr - 0.86, zb + 1.2), 0.05, "MI_KnobBlack", segs=14)
    bx(kx0, kx1, yr - 0.06, yr - 0.02, zb + 2.5, zb + 3.6, "MI_PanelDark")       # Preistafel
    for k in range(6):
        bx(kx0 + 0.3, kx1 - 0.3, yr - 0.07, yr - 0.065, zb + 3.4 - k * 0.15, zb + 3.43 - k * 0.15, "MI_LegendWhite")

    # Warteschlange (Zickzack, 4 Gassen) zwischen Kasse und Schranken
    rows = (ys + 0.7, ys + 2.0, ys + 3.3, ys + 4.6, ys + 5.9)
    qx0 = xg - 7.0
    for r, yq in enumerate(rows):
        posts = [qx0 + k * 1.45 for k in range(5)]
        for xp in posts:
            b.cylinder((xp, yq, zb), (xp, yq, zb + 0.02), 0.16, "MI_Stainless", segs=20)
            b.cylinder((xp, yq, zb), (xp, yq, zb + 0.98), 0.03, "MI_Stainless", segs=12)
            b.cylinder((xp, yq, zb + 0.95), (xp, yq, zb + 1.0), 0.045, "MI_KnobBlack", segs=14)
        a_, e_ = (posts[0], posts[-1]) if r in (0, len(rows) - 1) else ((posts[1], posts[-1]) if r % 2 else (posts[0], posts[-2]))
        bx(a_, e_, yq - 0.004, yq + 0.004, zb + 0.9, zb + 0.95, "MI_RedPaint")

    # Zutrittsschranken (Gehäuse; Flügel in Unreal) und Glasbrüstung bis zu den Wänden
    for yc in TAL_GATES_Y + (TAL_GATES_Y[-1] + 0.8,):
        yk = yc - 0.4
        bx(xg - 0.6, xg + 0.6, yk - 0.13, yk + 0.13, zb, zb + 1.0, "MI_Stainless")
        bx(xg - 0.62, xg + 0.62, yk - 0.14, yk + 0.14, zb + 1.0, zb + 1.04, "MI_KnobBlack")
        bx(xg - 0.5, xg - 0.2, yk - 0.06, yk + 0.06, zb + 1.04, zb + 1.07, "MI_KnobBlack")          # Kartenleser
        bx(xg - 0.48, xg - 0.22, yk - 0.05, yk + 0.05, zb + 1.07, zb + 1.072, "MI_LedGreen")
        bx(xg - 0.605, xg - 0.6, yk - 0.06, yk + 0.06, zb + 0.75, zb + 0.9, "MI_LedGreen")          # Pfeil
    for ya, yb_ in ((ys + 0.05, TAL_GATES_Y[0] - 0.53), (TAL_GATES_Y[-1] + 0.53, yr)):
        bx(xg - 0.02, xg + 0.02, ya, yb_, zb, zb + 1.1, "MI_TrainGlass")
        bx(xg - 0.03, xg + 0.03, ya, yb_, zb + 1.1, zb + 1.14, "MI_Stainless")
        yy = ya
        while yy < yb_:
            bx(xg - 0.03, xg + 0.03, yy, yy + 0.05, zb, zb + 1.14, "MI_Stainless")
            yy += 1.2

    # Warteraum: Bänke an der rechten Wand, Infobildschirm
    for xbch in (xg + 2.0, xg + 5.0):
        bx(xbch - 1.0, xbch + 1.0, yr - 0.55, yr - 0.1, zb + 0.44, zb + 0.48, "MI_Wood")
        for xl in (xbch - 0.8, xbch + 0.8):
            bx(xl - 0.03, xl + 0.03, yr - 0.5, yr - 0.15, zb, zb + 0.44, "MI_GalvSteel")
    bx(xg + 3.0, xg + 4.6, yr - 0.08, yr - 0.02, zb + 1.8, zb + 2.7, "MI_FrameBlack")
    bx(xg + 3.05, xg + 4.55, yr - 0.085, yr - 0.08, zb + 1.85, zb + 2.65, "MI_Screen")
    # Ausgangsgang: Sitzbank, Bodenleitlinie
    bx(xg - 4.0, xg - 2.0, yl + 0.1, yl + 0.55, zb + 0.44, zb + 0.48, "MI_Wood")
    bx(xe + 3.2, x0 - 0.6, 1.6, 1.7, zb, zb + 0.004, "MI_YellowMark")

    # Glasfront zum Bahnsteig: Ausgangstür (Y 1,55..4,03) und Zugangstür (Y 5,53..8,0), je zweiflügelig mit
    # Mittelöffnung (Flügel in Unreal), festes Glasfeld dazwischen
    xf = x0 - 0.45
    bx(xf - 0.015, xf + 0.015, 4.03, 5.53, zb, zb + 2.75, "MI_TrainGlass")
    for yy in (1.5, 4.03, 5.53, 8.03):
        bx(xf - 0.05, xf + 0.05, yy - 0.05, yy + 0.05, zb, zb + 3.12, "MI_FrameBlack")
    bx(xf - 0.06, xf + 0.06, 1.4, 8.15, zb + 2.75, zb + 2.85, "MI_FrameBlack")
    bx(xf - 0.06, xf + 0.06, 1.4, 8.15, zb + 2.85, zb + 3.12, "MI_TrainGlass")
    # Deckenleuchten (Paneele; Licht setzt Unreal)
    for xl in (xe + 6.0, xe + 11.0, xe + 16.0, xe + 21.0):
        for yl_ in (0.0, 5.0, 10.0):
            bx(xl - 0.6, xl + 0.6, yl_ - 0.6, yl_ + 0.6, zc - 0.27, zc - 0.25, "MI_LedPanel")

    # Ausstattung (2026-11-30): Leuchtplakate im Ausgangsgang (Wand yl, Blick +y), Wegweiser über den Schranken,
    # Abfahrtsanzeige über der Bahnsteigtür, Pflanzkübel im Warteraum
    for k, (xp, name) in enumerate(((xe + 7.0, "poster_ski"), (xe + 11.5, "poster_wildspitz"), (xe + 16.0, "poster_terrasse"))):
        bx(xp - 1.05, xp + 1.05, yl + 0.02, yl + 0.09, zb + 1.1, zb + 2.45, "MI_FrameBlack")
        quads.append(((xp, yl + 0.0905, zb + 1.775), (-1, 0, 0), (0, 0, 1), 1.96, 1.225, name))
    zs = zb + 3.2                                                              # Hängeschild über den Schranken
    ym = (TAL_GATES_Y[0] + TAL_GATES_Y[-1]) / 2
    bx(xg - 1.6, xg - 1.55, ym - 1.25, ym + 1.25, zs - 0.17, zs + 0.17, "MI_FrameBlack")
    for dy in (-1.0, 1.0):
        b.cylinder((xg - 1.575, ym + dy, zs + 0.17), (xg - 1.575, ym + dy, zc - 0.25), 0.012, "MI_GalvSteel", segs=6)
    quads.append(((xg - 1.6005, ym, zs), (0, -1, 0), (0, 0, 1), 2.4, 0.3, "sign_einstieg"))
    bx(xe + 3.5, xe + 3.55, yl + 0.3, yl + 2.7, zs - 0.17, zs + 0.17, "MI_FrameBlack")   # Ausgang (Blick vom Bahnsteig)
    for dy in (0.5, 2.5):
        b.cylinder((xe + 3.525, yl + dy, zs + 0.17), (xe + 3.525, yl + dy, zc - 0.25), 0.012, "MI_GalvSteel", segs=6)
    quads.append(((xe + 3.5505, yl + 1.5, zs), (0, 1, 0), (0, 0, 1), 2.4, 0.3, "sign_ausgang_tal_l"))
    bx(xf - 0.12, xf - 0.06, 5.53, 8.0, zb + 3.25, zb + 3.85, "MI_FrameBlack")          # Abfahrtsanzeige
    quads.append(((xf - 0.1205, 6.765, zb + 3.55), (0, -1, 0), (0, 0, 1), 2.4, 0.45, "board"))
    for (xp, yp) in ((xf - 0.7, yr - 0.6), (xg + 0.8, yr - 0.6)):                   # Pflanzkübel mit Zirbe
        b.cylinder((xp, yp, zb), (xp, yp, zb + 0.55), 0.3, "MI_PanelDark", segs=20)
        b.cylinder((xp, yp, zb + 0.5), (xp, yp, zb + 0.53), 0.27, "MI_Rubber", segs=20)
        b.cylinder((xp, yp, zb + 0.53), (xp, yp, zb + 1.1), 0.04, "MI_Wood", segs=8)
        prop_spot(0, "spruce", xp, yp, zb + 0.53, (xp * 37.0 + yp * 11.0) % 360.0, 1.9)
    obj = b.finish()
    attach_signs(obj, quads)
    return obj


def build_tal_outside():
    """Außenseite des Eingangsgebäudes und Parkplatz (eigenes Mesh: bekommt in Unreal den Sonnen-Lichtkanal;
    das Innere nicht, sonst leuchten die Glasscheiben innen in der Sonne auf)."""
    b = gx.Builder("SM_TalOutside")
    x0, zb = tal_entrance_frame()
    xe = x0 - TAL_ENTR_D
    yl, yr = TAL_ENTR_Y
    zc = zb + 4.6

    def bx(xa, xb, ya, yb, za, zb_, mat):
        b.box(((xa + xb) / 2, (ya + yb) / 2, (za + zb_) / 2), (abs(xb - xa), abs(yb - ya), abs(zb_ - za)), mat)

    # Fassade zum Parkplatz: Sichtbeton, Eingang (Y 4,4..8,0) und Ausgang (Y -0,2..3,4) mit Schiebetüren, Fensterband
    fx = xe - 0.3
    for ya, yb_ in ((yl - 0.3, -0.2), (3.4, 4.4), (8.0, 8.3)):
        bx(fx, xe, ya, yb_, zb - 0.3, zc + 0.35, "MI_Concrete")
    for (ya, yb_), yc in (((-0.2, 3.4), 1.6), ((4.4, 8.0), 6.2)):
        bx(fx, xe, ya, yb_, zb + 2.75, zc + 0.35, "MI_Concrete")
        d0, d1 = yc - 1.2375, yc + 1.2375                       # zweiflügelige Schiebetür, Mittelöffnung
        for yy in (ya, d0, d1, yb_):
            bx(fx - 0.04, xe + 0.04, yy - 0.04, yy + 0.04, zb, zb + 2.75, "MI_FrameBlack")
        for (sa, sb) in ((ya, d0), (d1, yb_)):                  # feste Seitenscheiben
            bx(fx + 0.12, fx + 0.15, sa + 0.04, sb - 0.04, zb + 0.02, zb + 2.65, "MI_TrainGlass")
        bx(fx, xe, d0 + 0.04, d1 - 0.04, zb - 0.3, zb, "MI_ConcreteSteps")   # Schwelle im Türdurchgang (Boden innen bis Gehweg)
        bx(fx - 0.04, xe + 0.04, ya, yb_, zb + 2.65, zb + 2.75, "MI_FrameBlack")
    bx(fx, xe, 8.3, yr + 0.3, zb - 0.3, zb + 0.8, "MI_Concrete")
    bx(fx, xe, 8.3, yr + 0.3, zb + 3.6, zc + 0.35, "MI_Concrete")
    y = 8.3
    while y < yr - 0.1:                                                         # Fensterband
        bx(fx - 0.02, xe + 0.02, y, y + 0.08, zb + 0.8, zb + 3.6, "MI_FrameBlack")
        bx(fx + 0.12, fx + 0.16, y + 0.08, min(y + 1.40, yr + 0.3), zb + 0.8, zb + 3.6, "MI_TrainGlass")
        y += 1.48
    bx(fx - 3.2, fx, -1.0, 9.1, zb + 3.0, zb + 3.25, "MI_FrameBlack")           # Vordach über beiden Türen
    bx(fx - 3.1, fx, -0.9, 9.0, zb + 2.98, zb + 3.0, "MI_LedPanel")
    bx(fx - 0.05, fx, 2.0, 11.0, zb + 3.5, zb + 4.4, "MI_PanelDark")            # Schildträger (Text setzt Unreal)
    # Außenhaut Seitenwände und Dach (5 cm vor dem Rohbau)
    bx(xe - 0.3, x0, yl - 0.36, yl - 0.31, zb - 2.0, zc + 0.5, "MI_Concrete")
    bx(xe - 0.3, x0, yr + 0.31, yr + 0.36, zb - 2.0, zc + 0.5, "MI_Concrete")
    bx(xe - 0.35, x0, yl - 0.36, yr + 0.36, zc + 0.4, zc + 0.55, "MI_Concrete")
    bx(xe - 0.35, x0, yl - 0.36, yl, zc + 0.55, zc + 1.0, "MI_Concrete")       # Attika
    bx(xe - 0.35, x0, yr, yr + 0.36, zc + 0.55, zc + 1.0, "MI_Concrete")
    bx(xe - 0.35, xe, yl - 0.36, yr + 0.36, zc + 0.55, zc + 1.0, "MI_Concrete")
    # Parkplatz vor dem Eingang: Asphalt mit Schneeresten, Markierungen, Bordstein, Lichtmasten
    px0, px1, py0, py1 = xe - 48.0, fx, -30.0, 40.0
    bx(px0, px1, py0, py1, zb - 0.6, zb - 0.15, "MI_Asphalt")
    bx(fx - 4.5, fx, yl - 0.3, yr + 0.3, zb - 0.6, zb - 0.02, "MI_ConcreteSteps")          # Gehweg vor dem Gebäude
    bx(fx - 4.6, fx - 4.5, py0, py1, zb - 0.15, zb - 0.02, "MI_Concrete")                  # Bordstein
    for row_x in (fx - 12.0, fx - 30.0):
        for k in range(26):
            yy = py0 + 3.0 + k * 2.6
            bx(row_x - 5.0, row_x, yy, yy + 0.12, zb - 0.15, zb - 0.145, "MI_WhitePaint")
    for xm, ym in ((fx - 21.0, -10.0), (fx - 21.0, 15.0), (fx - 21.0, 34.0)):
        b.cylinder((xm, ym, zb - 0.15), (xm, ym, zb + 7.5), 0.08, "MI_GalvSteel", segs=12)
        bx(xm - 0.7, xm + 0.05, ym - 0.18, ym + 0.18, zb + 7.4, zb + 7.55, "MI_GalvSteel")
        bx(xm - 0.65, xm, ym - 0.14, ym + 0.14, zb + 7.39, zb + 7.4, "MI_LedWhite")
    for ya, yb_ in ((py0, py0 + 3.0), (py1 - 3.0, py1)):                                  # Schneewälle
        b.box(((px0 + px1) / 2, (ya + yb_) / 2, zb + 0.3), (px1 - px0, yb_ - ya, 1.0), "MI_SnowPile")
    b.box((px0 + 1.5, (py0 + py1) / 2, zb + 0.3), (3.0, py1 - py0, 1.0), "MI_SnowPile")
    # Lärchenschalung (senkrechte Bretter) über dem Vordach und an den Seitenwänden, 3 cm vor dem Beton
    yy = yl - 0.3
    while yy < yr + 0.3:
        bx(fx - 0.05, fx - 0.025, yy, yy + 0.13, zb + 3.6, zc + 0.95, "MI_LarchWood")
        yy += 0.15
    for ys_ in (yl - 0.39, yr + 0.36):
        xx = xe - 0.3
        while xx < x0 - 0.2:
            bx(xx, xx + 0.13, ys_, ys_ + 0.03, zb, zc + 0.95, "MI_LarchWood")
            xx += 0.15
    # Fahnenmasten am Gehweg
    for k, ym in enumerate((-3.0, 11.0, 13.0)):
        b.cylinder((fx - 4.0, ym, zb - 0.02), (fx - 4.0, ym, zb + 8.0), 0.05, "MI_Stainless", segs=12)
        flag(b, Vector((fx - 4.0, ym, zb + 8.0)), Vector((0, 1, 0)), "AT" if k != 1 else "TIROL")
    # Skibus-Haltestelle mit Wartehäuschen (Glas, Dach) am Parkplatzrand
    hx, hy = fx - 8.0, py1 - 6.0
    bx(hx - 2.2, hx + 2.2, hy - 0.8, hy + 0.8, zb + 2.5, zb + 2.6, "MI_FrameBlack")
    bx(hx - 2.2, hx + 2.2, hy + 0.75, hy + 0.8, zb - 0.15, zb + 2.5, "MI_TrainGlass")
    for xx in (hx - 2.15, hx + 2.15):
        bx(xx - 0.04, xx + 0.04, hy - 0.8, hy + 0.8, zb - 0.15, zb + 2.5, "MI_FrameBlack")
    prop_spot(0, "bench_outdoor", hx, hy + 0.25, zb - 0.15, 180.0)                   # Bank im Wartehäuschen (Fab)
    b.cylinder((hx + 2.8, hy - 0.6, zb - 0.15), (hx + 2.8, hy - 0.6, zb + 2.6), 0.04, "MI_GalvSteel", segs=10)
    bx(hx + 2.6, hx + 3.0, hy - 0.62, hy - 0.58, zb + 2.2, zb + 2.6, "MI_YellowMark")    # Haltestellenschild
    # geparkte Autos (Fab City Sample Vehicles, setzt Unreal); Bus an der Skibus-Haltestelle
    import random as _rnd
    rnd = _rnd.Random(1740)
    for row_x in (fx - 12.0, fx - 30.0):
        for k in range(26):
            if rnd.random() < 0.45:
                continue
            yc = py0 + 3.0 + k * 2.6 + 1.3
            if row_x == fx - 12.0 and yc > 26.0:                       # Busspur an der Haltestelle frei
                continue
            cx = row_x - 2.5
            nose_in = rnd.random() < 0.75                              # meist vorwärts eingeparkt
            yaw = (0.0 if row_x == fx - 12.0 else 180.0) if nose_in else (180.0 if row_x == fx - 12.0 else 0.0)
            prop_spot(0, "car", cx, yc, zb - 0.15, yaw + rnd.uniform(-2.5, 2.5), rnd.randrange(0, 9))
    prop_spot(0, "bus", fx - 11.0, hy - 3.3, zb - 0.15, 0.0, 0)
    # Lärchen/Fichten am Rand (Kegel aus Stufen), auf den Schneewällen
    for k in range(14):
        tx = px0 + 3.0 + k * 3.4 + rnd.uniform(-0.8, 0.8)
        for ty in (py0 - 2.5 + rnd.uniform(-0.6, 0.6), py1 + 2.5 + rnd.uniform(-0.6, 0.6)):
            h = rnd.uniform(7.0, 11.0)
            prop_spot(0, "spruce", tx, ty, zb + 0.3, rnd.uniform(0.0, 360.0), h * 1.4)
    return b.finish()


def build_tal_shell():
    """Außenhülle von Talhalle und Maschinenhalle (Lärchenschalung, dunkles Blechdach). Vom Parkplatz sieht man so
    ein Stationsgebäude, das bergwärts bis zum Tunnelportal ansteigt, statt der Röhre. Eigenes Mesh (Sonnenkanal)."""
    b = gx.Builder("SM_TalShell")
    u0, u1 = TAL_U0, TAL_U1
    # Talhalle: geneigte Außenwände und Dach (gescherte Quader, z über der Schiene)
    sheared(b, u0, u1, HALL_L - 0.38, HALL_L - 0.32, -3.0, HALL_H + 0.5, "MI_Wood")
    sheared(b, u0, u1, HALL_R + 0.32, HALL_R + 0.38, -3.0, HALL_H + 0.5, "MI_Wood")
    sheared(b, u0 - 0.6, u1, HALL_L - 0.9, HALL_R + 0.9, HALL_H + 0.45, HALL_H + 0.62, "MI_TrainRoof")
    u = u0 + 0.5
    while u < u1:                                                    # Stehfalz-Rippen
        sheared(b, u, u + 0.04, HALL_L - 0.9, HALL_R + 0.9, HALL_H + 0.62, HALL_H + 0.66, "MI_TrainRoof")
        u += 0.6
    # Maschinenhalle: senkrechte Außenwände, Flachdach mit Attika
    x0, x1 = MH_U0 * CA, MH_U1 * CA
    zf = MH_U0 * SA + STEP_ABOVE_RAIL
    zt = MH_U1 * SA + 7.2
    def bx(xa, xb, ya, yb, za, zb_, mat):
        b.box(((xa + xb) / 2, (ya + yb) / 2, (za + zb_) / 2), (abs(xb - xa), abs(yb - ya), abs(zb_ - za)), mat)
    bx(x0 - 0.35, x1 + 1.8, HALL_L - 0.38, HALL_L - 0.32, zf - 5.0, zt + 0.9, "MI_Wood")
    bx(x0 - 0.35, x1 + 1.8, HALL_R + 0.32, HALL_R + 0.38, zf - 5.0, zt + 0.9, "MI_Wood")
    bx(x0 - 0.38, x0 - 0.32, HALL_L - 0.38, HALL_R + 0.38, u0 * SA + HALL_H - 1.0 + (u1 - u0) * SA, zt + 0.9, "MI_Wood")
    bx(x0 - 0.6, x1 + 1.8, HALL_L - 0.6, HALL_R + 0.6, zt + 0.35, zt + 0.55, "MI_TrainRoof")
    bx(x0 - 0.6, x1 + 1.8, HALL_L - 0.6, HALL_L - 0.38, zt + 0.55, zt + 0.95, "MI_TrainRoof")
    bx(x0 - 0.6, x1 + 1.8, HALL_R + 0.38, HALL_R + 0.6, zt + 0.55, zt + 0.95, "MI_TrainRoof")
    bx(x0 - 0.6, x0 - 0.38, HALL_L - 0.6, HALL_R + 0.6, zt + 0.55, zt + 0.95, "MI_TrainRoof")
    return b.finish()


def build_turnstile_flap():
    """Flügel einer Zutrittsschranke: Glasflügel mit Edelstahlkante, Ursprung am Gehäuse (Drehachse), ragt +Y."""
    b = gx.Builder("SM_TurnstileFlap")
    b.box((0.0, 0.14, 0.75), (0.02, 0.28, 0.55), "MI_TrainGlass")
    b.box((0.0, 0.28, 0.75), (0.03, 0.02, 0.55), "MI_Stainless")
    return b.finish()


def build_exit_door_leaf():
    """Schiebeflügel der Ausgangstür: Klarglas im schwarzen Rahmen, Griffstange. Ursprung = Flügelmitte unten,
    Breite entlang X (EXIT_W/2), Unreal verschiebt ihn entlang X."""
    b = gx.Builder("SM_ExitDoorLeaf")
    w = EXIT_W / 2 - 0.1
    b.box((0.0, 0.0, 1.3), (w - 0.04, 0.02, 2.5), "MI_TrainGlass")
    for z, hz in ((0.03, 0.06), (2.58, 0.06)):
        b.box((0.0, 0.0, z), (w, 0.06, hz), "MI_FrameBlack")
    for x in (-w / 2 + 0.03, w / 2 - 0.03):
        b.box((x, 0.0, 1.3), (0.06, 0.06, 2.6), "MI_FrameBlack")
    b.box((0.0, -0.06, 1.05), (0.03, 0.04, 0.6), "MI_Stainless")
    b.box((0.0, 0.06, 1.05), (0.03, 0.04, 0.6), "MI_Stainless")
    return b.finish()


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


def lathe(b, profile, mat, segs=32, both=True):
    """Drehkörper um die Z-Achse aus (Radius, Höhe)-Punkten; beidseitig sichtbar (offene Schalen)."""
    rings = [[Vector((r * math.cos(2 * math.pi * k / segs), r * math.sin(2 * math.pi * k / segs), z))
              for k in range(segs)] for r, z in profile]
    for ra, rb in zip(rings, rings[1:]):
        for k in range(segs):
            kn = (k + 1) % segs
            quad = [ra[k], ra[kn], rb[kn], rb[k]]
            b.face(quad, mat, smooth=True)
            if both:
                b.face(list(reversed(quad)), mat, smooth=True)


def build_station_light():
    """Hallenstrahler der Stationen wie im Foto Bergstation (2022_07_15_..._6_): Vorschaltgerätekasten oben,
    Hals, Aluminium-Reflektorglocke Ø 46 cm, offen nach unten; an einem Rohrpendel unter dem Gewölbe.
    Ursprung = Lichtpunkt in der Glocke (Unreal setzt dort die Punktleuchte)."""
    b = gx.Builder("SM_StationLight")
    # Reflektorglocke (außen gebürstet, innen glänzend), leicht gewölbt
    bell = [(0.235, -0.04), (0.228, -0.01), (0.205, 0.05), (0.170, 0.11), (0.125, 0.17), (0.085, 0.22), (0.065, 0.25)]
    lathe(b, bell, "MI_BrushedAlu", segs=36)
    lathe(b, [(0.238, -0.045), (0.238, -0.03)], "MI_GalvSteel", segs=36)            # Randwulst
    lathe(b, [(0.065, 0.25), (0.0, 0.25)], "MI_BrushedAlu", segs=36)                  # Glockendeckel
    lathe(b, [(0.0, 0.14), (0.045, 0.14)], "MI_LedPanel", segs=24, both=False)        # Leuchtmittel (nach unten)
    lathe(b, [(0.045, 0.14), (0.055, 0.19), (0.060, 0.245)], "MI_FrameBlack", segs=24)  # Fassung
    # Hals und Vorschaltgerät (weißer Kasten mit Lüftungsschlitzen)
    b.cylinder((0.0, 0.0, 0.25), (0.0, 0.0, 0.40), 0.045, "MI_GalvSteel", segs=16)
    b.box((0.0, 0.0, 0.53), (0.20, 0.20, 0.26), "MI_LegendWhite")
    b.box((0.0, 0.0, 0.665), (0.21, 0.21, 0.015), "MI_GalvSteel")
    for z in (0.47, 0.50, 0.53):
        b.box((0.1015, 0.0, z), (0.004, 0.12, 0.012), "MI_FrameBlack")
        b.box((-0.1015, 0.0, z), (0.004, 0.12, 0.012), "MI_FrameBlack")
    b.box((0.0, -0.1015, 0.58), (0.06, 0.004, 0.04), "MI_FrameBlack")               # Typschild/Anschluss
    # Pendelrohr bis ins Gewölbe (Ende steckt im Fels bzw. über der Holzdecke), Kabel daneben
    b.cylinder((0.0, 0.0, 0.67), (0.0, 0.0, 3.20), 0.018, "MI_GalvSteel", segs=12)
    b.cylinder((0.03, 0.0, 0.62), (0.03, 0.0, 3.20), 0.006, "MI_Cable", segs=6)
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
        # Bahnsteige beidseitig (rechts = Bahnsteigseite +Y: Tal Einstieg / Berg Ausstieg; links = Gegenseite)
        "platal": build_platform("SM_PlatformTal", TAL_U0, TAL_U1, HALL_R - PLATFORM_EDGE, 1, z_bottom=TAL_Z0,
                                 z_top=MH_U0 * SA + STEP_ABOVE_RAIL, edge_u0=tal_cross_u()),
        "platalL": build_platform("SM_PlatformTalL", TAL_U0, TAL_U1, -HALL_L - PLATFORM_EDGE, -1, z_bottom=TAL_Z0,
                                  z_top=MH_U0 * SA + STEP_ABOVE_RAIL, cab_gaps=False, edge_u0=tal_cross_u()),
        "plaberg": build_platform("SM_PlatformBerg", -30.0, 26.0, EXIT_Y0 - PLATFORM_EDGE, 1, z_top=exit_floor()[0],
                                  end_rail=True, wall=False, edge_u1=BERG_CROSS_U, station="berg",
                                  outer_gap=(EXIT_U * CA - EXIT_W / 2 - 0.05, EXIT_U * CA + EXIT_W / 2 + 0.05)),
        "plabergL": build_platform("SM_PlatformBergL", -30.0, 26.0, 3.6, -1, z_top=exit_floor()[0], end_rail=True,
                                   cab_gaps=False, wall=False, edge_u1=BERG_CROSS_U, station="berg"),
        # Querungen über dem Gleisende: Tal unten (zum Ausgang), Berg oben (vom Ausgangsstollen zum Einstieg)
        "crosstal": build_crossing("SM_CrossingTal", TAL_U0, tal_cross_u(), TAL_Z0, TAL_Z0 - 1.0, rail_u=tal_cross_u()),
        "trackendtal": build_track_end_tal(),
        "trackendberg": build_track_end_berg(),
        "machineberg": build_machine_room_berg(),
        "crossberg": build_crossing("SM_CrossingBerg", BERG_CROSS_U, 26.0, exit_floor()[0], rope_z_berg() + 0.25,
                                    rail_u=BERG_CROSS_U),
        "cabgate": build_cab_gate_panel(),
        "sgate": build_service_gate(),
        "gate": build_gate(),
        "gateled": build_gate_led(),
        "boom": build_gate_boom(),
        "picket": build_gate_picket(),
        "fence": build_fence(),
        "tal": build_tal_hall(),
        "mhall": build_machine_hall(),
        "talentr": build_tal_entrance(),
        "talout": build_tal_outside(),
        "talshell": build_tal_shell(),
        "flap": build_turnstile_flap(),
        "berg": build_berg_cavern(),
        "escape": build_escape_sign(),
        "hm": build_hm_plate(),
        "marker": build_marker_light(),
        "stlight": build_station_light(),
        "exit": build_berg_exit(),
        "exitdoor": build_exit_door_leaf(),
    }
    for o in objs.values():
        gx.export_fbx(o, OUT)
    write_clock_header()
    write_prop_header()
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
