# Diagnose: Kompression/sRGB/Größe von Texturen aus Fab-Paketen -> Saved/inspect_assets.txt
import os
import unreal
EAL = unreal.EditorAssetLibrary
out = []
for root in ["/Game/AutomotiveWinterScene/Megascans/Surfaces"]:
    for p in EAL.list_assets(root, recursive=True, include_folder=False):
        t = unreal.load_asset(p)
        if isinstance(t, unreal.Texture2D):
            out.append("%s %s srgb=%s %dx%d" % (p.split(".")[0], t.get_editor_property("compression_settings"),
                       t.get_editor_property("srgb"), t.blueprint_get_size_x(), t.blueprint_get_size_y()))
        elif isinstance(t, unreal.MaterialInstance):
            out.append("MI %s parent=%s" % (p.split(".")[0], t.get_editor_property("parent").get_path_name()))
# Wofür die Pakete ihre Flächen nutzen: Materialinstanzen mit diesen Texturen
for p in EAL.list_assets("/Game/AutomotiveWinterScene/Material", recursive=True, include_folder=False):
    out.append("MAT " + p.split(".")[0])
dst = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()), "inspect_assets.txt")
with open(dst, "w", encoding="utf-8") as fh:
    fh.write("\n".join(out))
