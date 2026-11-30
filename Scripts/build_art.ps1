# Erzeugt alle Modelle in Blender neu, erzeugt die Töne, aktualisiert die Materialbibliothek und importiert nach Unreal.
# Voraussetzung: Texturen in SourceArt\Textures (Scripts\fetch_textures.ps1), Blender 5.x, Python 3.12.
param([switch]$SkipBlender, [switch]$SkipSounds)
. "$PSScriptRoot\common.ps1"
$blender = Get-ChildItem "C:\Program Files\Blender Foundation\Blender*\blender.exe" | Sort-Object FullName -Descending | Select-Object -First 1
$meshes = Join-Path $ProjectRoot "SourceArt\Meshes"
if (-not $SkipBlender) {
    # Schilder-Atlas (Plakate, Wegweiser) vor den Modellen: build_world.py liest dessen UV-Layout
    & (Join-Path $env:LOCALAPPDATA "Programs\Python\Python312\python.exe") (Join-Path $PSScriptRoot "make_signs.py")
    foreach ($s in "build_train.py", "build_cab.py", "build_world.py", "build_terrain.py", "build_skiarea.py") {
        & $blender.FullName -b --factory-startup -P (Join-Path $PSScriptRoot "blender\$s") -- $meshes
        if ($LASTEXITCODE -ne 0) { throw "Blender-Skript $s fehlgeschlagen" }
    }
}
if (-not $SkipSounds) {
    $py = Join-Path $env:LOCALAPPDATA "Programs\Python\Python312\python.exe"
    & $py (Join-Path $PSScriptRoot "make_sounds.py")
    # echte Aufnahmen (BigSoundBank, CC0) ersetzen einzelne synthetische Toene, falls geladen (fetch_sounds.ps1)
    & $py (Join-Path $PSScriptRoot "library_sounds.py")
    # Durchsagen: freie Piper-Stimmen (Docs/Lizenzen.md), ohne Stimmmodelle Ersatz per Windows-Sprachausgabe
    if (Test-Path (Join-Path $ProjectRoot "SourceArt\Voices\de_DE-thorsten-high.onnx")) {
        & $py (Join-Path $PSScriptRoot "make_announcements_piper.py")
    } else {
        & "$PSScriptRoot\make_announcements.ps1"
    }
    & $py (Join-Path $PSScriptRoot "process_announcements.py")
}
& "$PSScriptRoot\editor_python.ps1" create_materials.py
& "$PSScriptRoot\editor_python.ps1" import_meshes.py
& "$PSScriptRoot\editor_python.ps1" import_sounds.py
