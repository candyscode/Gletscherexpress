# Gletscherexpress-Simulator – Arbeitsnotizen für Claude

Ziel und Vorbild: siehe `PROJEKT-BRIEFING.md`. Realistischer Standseilbahn-Simulator (UE 5.8, C++).

## Aufbau
- `Source/Gletscherexpress/SimCore/` – **Steuerungskern, reines C++ ohne Unreal-Typen**
  (Zustandsautomat, Fahrkurve, Überwachung, Bremsen, Störungen, Fahrphysik).
  - `SimParams.h` – alle Parameter (SI-Einheiten); „Annahme“ = nicht recherchiert.
  - `FunicularSim.*` – Kern. Koordinate `s` = Position Zug 1 ab Haltepunkt Tal; Zug 2 bei `L - s`.
  - `Faults.*` – Störcodes, Quittieren, Störprotokoll.
- `Source/Gletscherexpress/Game/` – dünne UE-Schicht: Strecke/Züge aus Grundformen, Kameras, Steuerpult (Slate, rein C++).
- `Tests/` – Kern-Tests mit MSVC, ohne Unreal: `powershell -ExecutionPolicy Bypass -File Tests\run_tests.ps1`
- `Scripts/` – Python-Editor-Skripte (Level-Aufbau) und Build-Skripte.

## Regeln
- Logik gehört in `SimCore` und wird dort getestet; UE-Code liest nur Zustand und ruft Befehle auf.
- Keine Blueprints/Binär-Assets für Logik oder UI. Level wird per Python-Skript erzeugt.
- SimCore muss mit `/W4 /WX` sauber bauen (UE-Shadowing-Regeln): keine gleichnamigen Locals/Member,
  keine Bezeichner, die UE-Makros sind (`check`, `verify`, `PI`, `TEXT` …).
- Texte in der Oberfläche auf Deutsch, Quelltexte UTF-8.

## Bauen / Starten
- Engine: `C:\Program Files\Epic Games\UE_5.8`
- Build: `powershell -ExecutionPolicy Bypass -File Scripts\build.ps1`
- Level neu erzeugen: `powershell -ExecutionPolicy Bypass -File Scripts\make_level.ps1`
- Spiel starten: `powershell -ExecutionPolicy Bypass -File Scripts\run.ps1`

## Stand (2026-11-25)
- MVP spielbar: Berg-/Talfahrt, Ausweiche, 2 Züge am Seil, Steuerpult (Slate), Fahrstand + freie Kamera.
- Steuerungskern: 100 Testprüfungen grün. UE-Build per `Scripts\build.ps1` sauber (UE 5.8.4).
- Im Spiel getestet: Start, Not-Halt, Quittieren, Zeitraffer, Kreuzung in der Ausweiche, Halt Bergstation.
- Nicht im Spiel getestet: Umsehen mit rechter Maustaste, Automatik-Umlauf, Übungsfehler (nur Kern-Tests).

## Fallstricke
- Eingabemodus GameAndUI: `SetHideCursorDuringCapture(false)` lassen, sonst geht jeder zweite Pult-Klick verloren.
- Geometrie ist reine Grundform-Instanzierung (ISM) zur Laufzeit; im Editor ist der Actor daher leer.
- Fahrzeit bei 12 m/s ≈ 6 min (Quelle sagt ~8 min → v_max ggf. niedriger, im Briefing als unsicher markiert).
