# Laedt echte Aufnahmen aus der freien Tonbibliothek BigSoundBank (CC0 1.0, gemeinfrei) nach SourceArt\Sounds\lib.
# Verarbeitung: Scripts\library_sounds.py (Zuschnitt, Pegel). Lizenzuebersicht: Docs\Lizenzen.md.
param([switch]$Force)
. "$PSScriptRoot\common.ps1"
$lib = Join-Path $ProjectRoot "SourceArt\Sounds\lib"
New-Item -ItemType Directory -Force $lib | Out-Null
foreach ($id in "3343", "2846", "0375") {
    $file = Join-Path $lib "bsb_$id.flac"
    if ((Test-Path $file) -and -not $Force) { "vorhanden: $file"; continue }
    Invoke-WebRequest -Uri "https://bigsoundbank.com/UPLOAD/flac/$id.flac" -OutFile $file -UseBasicParsing -UserAgent "Gletscherexpress-Sim"
    "geladen: $file"
    Start-Sleep -Seconds 1
}
