# Erzeugt Durchsagen (Ann_*) und Sprechstellen-Texte (Sprech_*) mit der deutschen Windows-Sprachausgabe
# (Microsoft Hedda) als Roh-WAV nach SourceArt\Sounds\raw; Scripts\process_announcements.py macht daraus den Klang
# von Lautsprecheranlage bzw. Gegensprechstelle (SourceArt\Sounds\SW_*.wav).
# Die Texte stehen in announcements.json (UTF-8). Dieses Skript bleibt bewusst rein ASCII: Windows PowerShell 5.1
# liest .ps1-Dateien ohne BOM als ANSI, Umlaute im Skript wuerden sonst zerstoert vorgelesen.
Add-Type -AssemblyName System.Speech
$out = Join-Path (Split-Path -Parent $PSScriptRoot) "SourceArt\Sounds\raw"
New-Item -ItemType Directory -Force $out | Out-Null
$json = Get-Content -Raw -Encoding UTF8 (Join-Path $PSScriptRoot "announcements.json")
$texts = $json | ConvertFrom-Json
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(44100, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
foreach ($p in $texts.PSObject.Properties) {
    $s = New-Object System.Speech.Synthesis.SpeechSynthesizer
    try { $s.SelectVoice("Microsoft Hedda Desktop") } catch { Write-Warning "Stimme Hedda fehlt, nehme Standardstimme" }
    $s.Rate = -1
    $file = Join-Path $out ("SW_{0}.wav" -f $p.Name)
    $s.SetOutputToWaveFile($file, $fmt)
    $s.Speak([string]$p.Value)
    $s.Dispose()
    "geschrieben: $file  ($($p.Value.Length) Zeichen)"
}
