# Laedt Lifte und Pisten um die Bergstation aus OpenStreetMap (Overpass API, ODbL, (c) OpenStreetMap-Mitwirkende)
# nach SourceArt\Terrain\osm\skiarea.json (nicht im Git). Genutzt von Scripts\blender\build_skiarea.py (Lifte)
# und build_terrain.py (Pisten als Vertex-Farbe). Der Hauptserver ist oft ausgelastet -> Spiegelserver der Reihe nach.
. "$PSScriptRoot\common.ps1"
$dir = Join-Path $ProjectRoot "SourceArt\Terrain\osm"
New-Item -ItemType Directory -Force $dir | Out-Null
$out = Join-Path $dir "skiarea.json"
$query = '[out:json][timeout:60];(way["aerialway"](46.88,10.82,46.96,10.94);way["piste:type"="downhill"](46.88,10.82,46.96,10.94);relation["piste:type"="downhill"](46.88,10.82,46.96,10.94););out body;>;out skel qt;'
$servers = "https://overpass-api.de/api/interpreter", "https://maps.mail.ru/osm/tools/overpass/api/interpreter", "https://overpass.kumi.systems/api/interpreter"
function Get-Osm([string]$q, [string]$file) {
    foreach ($s in $servers) {
        try {
            Invoke-WebRequest -Uri $s -Method Post -Body @{ data = $q } -UserAgent "GletscherexpressSim/1.0" -OutFile $file -TimeoutSec 150 -UseBasicParsing
            $head = Get-Content $file -TotalCount 1
            if ($head -match '^\s*\{') { Write-Host "OSM-Daten geladen von $s -> $file"; return }
            Write-Host "Keine JSON-Antwort von $s"
        } catch {
            Write-Host "Fehler bei ${s}: $($_.Exception.Message)"
        }
    }
    throw "Overpass nicht erreichbar"
}
Get-Osm $query $out
# Gletscherflaechen (natural=glacier, Multipolygone mit Felsinseln) fuer build_terrain.py
$qg = '[out:json][timeout:120];(way["natural"="glacier"](46.86,10.80,46.98,10.96);relation["natural"="glacier"](46.86,10.80,46.98,10.96););out body;>;out skel qt;'
Get-Osm $qg (Join-Path $dir "glacier.json")
