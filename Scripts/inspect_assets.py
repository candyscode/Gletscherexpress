# Diagnose: exportiert den Lack-Farbverlauf der City-Sample-Fahrzeuge als Bild -> Saved/CarPaint_Gradient.tga
import os
import unreal
sav = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())
for name, path in [("CarPaint_Gradient", "/Game/CitySampleVehicles/Texture/Gradient/CarPaint_Gradient")]:
    tex = unreal.load_asset(path)
    task = unreal.AssetExportTask()
    task.object = tex
    task.filename = os.path.join(sav, name + ".tga")
    task.automated = True
    task.replace_identical = True
    task.prompt = False
    ok = unreal.Exporter.run_asset_export_task(task)
    unreal.log("export %s %s %dx%d" % (name, ok, tex.blueprint_get_size_x(), tex.blueprint_get_size_y()))
