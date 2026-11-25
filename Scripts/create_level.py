# Erzeugt das Hauptlevel des Gletscherexpress-Simulators.
# Aufruf: Scripts\make_level.ps1 (UnrealEditor-Cmd -run=pythonscript)
import unreal

MAP_PATH = "/Game/Maps/Gletscherexpress"


def main():
    level_subsystem = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

    if unreal.EditorAssetLibrary.does_asset_exist(MAP_PATH):
        unreal.EditorAssetLibrary.delete_asset(MAP_PATH)

    if not level_subsystem.new_level(MAP_PATH):
        raise RuntimeError("Level konnte nicht angelegt werden: " + MAP_PATH)

    # Strecke mit Stationen, Zügen und Steuerung (alles in C++ aufgebaut)
    railway = actor_subsystem.spawn_actor_from_class(unreal.GERailwayActor, unreal.Vector(0, 0, 0))
    railway.set_actor_label("Gletscherexpress")

    # Startpunkt in der Talstation
    start = actor_subsystem.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(-2700, 600, 400))
    start.set_actor_label("Start_Talstation")

    level_subsystem.save_current_level()
    unreal.log("Level gespeichert: " + MAP_PATH)


main()
