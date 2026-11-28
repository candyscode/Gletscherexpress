# Fahrstandspult (Kommandostand) des Gletscherexpress, nach Foto References/fahrstand.jpg.
# SM_CabConsole: Pulttisch mit Rundkante, Alu-Tasterplatte, HMI-Touchpanel (zeigt in Unreal das FREY-Panel),
#   Gegensprechstelle (Hochformat, Lautsprecher/Display/Tastenfeld), Monitorarm, Fahrersitz.
# SM_Ctl*: einzelne Bedienelement-Teile (Chromring, Leuchtkappe, Wahlschalter, Schlüsselschalter, Not-Halt,
#   Beschriftungsschild, Fahrschalter). Unreal setzt sie zusammen und bewegt sie (GECabControls.cpp).
# Ursprung Pult: Kabinenboden unter der Pultvorderkante, X zum Bug, Z oben.
# Ursprung Teile: Mitte auf der Montagefläche (z = 0), Drehachse Z.
# Positionen sind in UNREAL-Koordinaten angegeben (Y nach rechts); Blender-Y = -Unreal-Y (FBX-Spiegelung).
import math

import bpy
import os
import sys

from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gx_blender as gx  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")
DESK_Z = 0.92
PLATE_TOP = DESK_Z + 0.004
HMI_TOP = DESK_Z + 0.0165      # Oberkante HMI-Rahmen; Unreal legt das FREY-Bild knapp darüber (93,72 cm)
SPRECH_TOP = DESK_Z + 0.016    # Front der Gegensprechstelle bei SPRECH_TOP + 0,4 mm (Unreal: IntercomZ = 1,24 cm über der Platte)


def V(x, y_ue, z):
    return Vector((x, -y_ue, z))


def box(b, x0, x1, y0, y1, z0, z1, mat, rot=None):
    b.box(V((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, abs(y1 - y0), z1 - z0), mat, rot)


def lathe(b, profile, mat, segs=32, center=(0.0, 0.0, 0.0)):
    """Drehkörper um die Z-Achse. profile = [(r, z), ...] entlang der Oberfläche; Außenseite links der Laufrichtung."""
    cx, cy, cz = center
    rows = []
    for r, z in profile:
        rows.append([Vector((cx + r * math.cos(-2 * math.pi * k / segs), cy + r * math.sin(-2 * math.pi * k / segs), cz + z))
                     for k in range(segs)])
    b.grid(rows, lambda i, j: mat, smooth=True, close=True)


def chamfer_box(b, x0, x1, y0, y1, z0, z1, c, mat):
    """Quader mit umlaufend abgeschrägter Oberkante (Fase c) – wirkt hochwertiger als harte Kanten.
    Eingabe in Unreal-Y; gebaut in Blender-Koordinaten mit aufsteigendem Y, damit die Normalen nach außen zeigen."""
    if c <= 0.0:
        box(b, x0, x1, y0, y1, z0, z1, mat)
        return
    yb0, yb1 = sorted((-y0, -y1))

    def P(x, y, z):
        return Vector((x, y, z))

    corners = [[[None, None], [None, None]], [[None, None], [None, None]]]
    for ix, x in enumerate((x0, x1)):
        for iy, y in enumerate((yb0, yb1)):
            corners[ix][iy][0] = P(x, y, z0)
            corners[ix][iy][1] = P(x, y, z1 - c)
    # Unterteil ohne Deckel (der Deckel ist die Fase)
    faces = [
        [(0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0)],
        [(1, 0, 0), (1, 1, 0), (1, 1, 1), (1, 0, 1)],
        [(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)],
        [(0, 1, 0), (0, 1, 1), (1, 1, 1), (1, 1, 0)],
        [(0, 0, 0), (0, 1, 0), (1, 1, 0), (1, 0, 0)],
    ]
    for f in faces:
        b.face([corners[i[0]][i[1]][i[2]] for i in f], mat)
    top = [P(x0 + c, yb0 + c, z1), P(x1 - c, yb0 + c, z1), P(x1 - c, yb1 - c, z1), P(x0 + c, yb1 - c, z1)]
    low = [P(x0, yb0, z1 - c), P(x1, yb0, z1 - c), P(x1, yb1, z1 - c), P(x0, yb1, z1 - c)]
    b.face(top, mat)
    for k in range(4):
        n = (k + 1) % 4
        b.face([low[k], low[n], top[n], top[k]], mat)


# ---------------------------------------------------------------------------
# Pult
# ---------------------------------------------------------------------------

def build_console():
    b = gx.Builder("SM_CabConsole")
    # Pulttisch (Schichtstoff gesprenkelt) mit gerundeter Vorderkante (Wulst) und Kantenleiste hinten
    box(b, 0.022, 0.66, -0.98, 0.98, DESK_Z - 0.035, DESK_Z, "MI_DeskSpeckle")
    # Nadelfilz läuft wie im Foto über die gerundete Vorderkante und als Blende nach unten
    b.cylinder(V(0.022, -0.98, DESK_Z - 0.0175), V(0.022, 0.98, DESK_Z - 0.0175), 0.0185, "MI_DeskSpeckle", segs=24)
    box(b, 0.004, 0.024, -0.98, 0.98, DESK_Z - 0.13, DESK_Z - 0.0175, "MI_DeskSpeckle")
    box(b, 0.66, 0.672, -0.98, 0.98, DESK_Z - 0.035, DESK_Z + 0.03, "MI_PanelDark")
    # Unterbau: Seitenschränke mit Türfugen und Griffmulden, Kniebereich, Sockel
    for (y0, y1) in ((-0.98, -0.40), (0.40, 0.98)):
        box(b, 0.03, 0.62, y0, y1, 0.06, DESK_Z - 0.035, "MI_TrainGrey")
        box(b, 0.026, 0.03, y0 + 0.02, y1 - 0.02, 0.10, DESK_Z - 0.08, "MI_PanelDark")
        ym = (y0 + y1) / 2
        box(b, 0.022, 0.026, ym - 0.06, ym + 0.06, DESK_Z - 0.12, DESK_Z - 0.10, "MI_Stainless")
    box(b, 0.45, 0.62, -0.40, 0.40, 0.06, DESK_Z - 0.035, "MI_TrainGrey")
    box(b, 0.03, 0.62, -0.98, 0.98, 0.0, 0.06, "MI_KnobBlack")
    b.cylinder(V(0.25, -0.38, 0.14), V(0.25, 0.38, 0.14), 0.018, "MI_Stainless", segs=16)    # Fußstütze

    # Alu-Tasterplatte (aufgesetzt, gefaste Kante) mit Senkschrauben
    # rechts verlängert für den Langsamfahrschalter (6. Spalte der rechten Schaltergruppe)
    chamfer_box(b, 0.10, 0.44, -0.66, 0.535, DESK_Z, PLATE_TOP, 0.0015, "MI_BrushedAlu")
    for x in (0.112, 0.428):
        for y in (-0.648, -0.38, -0.12, 0.17, 0.523):
            lathe(b, [(0.0038, 0.0), (0.0038, 0.0004), (0.0030, 0.0009), (0.0004, 0.001)], "MI_Stainless", segs=12,
                  center=tuple(V(x, y, PLATE_TOP)))

    # HMI-Touchpanel in der Plattenmitte (Bild = FREY-Panel aus Unreal): Rahmen mit Fase, dunkle Glaskante
    chamfer_box(b, 0.165, 0.365, -0.175, 0.115, PLATE_TOP, HMI_TOP, 0.003, "MI_PanelDark")
    box(b, 0.175, 0.355, -0.165, 0.105, HMI_TOP - 0.0006, HMI_TOP - 0.0001, "MI_KnobBlack")   # schwarze Glaskante
    for k in range(3):  # kleine Funktionstasten unter dem Bild (Fahrerseite)
        box(b, 0.168, 0.173, -0.05 + k * 0.03, -0.035 + k * 0.03, HMI_TOP - 0.002, HMI_TOP + 0.0006, "MI_KnobBlack")

    # Gegensprechstelle (Hochformat wie im Foto): Alurahmen, schwarze Front, Lautsprecher, Display, Tastenfeld.
    # Funktionstasten, Notruflampe und Displaytext setzt Unreal.
    # Alurahmen 1,5 mm unter der Front, damit sich die Flächen nicht überdecken (kein Flimmern)
    chamfer_box(b, 0.10, 0.38, 0.615, 0.765, DESK_Z, SPRECH_TOP - 0.0015, 0.003, "MI_BrushedAlu")
    box(b, 0.108, 0.372, 0.623, 0.757, SPRECH_TOP - 0.004, SPRECH_TOP + 0.0004, "MI_PanelDark")
    # Lautsprecher: Lochfeld
    for i in range(9):
        for j in range(7):
            x = 0.305 + i * 0.0075
            y = 0.645 + j * 0.0075
            box(b, x - 0.0018, x + 0.0018, y - 0.0018, y + 0.0018, SPRECH_TOP + 0.0004, SPRECH_TOP + 0.0016, "MI_KnobBlack")
    # Display mit Rahmen
    box(b, 0.234, 0.276, 0.638, 0.742, SPRECH_TOP + 0.0004, SPRECH_TOP + 0.0025, "MI_KnobBlack")
    box(b, 0.237, 0.273, 0.642, 0.738, SPRECH_TOP + 0.0025, SPRECH_TOP + 0.0037, "MI_Screen")
    # Tastenfeld 4 x 3 (Gummitasten)
    for r in range(4):
        for c in range(3):
            x = 0.122 + r * 0.019
            y = 0.655 + c * 0.035
            chamfer_box(b, x - 0.0065, x + 0.0065, y - 0.012, y + 0.012, SPRECH_TOP + 0.0004, SPRECH_TOP + 0.0045,
                        0.0012, "MI_Rubber")

    # Kameramonitor am Gelenkarm (links); Gehäuse und Bild setzt Unreal
    b.cylinder(V(0.52, -0.60, DESK_Z), V(0.52, -0.60, DESK_Z + 0.006), 0.05, "MI_PanelDark", segs=24)
    b.cylinder(V(0.52, -0.60, DESK_Z), V(0.52, -0.60, DESK_Z + 0.12), 0.018, "MI_Chrome", segs=16)
    b.cylinder(V(0.52, -0.60, DESK_Z + 0.12), V(0.42, -0.60, DESK_Z + 0.20), 0.015, "MI_Chrome", segs=16)
    lathe(b, [(0.024, -0.012), (0.024, 0.012), (0.0004, 0.0125)], "MI_PanelDark", segs=20, center=tuple(V(0.52, -0.60, DESK_Z + 0.12)))

    build_driver_seat(b, SEAT_X)
    return b.finish()


def build_driver_seat(b, xc):
    """Triebfahrzeugführer-Sitz (Bauart wie Isringhausen/Grammer): Säulenfuß auf Bodenplatte statt Bürostuhl-Kreuz,
    Sitzschale mit Seitenwangen, Rückenlehne mit Wangen und integrierter Kopfstütze, klappbare Armlehnen.
    Bezug dunkles Leder (MI_SeatLeather), Schale/Technik schwarz bzw. dunkelgrau."""
    fab, shell = "MI_SeatLeather", "MI_KnobBlack"
    # Bodenplatte mit Schrauben, Säule (Gasfeder im Faltenbalg), Sitzkonsole mit Verstellhebeln
    chamfer_box(b, xc - 0.21, xc + 0.21, -0.21, 0.21, 0.0, 0.014, 0.004, "MI_GalvSteel")
    for dx in (-0.17, 0.17):
        for dy in (-0.17, 0.17):
            lathe(b, [(0.009, 0.0), (0.009, 0.006), (0.0, 0.007)], "MI_Stainless", segs=10, center=tuple(V(xc + dx, dy, 0.014)))
    chamfer_box(b, xc - 0.09, xc + 0.09, -0.09, 0.09, 0.014, 0.24, 0.01, "MI_PanelDark")
    for k in range(6):                                          # Faltenbalg
        r = 0.062 if k % 2 == 0 else 0.054
        b.cylinder(V(xc, 0.0, 0.24 + k * 0.018), V(xc, 0.0, 0.258 + k * 0.018), r, "MI_Rubber", segs=24)
    chamfer_box(b, xc - 0.20, xc + 0.20, -0.21, 0.21, 0.35, 0.40, 0.008, "MI_PanelDark")      # Sitzkonsole
    box(b, xc + 0.08, xc + 0.20, 0.215, 0.225, 0.37, 0.38, "MI_Stainless")                  # Höhenhebel
    chamfer_box(b, xc + 0.18, xc + 0.21, 0.215, 0.235, 0.36, 0.39, 0.004, shell)
    box(b, xc - 0.05, xc + 0.20, -0.225, -0.215, 0.37, 0.38, "MI_Stainless")                # Längsverstellung
    # Polster, Lehne, Kopfstütze, Armlehnen als weich gerundete Einzelteile (soft_part), siehe seat_soft_parts()


SEAT_X = -0.55
SOFT_PARTS = []


def soft_part(mat, center, size, bevel, rot=None, segments=5):
    """Gepolstertes Teil: Quader mit umlaufend runder Kante (Bevel, 5 Segmente) und weicher Schattierung.
    center/size in Blender-Koordinaten (Pultsystem); rot = Rotationsmatrix um den Mittelpunkt."""
    import bmesh
    bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector((v.co.x * size[0], v.co.y * size[1], v.co.z * size[2]))
    bmesh.ops.bevel(bm, geom=list(bm.edges), offset=bevel, segments=segments, profile=0.5, affect="EDGES")
    for v in bm.verts:
        co = v.co if rot is None else rot @ v.co
        v.co = co + Vector(center)
    bm.normal_update()
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        f.smooth = True
        n = f.normal
        ax = max(range(3), key=lambda k: abs(n[k]))
        for loop in f.loops:
            co = loop.vert.co
            loop[uv].uv = (co.y, co.z) if ax == 0 else ((co.x, co.z) if ax == 1 else (co.x, co.y))
    mesh = bpy.data.meshes.new("soft")
    bm.to_mesh(mesh)
    bm.free()
    mesh.materials.append(gx.get_material(mat))
    obj = bpy.data.objects.new("soft", mesh)
    bpy.context.scene.collection.objects.link(obj)
    SOFT_PARTS.append(obj)
    return obj


def seat_soft_parts():
    """Fahrersitz-Polster nach Bauart Isringhausen/Grammer: Sitzkissen mit Seitenwangen und Vorderrolle, Lehne mit
    Lordosenwölbung und Seitenwangen, Rückenschale, Kopfstütze auf Chromstangen, gepolsterte Armlehnen auf Stützen."""
    fab, shell = "MI_SeatLeather", "MI_KnobBlack"
    xc = SEAT_X
    tilt = Matrix.Rotation(math.radians(-3), 3, "Y")                 # Sitzfläche hinten 3° tiefer
    soft_part(fab, V(xc - 0.01, 0.0, 0.465), (0.48, 0.44, 0.10), 0.035, tilt)
    for yy in (-0.215, 0.215):                                        # Seitenwangen Sitz
        soft_part(fab, V(xc - 0.03, yy, 0.49), (0.44, 0.075, 0.11), 0.034, tilt)
    soft_part(fab, V(xc + 0.215, 0.0, 0.47), (0.07, 0.42, 0.085), 0.034)   # Vorderrolle (Oberschenkelauflage)
    # Lehne um den Drehpunkt hinten am Sitz um 16° nach hinten geneigt (Fahrerstuhl: ~105° zur Sitzfläche).
    # Vorn ist +X (Vorderrolle) -> nach hinten = negativer Winkel um Y (früher +12°: Lehne kippte nach vorn)
    piv = Vector(V(xc - 0.255, 0.0, 0.52))
    back = Matrix.Rotation(math.radians(-16), 3, "Y")

    def on_back(dx, y, dz):
        return tuple(piv + back @ Vector((dx, -y, dz)))
    soft_part(shell, on_back(-0.05, 0.0, 0.34), (0.05, 0.50, 0.70), 0.02, back)          # Rückenschale
    soft_part(fab, on_back(0.0, 0.0, 0.33), (0.08, 0.40, 0.62), 0.035, back)              # Lehnenpolster
    soft_part(fab, on_back(0.04, 0.0, 0.17), (0.06, 0.32, 0.16), 0.03, back)              # Lordosenwölbung
    for yy in (-0.215, 0.215):                                                             # Seitenwangen Lehne
        soft_part(fab, on_back(0.03, yy, 0.30), (0.11, 0.08, 0.50), 0.038, back)
    soft_part(shell, on_back(-0.03, 0.0, 0.83), (0.06, 0.30, 0.19), 0.025, back)          # Kopfstützenschale
    soft_part(fab, on_back(0.01, 0.0, 0.83), (0.07, 0.28, 0.17), 0.03, back)              # Kopfstütze
    for yy in (-0.08, 0.08):
        p0, p1 = Vector(on_back(-0.01, yy, 0.64)), Vector(on_back(-0.01, yy, 0.76))
        SOFT_PARTS.append(None)
        SOFT_PARTS.pop()
        cyl = gx.Builder("rod")
        cyl.cylinder(tuple(p0), tuple(p1), 0.007, "MI_Chrome", segs=10)
        SOFT_PARTS.append(cyl.finish())
    # Armlehnen: Polster auf Stütze, Gelenk an der Lehne
    for yy in (-0.285, 0.285):
        soft_part(fab, V(xc - 0.08, yy, 0.69), (0.32, 0.075, 0.055), 0.025)
        rod = gx.Builder("arm")
        rod.cylinder(V(xc - 0.18, yy, 0.665), V(xc - 0.18, yy, 0.43), 0.016, "MI_Chrome", segs=12)
        rod.cylinder(V(xc - 0.18, yy, 0.43), V(xc - 0.05, yy, 0.43), 0.016, "MI_Chrome", segs=12)
        rod.cylinder(V(xc - 0.23, yy - 0.03, 0.69), V(xc - 0.23, yy + 0.03, 0.69), 0.022, "MI_KnobBlack", segs=12)
        SOFT_PARTS.append(rod.finish())


# ---------------------------------------------------------------------------
# Bedienelement-Teile (Maße in Metern, Ursprung auf der Montagefläche)
# ---------------------------------------------------------------------------

def part_bezel():
    """Chrom-Frontring eines 22-mm-Leuchtdrucktasters (Ø 30 mm) mit schwarzem Einsatz."""
    b = gx.Builder("SM_CtlBezel")
    lathe(b, [(0.0152, 0.0), (0.0151, 0.0040), (0.0145, 0.0056), (0.0132, 0.0064), (0.0118, 0.0062),
              (0.0110, 0.0050), (0.0110, 0.0016)], "MI_Chrome", segs=40)
    lathe(b, [(0.0110, 0.0016), (0.0004, 0.0016)], "MI_KnobBlack", segs=40)
    return b.finish()


def part_lens():
    """Leuchtkappe (Farbe/Leuchten setzt Unreal), leicht gewölbt."""
    b = gx.Builder("SM_CtlLens")
    lathe(b, [(0.0103, 0.0), (0.0103, 0.0042), (0.0099, 0.0054), (0.0086, 0.0061), (0.0055, 0.0065),
              (0.0004, 0.0066)], "MI_LedWhite", segs=40)
    return b.finish()


def part_selector():
    """Wahlschalter-Knebel: schwarzer Sockel mit Griffleiste (zeigt entlang +X)."""
    b = gx.Builder("SM_CtlSelector")
    lathe(b, [(0.0128, 0.0), (0.0128, 0.0040), (0.0120, 0.0058), (0.0100, 0.0064), (0.0004, 0.0065)], "MI_KnobBlack", segs=40)
    # Griffleiste, oben schmaler, Stirnseiten gerundet angedeutet durch Fasen
    c = [[[None, None], [None, None]], [[None, None], [None, None]]]
    for ix, x in enumerate((-0.0145, 0.0145)):
        for iy, y in enumerate((-0.0042, 0.0042)):
            c[ix][iy][0] = Vector((x, y, 0.0060))
            c[ix][iy][1] = Vector((x * 0.9, y * 0.7, 0.0215))
    b.hexa(c, "MI_KnobBlack")
    return b.finish()


def part_key_barrel():
    """Schlüsselschalter: Chromzylinder mit Schlüsselkanal."""
    b = gx.Builder("SM_CtlKeyBarrel")
    lathe(b, [(0.0130, 0.0), (0.0130, 0.0030), (0.0122, 0.0058), (0.0100, 0.0074), (0.0004, 0.0076)], "MI_Chrome", segs=40)
    box(b, -0.0010, 0.0010, -0.0045, 0.0045, 0.0070, 0.0078, "MI_KnobBlack")
    return b.finish()


def part_key():
    """Steckender Schlüssel: Bart (Edelstahl) und Griff (schwarz), Griff quer zu +X."""
    b = gx.Builder("SM_CtlKey")
    box(b, -0.0013, 0.0013, -0.0040, 0.0040, 0.0074, 0.0135, "MI_Stainless")
    chamfer_box(b, -0.0030, 0.0030, -0.0110, 0.0110, 0.0135, 0.0315, 0.0025, "MI_KnobBlack")
    b.cylinder(V(-0.0035, 0.0, 0.026), V(0.0035, 0.0, 0.026), 0.0032, "MI_Chrome", segs=12)  # Ring-Öse
    return b.finish()


def part_mushroom_head():
    """Pilzkopf des Not-Halt-Tasters (Ø 40 mm), Farbe setzt Unreal."""
    b = gx.Builder("SM_CtlMushroomHead")
    lathe(b, [(0.0060, 0.0), (0.0060, 0.0075), (0.0185, 0.0090), (0.0200, 0.0115), (0.0195, 0.0150),
              (0.0165, 0.0195), (0.0100, 0.0225), (0.0004, 0.0235)], "MI_LedRed", segs=48)
    return b.finish()


def part_mushroom_collar():
    """Schutzkragen und gelbes Hinweisschild des Not-Halt-Tasters."""
    b = gx.Builder("SM_CtlMushroomCollar")
    lathe(b, [(0.0340, 0.0), (0.0340, 0.0015), (0.0004, 0.0016)], "MI_YellowMark", segs=48)
    lathe(b, [(0.0165, 0.0016), (0.0165, 0.0085), (0.0145, 0.0100), (0.0085, 0.0100), (0.0075, 0.0090),
              (0.0075, 0.0016)], "MI_KnobBlack", segs=48)
    return b.finish()


def part_legend():
    """Beschriftungsschild unter einem Bedienelement (Text setzt Unreal), 34 x 11 mm."""
    b = gx.Builder("SM_CtlLegend")
    chamfer_box(b, -0.0055, 0.0055, -0.017, 0.017, 0.0, 0.0010, 0.0004, "MI_LegendWhite")
    return b.finish()


def part_lever_gate():
    """Fahrschalter-Gehäuse mit Kulisse (Schlitz entlang X) und Skalenstrichen."""
    b = gx.Builder("SM_CtlLeverGate")
    chamfer_box(b, -0.065, 0.065, -0.05, 0.05, 0.0, 0.036, 0.008, "MI_PanelDark")
    box(b, -0.055, 0.055, -0.040, -0.004, 0.036, 0.038, "MI_BrushedAlu")
    box(b, -0.055, 0.055, 0.004, 0.040, 0.036, 0.038, "MI_BrushedAlu")
    box(b, -0.055, 0.055, -0.004, 0.004, 0.030, 0.0365, "MI_KnobBlack")
    for k in range(6):
        x = -0.045 + k * 0.018
        box(b, x - 0.0007, x + 0.0007, 0.010, 0.030 if k % 5 == 0 else 0.022, 0.038, 0.0385, "MI_WhiteLine")
    return b.finish()


def part_lever_knob():
    """Griffkugel des Fahrschalters (Leuchten setzt Unreal)."""
    b = gx.Builder("SM_CtlLeverKnob")
    prof = [(0.0004, -0.020)]
    for k in range(1, 12):
        a = -math.pi / 2 + math.pi * k / 12
        prof.append((0.020 * math.cos(a), 0.020 * math.sin(a)))
    prof.append((0.0004, 0.020))
    lathe(b, prof, "MI_KnobBlack", segs=32)
    return b.finish()


PARTS = [part_bezel, part_lens, part_selector, part_key_barrel, part_key, part_mushroom_head, part_mushroom_collar,
         part_legend, part_lever_gate, part_lever_knob]


def main():
    gx.reset_scene()
    console = build_console()
    # weiche Sitzteile ins Pult-Mesh übernehmen (gleiches Unreal-Mesh SM_CabConsole)
    seat_soft_parts()
    bpy.ops.object.select_all(action="DESELECT")
    for o in SOFT_PARTS:
        o.select_set(True)
    console.select_set(True)
    bpy.context.view_layer.objects.active = console
    bpy.ops.object.join()
    gx.export_fbx(console, OUT)
    parts = []
    for fn in PARTS:
        obj = fn()
        gx.export_fbx(obj, OUT)
        parts.append(obj)
    prev = os.path.join(OUT, "preview")
    os.makedirs(prev, exist_ok=True)
    gx.render_preview([console], (-1.2, 0.6, 1.7), (0.3, 0.0, 0.95), os.path.join(prev, "cab_console.png"), lens=22)
    # Teile nebeneinander für die Vorschau
    for k, obj in enumerate(parts):
        obj.location = (0.0, -0.06 * k, 2.0)
        console.hide_render = True
    gx.render_preview(parts, (0.12, -0.27, 2.10), (0.0, -0.27, 2.0), os.path.join(prev, "cab_parts.png"), lens=50)


main()
