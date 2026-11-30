# Erzeugt Durchsagen (Ann_*) und Sprechstellen-Texte (Sprech_*) mit freien neuronalen Piper-Stimmen als Roh-WAV
# (44,1 kHz, mono, 16 bit) nach SourceArt/Sounds/raw. Danach macht Scripts/process_announcements.py daraus den Klang
# von Lautsprecheranlage bzw. Gegensprechstelle (SourceArt/Sounds/SW_*.wav), Scripts/import_sounds.py importiert.
#
# Stimmen (rhasspy/piper-voices, Download einmalig, nicht im Git):
#   python -m piper.download_voices --download-dir SourceArt/Voices de_DE-thorsten-high de_DE-kerstin-medium
#   thorsten-high  CC0  Thorsten-Voice (Thorsten Müller)  -> Lautsprecherdurchsagen, Leitstand
#   kerstin-medium CC0  rhasspy dataset-voice-kerstin      -> Kassa Talstation, Fahrgast am Notruf
#   (de_DE-mls-medium geprüft und verworfen: alle 236 Sprecher unverständlich, Vosk-Wortfehler > 100 %)
# Texte: Scripts/announcements.json (UTF-8). Aufruf: python Scripts/make_announcements_piper.py
import array
import io
import json
import os
import wave

from piper import PiperVoice, SynthesisConfig

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
VOICES = os.path.join(ROOT, "SourceArt", "Voices")
OUT = os.path.join(ROOT, "SourceArt", "Sounds", "raw")
RATE = 44100

# Stimme, Sprecher (nur mls), Sprechtempo (length_scale > 1 = langsamer) je Text
CAST = {
    "Ann": ("de_DE-thorsten-high", None, 1.12),           # ruhig und deutlich wie eine Bahnhofsdurchsage
    "Sprech_Leitstand": ("de_DE-thorsten-high", None, 1.0),
    "Sprech_Tal": ("de_DE-kerstin-medium", None, 1.05),
    "Sprech_Notruf": ("de_DE-kerstin-medium", None, 0.95),   # aufgeregt, etwas schneller
}


def cast_for(name):
    return CAST["Ann"] if name.startswith("Ann_") else CAST[name]


def resample(samples, src, dst):
    """Linear auf die Zielrate (Piper liefert 16/22,05 kHz, die Klangkette rechnet mit 44,1 kHz)."""
    if src == dst:
        return samples
    n = int(len(samples) * dst / src)
    out = array.array("h", bytes(2 * n))
    step = src / dst
    for i in range(n):
        p = i * step
        k = int(p)
        f = p - k
        a = samples[k] if k < len(samples) else 0
        b = samples[k + 1] if k + 1 < len(samples) else a
        out[i] = int(a + (b - a) * f)
    return out


def main():
    os.makedirs(OUT, exist_ok=True)
    with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "announcements.json"), encoding="utf-8") as fh:
        texts = json.load(fh)
    loaded = {}
    for name, text in texts.items():
        model, speaker, length = cast_for(name)
        if model not in loaded:
            loaded[model] = PiperVoice.load(os.path.join(VOICES, model + ".onnx"))
        voice = loaded[model]
        cfg = SynthesisConfig(speaker_id=speaker, length_scale=length, noise_scale=0.6, noise_w_scale=0.75)
        buf = io.BytesIO()
        with wave.open(buf, "wb") as wf:
            voice.synthesize_wav(text, wf, syn_config=cfg)
        buf.seek(0)
        with wave.open(buf) as rf:
            src = rf.getframerate()
            pcm = array.array("h", rf.readframes(rf.getnframes()))
        pcm = resample(pcm, src, RATE)
        path = os.path.join(OUT, "SW_%s.wav" % name)
        with wave.open(path, "wb") as wf:
            wf.setnchannels(1)
            wf.setsampwidth(2)
            wf.setframerate(RATE)
            wf.writeframes(pcm.tobytes())
        print("geschrieben: %s  (%s, %.1f s)" % (path, model, len(pcm) / RATE))


main()
