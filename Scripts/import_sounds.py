# Importiert SourceArt/Sounds/*.wav nach /Game/Art/Sounds; Fahr- und Antriebsgeräusch als Schleife.
import os
import unreal

PROJECT_DIR = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
SRC = os.path.join(PROJECT_DIR, "SourceArt", "Sounds")
DST = "/Game/Art/Sounds"
LOOPS = {"SW_Rolling", "SW_Hum", "SW_AmbTunnel", "SW_AmbCabin", "SW_SprechRuf", "SW_SprechNotruf"}

tasks = []
for f in sorted(os.listdir(SRC)):
    if f.lower().endswith(".wav"):
        t = unreal.AssetImportTask()
        t.filename = os.path.join(SRC, f)
        t.destination_path = DST
        t.automated = True
        t.replace_existing = True
        t.save = False
        tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    name = os.path.splitext(os.path.basename(t.filename))[0]
    wave = unreal.load_asset(DST + "/" + name)
    if wave is None:
        unreal.log_warning("Ton fehlt nach Import: " + name)
        continue
    wave.set_editor_property("looping", name in LOOPS)
    unreal.EditorAssetLibrary.save_loaded_asset(wave)
unreal.log("Ton-Import fertig: %d Dateien" % len(tasks))
