# Laedt Lifte und Pisten um die Bergstation aus OpenStreetMap (Overpass API, ODbL, (c) OpenStreetMap-Mitwirkende)
# nach SourceArt\Terrain\osm\skiarea.json (nicht im Git). Genutzt von Scripts\blender\build_skiarea.py (Lifte)
# und build_terrain.py (Pisten als Vertex-Farbe). Der Hauptserver ist oft ausgelastet -> Spiegelserver der Reihe nach.
. "$PSScriptRoot\common.ps1"
$dir = Join-Path $ProjectRoot "SourceArt\Terrain\osm"
New-Item -ItemType Directory -Force $dir | Out-Null
$out = Join-Path $dir "skiarea.json"
$query = '[out:json][timeout:60];(way["aerialway"](46.88,10.82,46.96,10.94);way["piste:type"="downhill"](46.88,10.82,46.96,10.94);relation["piste:type"="downhill"](46.88,10.82,46.96,10.94););out body;>;out skel qt;'
$servers = "https://overpass-api.de/api/interpreter", "https://maps.mail.ru/osm/tools/overpass/api/interpreter", "https://overpass.kumi.systems/api/interpreter"
foreach ($s in $servers) {
    try {
        Invoke-WebRequest -Uri $s -Method Post -Body @{ data = $query } -UserAgent "GletscherexpressSim/1.0" -OutFile $out -TimeoutSec 120 -UseBasicParsing
        $head = Get-Content $out -TotalCount 1
        if ($head -match '^\s*\{') { Write-Host "OSM-Daten geladen von $s"; exit 0 }
        Write-Host "Keine JSON-Antwort von $s"
    } catch {
        Write-Host "Fehler bei ${s}: $($_.Exception.Message)"
    }
}
throw "Overpass nicht erreichbar"
