# Hilfsbibliothek für die prozedurale Modellierung in Blender (headless).
# Koordinaten in Metern: X entlang Strecke (bergwärts), Y seitlich (links), Z oben.
import math
import os

import bmesh
import bpy
from mathutils import Matrix, Vector

SIN_A = 1100.0 / 3786.0
COS_A = math.sqrt(1.0 - SIN_A * SIN_A)
ALPHA = math.asin(SIN_A)

# Vorschaufarben (nur für Blender-Renderings; in Unreal werden die Materialien per Namen zugeordnet)
PREVIEW_COLORS = {
    "MI_TrainPaint": (0.05, 0.055, 0.065, 1),
    "MI_TrainGlass": (0.2, 0.3, 0.35, 0.4),
    "MI_FrameBlack": (0.01, 0.01, 0.01, 1),
    "MI_Interior": (0.6, 0.6, 0.58, 1),
    "MI_InteriorFloor": (0.2, 0.2, 0.22, 1),
    "MI_Stainless": (0.8, 0.8, 0.8, 1),
    "MI_Rubber": (0.03, 0.03, 0.03, 1),
    "MI_Bogie": (0.07, 0.07, 0.08, 1),
    "MI_TrainGrey": (0.2, 0.21, 0.22, 1),
    "MI_TrainRoof": (0.12, 0.12, 0.13, 1),
    "MI_DeskSpeckle": (0.58, 0.52, 0.44, 1),
    "MI_BrushedAlu": (0.65, 0.66, 0.67, 1),
    "MI_GatePedestal": (0.45, 0.46, 0.48, 1),
    "MI_LedRed": (1, 0.1, 0.1, 1),
    "MI_WhiteLine": (0.95, 0.95, 0.95, 1),
    "MI_LedWarm": (1.0, 0.6, 0.2, 1),
    "MI_LedWhite": (1, 1, 1, 1),
    "MI_LedGreen": (0.1, 1, 0.4, 1),
    "MI_LampTunnel": (1, 0.9, 0.7, 1),
    "MI_Screen": (0.2, 0.35, 0.6, 1),
    "MI_YellowMark": (0.95, 0.75, 0.05, 1),
    "MI_Cable": (0.02, 0.02, 0.02, 1),
    "MI_GalvSteel": (0.55, 0.56, 0.57, 1),
    "MI_RopeSteel": (0.35, 0.35, 0.35, 1),
    "MI_Rock": (0.35, 0.33, 0.3, 1),
    "MI_RockDark": (0.25, 0.24, 0.23, 1),
    "MI_Corrugated": (0.55, 0.55, 0.52, 1),
    "MI_Concrete": (0.5, 0.5, 0.48, 1),
    "MI_ConcreteSteps": (0.55, 0.55, 0.5, 1),
    "MI_TrackBed": (0.3, 0.28, 0.25, 1),
    "MI_RustySteel": (0.3, 0.2, 0.15, 1),
    "MI_Grating": (0.4, 0.4, 0.4, 1),
    "MI_Plaster": (0.9, 0.9, 0.88, 1),
    "MI_Wood": (0.6, 0.42, 0.25, 1),
}


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def get_material(name):
    mat = bpy.data.materials.get(name)
    if mat is None:
        mat = bpy.data.materials.new(name)
        mat.diffuse_color = PREVIEW_COLORS.get(name, (0.5, 0.5, 0.5, 1))
    return mat


def track_point(u, y, h):
    """Punkt im geneigten Streckensystem: u entlang Gleis, h senkrecht zur Gleisebene -> waagrechtes System."""
    return Vector((u * COS_A - h * SIN_A, y, u * SIN_A + h * COS_A))


def shear_point(u, y, z):
    """Gescherte Fahrzeugkoordinate: u entlang Gleis, z lotrecht über der Schienenlinie."""
    return Vector((u * COS_A, y, z + u * SIN_A))


class Builder:
    """Sammelt Geometrie in einem bmesh, Materialien per Name."""

    def __init__(self, name):
        self.name = name
        self.bm = bmesh.new()
        self.mats = []

    def mat(self, name):
        if name not in self.mats:
            self.mats.append(name)
        return self.mats.index(name)

    # --- Grundbausteine -------------------------------------------------------
    def face(self, pts, mat, smooth=False):
        verts = [self.bm.verts.new(p) for p in pts]
        try:
            f = self.bm.faces.new(verts)
        except ValueError:
            return None
        f.material_index = self.mat(mat)
        f.smooth = smooth
        return f

    def face_rev(self, pts, mat, smooth=False):
        return self.face(list(reversed(pts)), mat, smooth)

    def quad_both(self, pts, mat):
        self.face(pts, mat)
        self.face_rev(pts, mat)

    def box(self, center, size, mat, rot=None):
        c = Vector(center)
        sx, sy, sz = size
        r = rot if rot is not None else Matrix.Identity(3)

        def v(ix, iy, iz):
            return c + r @ Vector(((ix - 0.5) * sx, (iy - 0.5) * sy, (iz - 0.5) * sz))

        faces = [
            [(0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0)],
            [(1, 0, 0), (1, 1, 0), (1, 1, 1), (1, 0, 1)],
            [(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)],
            [(0, 1, 0), (0, 1, 1), (1, 1, 1), (1, 1, 0)],
            [(0, 0, 0), (0, 1, 0), (1, 1, 0), (1, 0, 0)],
            [(0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)],
        ]
        for f in faces:
            self.face([v(*i) for i in f], mat)

    def hexa(self, corners, mat):
        """Beliebiger Quader aus 8 Ecken corners[ix][iy][iz] (Index-Bits wie box)."""
        faces = [
            [(0, 0, 0), (0, 0, 1), (0, 1, 1), (0, 1, 0)],
            [(1, 0, 0), (1, 1, 0), (1, 1, 1), (1, 0, 1)],
            [(0, 0, 0), (1, 0, 0), (1, 0, 1), (0, 0, 1)],
            [(0, 1, 0), (0, 1, 1), (1, 1, 1), (1, 1, 0)],
            [(0, 0, 0), (0, 1, 0), (1, 1, 0), (1, 0, 0)],
            [(0, 0, 1), (1, 0, 1), (1, 1, 1), (0, 1, 1)],
        ]
        for f in faces:
            self.face([corners[i[0]][i[1]][i[2]] for i in f], mat)

    def sheared_box(self, u0, u1, y0, y1, z0, z1, mat):
        corners = [[[shear_point(u, y, z) for z in (z0, z1)] for y in (y0, y1)] for u in (u0, u1)]
        self.hexa(corners, mat)

    def track_box(self, u0, u1, y0, y1, h0, h1, mat):
        corners = [[[track_point(u, y, h) for h in (h0, h1)] for y in (y0, y1)] for u in (u0, u1)]
        self.hexa(corners, mat)

    def cylinder(self, p0, p1, radius, mat, segs=12, caps=True, smooth=True):
        p0 = Vector(p0)
        p1 = Vector(p1)
        d = (p1 - p0).normalized()
        helper = Vector((0, 0, 1)) if abs(d.z) < 0.9 else Vector((1, 0, 0))
        u = d.cross(helper).normalized()
        v = d.cross(u).normalized()
        # u x v muss d ergeben (rechtshändig)
        if u.cross(v).dot(d) < 0:
            v = -v
        ring0 = []
        ring1 = []
        for i in range(segs):
            a = 2 * math.pi * i / segs
            off = (u * math.cos(a) + v * math.sin(a)) * radius
            ring0.append(self.bm.verts.new(p0 + off))
            ring1.append(self.bm.verts.new(p1 + off))
        mi = self.mat(mat)
        for i in range(segs):
            j = (i + 1) % segs
            f = self.bm.faces.new([ring0[i], ring0[j], ring1[j], ring1[i]])
            f.material_index = mi
            f.smooth = smooth
        if caps:
            f = self.bm.faces.new(list(ring1))
            f.material_index = mi
            f = self.bm.faces.new(list(reversed(ring0)))
            f.material_index = mi

    def polyline_tube(self, pts, radius, mat, segs=8):
        for a, b in zip(pts[:-1], pts[1:]):
            self.cylinder(a, b, radius, mat, segs=segs, caps=False)

    def grid(self, rows, mat_fn, smooth=False, close=False):
        """Fläche aus Punkt-Zeilen rows[i][j] mit gemeinsamen Ecken (für glatte Schattierung).
        Flächen (i,j)->(i+1,j)->(i+1,j+1)->(i,j+1). mat_fn(i,j) -> Materialname oder None."""
        verts = [[self.bm.verts.new(p) for p in row] for row in rows]
        n = len(rows[0])
        jmax = n if close else n - 1
        for i in range(len(rows) - 1):
            for j in range(jmax):
                m = mat_fn(i, j)
                if m is None:
                    continue
                jn = (j + 1) % n
                f = self.bm.faces.new([verts[i][j], verts[i + 1][j], verts[i + 1][jn], verts[i][jn]])
                f.material_index = self.mat(m)
                f.smooth = smooth
        return verts

    def add_object_mesh(self, obj, transform_fn, mat):
        """Übernimmt die ausgewertete Geometrie eines Objekts (z. B. Text) mit Punkt-Abbildung."""
        dg = bpy.context.evaluated_depsgraph_get()
        ev = obj.evaluated_get(dg)
        mesh = ev.to_mesh()
        mw = obj.matrix_world
        mi = self.mat(mat)
        vmap = {}
        for v in mesh.vertices:
            vmap[v.index] = self.bm.verts.new(transform_fn(mw @ v.co))
        for poly in mesh.polygons:
            try:
                f = self.bm.faces.new([vmap[i] for i in poly.vertices])
            except ValueError:
                continue
            f.material_index = mi
            f.smooth = True
        ev.to_mesh_clear()

    # --- Abschluss ------------------------------------------------------------
    def finish(self, uv_scale=1.0):
        bm = self.bm
        bm.normal_update()
        uv = bm.loops.layers.uv.verify()
        for f in bm.faces:
            n = f.normal
            ax = max(range(3), key=lambda k: abs(n[k]))
            for loop in f.loops:
                co = loop.vert.co
                if ax == 0:
                    loop[uv].uv = (co.y * uv_scale, co.z * uv_scale)
                elif ax == 1:
                    loop[uv].uv = (co.x * uv_scale, co.z * uv_scale)
                else:
                    loop[uv].uv = (co.x * uv_scale, co.y * uv_scale)
        mesh = bpy.data.meshes.new(self.name)
        bm.to_mesh(mesh)
        bm.free()
        for m in self.mats:
            mesh.materials.append(get_material(m))
        obj = bpy.data.objects.new(self.name, mesh)
        bpy.context.scene.collection.objects.link(obj)
        return obj


def export_fbx(obj, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    path = os.path.join(out_dir, obj.name + ".fbx")
    bpy.ops.export_scene.fbx(
        filepath=path,
        use_selection=True,
        object_types={"MESH"},
        apply_unit_scale=True,
        apply_scale_options="FBX_SCALE_NONE",
        axis_forward="X",
        axis_up="Z",
        mesh_smooth_type="FACE",
        add_leaf_bones=False,
        use_mesh_modifiers=True,
        bake_space_transform=False,
    )
    print("FBX exportiert:", path, "Polygone:", len(obj.data.polygons))
    return path


def render_preview(objs, cam_loc, cam_target, path, lens=30, res=(1280, 720)):
    scene = bpy.context.scene
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.render.resolution_x, scene.render.resolution_y = res
    scene.render.film_transparent = False
    world = bpy.data.worlds.new("W") if scene.world is None else scene.world
    scene.world = world
    world.color = (0.12, 0.12, 0.13)
    cam_data = bpy.data.cameras.new("PreviewCam")
    cam_data.lens = lens
    cam_data.clip_end = 2000
    cam = bpy.data.objects.new("PreviewCam", cam_data)
    scene.collection.objects.link(cam)
    cam.location = Vector(cam_loc)
    direction = Vector(cam_target) - cam.location
    cam.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
    scene.camera = cam
    hidden = []
    for o in scene.objects:
        if o.type == "MESH" and o not in objs:
            o.hide_render = True
            hidden.append(o)
    scene.render.filepath = path
    bpy.ops.render.render(write_still=True)
    for o in hidden:
        o.hide_render = False
    bpy.data.objects.remove(cam)
