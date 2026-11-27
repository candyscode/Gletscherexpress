# Beendet nur laufende Simulator-Instanzen (UnrealEditor mit -game), nie einen offenen Editor des Nutzers.
Get-CimInstance Win32_Process -Filter "Name = 'UnrealEditor.exe'" |
    Where-Object { $_.CommandLine -like "*-game*" } |
    ForEach-Object { Stop-Process -Id $_.ProcessId -Force; "beendet: $($_.ProcessId)" }
