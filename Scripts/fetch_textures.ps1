# Lädt die verwendeten CC0-Texturen (2K, JPG) von Poly Haven nach SourceArt\Textures.
$dst = Join-Path (Split-Path -Parent $PSScriptRoot) "SourceArt\Textures"
New-Item -ItemType Directory -Force $dst | Out-Null
$ids = "rock_wall_10", "rock_wall_08", "worn_corrugated_iron", "concrete_wall_008", "concrete_floor_worn_001",
       "dirty_concrete", "rusty_metal_02", "metal_grate_rusty", "white_plaster_rough_01", "wood_planks"
foreach ($id in $ids) {
    $f = Invoke-RestMethod "https://api.polyhaven.com/files/$id"
    foreach ($m in @{ Diffuse = "diff"; nor_dx = "nor"; arm = "arm" }.GetEnumerator()) {
        $out = Join-Path $dst ("T_{0}_{1}.jpg" -f $id, $m.Value)
        if (-not (Test-Path $out)) { Invoke-WebRequest -Uri $f.($m.Key).'2k'.jpg.url -OutFile $out -UseBasicParsing }
    }
}
