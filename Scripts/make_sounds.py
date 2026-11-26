# Erzeugt die Geräusche des Simulators synthetisch (nur Python-Standardbibliothek) nach SourceArt/Sounds.
# Aufruf: python Scripts/make_sounds.py
import math
import os
import random
import struct
import wave

RATE = 44100
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "SourceArt", "Sounds")
random.seed(7)


# Ziel-Lautheit (RMS in dBFS) je Ton, damit Alarm, Signale und Durchsagen zueinander passen
TARGET_RMS = {"Rolling": -20.0, "Hum": -21.0, "Chime": -19.0, "DoorMotor": -21.0, "GateBeep": -22.0,
              "Brake": -18.0, "Alarm": -19.0, "Click": -24.0, "Horn": -16.0,
              "AmbTunnel": -24.0, "AmbCabin": -27.0, "SprechRuf": -24.0, "SprechNotruf": -20.0,
              "ClickKey": -22.0, "ClickKnob": -22.0}


def fade_edges(x, fade_in=0.004, fade_out=0.012):
    """Kurze Ein-/Ausblendung gegen Knackser am Anfang und Ende (nicht für Schleifen)."""
    ni, no = int(fade_in * RATE), int(fade_out * RATE)
    for i in range(min(ni, len(x))):
        x[i] *= i / ni
    for i in range(min(no, len(x))):
        x[-1 - i] *= i / no
    return x


def write(name, samples, loop=False):
    os.makedirs(OUT, exist_ok=True)
    if not loop:
        samples = fade_edges(list(samples))
    rms = math.sqrt(sum(s * s for s in samples) / len(samples)) or 1e-9
    gain = 10 ** (TARGET_RMS[name] / 20.0) / rms
    # weicher Begrenzer statt harter Spitzen (tanh), Spitze bleibt unter -1 dBFS
    out = [0.89 * math.tanh(s * gain / 0.89) for s in samples]
    path = os.path.join(OUT, "SW_%s.wav" % name)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(RATE)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, s)) * 32767)) for s in out))
    print("geschrieben:", path)


def lowpass(x, cutoff):
    a = 1.0 - math.exp(-2.0 * math.pi * cutoff / RATE)
    y, out = 0.0, []
    for v in x:
        y += a * (v - y)
        out.append(y)
    return out


def noise(n):
    return [random.uniform(-1.0, 1.0) for _ in range(n)]


def loop_seamless(x, fade=0.3):
    """Schleife ohne Knacks: Ende weich in den Anfang überblenden."""
    nf = int(fade * RATE)
    body = x[:-nf]
    tail = x[-nf:]
    for i in range(nf):
        t = i / nf
        body[i] = body[i] * t + tail[i] * (1.0 - t)
    return body


def rolling():
    n = int(6.3 * RATE)
    rumble = lowpass(lowpass(noise(n), 140.0), 140.0)
    hiss = lowpass(noise(n), 2200.0)
    out = []
    for i in range(n):
        t = i / RATE
        thump = 0.0
        ph = (t % 0.9) / 0.9        # Seilrollen/Schienenstöße
        if ph < 0.06:
            thump = math.sin(2 * math.pi * 55 * t) * (1.0 - ph / 0.06)
        tone = 0.25 * math.sin(2 * math.pi * 92 * t) + 0.12 * math.sin(2 * math.pi * 184 * t)
        out.append(2.2 * rumble[i] + 0.08 * hiss[i] + 0.6 * thump + tone * 0.5)
    return loop_seamless(out)


def hum():
    n = int(4.3 * RATE)
    nz = lowpass(noise(n), 400.0)
    out = []
    for i in range(n):
        t = i / RATE
        mod = 1.0 + 0.08 * math.sin(2 * math.pi * 0.7 * t)
        v = (0.6 * math.sin(2 * math.pi * 50 * t) + 0.35 * math.sin(2 * math.pi * 100 * t)
             + 0.2 * math.sin(2 * math.pi * 150 * t) + 0.12 * math.sin(2 * math.pi * 620 * t)
             + 0.05 * math.sin(2 * math.pi * 1240 * t))
        out.append(v * mod + 0.6 * nz[i])
    return loop_seamless(out)


def tone(freq, dur, decay, harmonics=((1, 1.0), (2, 0.35), (3, 0.15), (4.2, 0.08))):
    n = int(dur * RATE)
    return [sum(a * math.sin(2 * math.pi * freq * h * i / RATE) for h, a in harmonics) * math.exp(-i / RATE / decay)
            * min(1.0, i / 200.0) for i in range(n)]


def chime():
    a = tone(784.0, 1.6, 0.55)
    b = tone(659.3, 1.8, 0.6)
    off = int(0.45 * RATE)
    out = [0.0] * (off + len(b))
    for i, v in enumerate(a):
        out[i] += v
    for i, v in enumerate(b):
        out[off + i] += v
    return out


def door_motor():
    n = int(2.2 * RATE)
    nz = lowpass(noise(n), 900.0)
    out = []
    for i in range(n):
        t = i / RATE
        env = min(1.0, t / 0.2) * (1.0 if t < 1.7 else max(0.0, 1.0 - (t - 1.7) / 0.3))
        whine = math.sin(2 * math.pi * (180 + 60 * t) * t)
        thunk = 0.0
        if t > 1.75:
            thunk = math.sin(2 * math.pi * 70 * (t - 1.75)) * math.exp(-(t - 1.75) / 0.08) * 2.0
        out.append(env * (0.5 * nz[i] * 3 + 0.25 * whine) + thunk)
    return out


def gate_beep():
    out = []
    for k in range(3):
        out += [math.sin(2 * math.pi * 1800 * i / RATE) * min(1.0, i / 100.0) for i in range(int(0.14 * RATE))]
        out += [0.0] * int(0.12 * RATE)
    return out


def brake():
    n = int(1.8 * RATE)
    nz = lowpass(noise(n), 5000.0)
    out = []
    for i in range(n):
        t = i / RATE
        thud = math.sin(2 * math.pi * 48 * t) * math.exp(-t / 0.18) * 2.5
        hiss = nz[i] * math.exp(-t / 0.7) * 1.2
        out.append(thud + hiss)
    return out


def alarm():
    # Zweiton-Signal mit stetiger Phase (kein Knacks beim Tonwechsel)
    out, ph = [], 0.0
    for k in range(8):
        f = 960.0 if k % 2 == 0 else 770.0
        for i in range(int(0.25 * RATE)):
            ph += 2 * math.pi * f / RATE
            out.append(0.7 * math.sin(ph) + 0.2 * math.sin(3 * ph))
    return out


def click():
    n = int(0.03 * RATE)
    return [math.exp(-i / 90.0) * random.uniform(-1, 1) + 0.6 * math.sin(2 * math.pi * 2400 * i / RATE) * math.exp(-i / 60.0)
            for i in range(n)]


def click_key():
    """Schlüsselschalter: metallisches Doppelklicken (Zuhaltung, dann Rastung)."""
    n = int(0.12 * RATE)
    out = [0.0] * n
    for t0, amp, f in ((0.0, 0.7, 3900.0), (0.055, 1.0, 3100.0)):
        k0 = int(t0 * RATE)
        for i in range(int(0.04 * RATE)):
            env = math.exp(-i / 70.0)
            out[k0 + i] += amp * env * (random.uniform(-1, 1) * 0.6 + math.sin(2 * math.pi * f * i / RATE)
                                         + 0.5 * math.sin(2 * math.pi * f * 1.73 * i / RATE))
    return out


def click_knob():
    """Wahlschalter: dumpfe Rastung mit kurzem Kunststoffklacken."""
    n = int(0.07 * RATE)
    thud = lowpass([random.uniform(-1, 1) for _ in range(n)], 1200.0)
    return [math.exp(-i / 160.0) * (2.5 * thud[i] + 0.4 * math.sin(2 * math.pi * 900 * i / RATE))
            + math.exp(-i / 40.0) * 0.5 * random.uniform(-1, 1) for i in range(n)]


def horn():
    n = int(1.6 * RATE)
    out = []
    for i in range(n):
        t = i / RATE
        env = min(1.0, t / 0.05) * min(1.0, (1.6 - t) / 0.15)
        v = 0.0
        for f in (370.0, 466.2):
            v += sum(a * math.sin(2 * math.pi * f * h * t) for h, a in ((1, 1.0), (2, 0.5), (3, 0.3), (4, 0.15)))
        out.append(v * env)
    return out


def amb_tunnel():
    """Stations-/Tunnelgrundgeräusch: Luftzug der Lüftung, tiefes Brummen, entferntes Rauschen."""
    n = int(8.4 * RATE)
    air = lowpass(lowpass(noise(n), 600.0), 900.0)
    deep = lowpass(lowpass(noise(n), 60.0), 60.0)
    out = []
    for i in range(n):
        t = i / RATE
        gust = 1.0 + 0.25 * math.sin(2 * math.pi * 0.11 * t) + 0.15 * math.sin(2 * math.pi * 0.37 * t + 1.3)
        fan = 0.05 * math.sin(2 * math.pi * 47.5 * t) + 0.03 * math.sin(2 * math.pi * 95 * t)
        out.append(air[i] * gust + 3.0 * deep[i] + fan)
    return loop_seamless(out)


def amb_cabin():
    """Lüfter/Klima im Fahrzeug: gleichmäßiges Rauschen mit leisem Lüfterton."""
    n = int(5.3 * RATE)
    air = lowpass(noise(n), 1800.0)
    out = []
    for i in range(n):
        t = i / RATE
        blade = 0.06 * math.sin(2 * math.pi * 236 * t) + 0.03 * math.sin(2 * math.pi * 472 * t)
        out.append(0.5 * air[i] * (1.0 + 0.04 * math.sin(2 * math.pi * 1.9 * t)) + blade)
    return loop_seamless(out)


def sprech_ruf():
    """Rufton (Freiton) der Gegensprechanlage: 1 s Ton 425 Hz, 1,5 s Pause – als Schleife."""
    out = []
    for i in range(int(2.5 * RATE)):
        t = i / RATE
        if t < 1.0:
            env = min(1.0, t / 0.01) * min(1.0, (1.0 - t) / 0.01)
            out.append(env * (math.sin(2 * math.pi * 425 * t) + 0.15 * math.sin(2 * math.pi * 850 * t)))
        else:
            out.append(0.0)
    return out


def sprech_notruf():
    """Notrufton am Pult: schnelle Dreiklang-Folge, 0,6 s Pause – als Schleife."""
    out, ph = [], 0.0
    for f in (880.0, 1175.0, 1480.0):
        for i in range(int(0.12 * RATE)):
            ph += 2 * math.pi * f / RATE
            env = min(1.0, i / 120.0) * min(1.0, (int(0.12 * RATE) - i) / 120.0)
            out.append(env * (math.sin(ph) + 0.25 * math.sin(2 * ph)))
    out += [0.0] * int(0.6 * RATE)
    return out


def main():
    write("Rolling", rolling(), loop=True)
    write("Hum", hum(), loop=True)
    write("Chime", chime())
    write("DoorMotor", door_motor())
    write("GateBeep", gate_beep())
    write("Brake", brake())
    write("Alarm", alarm())
    write("Click", click())
    write("ClickKey", click_key())
    write("ClickKnob", click_knob())
    write("Horn", horn())
    write("AmbTunnel", amb_tunnel(), loop=True)
    write("AmbCabin", amb_cabin(), loop=True)
    write("SprechRuf", sprech_ruf(), loop=True)
    write("SprechNotruf", sprech_notruf(), loop=True)


main()
