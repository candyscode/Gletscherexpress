# Lädt die verwendeten CC0-Texturen (JPG) von Poly Haven nach SourceArt\Textures.
# Standard 4K (Grafikdemo-Qualität); -Res 2k für kleinere Downloads, -Force lädt vorhandene Dateien neu.
param([string]$Res = "4k", [switch]$Force)
$dst = Join-Path (Split-Path -Parent $PSScriptRoot) "SourceArt\Textures"
New-Item -ItemType Directory -Force $dst | Out-Null
$ids = "rock_wall_10", "rock_wall_08", "worn_corrugated_iron", "concrete_wall_008", "concrete_floor_worn_001",
       "dirty_concrete", "rusty_metal_02", "metal_grate_rusty", "white_plaster_rough_01", "wood_planks",
       "snow_02", "snow_field_aerial", "metal_plate", "fabric_leather_02", "asphalt_snow",
       "granite_tile", "brown_planks_05", "anti_skid_tiles", "floor_tiles_06"
foreach ($id in $ids) {
    $f = Invoke-RestMethod "https://api.polyhaven.com/files/$id"
    foreach ($m in @{ Diffuse = "diff"; nor_dx = "nor"; arm = "arm" }.GetEnumerator()) {
        $out = Join-Path $dst ("T_{0}_{1}.jpg" -f $id, $m.Value)
        if ($Force -or -not (Test-Path $out)) {
            $url = $f.($m.Key).$Res.jpg.url
            if (-not $url) { $url = $f.($m.Key).'2k'.jpg.url }
            Invoke-WebRequest -Uri $url -OutFile $out -UseBasicParsing
            "{0,-48} {1,8:N1} MB" -f (Split-Path $out -Leaf), ((Get-Item $out).Length / 1MB)
        }
    }
}
