# Startet den Simulator im Spielmodus (ohne Editor-Oberfläche, nutzt den Editor-Build).
param([switch]$Windowed)
. "$PSScriptRoot\common.ps1"
$gameArgs = @("`"$Project`"", "-game", "-log")
if ($Windowed) { $gameArgs += @("-windowed", "-ResX=1920", "-ResY=1080") }
Start-Process -FilePath $EditorExe -ArgumentList $gameArgs
