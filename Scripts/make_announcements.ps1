# Erzeugt die Durchsagen mit der deutschen Windows-Sprachausgabe (Microsoft Hedda) als Roh-WAV nach SourceArt\Sounds\raw.
# Scripts\process_announcements.py macht daraus den Lautsprecherklang (SourceArt\Sounds\SW_Ann_*.wav).
Add-Type -AssemblyName System.Speech
$out = Join-Path (Split-Path -Parent $PSScriptRoot) "SourceArt\Sounds\raw"
New-Item -ItemType Directory -Force $out | Out-Null
$texts = [ordered]@{
    "Ann_Abfahrt"  = "Bitte zurücktreten. Die Türen schließen. Der Gletscherexpress fährt ab."
    "Ann_Berg"     = "Bergstation Pitztaler Gletscher, zweitausendachthundertvierzig Meter. Bitte alle aussteigen. Vielen Dank für Ihre Fahrt."
    "Ann_Tal"      = "Talstation Mittelberg. Bitte alle aussteigen. Wir wünschen Ihnen einen schönen Tag."
    "Ann_Tueren"   = "Bitte die Türen freigeben. Der Zug fährt gleich ab."
    "Ann_Stoerung" = "Werte Fahrgäste, wegen einer technischen Störung verzögert sich die Weiterfahrt. Bitte bleiben Sie ruhig im Fahrzeug."
}
$fmt = New-Object System.Speech.AudioFormat.SpeechAudioFormatInfo(44100, [System.Speech.AudioFormat.AudioBitsPerSample]::Sixteen, [System.Speech.AudioFormat.AudioChannel]::Mono)
foreach ($k in $texts.Keys) {
    $s = New-Object System.Speech.Synthesis.SpeechSynthesizer
    try { $s.SelectVoice("Microsoft Hedda Desktop") } catch { }
    $s.Rate = -1
    $file = Join-Path $out ("SW_{0}.wav" -f $k)
    $s.SetOutputToWaveFile($file, $fmt)
    $s.Speak($texts[$k])
    $s.Dispose()
    "geschrieben: $file"
}
