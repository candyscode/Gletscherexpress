# Automatischer Prueflauf: startet das Spiel mit -GECheck, wartet bis es sich beendet.
# Bericht: Saved\Check\Bericht.md, Bilder: Saved\Screenshots\WindowsEditor\Check_NNN.png (alte werden vorher geloescht)
# Beispiel: Scripts\check.ps1 -Shots 60
param([int]$Shots = 40, [string]$Extra = "")
. "$PSScriptRoot\common.ps1"
$root = Split-Path -Parent $PSScriptRoot
$shotsDir = Join-Path $root "Saved\Screenshots\WindowsEditor"
if (Test-Path $shotsDir) { Remove-Item "$shotsDir\Check_*.png" -ErrorAction SilentlyContinue }
$gameArgs = @("`"$Project`"", "-game", "-log", "-GECheck", "-GECheckShots=$Shots", "-windowed", "-ResX=1600", "-ResY=900")
if ($Extra) { $gameArgs += $Extra.Split(" ") }
$p = Start-Process -FilePath $EditorExe -ArgumentList $gameArgs -PassThru
$p.WaitForExit(1800000) | Out-Null
$log = Join-Path $root "Saved\Logs\Gletscherexpress.log"
Select-String -Path $log -Pattern "GECheck:" | ForEach-Object { $_.Line -replace '^.*GECheck: ', '' }
