# Listet Static Meshes, Decal-Materialien und Blueprints der von Fab hinzugefügten Pakete mit Abmessungen (cm),
# damit sie maßstabsgerecht platziert werden können. Ausgabe: Saved/fab_assets.txt
import os
import unreal

ROOTS = ["/Game/Iceland_Environment", "/Game/NY_Subway", "/Game/Scene_Warehouse", "/Game/Fab", "/Game/AutomotiveWinterScene", "/Game/CitySampleVehicles", "/Game/Megaplant_Library", "/Game/MetroMaintenanceStation", "/Game/SimpleRocks", "/Game/Wooden_Pallet"]
EAL = unreal.EditorAssetLibrary
out = []
for root in ROOTS:
    for path in EAL.list_assets(root, recursive=True, include_folder=False):
        data = EAL.find_asset_data(path)
        cls = str(data.asset_class_path.asset_name)
        if cls == "StaticMesh":
            mesh = unreal.load_asset(path)
            box = mesh.get_bounding_box()
            size = box.max - box.min
            mats = [str(m.get_editor_property("material_interface").get_name()) if m.get_editor_property("material_interface") else "-"
                    for m in mesh.get_editor_property("static_materials")]
            nanite = mesh.get_editor_property("nanite_settings").get_editor_property("enabled")
            out.append("MESH %s size=(%.0f %.0f %.0f) min=(%.0f %.0f %.0f) nanite=%s mats=%s" % (
                path.split(".")[0], size.x, size.y, size.z, box.min.x, box.min.y, box.min.z, nanite, ",".join(mats)))
        elif cls in ("MaterialInstanceConstant", "Material") and "Decal" in path:
            out.append("DECAL %s" % path.split(".")[0])
        elif cls == "Blueprint":
            out.append("BP %s" % path.split(".")[0])
        elif cls == "World":
            out.append("MAP %s" % path.split(".")[0])
dst = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "fab_assets.txt")
with open(dst, "w", encoding="utf-8") as fh:
    fh.write("\n".join(out))
unreal.log("Fab-Liste: %d Einträge -> %s" % (len(out), dst))
