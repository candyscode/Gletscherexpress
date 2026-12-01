# Importiert alle FBX aus SourceArt/Meshes nach /Game/Art/Meshes, aktiviert Nanite (außer transluzenten/
# kleinen bewegten Teilen) und ordnet Materialien über die Slot-Namen (= Namen der Materialinstanzen) zu.
import os
import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT_DIR, "SourceArt", "Meshes")
DST = "/Game/Art/Meshes"
MAT_DST = "/Game/Art/Materials"
NO_NANITE = {"SM_TrainGlass", "SM_TrainDoor", "SM_CabDoor", "SM_ExitDoorLeaf", "SM_GateBoom", "SM_GatePicket", "SM_GateLed"}

AT = unreal.AssetToolsHelpers.get_asset_tools()
EAL = unreal.EditorAssetLibrary


def import_fbx(path):
    # Vorhandenes Mesh vorher löschen: der FBX-Reimport behält sonst die ALTE Materialslot-Liste,
    # und neue Teile bekämen Materialien über verschobene Indizes (falsche Oberflächen).
    target = DST + "/" + os.path.splitext(os.path.basename(path))[0]
    if EAL.does_asset_exist(target):
        EAL.delete_asset(target)
    task = unreal.AssetImportTask()
    task.filename = path
    task.destination_path = DST
    task.automated = True
    task.replace_existing = True
    task.save = False
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = False
    ui.import_materials = False
    ui.import_textures = False
    ui.import_animations = False
    ui.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    data = ui.static_mesh_import_data
    data.combine_meshes = True
    data.generate_lightmap_u_vs = False
    data.auto_generate_collision = False
    data.remove_degenerates = True
    data.convert_scene = True
    data.force_front_x_axis = False
    # Vertex-Farben übernehmen (Gelände: Piste/Gletscher/Fels als Masken); Vorgabe wäre "Ignorieren"
    data.vertex_color_import_option = unreal.VertexColorImportOption.REPLACE
    task.options = ui
    AT.import_asset_tasks([task])


def configure(name):
    mesh = unreal.load_asset(DST + "/" + name)
    if mesh is None:
        unreal.log_error("Mesh fehlt nach Import: " + name)
        return
    for i, sm in enumerate(mesh.get_editor_property("static_materials")):
        slot = str(sm.get_editor_property("material_slot_name"))
        mi = unreal.load_asset(MAT_DST + "/" + slot)
        if mi is None:
            unreal.log_warning("%s: kein Material fuer Slot %s" % (name, slot))
            continue
        mesh.set_material(i, mi)
    settings = mesh.get_editor_property("nanite_settings")
    settings.set_editor_property("enabled", name not in NO_NANITE)
    # Raytracing (Schatten, Lumen-Treffer) nutzt das Fallback-Netz: volle Auflösung, sonst werfen die vereinfachten
    # Dreiecke kantige Eigenschatten auf Fels und Röhre (dunkle Vielecke)
    for prop, val in (("fallback_target", getattr(unreal.NaniteFallbackTarget, "PERCENT_TRIANGLES", None)),
                      ("fallback_percent_triangles", 1.0), ("fallback_relative_error", 0.0),
                      ("keep_percent_triangles", 1.0)):
        if val is None:
            continue
        try:
            settings.set_editor_property(prop, val)
        except Exception as exc:
            unreal.log_warning("Nanite-Einstellung %s nicht gesetzt: %s" % (prop, exc))
    try:
        unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).set_nanite_settings(mesh, settings, True)
    except Exception:
        mesh.set_editor_property("nanite_settings", settings)
    # Kollision: Dreiecksnetz direkt verwenden (Treppen, Wände, Zug begehbar bzw. blockierend)
    body = mesh.get_editor_property("body_setup")
    if body is not None:
        body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    else:
        unreal.log_warning("%s: kein BodySetup fuer Kollision" % name)
    box = mesh.get_bounding_box()
    unreal.log("MESHINFO %s min=(%.0f %.0f %.0f) max=(%.0f %.0f %.0f) nanite=%s" % (
        name, box.min.x, box.min.y, box.min.z, box.max.x, box.max.y, box.max.z, name not in NO_NANITE))
    EAL.save_loaded_asset(mesh)


def main():
    unreal.SystemLibrary.execute_console_command(None, "Interchange.FeatureFlags.Import.FBX False")
    names = []
    for f in sorted(os.listdir(SRC)):
        if f.lower().endswith(".fbx"):
            import_fbx(os.path.join(SRC, f))
            names.append(os.path.splitext(f)[0])
    for n in names:
        configure(n)
    # Nicht mehr erzeugte Meshes entfernen
    for path in EAL.list_assets(DST, recursive=False):
        base = path.split("/")[-1].split(".")[0]
        if base.startswith("SM_") and base not in names:
            EAL.delete_asset(path)
            unreal.log("Veraltetes Mesh entfernt: " + base)
    # Von einem Import automatisch angelegte Materialien im Mesh-Ordner entfernen
    for path in EAL.list_assets(DST, recursive=True):
        asset = unreal.load_asset(path)
        if isinstance(asset, (unreal.Material, unreal.MaterialInstance, unreal.Texture)):
            EAL.delete_asset(path)
    unreal.log("Mesh-Import fertig: %d Meshes" % len(names))


main()
