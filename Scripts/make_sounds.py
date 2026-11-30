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
TARGET_RMS = {"Rolling": -20.0, "Hum": -26.0, "Chime": -19.0, "DoorMotor": -21.0, "GateBeep": -22.0,
              "Brake": -18.0, "Alarm": -19.0, "Click": -24.0, "Horn": -16.0,
              "AmbTunnel": -24.0, "AmbCabin": -27.0, "SprechRuf": -24.0, "SprechNotruf": -20.0,
              "ClickKey": -22.0, "ClickKnob": -22.0, "DoorOpen": -21.0, "DoorClose": -21.0,
              "CabDoorOpen": -22.0, "CabDoorClose": -20.0, "SlideDoor": -24.0,
              "RollerThump": -22.0, "SwitchClatter": -19.0, "PassBy": -21.0}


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


def biquad(x, kind, f0, q=0.707):
    """RBJ-Biquad: 'bp' (Bandpass, Spitze 1), 'hp', 'lp'."""
    w = 2 * math.pi * f0 / RATE
    al = math.sin(w) / (2 * q)
    c = math.cos(w)
    if kind == "bp":
        b0, b1, b2 = al, 0.0, -al
    elif kind == "hp":
        b0, b1, b2 = (1 + c) / 2, -(1 + c), (1 + c) / 2
    else:
        b0, b1, b2 = (1 - c) / 2, 1 - c, (1 - c) / 2
    a0, a1, a2 = 1 + al, -2 * c, 1 - al
    b0, b1, b2, a1, a2 = b0 / a0, b1 / a0, b2 / a0, a1 / a0, a2 / a0
    y, x1, x2, y1, y2 = [], 0.0, 0.0, 0.0, 0.0
    for v in x:
        o = b0 * v + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2
        x2, x1, y2, y1 = x1, v, y1, o
        y.append(o)
    return y


def reverb(x, mix=0.3, size=1.0, damp=0.35):
    """Schroeder-Hall (4 Kämme + 2 Allpässe) – Tunnel-/Röhrenklang."""
    n = len(x)
    out = [0.0] * n
    for d, g in ((1557, 0.84), (1617, 0.83), (1491, 0.82), (1422, 0.81)):
        d = int(d * size)
        buf = [0.0] * d
        lp, k = 0.0, 0
        for i in range(n):
            yv = buf[k]
            lp = yv * (1 - damp) + lp * damp
            buf[k] = x[i] + lp * g
            out[i] += yv * 0.25
            k = (k + 1) % d
    for d, g in ((556, 0.5), (225, 0.5)):
        buf = [0.0] * d
        k = 0
        for i in range(n):
            bv = buf[k]
            yv = -out[i] * g + bv
            buf[k] = out[i] + bv * g
            out[i] = yv
            k = (k + 1) % d
    return [x[i] * (1 - mix) + out[i] * mix for i in range(n)]


def mix_in(dst, src, t0, gain=1.0):
    k0 = int(t0 * RATE)
    for i, v in enumerate(src):
        if 0 <= k0 + i < len(dst):
            dst[k0 + i] += v * gain
    return dst


def ping(freq, dur, decay, partials=((1.0, 1.0), (2.32, 0.4), (4.1, 0.2))):
    """Metallisch angeschlagener Körper (Seilrolle, Riegel): unharmonische Teiltöne."""
    n = int(dur * RATE)
    return [sum(a * math.sin(2 * math.pi * freq * r * i / RATE) * math.exp(-i / RATE / (decay / r ** 0.5))
                for r, a in partials) for i in range(n)]


def thud(dur, f0=60.0, decay=0.08):
    n = int(dur * RATE)
    nz = lowpass(lowpass(noise(n), 300.0), 300.0)
    return [(math.sin(2 * math.pi * f0 * i / RATE) + 2.0 * nz[i]) * math.exp(-i / RATE / decay) for i in range(n)]


def motor(dur, f_start, f_end, grain=0.35):
    """Kleiner Getriebemotor (Türantrieb): Grundton + Oberwellen + Getrieberauschen, Ein-/Auslauf."""
    n = int(dur * RATE)
    nz = biquad(noise(n), "bp", 1400.0, 1.2)
    out, ph = [], 0.0
    for i in range(n):
        t = i / RATE
        f = f_start + (f_end - f_start) * min(1.0, t / dur)
        ph += 2 * math.pi * f / RATE
        env = min(1.0, t / 0.15) * min(1.0, (dur - t) / 0.2)
        out.append(env * (0.5 * math.sin(ph) + 0.3 * math.sin(2 * ph) + 0.18 * math.sin(3 * ph)
                          + 0.1 * math.sin(7 * ph) + grain * nz[i]))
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
    """Fahrgeräusch im Fahrstand (bei v_max; Unreal verstellt Tonhöhe/Lautstärke mit der Geschwindigkeit).
    Bewusst ohne tonale Anteile (kein Klingeln beim Tonhöhenverstellen): tiefes Rad-Schiene-Rumpeln, breitbandiges
    Seilrauschen, dumpfe Stöße der Seilrollen/Schienenstöße im Takt, Fahrtwind; dezenter Röhrenhall."""
    dur = 8.5
    n = int(dur * RATE)
    rumble = biquad(biquad(noise(n), "lp", 140.0), "lp", 140.0)
    mid = biquad(biquad(noise(n), "hp", 180.0), "lp", 900.0)
    rope = biquad(biquad(noise(n), "hp", 300.0), "lp", 1600.0)
    wind = biquad(biquad(noise(n), "hp", 600.0), "lp", 3000.0)
    out = []
    for i in range(n):
        t = i / RATE
        sway = 1.0 + 0.18 * math.sin(2 * math.pi * 0.23 * t) + 0.1 * math.sin(2 * math.pi * 0.61 * t + 1.1)
        rope_mod = 1.0 + 0.35 * math.sin(2 * math.pi * 1.18 * t) ** 2     # Seil schwingt im Rollentakt
        out.append(3.0 * rumble[i] * sway + 0.55 * mid[i] + 0.22 * rope[i] * rope_mod + 0.07 * wind[i])
    # Seilrollen/Schienenstöße: nur dumpfe, tiefe Stöße (kein Anschlagton)
    rnd = random.Random(11)
    t0 = 0.3
    while t0 < dur - 0.4:
        # Seilrollen kommen jetzt einzeln im Takt der Strecke (RollerThump), hier nur noch ein leiser Grundtakt
        mix_in(out, biquad(thud(0.22, 55.0, 0.06), "lp", 260.0), t0, 0.45)
        mix_in(out, biquad(thud(0.16, 65.0, 0.045), "lp", 260.0), t0 + 0.12, 0.25)
        t0 += 0.85 + rnd.uniform(-0.04, 0.04)
    out = reverb(out, mix=0.18, size=1.2, damp=0.6)
    return loop_seamless(out)


def hum():
    """Bordnetz/Lüfter des Fahrzeugs: leises Brummen (50/100 Hz) und Rauschen, keine hohen Töne
    (die Tonhöhe folgt in Unreal der Geschwindigkeit - hohe Sinustöne klangen dabei wie Klingeln)."""
    n = int(4.3 * RATE)
    nz = biquad(biquad(noise(n), "lp", 350.0), "hp", 60.0)
    out = []
    for i in range(n):
        t = i / RATE
        v = 0.35 * math.sin(2 * math.pi * 50 * t) + 0.2 * math.sin(2 * math.pi * 100 * t)
        out.append(0.4 * v + 1.2 * nz[i])
    return loop_seamless(out)


def tone(freq, dur, decay, harmonics=((1, 1.0), (2, 0.35), (3, 0.15), (4.2, 0.08))):
    n = int(dur * RATE)
    return [sum(a * math.sin(2 * math.pi * freq * h * i / RATE) for h, a in harmonics) * math.exp(-i / RATE / decay)
            * min(1.0, i / 200.0) for i in range(n)]


def chime():
    """Zweiklang-Gong (G5 - E5) mit glockenartigen Teiltönen und Lautsprecherband."""
    bell = ((1.0, 1.0, 1.0), (2.0, 0.45, 0.6), (2.76, 0.25, 0.35), (5.4, 0.1, 0.18), (8.9, 0.04, 0.1))
    def strike(f, dur):
        n = int(dur * RATE)
        return [sum(a * math.sin(2 * math.pi * f * r * i / RATE) * math.exp(-i / RATE / (1.1 * d)) for r, a, d in bell)
                * min(1.0, i / 60.0) for i in range(n)]
    out = [0.0] * int(2.6 * RATE)
    mix_in(out, strike(784.0, 2.0), 0.0)
    mix_in(out, strike(659.3, 2.1), 0.5)
    return biquad(biquad(out, "hp", 300.0), "lp", 5000.0)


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


def shaped_noise(dur, lo, hi, env_fn, q=0.7):
    """Bandbegrenztes Rauschen mit Hüllkurve env_fn(t) - Grundbaustein für Antriebe ohne tonale Sinus-Motoren."""
    n = int(dur * RATE)
    nz = biquad(biquad(noise(n), "hp", lo, q), "lp", hi, q)
    return [nz[i] * env_fn(i / RATE) for i in range(n)]


def roll(dur, speed_env):
    """Laufwagen/Rollen: tiefes Rumpeln + feines Lagerrauschen, Pegel folgt der Geschwindigkeit."""
    n = int(dur * RATE)
    low = biquad(biquad(noise(n), "lp", 220.0), "lp", 220.0)
    hiss = biquad(biquad(noise(n), "bp", 2600.0, 0.9), "lp", 6000.0)
    out = []
    for i in range(n):
        v = speed_env(i / RATE)
        out.append(v * (1.6 * low[i] + 0.35 * v * hiss[i]))
    return out


def smooth(t, t0, t1):
    if t <= t0:
        return 0.0
    if t >= t1:
        return 1.0
    x = (t - t0) / (t1 - t0)
    return x * x * (3 - 2 * x)


def door_open():
    """Fahrgasttür öffnen: Entriegelung (Klack), kurzes Entlüften (Druckluft), Laufwagen rollt, weicher Endanschlag."""
    out = [0.0] * int(2.3 * RATE)
    mix_in(out, thud(0.08, 140.0, 0.02), 0.0, 0.7)
    mix_in(out, ping(1500.0, 0.05, 0.012, ((1.0, 1.0), (2.7, 0.5))), 0.0, 0.25)
    mix_in(out, shaped_noise(0.45, 1800.0, 9000.0, lambda t: math.exp(-t / 0.12) * smooth(t, 0.0, 0.02)), 0.05, 0.55)
    mix_in(out, roll(1.7, lambda t: smooth(t, 0.0, 0.35) * (1.0 - smooth(t, 1.25, 1.65))), 0.15, 0.9)
    mix_in(out, thud(0.22, 70.0, 0.06), 1.78, 0.9)
    return reverb(out, 0.18, 0.6)


def door_close():
    """Fahrgasttür schließen: weicher Zweiklang-Warnton, Laufwagen, Gummidichtung schlägt zu, Verriegelung rastet."""
    out = [0.0] * int(3.3 * RATE)
    for k, f in enumerate((1047.0, 784.0)):                     # c'' - g' (sanft, kein Piepsen)
        mix_in(out, tone(f, 0.55, 0.22, ((1, 1.0), (2, 0.18), (3, 0.05))), k * 0.36, 0.30)
    mix_in(out, roll(1.6, lambda t: smooth(t, 0.0, 0.3) * (1.0 - smooth(t, 1.3, 1.55))), 0.95, 0.9)
    mix_in(out, thud(0.32, 55.0, 0.09), 2.5, 1.3)
    mix_in(out, shaped_noise(0.12, 300.0, 2500.0, lambda t: math.exp(-t / 0.03)), 2.5, 0.6)
    mix_in(out, thud(0.06, 180.0, 0.015), 2.72, 0.6)
    mix_in(out, ping(2400.0, 0.05, 0.01, ((1.0, 1.0), (1.6, 0.4))), 2.72, 0.25)
    return reverb(out, 0.18, 0.6)


def cab_door_open():
    """Fahrertür öffnen: Klinke, Schloss, leises Scharnier."""
    out = [0.0] * int(1.0 * RATE)
    mix_in(out, ping(2600.0, 0.06, 0.015, ((1.0, 1.0), (1.9, 0.5))), 0.0, 0.7)
    mix_in(out, ping(1500.0, 0.09, 0.02, ((1.0, 1.0), (2.3, 0.4))), 0.09, 0.9)
    creak = biquad(noise(int(0.5 * RATE)), "bp", 900.0, 8.0)
    mix_in(out, [v * math.sin(math.pi * i / len(creak)) for i, v in enumerate(creak)], 0.25, 0.6)
    return out


def cab_door_close():
    """Fahrertür zuziehen: Schwung, Anschlag mit Dichtung, Schloss rastet ein."""
    out = [0.0] * int(1.0 * RATE)
    whoosh = biquad(noise(int(0.3 * RATE)), "lp", 700.0)
    mix_in(out, [v * math.sin(math.pi * i / len(whoosh)) for i, v in enumerate(whoosh)], 0.0, 0.5)
    mix_in(out, thud(0.35, 55.0, 0.1), 0.28, 1.6)
    mix_in(out, ping(1800.0, 0.1, 0.025, ((1.0, 1.0), (2.1, 0.6))), 0.30, 0.8)
    mix_in(out, ping(3000.0, 0.05, 0.012), 0.36, 0.5)
    return out


def slide_door():
    """Automatische Glasschiebetür: Zahnriemenantrieb als leises Rauschen (kein Ton), Rollen im Laufprofil, sanfter
    Halt mit kleinem Dämpferanschlag."""
    out = [0.0] * int(2.0 * RATE)
    env = lambda t: smooth(t, 0.0, 0.3) * (1.0 - smooth(t, 1.15, 1.5))      # noqa: E731
    mix_in(out, shaped_noise(1.5, 120.0, 900.0, env), 0.0, 0.7)
    mix_in(out, shaped_noise(1.5, 2500.0, 7000.0, lambda t: 0.35 * env(t)), 0.0, 0.5)
    mix_in(out, thud(0.12, 95.0, 0.03), 1.5, 0.35)
    return reverb(out, 0.25, 0.8)


def gate_beep():
    """Bahnsteigsperre / Zutrittsschranke schwenkt: dezenter Bestätigungston, kurzes Getriebesurren, Endanschlag."""
    out = [0.0] * int(1.3 * RATE)
    mix_in(out, tone(1568.0, 0.25, 0.08, ((1, 1.0), (2, 0.12))), 0.0, 0.22)        # einzelnes "Ding"
    env = lambda t: smooth(t, 0.0, 0.12) * (1.0 - smooth(t, 0.65, 0.85))           # noqa: E731
    mix_in(out, shaped_noise(0.9, 250.0, 1400.0, lambda t: env(t) * (0.8 + 0.2 * math.sin(2 * math.pi * 38.0 * t))),
           0.12, 0.6)
    mix_in(out, thud(0.12, 110.0, 0.03), 0.98, 0.55)
    return reverb(out, 0.15, 0.5)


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
    """Not-Halt-Hupe am Pult: Industriehupe (Rechteck ~ 420 Hz mit Membranresonanz), 0,45 s an / 0,15 s aus."""
    out = []
    for k in range(6):
        n_on, n_off = int(0.45 * RATE), int(0.15 * RATE)
        ph = 0.0
        for i in range(n_on):
            ph += 2 * math.pi * 420.0 / RATE
            sq = math.tanh(3.0 * math.sin(ph))                     # weich begrenztes Rechteck
            env = min(1.0, i / 200.0) * min(1.0, (n_on - i) / 300.0)
            out.append(env * sq)
        out += [0.0] * n_off
    res = biquad(out, "bp", 2100.0, 3.0)                       # Membran/Trichter
    return [0.55 * a + 0.9 * b for a, b in zip(biquad(out, "lp", 4000.0), res)]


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


def roller_thump():
    """Überfahren einer Seilrollenstation (alle 10 m): dumpfer Doppelstoß, leises Klappern der Rollen."""
    out = [0.0] * int(0.4 * RATE)
    mix_in(out, biquad(thud(0.3, 50.0, 0.07), "lp", 320.0), 0.0, 1.0)
    mix_in(out, biquad(thud(0.22, 68.0, 0.05), "lp", 380.0), 0.045, 0.55)
    rattle = biquad(biquad(noise(int(0.05 * RATE)), "hp", 900.0), "lp", 3200.0)
    mix_in(out, [c * math.exp(-i / (0.008 * RATE)) for i, c in enumerate(rattle)], 0.012, 0.15)
    return reverb(out, mix=0.22, size=1.3, damp=0.55)


def switch_clatter():
    """Abt'sche Weiche: Spurkranz und Laufrad über Herzstück und Seillücke - vier metallische Schläge, tiefer Stoß."""
    dur = 1.1
    out = [0.0] * int(dur * RATE)
    for k, (t, g) in enumerate(((0.0, 1.0), (0.09, 0.7), (0.42, 0.85), (0.5, 0.6))):
        mix_in(out, biquad(thud(0.25, 58.0 + 6 * k, 0.06), "lp", 420.0), t, 0.9 * g)
        mix_in(out, ping(610.0 + 40 * k, 0.22, 0.03, ((1.0, 1.0), (2.7, 0.35), (5.1, 0.12))), t + 0.004, 0.22 * g)
        mix_in(out, [c * math.exp(-i / (0.01 * RATE)) for i, c in enumerate(biquad(noise(int(0.06 * RATE)), "hp", 1500.0))],
               t, 0.2 * g)
    return reverb(out, mix=0.3, size=1.6, damp=0.5)


def pass_by():
    """Begegnung in der Ausweiche: Luftstoß und Fahrgeräusch des Gegenzugs, an- und abschwellend."""
    dur = 3.4
    n = int(dur * RATE)
    air = biquad(biquad(noise(n), "hp", 120.0), "lp", 1400.0)
    rum = biquad(biquad(noise(n), "lp", 160.0), "lp", 160.0)
    out = []
    for i in range(n):
        t = i / RATE
        env = math.exp(-((t - 1.3) / 0.55) ** 2)
        out.append(env * (0.8 * air[i] + 2.2 * rum[i]))
    mix_in(out, biquad(thud(0.4, 45.0, 0.12), "lp", 200.0), 1.05, 0.8)   # Druckstoß
    return reverb(out, mix=0.35, size=1.8, damp=0.5)


def main():
    write("Rolling", rolling(), loop=True)
    write("Hum", hum(), loop=True)
    write("Chime", chime())
    write("DoorMotor", door_motor())
    write("DoorOpen", door_open())
    write("DoorClose", door_close())
    write("CabDoorOpen", cab_door_open())
    write("CabDoorClose", cab_door_close())
    write("SlideDoor", slide_door())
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
    write("RollerThump", roller_thump())
    write("SwitchClatter", switch_clatter())
    write("PassBy", pass_by())


main()
