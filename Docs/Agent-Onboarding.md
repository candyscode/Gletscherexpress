# Einstieg für neue Entwickler (und ihren Coding-Agenten)

Ziel: Nach einem Klon des Repos kann ein neuer Entwickler mit seinem Agenten (z. B. Claude Code) sofort
weiterarbeiten, ohne den Verlauf der bisherigen Sitzungen zu kennen. Alles Wichtige steht in drei Dateien:

| Datei | Inhalt |
|---|---|
| `PROJEKT-BRIEFING.md` | Ziel, Vorbild (Pitztaler Gletscherexpress), Qualitätsanspruch, recherchierte Daten |
| `CLAUDE.md` | Aufbau, Regeln, Fallstricke, Stand je Bereich, **aktuelle Baustellen** (wird von Claude Code automatisch geladen) |
| `Docs/Agent-Onboarding.md` | dieses Dokument: Einrichtung, erste Schritte, Arbeitsweise |

Weitere Hintergründe: `Docs/Umbau-Bahnsteige.md` (Bahnsteige/Treppen, Türseiten), `Docs/Fab-und-Gelaende.md`
(Fab-Inhalte, Geländedaten Tirol).

## 1. Einrichtung (einmalig, Windows)

1. **Werkzeuge** installieren:
   - Unreal Engine **5.8.4** über den Epic Games Launcher (Standardpfad `C:\Program Files\Epic Games\UE_5.8`)
   - Visual Studio 2022 mit „Spieleentwicklung mit C++“
   - Blender **5.3** (`C:\Program Files\Blender Foundation\…`), Python **3.12** (Benutzerinstallation,
     `%LOCALAPPDATA%\Programs\Python\Python312\python.exe`), Git
   - Andere Pfade? Dann `Scripts\common.ps1` und die Pfade in `CLAUDE.md` anpassen.
2. **Repo klonen** nach `C:\Dev\Gletscherexpress`. Nicht in OneDrive o. Ä. legen, weil die Build-Ordner mehrere GB groß sind.
3. **Nicht im Git enthaltene Inhalte** holen (Lizenz bzw. Größe):
   - Texturen (Poly Haven, CC0): `powershell -ExecutionPolicy Bypass -File Scripts\fetch_textures.ps1` (Standard 4K, `-Res 2k` spart Platz)
   - Gelände Tirol (Laserscan-DGM, CC BY 4.0, Namensnennung „Land Tirol – data.tirol.gv.at“): `Scripts\fetch_terrain.ps1`
   - Lifte und Pisten (OpenStreetMap, ODbL): `Scripts\fetch_skiarea.ps1` (vor `build_terrain.py`/`build_skiarea.py`)
   - Fahrgäste: Fab-Paket **„City Sample Crowds“** (kostenlos, braucht eigenen Epic-Login) im Editor über
     Window → Fab → Add to Project nach `Content/CitySampleCrowd`. Ohne das Paket läuft das Spiel, nur ohne Fahrgäste.
   - Ausstattung (`GEProps.cpp`): Fab-Pakete nach `Content/NY_Subway` und `Content/Scene_Warehouse` (Liste und
     Größen: `Scripts\editor_python.ps1 list_fab_assets.py` -> `Saved/fab_assets.txt`). Fehlen sie, bleibt die Ausstattung weg.
     Außen: `CitySampleVehicles`, `Megaplant_Library` (Norway Spruce), Snowmobile unter `Content/Fab`. Pakete im Fab-Fenster
     einzeln hinzufügen und jeden Download abwarten, erst dann den Editor schließen.
4. **Grafik, Töne und Durchsagen erzeugen** (Blender → Materialien → Import): `Scripts\build_art.ps1`
5. **Bauen** mit `Scripts\build.ps1`, **Steuerungskern-Tests** mit `Tests\run_tests.ps1` (erwartet: 253 Prüfungen, 0 Fehler).
6. **Level erzeugen** (falls nötig) mit `Scripts\make_level.ps1`, **starten** mit `Scripts\run.ps1 -Windowed`.

Bekannte Stolpersteine bei der Einrichtung:
- **Windows Smart App Control** blockiert die selbst gebaute DLL. Dann starten weder Spiel noch Editor-Python
  (Log `GetLastError=4551`). Ob es abgeschaltet wird, entscheidet der Nutzer selbst.
- Der **erste Start nach Shader-Änderungen** dauert lange (SM6, Raytracing). Das Fenster bleibt so lange schwarz.
- **„Fehlende Projekteinstellungen“**-Meldungen sind über `Config/DefaultEngine.ini` gelöst. Bei neuen Meldungen dort ergänzen.

## 2. Arbeitsweise (für Mensch und Agent)

- **Logik gehört in `Source/Gletscherexpress/SimCore`** (reines C++, ohne Unreal) und wird in `Tests/CoreTests.cpp`
  getestet. Die Unreal-Schicht (`Game/`) liest nur Zustand und ruft Befehle auf.
- **Modelle per Python in Blender** (`Scripts/blender/*.py`), nie von Hand im Editor; Materialslot-Namen = `MI_*`.
  Danach importieren: `Scripts\editor_python.ps1 import_meshes.py`.
- **Keine Blueprints**, das Level baut ein Skript.
- **Prüfen ohne Fernsteuerung:**
  - `Scripts\tour.ps1 [-Extra "-GETourFrom=N -GETourTo=M"]` fährt feste Ansichten ab und speichert Bilder in
    `Saved\Screenshots\WindowsEditor\Tour_*.png`. Eine neue Ansicht ist ein neuer `case` in `GetTourShot`.
  - `Scripts\check.ps1` ist der automatische Prüflauf: schwebende Teile, Türflügel, Lichtraum des Zuges,
    Fahrgäste, Ersatzmaterialien. Bericht in `Saved\Check\Bericht.md`. Vor jedem Commit laufen lassen, Ziel: 0 Funde.
- **Spiel nur mit `Scripts\stop_game.ps1` beenden**, nie per `taskkill /IM UnrealEditor.exe`: Das schließt auch einen
  offenen Editor, etwa mitten in einem Fab-Download. Solange der Editor mit dem Projekt offen ist, keine
  Editor-Python-Läufe starten.
- Oberflächentexte auf Deutsch, Quelltexte UTF-8. In `.ps1` keine Umlaute (Windows PowerShell 5.1 liest ANSI).
- Commits klein und beschreibend, auf Deutsch.

## 3. Erste Stunde für einen neuen Agenten

1. `CLAUDE.md` vollständig lesen, besonders **Fallstricke** und **Aktuelle Baustellen**.
2. `Tests\run_tests.ps1` ausführen. Grün? Dann `Scripts\build.ps1`.
3. `Scripts\tour.ps1 -Extra "-GETourFrom=60 -GETourTo=70"` ausführen und die Bilder ansehen: Leitstand und Fahrgastwechsel.
4. Die oberste offene Baustelle aus `CLAUDE.md` übernehmen und nach jedem Schritt Tests, Rundgang und Prüflauf laufen lassen.

## 4. Bedienung im Spiel (Kurzfassung)

- **Esc** öffnet das Hauptmenü (Startpunkte, Übungen, Betriebsart, Grafik, Lautstärke, Tastenübersicht).
- **H** Lernmodus: Erklärung des Bedienelements unter der Maus.

- **Betriebsarten** (Schlüssel BETRIEBSART):
  - **Automatik:** alles automatisch
  - **Halbautomatik:** Fahrt nach Fahrkurve, Türen und START von Hand
  - **Hand:** Langsamfahrschalter N/L1/L2 (W/S), START/HALT
  - **Revision:** kein Fahrgastbetrieb
- **Türen:**
  - **FG-WECHSEL** führt den ganzen Fahrgastwechsel automatisch aus.
  - **AUSSTIEG** und **EINSTIEG** öffnen je eine Seite (Tal: Ausstieg links, Einstieg rechts; Berg umgekehrt).
  - **TÜREN ZU** schließt alle Türen. Gestartet wird nur bei verriegelten Türen.
- **Schnellreise zu Fuß:** 1 Bahnsteig Tal, 2 Bahnsteig Berg, 3 Ausgangsstollen, 4 Parkplatz Tal,
  5 Maschinenraum Berg, 6 Leitstand Tal. E steigt ein bzw. setzt sich, F öffnet die FREY-Großansicht,
  V oder Mausrad beugt sich im Fahrstand vor.
- **Leitstand** (Taste 6): Pult wie im Fahrstand, zu Fuß per Mausklick bedienbar (unbemannter Betrieb), Tunnel- und
  Stationslicht, Monitorwand mit 6 Kameras.
- **Grafik:** F7 schaltet Ultra / Hoch (Standard) / Mittel; Messlauf `Scripts\bench.ps1`.
- **Diagnose:** F9 schreibt die Monitorbilder, F10 nimmt Ton auf (`Saved\Audio`).
