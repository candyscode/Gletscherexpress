# Erzeugt das Level /Game/Maps/Gletscherexpress per Python-Editor-Skript (ohne Editor-Oberfläche).
. "$PSScriptRoot\common.ps1"
$script = Join-Path $PSScriptRoot "create_level.py"
& $EditorCmd $Project -run=pythonscript "-script=$script" -unattended -nop4 -nosplash -NullRHI -stdout -FullStdOutLogOutput
exit $LASTEXITCODE
