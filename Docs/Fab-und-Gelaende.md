# Fahrgäste (Fab) und Gletscherblick (Gelände) – was du tun musst

Beides braucht einen Schritt von dir: Fab verlangt dein Epic-Login, das Gelände einen Download, dem du zustimmst.
Danach baue ich alles ins Spiel ein.

## 1. Fotorealistische Fahrgäste aus Fab (kostenlos)

Empfehlung: **City Sample Crowds** von Epic: MetaHuman-Figuren mit Kleidung, Frisuren und Lauf-/Steh-Animationen.
Laut Fab-Seite kostenlos und ab UE 5.0 nutzbar.
<https://www.fab.com/listings/903037e9-e1ac-4f41-96e8-1683c6fa7ad4>
Alternative für 5.8: das **MetaHuman Crowd Sample**:
<https://dev.epicgames.com/documentation/metahuman/metahuman-crowds-in-unreal-engine>

So geht es:
1. Editor öffnen (das Spiel vorher schließen):
   `"C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe" "C:\Dev\Gletscherexpress\Gletscherexpress.uproject"`
2. Menü **Window → Fab** und dort mit deinem Epic-Konto anmelden.
3. „City Sample Crowds“ suchen, **Add to My Library**, dann **Add to Project**. Ziel ist das Projekt
   Gletscherexpress. Sind es mehrere GB, dauert das.
4. Optional: in Fab 2–3 kostenlose **Megascans-Felsen/-Geröll** hinzufügen, für die Kavernen.
5. Editor schließen und mir Bescheid geben. Ich übernehme dann:
   - sitzende und stehende Fahrgäste per Skript
   - Ein- und Aussteigen nach dem Fahrgastwechsel im SimCore
   - Kleidung im Winter-/Skilook

## 2. Gletscherblick draußen (echtes Gelände)

Poly Haven hat kein passendes Gletscher-HDRI. Die Kandidaten zeigen Bäume und liegen unter der Baumgrenze. Der
Ausgang an der Bergstation (3.440 m) braucht echtes Hochgebirge.

Vorschlag: **Digitales Geländemodell Tirol** (Laserscan, 1 m Raster) für den Ausschnitt Pitztaler Gletscher /
Mittelbergferner, als Landschaft in UE mit Schnee-/Eis-/Fels-Material, dazu SkyAtmosphere und Volumenwolken.
- Quelle: Land Tirol, tiris Laserscandaten:
  <https://tirol.gv.at/sicherheit/geoinformation/geodaten-tiris/laserscandaten>
- Lizenz laut einer Drittquelle CC BY 4.0, Namensnennung „Land Tirol – data.tirol.gv.at“ (prüfe ich vor dem Einbau):
  <https://geopanda1.github.io/blog/posts/dem-tirol/index.html>
- Größe: ein Ausschnitt von etwa 6 × 6 km sind einige 100 MB Rohdaten. Ich lade nur diesen Ausschnitt.
- Einschränkung: der Gletscherstand in den Daten ist älter (Pitztal ca. 2010), das sieht für ein Spiel aber
  stimmig aus.

Erledigt (2026-11-27): Gelände über den offiziellen WCS-Dienst des Landes Tirol geladen (Lizenz laut Dienst
CC BY 4.0 AT, Namensnennung „Land Tirol – data.tirol.gv.at“), Außenbereich mit Terrasse gebaut.
