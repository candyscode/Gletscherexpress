# Messlauf: startet das Spiel mit -GEBench (Fenster 1920x1080), misst feste Ansichten je Qualitaetsstufe in 1080p und
# 4K-Last (r.ScreenPercentage x2) und beendet sich. Bericht: Saved\Bench\Bench.md
param([string]$Extra = "")
. "$PSScriptRoot\common.ps1"
$gameArgs = @("`"$Project`"", "-game", "-log", "-GEBench", "-windowed", "-ResX=1920", "-ResY=1080")
if ($Extra) { $gameArgs += $Extra.Split(" ") }
$p = Start-Process -FilePath $EditorExe -ArgumentList $gameArgs -PassThru
$p.WaitForExit(1200000) | Out-Null
$report = Join-Path (Split-Path -Parent $PSScriptRoot) "Saved\Bench\Bench.md"
if (Test-Path $report) { Get-Content $report -Encoding UTF8 } else { "kein Bericht" }
