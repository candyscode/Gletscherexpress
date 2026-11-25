# Führt ein Python-Skript im Editor ohne Oberfläche aus (UnrealEditor-Cmd -run=pythonscript).
# Beispiel: Scripts\editor_python.ps1 create_materials.py
param([Parameter(Mandatory = $true)][string]$Script)
. "$PSScriptRoot\common.ps1"
$path = if ([IO.Path]::IsPathRooted($Script)) { $Script } else { Join-Path $PSScriptRoot $Script }
& $EditorCmd $Project -run=pythonscript "-script=$path" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput
exit $LASTEXITCODE
