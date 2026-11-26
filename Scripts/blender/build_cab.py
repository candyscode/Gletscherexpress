# Fahrstandspult (Kommandostand) des Gletscherexpress, nach Foto References/fahrstand.jpg.
# Statische Geometrie: Pulttisch, Alu-Tasterplatte, HMI, Gegensprechstelle, Monitorarm, FREY-Monitorfuß, Sitz.
# Bewegliche/beleuchtete Bedienelemente werden in Unreal ergänzt (siehe GECabConsole.cpp).
# Ursprung: Kabinenboden unter der Pultvorderkante, X zum Bug, Z oben.
# Positionen sind in UNREAL-Koordinaten angegeben (Y nach rechts); Blender-Y = -Unreal-Y (FBX-Spiegelung).
import math
import os
import sys

from mathutils import Matrix, Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gx_blender as gx  # noqa: E402

OUT = sys.argv[sys.argv.index("--") + 1] if "--" in sys.argv else os.path.join(os.getcwd(), "out")
DESK_Z = 0.92


def V(x, y_ue, z):
    return Vector((x, -y_ue, z))


def box(b, x0, x1, y0, y1, z0, z1, mat, rot=None):
    b.box(V((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2), (x1 - x0, abs(y1 - y0), z1 - z0), mat, rot)


def build_console():
    b = gx.Builder("SM_CabConsole")
    # Pulttisch (Schichtstoff gesprenkelt) mit dunkler Kantenleiste
    box(b, 0.0, 0.66, -0.98, 0.98, DESK_Z - 0.035, DESK_Z, "MI_DeskSpeckle")
    box(b, -0.015, 0.0, -0.98, 0.98, DESK_Z - 0.045, DESK_Z + 0.002, "MI_FrameBlack")
    # Unterbau: Seitenschränke, Kniebereich, Sockel
    for (y0, y1) in ((-0.98, -0.40), (0.40, 0.98)):
        box(b, 0.03, 0.62, y0, y1, 0.06, DESK_Z - 0.035, "MI_TrainGrey")
        box(b, 0.025, 0.03, y0 + 0.02, y1 - 0.02, 0.10, DESK_Z - 0.08, "MI_FrameBlack")   # Schranktür-Fuge
    box(b, 0.45, 0.62, -0.40, 0.40, 0.06, DESK_Z - 0.035, "MI_TrainGrey")
    box(b, 0.03, 0.62, -0.98, 0.98, 0.0, 0.06, "MI_FrameBlack")
    b.cylinder(V(0.25, -0.38, 0.14), V(0.25, 0.38, 0.14), 0.018, "MI_Stainless", segs=10)    # Fußstütze
    # Alu-Tasterplatte (eingelassen) mit Schrauben
    box(b, 0.10, 0.44, -0.66, 0.42, DESK_Z, DESK_Z + 0.004, "MI_BrushedAlu")
    for x in (0.115, 0.425):
        for y in (-0.645, -0.12, 0.405):
            b.cylinder(V(x, y, DESK_Z + 0.004), V(x, y, DESK_Z + 0.006), 0.004, "MI_Stainless", segs=8)
    # HMI (Touch-Bediengerät) in der Plattenmitte
    box(b, 0.19, 0.34, -0.17, 0.09, DESK_Z + 0.004, DESK_Z + 0.022, "MI_FrameBlack")
    box(b, 0.205, 0.325, -0.155, 0.075, DESK_Z + 0.022, DESK_Z + 0.024, "MI_Screen")
    # Gegensprechstelle rechts (Gehäuse, Display, Lautsprecher); Tasten und Notruflampe setzt Unreal (GECabControls)
    box(b, 0.12, 0.42, 0.62, 0.84, DESK_Z, DESK_Z + 0.02, "MI_TrainGrey")
    box(b, 0.31, 0.40, 0.67, 0.81, DESK_Z + 0.02, DESK_Z + 0.022, "MI_FrameBlack")
    for k in range(7):  # Lautsprecherschlitze
        box(b, 0.32 + k * 0.012, 0.326 + k * 0.012, 0.68, 0.80, DESK_Z + 0.022, DESK_Z + 0.0225, "MI_Rubber")
    box(b, 0.235, 0.285, 0.665, 0.815, DESK_Z + 0.02, DESK_Z + 0.022, "MI_FrameBlack")
    box(b, 0.24, 0.28, 0.67, 0.81, DESK_Z + 0.022, DESK_Z + 0.023, "MI_Screen")
    # Kameramonitor am Gelenkarm (links)
    b.cylinder(V(0.52, -0.60, DESK_Z), V(0.52, -0.60, DESK_Z + 0.12), 0.022, "MI_GalvSteel", segs=10)
    b.cylinder(V(0.52, -0.60, DESK_Z + 0.12), V(0.42, -0.60, DESK_Z + 0.20), 0.018, "MI_GalvSteel", segs=10)
    # Monitorgehäuse und Bild setzt Unreal (Bildschirm-Ebene mit Rahmen)
    # Fuß des FREY-Monitors (rechts der Mitte)
    b.box(V(0.52, 0.30, DESK_Z + 0.01), (0.16, 0.22, 0.02), "MI_FrameBlack")
    b.cylinder(V(0.52, 0.30, DESK_Z + 0.02), V(0.50, 0.30, DESK_Z + 0.16), 0.025, "MI_FrameBlack", segs=10)
    # Fahrersitz
    b.cylinder(V(-0.55, 0.0, 0.0), V(-0.55, 0.0, 0.44), 0.05, "MI_GalvSteel", segs=12)
    b.cylinder(V(-0.55, 0.0, 0.0), V(-0.55, 0.0, 0.02), 0.28, "MI_FrameBlack", segs=16)
    box(b, -0.80, -0.32, -0.24, 0.24, 0.44, 0.54, "MI_Rubber")
    back = Matrix.Rotation(math.radians(12), 3, "Y")
    b.box(V(-0.84, 0.0, 0.88), (0.08, 0.46, 0.62), "MI_Rubber", back)
    for y in (-0.27, 0.27):
        box(b, -0.70, -0.40, y - 0.03, y + 0.03, 0.66, 0.70, "MI_Rubber")
        box(b, -0.70, -0.66, y - 0.015, y + 0.015, 0.54, 0.66, "MI_GalvSteel")
    return b.finish()


def main():
    gx.reset_scene()
    obj = build_console()
    gx.export_fbx(obj, OUT)
    prev = os.path.join(OUT, "preview")
    os.makedirs(prev, exist_ok=True)
    gx.render_preview([obj], (-1.2, 0.6, 1.7), (0.3, 0.0, 0.95), os.path.join(prev, "cab_console.png"), lens=22)


main()
