# Gletscherexpress-Simulator – Arbeitsnotizen für Claude

Ziel und Vorbild: siehe `PROJEKT-BRIEFING.md`. Realistischer Standseilbahn-Simulator (UE 5.8, C++).
Neu im Projekt? Zuerst `Docs/Agent-Onboarding.md` (Einrichtung, Arbeitsweise), dann unten **Aktuelle Baustellen**.
Repo: GitHub `candyscode/Gletscherexpress` (öffentlich). Nicht im Git: Fab „City Sample Crowds“, Texturen, Gelände
(per Skript bzw. Fab laden, siehe Onboarding).

## Aktuelle Baustellen (Stand 2026-11-28, Reihenfolge = Priorität)
1. **Türsteuerung neu – geprüft, von Hand noch einmal durchspielen.** SimCore: `OpenExitSide`, `OpenEntrySide`,
   `StartExchange` (Taste FG-WECHSEL, Ablauf über die Automatik-Phasen bis `AutoPhase::Bereit`), Seitenwechsel über
   `PendingSide`, `ToAlight`/`Boarded` je Zug (Eingestiegene steigen beim selben Halt nicht wieder aus); Tests
   `TestDoorSides` grün. 3D-Pult: linke Tastergruppe 4 Reihen (FG-WECHSEL/AUSSTIEG/EINSTIEG/TÜREN ZU, Lampen
   OFFEN LI/RE); der Prüflauf klickt alle 207 Bedienelemente aller 5 Pulte per Sichtlinie an (0 Funde). Seit
   2026-11-30 spielt `TestDoorCyclesAllModes` je drei Umläufe in Halbautomatik und Hand (AUSSTIEG -> EINSTIEG ->
   TÜREN ZU -> START) und sechs Fahrgastwechsel in Automatik durch (grün). Offen nur noch: Gefühl am echten Pult.
2. **Fahrgastfluss (`Game/GEFlow.cpp`) – läuft (Stand 2026-11-30).** City-Sample-Figuren steigen aus und ein
   (Gehanimation `*_N_Walk_F*`, Wurzel festgehalten), eigene Spur je Figur (`Lane`), Abstand zum Vordermann (`Wait`),
   Wege mit Bodenstrahlen (`FlowFloorAt`, nur Bahnsteige/Querungen/Gebäude) und `FlowRefine` (0,7 m über Treppen).
   Tal: Ausstieg links -> Querung -> Ausgangsgang -> Parkplatz; Einstieg Warteraum -> Glastür -> rechter Bahnsteig.
   Berg: Ausstieg rechts -> Stollen -> Terrasse; Wartende oben am linken Bahnsteig, Nachschub von der Terrasse.
   Rundgang 62–75 (62 löst FG-WECHSEL aus), Prüflauf „Laufweg“ tastet 82 Wege mit einer Figurkapsel ab (0 Funde).
   Dabei behoben: Gelände ragte am Bergausgang in Stollen/Türdurchgang (neu `SM_TerrainExit`, 0,5-m-Raster,
   Fernbereich dort ausgeschnitten), Außengeländer Bergbahnsteig versperrte den Stollen (`outer_gap`), fehlende
   Schwelle in den Parkplatztüren Tal. Am Wegende bleiben Figuren stehen (`EGEFlowState::Leaving`), bis die Kamera
   weit weg ist oder nicht hinsieht, erst dann werden sie verborgen; Abstand zum Vordermann 1,05 m.
3. **Leitstand – erledigt (2026-11-30).** Streckenbild als Wandanzeige über der Monitorwand und Störprotokoll am
   Seitentisch (`Game/GELeitstandDisplay.*`, `EGELeitstandView`, 4 Hz solange jemand im Raum ist), Fernquittieren
   über QUITT am Leitstandpult. Rundgang 76/77, Ausweiche 78/79 (Kamera nah über der Kreuzungsstelle; die
   Überwachungsbilder rendern ohne indirektes Licht, daher Belichtung +1,4).
4. **Durchsagestimme – erledigt (2026-11-30).** Freie Piper-Stimmen (CC0): `de_DE-thorsten-high` (Durchsagen,
   Leitstand), `de_DE-kerstin-medium` (Kassa, Notruf); `Scripts/make_announcements_piper.py`, Stimmmodelle in
   `SourceArt/Voices` (nicht im Git, Download-Befehl im Skript). `build_art.ps1` nimmt Piper, sonst Hedda als Ersatz.
   Verständlichkeit per Vosk geprüft (Wortfehler 11 % roh, Hedda 13 %); `de_DE-mls-medium` ist unbrauchbar.
   Lizenzen aller Fremdinhalte: `Docs/Lizenzen.md`.
5. **Signaltöne – erledigt (2026-11-30).** Echte Aufnahmen von BigSoundBank (CC0, ohne Login; HTML-Seiten sind
   per Cloudflare für Skripte gesperrt, die Mediendateien `/UPLOAD/flac/<Nr>.flac` nicht): Türschließwarnung (3343),
   Signalhorn (2846), Ruf der Sprechstelle (0375). `Scripts/fetch_sounds.ps1` lädt, `Scripts/library_sounds.py`
   schneidet und pegelt (ersetzt die synthetischen Töne, läuft in `build_art.ps1` nach `make_sounds.py`). Gong,
   Türmotor, Schiebetüren, Sperren bleiben synthetisch (keine passende freie Aufnahme; SNCF-Jingle bewusst nicht –
   geschützte Hörmarke). Türgeräusche kommen jetzt von der offenen Seite; die Abfahrtsdurchsage entfällt beim
   Seitenwechsel (`IsSideChangePending`). Ton des Rundgangs aufnehmen: `-GETourAudio`.
6. **Leistung / Grafikstufen – erledigt (2026-11-30).** `Game/GEQuality.*`: Ultra (Raytracing-Schatten, Lumen-
   Qualität 4), **Hoch = Standard** (virtuelle Schattenkarten, Lumen-Qualität 1, 67 % + TSR), Mittel (50 %, Skalierung 2);
   F7 schaltet um, `-GEQuality=0..2`. Konsolenvariablen mit `ECVF_SetByCode` setzen (Spieleinstellung liegt UNTER den
   Projekteinstellungen der `DefaultEngine.ini` und wäre wirkungslos); Lumen-Qualität steckt im Post-Process der
   Anlage (`ApplyQualityPostProcess`). Messlauf `Scripts\bench.ps1` (`-GEBench`, 8 Ansichten x 4 Durchgänge,
   Bericht `Saved/Bench/Bench.md`, `-GEBenchProfile=N` schreibt ein GPU-Profil ins Log). RTX 5080: Ultra 1080p 20–48 FPS
   (Raytracing-Schatten der ~25 Hallenleuchten ~23 ms, Lumen-Qualität 4 ~10 ms). Detailstufe der Figuren
   (`UpdateCrowdLod`: weiter als 80 m oder außerhalb des Blickfelds -> Animation und Tick aus) senkt den Spiel-Thread
   von ~14 auf 5–8 ms. Ergebnis: Hoch 1080p 51–171 FPS, Hoch 4K 33–105, Mittel 4K 67–160 FPS.
7. **Hauptmenü – erledigt (2026-11-30).** `Game/GEMainMenu.*` (Slate): beim Start und mit Esc; Startpunkte (Fahrstand,
   Bahnsteig Tal, Bergstation, Leitstand, freie Kamera), Betriebsart, Grafikstufe, Lautstärke (`SetTransientPrimaryVolume`),
   Tastenübersicht. Bei `-GETour/-GECheck/-GEBench/-GENoMenu` aus. Steuerpult/FREY werden ausgeblendet, solange es offen
   ist (sie zeichnen sonst darüber). Rundgang 80 zeigt das Menü (Bild mit Oberfläche).
8. **Übungen mit Bewertung – erledigt (2026-11-30).** SimCore: `StartScenario(ScenarioId)` (Normalbetrieb, Störung im
   Tunnel, Fahrgastnotruf, Seilstörung), `ScenarioStatus` (Aufgaben, erledigt, Notizen, Punkte). Ereignisse laufen über
   `Emit()` (statt `Events.push_back`), damit die Übung sie sieht; Übungsfehler werden nach einer Strecke eingespielt und
   nach dem Ruf an den Leitstand zurückgenommen; zusätzliche Störungen -15, Reaktionszeiten und Haltegenauigkeit werden
   bewertet. Tests `TestScenarios` (alle vier durchgespielt). UE: Hauptmenü Abschnitt ÜBUNGEN (startet im führenden
   Fahrstand), Aufgabenliste oben links (`GetScenarioText`), Rundgang 81.
9. **Fahrgastandrang nach Uhrzeit – erledigt (2026-11-30).** `GetTimeOfDay` (Start `DayStartHour` 8:00, läuft mit dem
   Zeitraffer), `GetDemand(Station)`: vormittags Tal ~95 %, mittags gemischt, nachmittags Berg ~95 %; `RandomLoad(Station)`
   ± 30 %. Uhren in Fahrgastanzeige und Leitstand zeigen die Simulationszeit. Test `TestDemand`.
10. **Seildehnung – erledigt (2026-11-30).** `UpdateSurge`: Zug als gedämpfter Schwinger zwischen Zugseil (EA/Länge bis
   Treibscheibe) und Spannseil (halbe Steifigkeit bis Seilgrube Tal), angeregt durch die Seilbeschleunigung;
   `GetTrainSurge` nur für die Darstellung (`TrainTransform`), die Regelung sieht die Seilstellung. Im Stillstand
   Dämpfung 0,7. Test `TestRopeSurge`.
11. **Lernmodus – erledigt (2026-11-30).** Taste H (Standard an): Maus über einem Bedienelement in Fahrstand/Leitstand
   zeigt Titel und Erklärung (`Game/GEHelpTexts.h`, Tabelle je Id). Rundgang 82 legt die Maus über QUITT.
12. **Wetter außen – erledigt (2026-11-30).** `SetWeather(0..2)` (Menü WETTER, Startoption `-GEWeather=`): sonnig /
   bewölkt / Schneefall. In `UpdateOutside`: Sonne 85 000 / 11 000 / 2 600 lx, Lichtwinkel, Himmelslicht ×1 / 1,6 / 1,9,
   Höhennebel. Wichtig: die Nebelfarbe ist eine Leuchtdichte (cd/m²) – bei Tageslicht 1 500–3 000, sonst wirkt der
   Nebel schwarz und die Atmosphäre mischt Himmelsblau hinein (`SkyAtmosphere->SetHeightFogContribution(0)` bei
   Bewölkung). Schneeflocken `UpdateSnow`: 3 400 Würfel 2,6 cm um die Kamera, selbstleuchtend ~ Nebelhelligkeit.
13. **Skigebiet – erledigt (2026-11-30).** Lifte und Pisten aus OpenStreetMap (`Scripts\fetch_skiarea.ps1` ->
   `SourceArt/Terrain/osm/skiarea.json`, ODbL). `build_skiarea.py`: Wildspitzbahn, Mittelbergbahn (Gondel),
   Gletschersee (Sessel), Brunnenkogellift (T-Bügel), Mittagskogel (Teller) mit Stützen (Höhe nach Bodenfreiheit des
   Seils mit Durchhang), Seilen, Stationen -> `SM_SkiLifts`; Seilschleifen als erzeugter Header `Game/GESkiLiftData.h`.
   `Game/GESkiArea.cpp`: fahrende Gondeln/Sessel/Bügel (ISM, Bügel auf Hüfthöhe über dem Boden, Talfahrt eingezogen),
   nur sichtbar, solange die Kamera draußen ist; `-GENoSki` schaltet ab. Pisten: Vertex-Farbe R im Gelände
   (`build_terrain.py` `piste_mask`), `M_Terrain4` zeigt präparierten Schnee mit Spurstreifen quer zur Fallinie.
   Hinter der Kaverne (Blender-Y < −16 m) gilt die Kamera als draußen. Rundgang 83–85.
14. **Standseilbahn verfeinert – erledigt (2026-11-30).**
   - Fahrzeit: Wikipedia 43,2 km/h und 432 s (7,2 min); `VMax` 12 m/s bleibt Auslegung/Überdrehzahl, gefahren wird
     `VService` 10,6 m/s (kalibriert: 432–433 s), Anfahren/Bremsen 0,5 m/s². Strecke laut OSM gerade (maxspeed 43).
   - Physik: Gegenseil (`CounterRopeMassPerMeter` 3,6 kg/m) gleicht das Seilgewicht teilweise aus; Treibscheibe als
     eigener Körper, Seilkräfte je Seite (`GetRopeTension`), Haftgrenze nach Euler-Eytelwein (`SheaveCapacity`);
     Übungsfehler „Rillenfutter verölt“ (μ 0,03) -> Seil rutscht, F402 Seilschlupf -> Schienenzangenbremse;
     Geber 1 = Treibscheibe, Geber 2 = Strecke, Quittieren im Stillstand gleicht ab. Energie Bezug/Rückspeisung
     (`GetDriveEnergyIn/Out`, Wirkungsgrad 0,93): voll bergwärts ~71 kWh, voll talwärts ~34 kWh zurück. Steuerpult
     und Leitstand zeigen es. Test `TestSheaveAndEnergy`.
   - Fahrgäste im Zug: während der Fahrt füllt `GEFlow` aus einem Vorrat (24 verborgene Figuren) auf ~1 Figur je
     8 Fahrgäste auf, nur außerhalb des Blickfelds.
   - Ton/Bewegung: `RollerThump` je Seilrollenstation (10-m-Takt), `SwitchClatter` an den Weichen, `PassBy` bei der
     Begegnung, Fahrklang lauter/heller im Wellblech, gedämpft in der Kaverne; Wanken (Schlingern + Neigung in den
     Bögen der Ausweiche, < 0,4°) in `TrainTransform`. Rundgang 86 fährt wirklich (x2,5) bis zur Begegnung.
15. **Stationen verschönert (2026-11-30, laufend).** Schilder-Atlas `Scripts/make_signs.py` (Pillow, Bahnschrift):
   Leuchtplakate aus Spielbildern (`Scripts/poster_src`), Wegweiser, Stationsnamen, Fluchtweg, Zifferblatt,
   Abfahrtsanzeige, gelbe Liftwegweiser -> `SourceArt/Textures/T_signs_diff.jpg` + `signs_layout.json`; in Blender
   `attach_signs` (Atlas-UVs, u gespiegelt wegen des Y-Spiegels beim FBX-Import; rechts-Vektor = Blickrichtung x oben),
   Material `MI_SignAtlas` (M_ScreenRT, Leuchtkasten). Bahnsteige (`platform_dressing`): Granit (`MI_GraniteFloor`),
   Alu-Paneele, Plakate, Stationsname, Stelen, Feuerlöscher, Notruf, Kameras, Bank, LED-Kante; Bahnhofsuhren mit
   Zeigern nach Simulationszeit (`GEClocks.cpp`, Positionen im erzeugten `GEStationClocks.h`). Talstation: Fliesen,
   Plakate, Hängeschilder, Abfahrtsanzeige, Zirben; außen Lärche, Fahnen, Skibus-Haltestelle, Autos, Bäume.
   Bergstation: Stollen mit Lambris/Plakaten/Gitterrost, Fassade Lärche + Schriftzug, Liegestühle, Fahnen,
   Liftwegweiser, Pistenraupe (`ground_at` nutzt build_terrain.py). Maschinenhalle: Werkbank, Rollenregal,
   Gabelstapler, Palette, Bodenmarkierungen. Neue Poly-Haven-Texturen (2K): granite_tile, brown_planks_05,
   anti_skid_tiles, floor_tiles_06.
16. **Gelände und Wald (2026-12-01).** Vertex-Farbe im Gelände: R Piste, G Gletscher (OSM natural=glacier inkl.
   Felsinseln, `glacier.json` über `fetch_skiarea.ps1`), B Fels (Neigung > 35° und Grate aus dem Raster, geglättet).
   WICHTIG: `import_meshes.py` setzt `vertex_color_import_option = REPLACE` (Vorgabe ignorierte die Farben!).
   `M_Terrain5`: Fels nach Maske, bläulicher Gletscherschnee, blankes Eis mit Spalten nur in steilen Brüchen.
   Feine Geländestücke (0,5/2,5 m) werden nach dem Abtasten geglättet (`blur2d`), sonst Interpolations-Terrassen.
   Wald um die Talstation: `build_forest.py` (13 740 Fichten bis 2 050 m, < 38°) -> `SM_Conifer` + `GEForestData.h`,
   `BuildForest` (ISM, `-GENoForest`). Sonniger Dunst hell (Leuchtdichte ~4 500), sonst ferne Berge dunkel.
   Messlauf danach: Hoch 1080p 60–158 FPS, Hoch 4K 35–99. NÄCHSTER SCHRITT: echte Modelle statt Code-Modelle
   (Nutzer lädt aus Fab: Megascans Felsen/Fichten/Schnee, City Sample Vehicles, Pistenraupe) – Pistenraupe, Autos,
   Bäume per Code sehen zwangsläufig nach Klötzchen aus.
17. **Fab-Ausstattung (2026-12-01).** `Game/GEProps.cpp` (`BuildProps`, `BuildPropSpots`, `-GENoProps`):
   - Innen: NY-Subway-Fahrkartenautomaten (Kassenhalle, `PropYawWall` 180°), Getränkeautomat (Warteraum),
     Warehouse-Regal mit Paletten (Regal hat keine Fachböden!), Fässer, Sackkarre, Leiter, Megascans-Abziehbilder.
   - Außen an Aufstellpunkten aus `build_world.py` (`prop_spot` -> erzeugtes `GEPropSpots.h`): City-Sample-Autos
     (Karosserie `_No_Wheel` + 4 Räder, Lack über Custom Primitive Data 0 = Zeile in `CarPaint_Gradient`:
     0,04 Silber, 0,45 Schwarz, 0,65 Grau, 0,80 Blau, 0,87 Rot; 0,09–0,34 Taxigelb meiden; Modelle 02/03/12/13
     sind NY-Taxi/Polizei), Bus an der Skibus-Haltestelle, Motorschlitten der Pistenrettung (Bergstation, statt
     Code-Pistenraupe), Fichten in Pflanzkübeln und am Parkplatz. Karosserien tragen den Tag `GEResting`
     (Prüflauf: Räder haben keine Kollision).
   - Wald (`BuildForest`): Megaplant „Norway Spruce“ A–D (Nanite-Skelettnetze 27/21/16/6,5 m) als
     `UInstancedSkinnedMeshComponent`, Variante nach Höhe; Ersatz `SM_Conifer` mit `-GEOldForest` oder ohne Paket.
     WICHTIG: Äste hängen als Nanite-Assembly -> `r.Nanite.Foliage=1`, `r.Nanite.AllowAssemblies=1` in
     DefaultEngine.ini, sonst kahle Stämme. Messlauf danach: Hoch 1080p 58–122 FPS, Hoch 4K 34–95.
   - Pfade/Größen: `Scripts/list_fab_assets.py` -> `Saved/fab_assets.txt`. Fab-Inhalte NICHT ins Git (öffentliches
     Repo, Fab-Lizenz). Rundgang 89–93. Fab-Download im Editor: Pakete EINZELN „Add to Project“ (69 gleichzeitig
     brachen ab). Ein Paket speicherte die `.uproject` als UTF-16 (Plugin ProceduralVegetationEditor) -> UTF-8.
   - Teil 2 (2026-12-01): Gelände/Schneewälle mit Megascans-Farbe+Normalen (CleanSnow, RockWall aus
     AutomotiveWinterScene; `create_materials.py` `fab_tex`, Rauheit/AO bleiben Poly Haven, weil TRO/HRO andere Kanäle
     haben). Tunnel: Kabelträger + Kabel (Metro Maintenance) an der Gleisseite in 2,5 m (`BuildTunnelCables`,
     `CableHeight`, dem Röhrenquerschnitt nach geneigt). Schaltkästen (`FuseBoxYaw` 180°) Werkstatt Tal und
     Maschinenraum Berg, Palette mit Plane, Bänke (Nelson auf Bahnsteigen, Parkbank Terrasse/Bushaltestelle),
     verschneites Schild. Aufstellpunkte auch im Bahnsteig-Rahmen (Rahmen 2 + Bahnsteig-Index). Rundgang 94–97.
   - Teil 3 (2026-12-01): Felsen, Eisklippen, Schneehaufen um die Bergstation. `Scripts/blender/build_rocks.py`
     (Blender, wie build_forest.py) wählt Plätze im 5-m-Raster von SM_TerrainNear: Felsabbrüche (Quarry Cliff,
     Rock Assembly) in Fels > 0,7 und > 36°, Stirn hangabwärts; Blöcke (Megascans) am Fels-Schnee-Übergang;
     Eisklippen in Gletscher > 17°; Räumwälle an Pistenrändern; frei bleiben Pisten, Liftlinien ±15 m, Terrasse,
     Bauwerke -> `GERockData.h` (~2 750). Unreal `BuildRocks` (ISM je Modell, in `SkiIsm` -> nur draußen sichtbar).
     WICHTIG: Cliff-/Eis-Scans sind offene Schalen (nur Vorderseite) -> `RockFaceYaw`/`IceFaceYaw` -90°, Rückseite
     liegt am Hang. Eis der Winterszene wird schwarz -> `MI_GlacierIce`; Megascans-Schneehaufen sind grauer
     Straßenschnee -> `MI_SnowPile`. Flache Outcrops (4/5) sehen von oben wie graue Flecken aus -> nicht verwendet.
     Diagnose: `-GERockLineup` + Rundgang 101/102 (alle Modelle in einer Reihe), 98–100 nächster Fels/Eis/Wall.
   - Noch ungenutzt: SimpleRocks, Leitplanke, Häuser, Strommasten, Monitore (keine passende Stelle), Snow Trees
     Pack (ein einziges 470-m-Mesh).
18. Offen (Ideen): Pistenmarkierungen, Skifahrer auf Pisten und Liften, Wetter auch am Parkplatz Tal prüfen,
   Stromausfall mit Notantrieb und Bergung, Evakuierung über die Wartungstreppe als Übung, Schichtbeginn-Ablauf.

## Aufbau
- `Source/Gletscherexpress/SimCore/` – **Steuerungskern, reines C++ ohne Unreal-Typen**
  (Zustandsautomat, Fahrkurve, Überwachung, Bremsen, Störungen, Fahrphysik).
  - `SimParams.h` – alle Parameter (SI-Einheiten); „Annahme“ = nicht recherchiert.
  - `FunicularSim.*` – Kern. Koordinate `s` = Position Zug 1 ab Haltepunkt Tal; Zug 2 bei `L - s`.
  - `Faults.*` – Störcodes, Quittieren, Störprotokoll.
- `Source/Gletscherexpress/Game/` – dünne UE-Schicht: platziert die Blender-Modelle, Licht/Nebel/Post-Process, Kameras,
  Steuerpult (Slate, rein C++).
- `Scripts/blender/` – **Modelle per Python in Blender** (`build_train.py`, `build_world.py`, Hilfen `gx_blender.py`).
  Materialslots heißen wie die Unreal-Materialinstanzen (`MI_*`) und werden beim Import automatisch zugeordnet.
- `Scripts/create_materials.py` – Materialbibliothek (`/Game/Art/Materials`); `Scripts/import_meshes.py` – FBX-Import mit Nanite.
- `References/` – Fotos/Screenshots des echten Gletscherexpress (Vorbild für Modelle und Fahrstand).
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
- Spiel starten: `powershell -ExecutionPolicy Bypass -File Scripts\run.ps1 -Windowed`
- Grafik neu erzeugen (Blender → Materialien → Import): `powershell -ExecutionPolicy Bypass -File Scripts\build_art.ps1`
  (Texturen vorher einmal per `Scripts\fetch_textures.ps1` – Standard 4K, `-Res 2k`, `-Force` lädt neu; Blender 5.3 liegt unter `C:\Program Files\Blender Foundation`)

## Stand (2026-11-25)
- MVP spielbar: Berg-/Talfahrt, Ausweiche, 2 Züge am Seil, Steuerpult (Slate), Fahrstand + freie Kamera.
- Steuerungskern: 395 Testprüfungen grün (Stand 2026-11-30). UE-Build per `Scripts\build.ps1` sauber (UE 5.8.4).
- Im Spiel getestet: Start, Not-Halt, Quittieren, Zeitraffer, Kreuzung in der Ausweiche, Halt Bergstation.
- Im Spiel getestet (2026-11-26): Automatik-Umlauf (x20), Übungsfehler Seillage (auslösen, beheben, quittieren).
- Nicht im Spiel getestet: Umsehen mit rechter Maustaste (per Fernsteuerung nicht möglich).

## Grafik (Stand 2026-11-25)
- Zug nach Carvatech-Design (Kanzel, gestufte Abteile, Glas, EXPRESS-/Steinbock-Linien, Innenraum, Kommandostände),
  Spritzbeton- und Wellblechröhre, Felskaverne an der Ausweiche, Talstation (Putz/Holz), Bergstation (Felskaverne),
  Bahnsteigtreppen mit Sperren. Lumen mit Hardware-Raytracing (SM6), Volumennebel, Post-Process im Actor.
- Kanzel (neu 2026-11-26, nach Foto 2022_06_02_..._35_, ..._12_ und Screenshot 170116): facettierter Bug in
  `build_nose()`, Frontscheibe ~25° zurückgeneigt und nach oben schmaler, Eckscheiben mit schwarzen A-Säulen,
  Seitenfenster bis zur Fahrertür, Dachhaube mit Schirm, Frontkragen (Oberkante 1,55 m über Schiene) mit zwei
  LED-Leisten, Bugschürze; Wischer mit Achse an der Scheibenunterkante, liegt auf dem Glas. Vorschau-Renders zum
  Vergleich mit den Fotos: Blender-Skript wie in der Sitzung (Front/3-4/Seite), lohnt vor jedem Import.
- Fahrertür Bahnsteigseite: Öffnung im Wagenkasten + Türblatt `SM_CabDoor` (dreht nach außen, Kollision nur zu).
  Zustand im SimCore (`TrainState::CabDoor`, `ToggleCabDoor`, Startfreigabe „Fahrertüren zu“). Tür nur per Klick
  auf die Klinke (innen/außen, `HandleCabDoorClick`); E vor offener Tür = einsteigen, E im Kommandostand = Platz
  nehmen, im Sitzen E = aufstehen. Türblatt blockiert die Figur nur geschlossen (Pawn-Kanal), Klicks treffen immer. Tür 73 cm breit, Figur Radius 25 cm; End-Fahrgasttüren 1,10 m zur Mitte versetzt (Sperrensockel).
- Lack: `M_CarPaint` mit Shading-Modell Clear Coat (Standard-Klarlack), blaustichiges Anthrazit; Glas Opazität 0,45.
- FREY-Touchpanel (`Game/GEFreyPanel.*`, Slate-Leaf-Widget in 1280x800-Basiskoordinaten): auf dem HMI-Touchpanel
  in der Mitte der Alu-Tasterplatte (wie im Foto; flach, 26 x 16,25 cm, kein eigener Monitor mehr), in beiden
  Kommandoständen (FWidgetRenderer -> Render-Target -> `M_ScreenRT`) und als bedienbare Großansicht auf Taste F
  (Navigation, Durchsagen). Energiemodell (4 Batteriesysteme, Generator, Ladeschiene), Drehmoment in % im SimCore.
- Offen: Fahrgäste (Fab City Sample Crowds/MetaHuman, braucht Login des Nutzers, siehe `Docs/Fab-und-Gelaende.md`),
  Gletscherblick draußen (Tiroler DGM-Gelände, CC BY 4.0, Download erst nach Zustimmung).

## Stand 2026-11-25 (Abend)
- Zu Fuß gehen (`Game/GEWalker.*`, Standardfigur): Treppen, Einsteigen, Mitfahren auf dem Wagenboden
  (eigene Mitnahme in `GEPlayerController::TickWalk`, da die Engine-Basisbewegung bei teleportierten Zügen nicht greift).
  Bahnsteigstufen liegen auf mittlerer Türbodenhöhe (`StepAboveRail = 1.28`), Türen 1,91 m hoch, Figur 1,75 m.
- Zug neu: gestufter Wagenkasten (Fenster/Unterkante je Abteil waagrecht), Kanzelzone grau mit Fahrertüren,
  Kommandostand als eigener Raum (Trennwand mit verschlossener Tür), Pult `SM_CabConsole` (`build_cab.py`).
- Bedienelemente im 3D-Fahrstand (`Game/GECabControls.*`): Taster/Leuchtmelder/Not-Halt/Schlüssel/Fahrhebel,
  Klick per Linienzug (Glas ignoriert Sichtbarkeitskanal), FREY-Bildschirm per unsichtbarem Klick-Quader + `ClickAt`.
  Seit 2026-11-26 aus Blender-Teilen `SM_Ctl*` (build_cab.py): Chrom-Frontring + Leuchtkappe, Wahlschalter-Knebel,
  Schlüsselschalter mit Schlüssel, Not-Halt-Pilz mit Kragen/gelbem Schild, weiße Beschriftungsschilder, Fahrschalter
  mit Kulisse. Pult: Rundkante, gefaste Platte, Senkschrauben, Gegensprechstelle im Hochformat, Sitz mit Fußkreuz.
- Bahnsteigsperren: Sockel + LED (rot/grün per Station-MID) + Schrankenbaum mit senkrechten Gitterstäben, Zaunfelder.
- Ton: synthetisch (`Scripts/make_sounds.py`) + Durchsagen per Windows-Sprachausgabe Hedda (`make_announcements.ps1`),
  Import `import_sounds.py`; Ereignisse aus `FunicularSim::PopEvents()` lösen Töne aus.
  Roh-Durchsagen liegen in `SourceArt/Sounds/raw`, `process_announcements.py` macht den Lautsprecherklang (Band 280–4200 Hz,
  Kompression, −18 dB). `make_sounds.py` gleicht per Ziel-RMS je Ton an. Gesamtlautstärke `GERailway::MasterGain`.
- Ton-Diagnose: F10 startet/stoppt eine Aufnahme der Spielausgabe → `Saved/Audio/aufnahme_N.wav` (beginnt einige
  Sekunden verzögert); Log-Zeilen `GESound:` je abgespieltem Ton. Mischung zuletzt: Durchsage/Gong ≈ −20 dB,
  Fahrgeräusch bei 12 m/s ≈ −25 dB im Fahrstand, Spitzen ≤ −6 dB.
- Bergkaverne: Material `M_RockWhitewash3` (Putztextur entsättigt, Kalk folgt dem Felsrelief, Deckung per Weltrauschen + AO, senkrechte
  Sinterfahnen). Bahnsteigleuchten Tal/Berg: Hallenstrahler mit Reflektorglocke (`MakeHighBayLight`, `SM_StationLight`, wie Foto).
- Kameramonitor (Szenen-Capture, `bAlwaysPersistRenderingState`) zeigt Livebild; Monitor sitzt bei Pult-Y -60
  (weiter außen steckte er in der Kanzelwand). Diagnose: Taste F9 schreibt `Saved/monitor_kamera.png` und `monitor_frey.png`.
- [E] im Spiel getestet: Einstieg vom Bahnsteig an der Fahrertür (Zaun dort offen) und von innen an der Trennwand,
  Ausstieg ins erste Abteil.
- Kamera-Umschalter (Drehknopf KAMERA) im Spiel getestet: Front → Bahnsteig Tal → Bergkaverne.
- Schalter (2026-11-26, Logik im SimCore `CabSwitch`): Antrieb/Türfreigabe (Schlüssel), Licht FG, Licht Kabine,
  Scheinwerfer (aus/Abblend/Fern), Heizung (aus/Auto/ein), Lautsprecher FG, Ladeschiene; Bremsprobe (Taster).
  Wirkung: Startfreigabe, Türsperre (Automatik wartet), Batterieverbrauch, Ladeschiene, Durchsagen, Licht im Zug,
  Scheinwerfer nur am führenden Zugende. 3D-Pult rechte Gruppe 3 x 5 wie im Foto; Steuerpult Abschnitt SCHALTER.
- Ankunftsdurchsage läuft ab 170 m Restweg (Einfahrt), Automatik öffnet Türen 2,5 s nach dem Halt.
- Vorbeugen im Fahrstand: Mausrad oder V (Auge über die Pultkante, Blick gesenkt) – FREY-Panel und Schilder lesbar.
- FREY-Bild: `FWidgetRenderer(false, …)` – das sRGB-Render-Target wandelt selbst; mit Gamma-Korrektur wäre es
  doppelt (blasses Bild). M_ScreenRT hat Specular 0,05 (entspiegelt).
- Alte Fahrgastfiguren ausgeblendet (`GERailway::bShowPassengers=false`); Fahrgastwechsel läuft im SimCore
  (`GetWaitingPassengers`, `GetExchangeCount`). Stattdessen City-Sample-Crowds (siehe unten).
- Fahrgäste (2026-11-28, `Game/GECrowd.*`, `BuildCrowd`, abschaltbar `-GENoCrowd`): Fab „City Sample Crowds“ in
  `/Game/CitySampleCrowd` (nicht im Git). Basisskelett (verborgen) spielt Idle, Körper/Kleidung/MetaHuman-Gesicht per
  Leader-Pose, Haar-/Bartkarten am Knochen `head` mit inverser Referenzpose. Rucksack-Mesh: Träger blickt im Mesh
  nach -Y -> 180° + 20 cm nach hinten, Schulter 148/89 cm (Vertex-Auswertung). Kleidung: `A_Pattern_Select = 6`
  (Pullover uni, Hemd Nadelstreifen, Sakko/Hose Karo), `*_var` NICHT setzen; Kleidung wirft KEINEN Schatten (ihre
  Schattengeometrie folgt der Leader-Pose nicht -> dunkle Flecken), Körper wirft ihn. Prüfaufbau: Rundgang 52 mit
  `-GECrowdTest` (vier Figuren mit Rucksack im Warteraum). Kommandostände bleiben frei (CabLen).
- Bergstation außen (2026-11-27): echtes Gelände aus dem Laserscan-DGM 5 m des Landes Tirol (WCS gis.tirol.gv.at,
  Coverage `Gelaendemodell_5m_M28`, CC BY 4.0 AT, Namensnennung „Land Tirol – data.tirol.gv.at“). Laden:
  `Scripts\fetch_terrain.ps1` (10 x 10 km, nicht im Git), Mesh: `build_terrain.py` (SM_TerrainNear ±1,5 km/5 m,
  SM_TerrainFar ±4,4 km/20 m). Lage aus OSM (Weg 29006128), Umrechnung WGS84 -> GK M28 in `terrain_coords.py`.
  Schiene Berg ergibt 2839,5 m ü. A. (real 2840). Gelände über Kaverne/Stollen/Tunnel per Mindesthöhe mit Böschung.
  Ausgang: Glas-Schiebetür (`SM_ExitDoorLeaf`, öffnet bei < 3,5 m), Fassade, Terrasse OFFEN zum Schnee (seit
  2026-11-30; vorher Geländer rundum -> Spieler kam nicht hinaus), Skiständer an der Fassade, Pistentafel.
  Material `M_Terrain3` (vorher 2): Schnee nach Hangneigung (Poly Haven snow_02 + snow_field_aerial), Fels biplanar.
  Sonne (85 000 lx, SW 38°), SkyAtmosphere, Echtzeit-SkyLight, Volumenwolken. `UpdateOutside`: draußen klare Luft und
  Tagesbelichtung, drinnen Tunneldunst; Himmel/Atmosphäre/Wolken sind unter Tage AUS (sonst blaue Flecken im Tunnel).
- Talstation-Eingang (2026-11-27, `build_tal_entrance`/`build_tal_outside`, Unreal `BuildTalEntrance`/`UpdateTalEntrance`):
  Parkplatz (Asphalt mit Schnee, Markierung, Masten, Schneewälle) -> Schiebetür -> Windfang -> Kassenhalle (KASSA,
  Preistafel) mit Absperrband-Schlange -> 5 Zutrittsschranken (Glasflügel öffnen bei Annäherung, solange
  `GetWaitingPassengers(0) < MaxPassengers`) -> Warteraum mit Bänken -> Glasschiebetür zum Bahnsteig, öffnet erst,
  wenn ein Zug < 40 m vor dem Haltepunkt Tal ist und sich nähert/steht. Ausgang Gegenseite mit eigener Schiebetür.
  Innen/außen getrennte Meshes (Sonnenkanal nur außen). Gelände: `SM_TerrainTal` (±350 m, 2,5 m) mit Loch über
  Gebäude und Hallenende; im Tal um 82 m versetzt abgetastet (Spiel-Talstation liegt weiter talwärts als real).
  Schnellreise 4 = Parkplatz Tal. `TrackPoint`-Höhe ist senkrecht zum Gleis (Schilder im Tal sonst in der Wand).
- Maschinenhalle (`SM_MachineHall`, u 36–50 m, `MachineHallEnd`): weiße Halle zwischen Talstation und Tunnelportal
  (Video-Screenshot 170059), waagrechter Boden auf Höhe der obersten Bahnsteigstufe, Gleisgraben mit Geländer, Gleis
  auf Stahlstützen, Wartungstreppe beginnt auf dem Hallenboden. Brückenkran (Kranbahn auf Konsolen, gelbe Brücke,
  Laufkatze über dem Hallenboden), Steigleiter mit Rückenschutz zur Ausstiegsbühne (vorher Leiter ins Nichts). Bahnsteigzäune über die ganze Treppenlänge; vor den
  Fahrertüren ein Zaunfeld, das nur bei stehendem Zug offen ist (`CabGateIsm`). Wartungstreppe im Tunnel: Handlauf an
  der Wand, Gleisseite offen (Notausstieg wie im Original).
- Schnellreise zu Fuß: 1 = Bahnsteig Tal, 2 = Bahnsteig Berg, 3 = Ausgangsstollen, 4 = Parkplatz Tal,
  5 = Maschinenraum Berg, 6 = Leitstand Tal. Sitzhöhe im Fahrstand: Bild auf/ab.
- Grafik (Stufe Ultra, `GEQuality`): Raytracing-Schatten an, alle Leuchten werfen Schatten, Lumen-Qualität 4, Hit
  Lighting, Reflexionen volle Auflösung, sg.*=4. Im Spiel Standard ist Stufe Hoch (siehe Baustelle 6). Flächenmaterialien hängen an `M_SurfaceHQ2` (Anti-Kachelung). ARM-Texturen sind als
  Masks komprimiert -> Sampler-Typ Masks verwenden, sonst „Failed to compile Material“ (Gitter-Ersatzmaterial).
- Ton per Aufnahme (F10) geprüft; Durchsagen per Windows-Spracherkennung gegengeprüft (Umlaute korrekt).
- Grundgeräusch: `AmbTunnel` (Tal, Ausweiche, Berg) und `AmbCabin` (Lüfter je Zug), Stillstand im Fahrstand ≈ −35 dB.
- Gegensprechanlage (Stand 2026-11-26): Logik im SimCore (`IntercomCall/Answer/HangUp`, Zustände Ruhe/Rufen/Eingehend/
  Verbunden). Leitstand/Talstation heben nach `IntercomRingTime` ab. Fahrgastnotruf = Übungsfehler: klingelt am Pult,
  nicht abweisbar, F701 Startsperre bis bearbeitet und quittiert, Fahrt läuft weiter. Bedienung: Sprechstelle rechts
  im 3D-Pult (RUF BERG/RUF TAL/ANNEHMEN/ENDE, Lampe NOTRUF, Display) und Abschnitt GEGENSPRECHANLAGE im Steuerpult.
  Sprechtexte `SW_Sprech_*` (schmalbandiger Sprechstellenklang). Im Spiel getestet.

## Umbau 2026-11-28 (Feedback 1–30)
- Türseiten (`DoorSide`, bergwärts gesehen; Rechts = Unreal −Y = alte Bahnsteigseite): Ausstieg Tal links, Berg rechts,
  Einstieg jeweils Gegenseite (`ExitSide`/`EntrySide`). Fahrgastwechsel `Exchange` Keiner -> Aussteigen -> Einsteigen
  -> Fertig, schrittweise (`AlightRate`, `BoardRate`, `AlightMinTime`); Automatik mit Phase `Seitenwechsel`.
  Unreal: Türblätter `SM_TrainDoor{R|L}{K}` (Index (Zug·2+Seite)·8+K), Sperren/LEDs je Station·2+Seite.
- Bahnsteige beidseitig (`build_platform`): je Tür ein Podest auf Schwellenhöhe `train_floor(k)`, dazwischen Treppen
  nach `best_flight` (Stufe ≤ 19 cm, Auftritt ≥ 28 cm, 2s+a ≈ 63 cm); End-Fahrgasttüren 0,92 m versetzt. Querungen
  über dem Gleisende (`build_crossing`). Entwurf: `Docs/Umbau-Bahnsteige.md`.
- Fahrhebel entfernt, Langsamfahrschalter N/L1/L2 (`CabSwitch::Langsamfahrt`, `VSlowL1` 6 / `VSlowL2` 2,5 m/s,
  Tasten W/S); Bahnsteigzone 35 m mit 1,5 m/s (Plan- und Überwachungskurve).
- Gleisenden: Seilgrube Tal mit Spannscheibe (u −17,3), Umlenkscheibe Berg (u L+17,6), Prellböcke, 4 Seilstränge.
  Maschinenraum Berg ab Kavernen-Stirnwand +26 m (`build_machine_room_berg`, Treibscheibe, Getriebe, Motoren).
- Scheinwerfer: führendes Ende weiß nach Schalter (aus/Abblend/Fern), hinteres Ende rot (`HeadlampMids`).
- Fahrgastanzeigen (`Game/GEInfoDisplay.*`, Zustand `FunicularSim::GetInfoScreen`): Willkommen, Fahrt (Höhe, Restzeit),
  Ankunft, Aussteigen (Skitag/Heimreise), Betriebshalt, Notruf, Sonderfahrt. Je Zug ein Render-Target, 2 Hz.
- Lackierung (EXPRESS/Steinbock) flach in eigenem Builder, an Türkanten geschnitten; Türstücke fahren mit der Tür.
- Leitstand Talstation (`build_leitstand` in der Maschinenhalle, Unreal `BuildLeitstand`): fünftes Pult
  (`CabControls[4]`, nur dort Tunnellicht/Stationslicht, `FDef::bLeitstandOnly`), zu Fuß per Mausklick bedienbar
  (`ControlsIndexOf` sucht das Pult des getroffenen Bauteils). Monitorwand 2 x 3 Kameras (`CameraView` 0 Front,
  1 Tal, 2 Berg, 3 Fahrgastraum, 4 Ausweiche, 5 Maschinenraum), nur aufgenommen, solange der Betrachter im Raum ist.
  Kameraknopf im Fahrstand: 5 Quellen. Rundgang 60/61.
- „Fehlende Projekteinstellungen“: `DefaultEngine.ini` (VirtualTextures, 16-Bit-Knochen, unbegrenzte Einflüsse, Skin Cache).

## Prüflauf (2026-11-28)
- `Scripts\check.ps1 [-Shots N]` startet das Spiel mit `-GECheck` (`Game/GECheck.cpp`, `TickCheck`): macht alle Teile für
  Abfragen kollidierbar und prüft gegen die genaue Dreiecksgeometrie: schwebende Teile (nichts in 3 cm Umkreis, je
  Komponente/ISM-Instanz), Schiebetürflügel zu/offen, Fahrgäste (Boden, Kapsel, ineinander), Lichtraum beider Züge
  alle 2 m über die ganze Strecke (Querschnitt aus 380 Strahlen), Ersatzmaterialien. Bericht `Saved/Check/Bericht.md`,
  Bilder `Check_NNN` mit rotem Pfeil. Erster Lauf fand: Fernbereichsgelände im Tunnel (80-m-Absenkung), Hektometer-
  tafeln 15 cm vor der Wand, Frisuren PulledBack/Coil ohne Kartenmaterial, Fahrgast im Gelände. Vor Abgabe laufen lassen.
- Seit 2026-11-30 zusätzlich: Laufwege der Fahrgäste (jede Tür, jeder Weg, Kapsel 20 cm / 30–174 cm, Boden je
  Wegpunkt) und Bedienelemente (Sichtlinie von der Sitzposition auf jedes Element jedes Pults).

## Fallstricke
- Eingabemodus GameAndUI: `SetHideCursorDuringCapture(false)` lassen, sonst geht jeder zweite Pult-Klick verloren.
- Geometrie wird zur Laufzeit platziert (ISM in BeginPlay); im Editor ist der Actor daher leer.
- FBX-Import spiegelt Blender-Y: Blender +Y = Unreal -Y. Bahnsteig, Zugtüren und Wartungstreppe liegen auf Unreal -Y.
- Streckenmodule sind in Blender schon geneigt modelliert (Ursprung auf der Schienenlinie) → in Unreal nur verschieben/gieren.
- Materialskript baut Master-Materialien nicht neu, wenn sie existieren (Referenzen bleiben); Instanzen werden aktualisiert.
- FBX-Reimport behält die ALTE Materialslot-Liste → `import_meshes.py` löscht jedes Mesh vor dem Import (sonst falsche
  Oberflächen über verschobene Slot-Indizes). Prüfen: Slotliste per Editor-Python ausgeben.
- Flächen nie bündig übereinander (z. B. Front auf Gehäuse): ≥ 1 mm Abstand, sonst Flimmern (Z-Fighting).
- Computer-Use: Klicks kommen nur an, wenn das Spielfenster wirklich vorn ist – vor Klicks `focus_game.ps1` ausführen.
  Am rechten oberen Rand des Steuerpults (QUITTIEREN, RICHTUNG) kamen Klicks per Fernsteuerung nicht an (Hover ja) –
  vermutlich unsichtbares Overlay-Fenster; von Hand prüfen. Ersatz: Tasten im 3D-Pult.
- Bedienelement-MIDs nur roh referenziert → müssen in `CabControlMids` (UPROPERTY) stehen, sonst GC-Absturz.
  Diagnose: Log-Zeilen `GECab: Klick …` / `GECab: Treffer …`.
- Erster Start nach Shader-Änderungen dauert (SM6/Raytracing), das Fenster bleibt so lange schwarz.
- Fernbedienung/Tests: `Scripts\focus_game.ps1` holt das Spielfenster nach vorn. Per Computer-Use nie
  `open_application` auf UnrealEditor anwenden, das startet einen leeren Editor.
- Python für Hilfsskripte liegt unter `%LOCALAPPDATA%\Programs\Python\Python312\python.exe` (nicht im PATH der Bash).
- Windows PowerShell 5.1 liest `.ps1` ohne BOM als ANSI: keine Umlaute in `.ps1`-Skripten, Texte aus UTF-8-Dateien
  mit `-Encoding UTF8` lesen (siehe `make_announcements.ps1` / `announcements.json`).
- Patch-Skripte per Bash-Heredoc: `\n` in C++-Strings wird dabei zum echten Zeilenumbruch → solche Stellen mit dem
  Edit-Werkzeug ändern und danach prüfen.
- Fahrzeit: gefahren wird VService 10,6 m/s -> 432 s wie Wikipedia (12 m/s nur Auslegung, siehe Baustelle 14).
- Nanite-Meshes: Raytracing nutzt das Fallback-Netz -> `import_meshes.py` setzt den Fallback auf 100 % Dreiecke.
  Sonst kantige dunkle Vielecke (Eigenschatten des vereinfachten Netzes) auf Fels und Röhren.
- Smart App Control (Windows, Modus „Ein“) blockiert seit 2026-11-26 die selbst gebaute, unsignierte
  `UnrealEditor-Gletscherexpress.dll` (Log `GetLastError=4551`, Ereignisanzeige CodeIntegrity 3077). Dann starten
  weder Spiel noch Editor-Python. Abschalten entscheidet der Nutzer selbst (nie per Skript ändern).
- Grafik prüfen ohne Fernsteuerung: `Scripts\tour.ps1` startet das Spiel mit `-GETour`, fährt feste Ansichten ab
  (`GetTourShot`, inkl. Klinke klicken, Fahrstand), speichert `Saved\Screenshots\WindowsEditor\Tour_*.png` und beendet
  sich. Neue Ansicht = neuer `case` in `GetTourShot`. Vorrang vor Computer-Use, wenn der Nutzer am Rechner arbeitet.
- Prozedurales Rauschen hat keine Mipmaps → feine Sprenkel flimmern. `M_Solid2` blendet Sprenkel nach Pixelgröße
  (ddx/ddy der Weltposition) aus.
- Materialinstanzen: Elternwechsel markiert das Paket nicht als geändert -> `instance()` speichert mit
  `only_if_is_dirty=False`. Alte Master VOR dem Anlegen der Instanzen löschen (Löschen setzt Eltern auf None).
- ComponentMask im Python-Material: alle Kanäle r/g/b/a explizit setzen (Vorgabe ist nicht „aus“).
- Volumetrischer Nebel nutzt keine Raytracing-Schatten: Sonne/Himmel `VolumetricScatteringIntensity = 0`.
  Lumen nutzt SkyLight/SkyAtmosphere auch bei Intensität 0 -> unter Tage per Sichtbarkeit abschalten.
- Diagnose-Startoptionen: `-GENoSun -GENoClouds -GENoAtmo -GENoTerrain`; Rundgang teilweise:
  `Scripts\tour.ps1 -Extra "-GETourFrom=6 -GETourTo=6"`.
- Sonne nur auf Lichtkanal 1 (Gelände, Ausgang, Schiebetür): transluzentes Glas nutzt keine Raytracing-Schatten und
  leuchtete unter Tage weiß (Diagnose `-GENoSun`, `-GENoGlass`, `-GENoHeadlights`, `-GENoCabLights`).
- Gelände `M_Terrain3` (2026-11-28): Schnee in zwei Kachelgrößen (3 m / 14 m) per Weltrauschen gemischt, sonst
  sichtbares 3-m-Muster. Bergkaverne: Betonkragen um den Tunnelmund.
- Kommandostand (2026-11-27): Tf-Sitz auf Säulenfuß (`build_driver_seat`, Leder `MI_SeatLeather`), Nadelfilz über
  die Pultkante, Riffelblechboden `MI_TreadPlate`, Alu-Wandverkleidung, Feuerlöscher/Verbandkasten an der Trennwand.
  Wischer in Parkstellung: Achse unten rechts, Arm und Blatt parallel zur Scheibenunterkante.
  Nahaufnahmen ohne Unreal: Blender-Render der FBX (wie `closeup.py` in der Sitzung).
- Spiel beenden NUR mit `Scripts\stop_game.ps1` (nur Prozesse mit -game), nie `taskkill /IM UnrealEditor.exe`:
  das schließt auch einen offenen Editor des Nutzers (z. B. mit laufendem Fab-Download). Editor-Python-Läufe
  (`editor_python.ps1`) nicht starten, solange der Nutzer den Editor mit dem Projekt offen hat.
- Aufräumregeln (2026-11-27): Anbauteile immer mit Halter bis zur Fläche (Tunnelleuchten/Kabel über `wall_y()`
  aus dem Röhrenquerschnitt), freie Treppen mit Stützen bis zum Boden, flächennahe Teile ≥ 1,5 mm Abstand
  (Gegensprechstelle: `IntercomZ` 1,55 cm). Schiebetüren: jeder Flügel eigene Ebene (XOff), teleskopartig zur Seite.
  Fahrertüren öffnen nach innen. Prüfen per Rundgang-Detailansichten 39–45.

