# Hinweise für Coding-Agenten

Dieses Projekt pflegt seine Agenten-Notizen in **`CLAUDE.md`** (Aufbau, Regeln, Fallstricke, aktueller Stand,
**aktuelle Baustellen**). Einrichtung und Arbeitsweise stehen in **`Docs/Agent-Onboarding.md`**, Ziel und Vorbild in
**`PROJEKT-BRIEFING.md`**. Bitte alle drei vor der ersten Änderung lesen.

Kurz das Wichtigste:
- Logik in `Source/Gletscherexpress/SimCore` (reines C++, Tests in `Tests/`), Unreal-Schicht in `Game/` bleibt dünn.
- Modelle per Python in Blender (`Scripts/blender`), keine Blueprints.
- Prüfen: `Tests\run_tests.ps1`, `Scripts\build.ps1`, `Scripts\tour.ps1`, `Scripts\check.ps1` (Ziel 0 Funde).
- Spiel nur mit `Scripts\stop_game.ps1` beenden; Oberflächentexte auf Deutsch.
