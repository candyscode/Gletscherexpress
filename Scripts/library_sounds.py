# Ersetzt einzelne synthetische Töne (Scripts/make_sounds.py) durch echte Aufnahmen aus der freien Tonbibliothek
# BigSoundBank (https://bigsoundbank.com, CC0 1.0 - gemeinfrei, Namensnennung nicht nötig; Docs/Lizenzen.md).
# Rohdateien: SourceArt/Sounds/lib/bsb_<Nummer>.flac (Scripts/fetch_sounds.ps1, nicht im Git).
# Zuschnitt, Mono, 44,1 kHz, Pegel wie make_sounds.py (Ziel-RMS je Ton, weicher Begrenzer), Ausgabe SW_<Name>.wav.
# Aufruf nach make_sounds.py: python Scripts/library_sounds.py   (braucht: pip install soundfile numpy)
import os

import numpy as np
import soundfile as sf

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
LIB = os.path.join(ROOT, "SourceArt", "Sounds", "lib")
OUT = os.path.join(ROOT, "SourceArt", "Sounds")
RATE = 44100

# Name im Spiel: (Datei, von [s], bis [s], Ziel-RMS [dB] wie make_sounds.py, Schleife, Beschreibung)
SOUNDS = {
    # Türschließwarnung: Pieptakt 1,4 kHz eines Regionalzugs, die Tür fällt nach ~3,3 s zu (Türlaufzeit 4 s)
    "DoorClose": ("bsb_3343.flac", 2.6, 6.8, -21.0, False, "Train door beeps (BigSoundBank 3343)"),
    # Signalhorn (Taste SIGNAL): kurzer Hornstoß mit Nachhall
    "Horn": ("bsb_2846.flac", 0.0, 3.2, -16.0, False, "Train Horn #2 (BigSoundBank 2846)"),
    # Ruf an der Gegensprechstelle: Klingeln + Pause, nahtlose Schleife
    "SprechRuf": ("bsb_0375.flac", 0.0, 5.0, -24.0, True, "Phone Ring #5 (BigSoundBank 0375)"),
}


def load(name, t0, t1):
    x, sr = sf.read(os.path.join(LIB, name), always_2d=True)
    x = x.mean(axis=1)[int(t0 * sr):int(t1 * sr)]
    n = int(len(x) * RATE / sr)
    return np.interp(np.arange(n) * sr / RATE, np.arange(len(x)), x)


def fades(x, fin=0.004, fout=0.35):
    ni, no = int(fin * RATE), int(fout * RATE)
    x[:ni] *= np.linspace(0.0, 1.0, ni)
    x[-no:] *= np.linspace(1.0, 0.0, no) ** 2
    return x


def main():
    for game_name, (src, t0, t1, rms_db, loop, desc) in SOUNDS.items():
        path = os.path.join(LIB, src)
        if not os.path.exists(path):
            print("fehlt (Scripts/fetch_sounds.ps1): %s - %s bleibt synthetisch" % (src, game_name))
            continue
        x = load(src, t0, t1)
        x = x - x.mean()
        if not loop:
            x = fades(x)
        gain = 10 ** (rms_db / 20.0) / max(1e-9, float(np.sqrt(np.mean(x * x))))
        y = 0.89 * np.tanh(x * gain / 0.89)
        out = os.path.join(OUT, "SW_%s.wav" % game_name)
        sf.write(out, (np.clip(y, -1.0, 1.0) * 32767).astype(np.int16), RATE, subtype="PCM_16")
        print("geschrieben: %s  (%s, %.1f s)" % (out, desc, len(y) / RATE))


main()
