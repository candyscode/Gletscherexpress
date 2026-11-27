# Laedt das Gelaendemodell (DGM 5 m) um die Bergstation vom WCS des Landes Tirol (CC BY 4.0 AT,
# Namensnennung: "Land Tirol - data.tirol.gv.at") nach SourceArt\Terrain\dgm5_pitztal.tif.
# Ausschnitt 10 x 10 km, MGI GK M28 (EPSG:31254), E 36625..46625, N 193800..203800 (Mitte = Bergstation).
$root = Split-Path -Parent $PSScriptRoot
$dir = Join-Path $root "SourceArt\Terrain"
New-Item -ItemType Directory -Force $dir | Out-Null
$raw = Join-Path $dir "dgm5_pitztal_wcs.bin"
$url = "https://gis.tirol.gv.at/arcgis/services/Service_Public/terrain/MapServer/WCSServer?SERVICE=WCS&VERSION=2.0.1" +
       "&REQUEST=GetCoverage&COVERAGEID=Gelaendemodell_5m_M28&FORMAT=image/tiff&SUBSET=y(193800,203800)&SUBSET=x(36625,46625)"
Invoke-WebRequest -Uri $url -OutFile $raw -UseBasicParsing
# Antwort ist multipart (GML + GeoTIFF): TIFF-Teil herausschneiden
$py = Join-Path $env:LOCALAPPDATA "Programs\Python\Python312\python.exe"
& $py -c "import sys; d=open(sys.argv[1],'rb').read(); i=d.find(b'II*\x00'); e=d.rfind(b'\n--wcs'); open(sys.argv[2],'wb').write(d[i:e if e>i else len(d)])" $raw (Join-Path $dir "dgm5_pitztal.tif")
Remove-Item $raw
Get-Item (Join-Path $dir "dgm5_pitztal.tif") | ForEach-Object { "{0} {1:N1} MB" -f $_.Name, ($_.Length / 1MB) }
