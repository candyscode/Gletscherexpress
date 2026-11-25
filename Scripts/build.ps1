# Baut das Editor-Target (Development, Win64) per Kommandozeile.
. "$PSScriptRoot\common.ps1"
& $BuildBat GletscherexpressEditor Win64 Development "-Project=$Project" -WaitMutex -NoHotReloadFromIDE
exit $LASTEXITCODE
