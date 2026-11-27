# Bildschirmfoto-Rundgang: startet das Spiel mit -GETour, wartet bis es sich beendet.
# Bilder: Saved\Screenshots\WindowsEditor\Tour_*.png (alte werden vorher geloescht)
param([string]$Extra = "")
. "$PSScriptRoot\common.ps1"
$shots = Join-Path (Split-Path -Parent $PSScriptRoot) "Saved\Screenshots\WindowsEditor"
if (Test-Path $shots) { Remove-Item "$shots\Tour_*.png" -ErrorAction SilentlyContinue }
$gameArgs = @("`"$Project`"", "-game", "-log", "-GETour", "-windowed", "-ResX=1920", "-ResY=1080")
if ($Extra) { $gameArgs += $Extra.Split(" ") }
$p = Start-Process -FilePath $EditorExe -ArgumentList $gameArgs -PassThru
$p.WaitForExit(900000) | Out-Null
Get-ChildItem "$shots\Tour_*.png" | ForEach-Object { $_.Name }
