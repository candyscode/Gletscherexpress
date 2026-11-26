# Macht aus den Roh-Sprachdateien (SourceArt/Sounds/raw, Windows-Sprachausgabe) den fertigen Klang:
#  SW_Ann_*    Fahrgast-Lautsprecheranlage: Band 280-4200 Hz, leichte Kompression, etwas Nachhall
#  SW_Sprech_* Gegensprechstelle im Pult: schmales Band 450-3200 Hz, stärkere Kompression, leichte Verzerrung
# Einheitliche Lautheit, Ein-/Ausblendung, etwas Vorlauf. Nur Python-Standardbibliothek.
# Aufruf: python Scripts/process_announcements.py
import glob
import math
import os
import struct
import wave

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
RAW = os.path.join(ROOT, "SourceArt", "Sounds", "raw")
OUT = os.path.join(ROOT, "SourceArt", "Sounds")
TARGET_RMS_DB = -18.0   # Sprache (nur Abschnitte mit Signal gemessen)
RATE = 44100


def read(path):
    with wave.open(path) as w:
        assert w.getsampwidth() == 2 and w.getnchannels() == 1, path
        n = w.getnframes()
        rate = w.getframerate()
        data = struct.unpack("<%dh" % n, w.readframes(n))
    return [v / 32768.0 for v in data], rate


def biquad(x, b0, b1, b2, a1, a2):
    y = []
    x1 = x2 = y1 = y2 = 0.0
    for v in x:
        o = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        y.append(o)
    return y


def highpass(x, f, q=0.707):
    w0 = 2 * math.pi * f / RATE
    al = math.sin(w0) / (2 * q)
    c = math.cos(w0)
    a0 = 1 + al
    return biquad(x, (1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - al) / a0)


def lowpass(x, f, q=0.707):
    w0 = 2 * math.pi * f / RATE
    al = math.sin(w0) / (2 * q)
    c = math.cos(w0)
    a0 = 1 + al
    return biquad(x, (1 - c) / 2 / a0, (1 - c) / a0, (1 - c) / 2 / a0, -2 * c / a0, (1 - al) / a0)


def peaking(x, f, gain_db, q=1.0):
    a = 10 ** (gain_db / 40)
    w0 = 2 * math.pi * f / RATE
    al = math.sin(w0) / (2 * q)
    c = math.cos(w0)
    a0 = 1 + al / a
    return biquad(x, (1 + al * a) / a0, -2 * c / a0, (1 - al * a) / a0, -2 * c / a0, (1 - al / a) / a0)


def compress(x, threshold_db=-24.0, ratio=3.0, attack=0.005, release=0.12):
    thr = 10 ** (threshold_db / 20)
    ka = math.exp(-1 / (attack * RATE))
    kr = math.exp(-1 / (release * RATE))
    env, out = 0.0, []
    for v in x:
        a = abs(v)
        env = ka * env + (1 - ka) * a if a > env else kr * env + (1 - kr) * a
        g = 1.0
        if env > thr:
            g = (thr * (env / thr) ** (1 / ratio)) / env
        out.append(v * g)
    return out


def room(x, delays=((0.023, 0.22), (0.041, 0.15), (0.067, 0.10), (0.089, 0.07))):
    """Kurzer Nachhall (Wagenraum mit Glas): einige frühe Reflexionen."""
    n_tail = int(0.35 * RATE)
    y = list(x) + [0.0] * n_tail
    for d, g in delays:
        k = int(d * RATE)
        for i, v in enumerate(x):
            y[i + k] += g * v
    return y


def speech_rms(x):
    # RMS nur über Blöcke mit Signal (Pausen verfälschen sonst die Lautheit)
    blk = int(0.05 * RATE)
    vals = []
    for i in range(0, len(x) - blk, blk):
        r = math.sqrt(sum(v * v for v in x[i:i + blk]) / blk)
        vals.append(r)
    loud = [r for r in vals if r > 0.1 * max(vals)]
    return math.sqrt(sum(r * r for r in loud) / max(1, len(loud)))


def process(x, intercom=False):
    x = [0.0] * int(0.15 * RATE) + x        # Vorlauf (Anlage schaltet ein)
    if intercom:
        x = highpass(highpass(x, 450.0), 450.0)
        x = lowpass(lowpass(x, 3200.0), 3200.0)
        x = peaking(x, 1800.0, 5.0, 1.0)
        x = compress(x, threshold_db=-30.0, ratio=4.0)
        x = [math.tanh(2.5 * v) / 2.5 for v in x]   # kleiner Lautsprecher, leicht übersteuert
    else:
        x = highpass(highpass(x, 280.0), 280.0)
        x = lowpass(lowpass(x, 4200.0), 4200.0)
        x = peaking(x, 2500.0, 4.0, 1.2)         # Präsenz des Deckenlautsprechers
        x = compress(x)
        x = room(x)
    gain = 10 ** (TARGET_RMS_DB / 20) / max(1e-9, speech_rms(x))
    x = [0.89 * math.tanh(v * gain / 0.89) for v in x]
    nf = int(0.01 * RATE)
    for i in range(nf):
        x[i] *= i / nf
        x[-1 - i] *= i / nf
    return x


def main():
    files = sorted(glob.glob(os.path.join(RAW, "SW_Ann_*.wav")) + glob.glob(os.path.join(RAW, "SW_Sprech_*.wav")))
    if not files:
        raise SystemExit("keine Roh-Durchsagen in " + RAW + " (erst make_announcements.ps1)")
    for f in files:
        x, rate = read(f)
        assert rate == RATE, (f, rate)
        y = process(x, intercom=os.path.basename(f).startswith("SW_Sprech_"))
        path = os.path.join(OUT, os.path.basename(f))
        with wave.open(path, "wb") as w:
            w.setnchannels(1)
            w.setsampwidth(2)
            w.setframerate(RATE)
            w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, v)) * 32767)) for v in y))
        print("geschrieben:", path)


main()
