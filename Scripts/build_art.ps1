# Erzeugt alle Modelle in Blender neu, aktualisiert die Materialbibliothek und importiert nach Unreal.
# Voraussetzung: Texturen in SourceArt\Textures (Scripts\fetch_textures.ps1), Blender 5.x installiert.
param([switch]$SkipBlender)
. "$PSScriptRoot\common.ps1"
$blender = Get-ChildItem "C:\Program Files\Blender Foundation\Blender*\blender.exe" | Sort-Object FullName -Descending | Select-Object -First 1
$meshes = Join-Path $ProjectRoot "SourceArt\Meshes"
if (-not $SkipBlender) {
    foreach ($s in "build_train.py", "build_world.py") {
        & $blender.FullName -b --factory-startup -P (Join-Path $PSScriptRoot "blender\$s") -- $meshes
        if ($LASTEXITCODE -ne 0) { throw "Blender-Skript $s fehlgeschlagen" }
    }
}
& "$PSScriptRoot\editor_python.ps1" create_materials.py
& "$PSScriptRoot\editor_python.ps1" import_meshes.py
