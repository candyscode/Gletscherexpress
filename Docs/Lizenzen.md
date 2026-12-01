# Fremdinhalte und Lizenzen

| Inhalt | Quelle | Lizenz | Im Repo? |
|---|---|---|---|
| Geländemodell Bergstation/Tal (`SM_Terrain*`) | Land Tirol – data.tirol.gv.at, Laserscan-DGM 5 m (`Scripts/fetch_terrain.ps1`) | CC BY 4.0 AT, **Namensnennung: „Land Tirol – data.tirol.gv.at“** | abgeleitete Meshes ja, Rohdaten nein |
| Lage der Strecke | OpenStreetMap (Weg 29006128) | ODbL, © OpenStreetMap-Mitwirkende | nur Koordinaten im Skript |
| Lifte und Pisten am Gletscher (`SM_SkiLifts`, `GESkiLiftData.h`, Pisten im Gelände) | OpenStreetMap, Overpass-Abfrage (`Scripts/fetch_skiarea.ps1`) | ODbL, **© OpenStreetMap-Mitwirkende** | abgeleitete Meshes/Seillinien ja, Rohdaten nein |
| Oberflächentexturen | Poly Haven (`Scripts/fetch_textures.ps1`) | CC0 | importierte Texturen ja, Rohdateien nein |
| Durchsagestimme, Leitstand | Piper-Stimme `de_DE-thorsten-high` (Thorsten-Voice, Thorsten Müller) | CC0 | erzeugte Töne ja, Stimmmodell nein |
| Kassa Talstation, Fahrgast am Notruf | Piper-Stimme `de_DE-kerstin-medium` (rhasspy dataset-voice-kerstin) | CC0 | erzeugte Töne ja, Stimmmodell nein |
| Sprachsynthese-Programm | Piper (`pip install piper-tts`) | GPL-3.0 (nur Werkzeug, nicht im Spiel enthalten) | nein |
| Fahrgäste | Epic „City Sample Crowds“ (Fab) | Fab-/Epic-Inhaltslizenz, nur zur Nutzung mit Unreal Engine | **nein** (jeder holt es selbst über Fab) |
| Autos und Bus am Parkplatz Tal, Fichtenwald, Motorschlitten (`GEProps.cpp`, `GESkiArea.cpp`) | Fab: Epic „City Sample Vehicles“ (`Content/CitySampleVehicles`), Quixel Megaplants „Norway Spruce“ (`Content/Megaplant_Library`), „Ski Patrol Snowmobile MEDPOLY“ (`Content/Fab`), „Metro Maintenance Station“ (Kabeltrasse, Schaltkästen), „Automotive Winter Scene“ (Schnee-/Felstexturen, Felsabbrüche, Eisklippen), Megascans-Felsen und -Schneehaufen (`build_rocks.py`), Bänke und Schild aus `Content/Fab`, weitere Pakete (SimpleRocks, Megascans) | Fab Standard License bzw. Epic-Inhaltslizenz, nur zur Nutzung mit Unreal Engine, **keine Weitergabe der Rohdateien** | **nein** (jeder holt es selbst über Fab; ohne Pakete Ersatzbaum, keine Autos) |
| Ausstattung Talstation/Maschinenhalle (`Game/GEProps.cpp`): Fahrkarten-/Getränkeautomat, Regal, Fässer, Sackkarre, Leiter, Abziehbilder (Schmutz, Risse, Sickerspuren) | Fab-Pakete in `Content/NY_Subway`, `Content/Scene_Warehouse` (Megascans-Abziehbilder), außerdem `Content/Iceland_Environment`, `Content/Fab` (Brandschutztür, Schiebefenster; noch nicht verwendet) | Fab Standard License – Nutzung im eigenen Projekt, **keine Weitergabe der Rohdateien** | **nein** (jeder holt es selbst über Fab; fehlt es, bleiben die Stellen leer, `-GENoProps` schaltet ab) |
| Türschließwarnung, Signalhorn, Ruf der Sprechstelle | BigSoundBank (bigsoundbank.com) Nr. 3343 „Train door beeps“, 2846 „Train Horn #2“, 0375 „Phone Ring #5“ (`Scripts/fetch_sounds.ps1`, `Scripts/library_sounds.py`) | CC0 1.0 (gemeinfrei, Namensnennung freiwillig: Joseph Sardin – BigSoundBank.com) | bearbeitete Töne ja, Rohdateien nein |
| Übrige Töne | synthetisch (`Scripts/make_sounds.py`) | eigen | ja |
| Vorbildfotos `References/` | Fotos und Video-Screenshots des echten Gletscherexpress (u. a. Julia Brunner) | Rechte bei den Urhebern, nur als Vorlage | ja (Entscheidung des Repo-Inhabers) |

Stimmmodelle laden: `python -m piper.download_voices --download-dir SourceArt/Voices de_DE-thorsten-high de_DE-kerstin-medium`,
dann `python Scripts/make_announcements_piper.py`, `python Scripts/process_announcements.py`,
`Scripts\editor_python.ps1 import_sounds.py`.
