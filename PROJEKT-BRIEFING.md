# Projekt-Briefing: Gletscherexpress-Simulator (Unreal Engine 5)

> Dieses Briefing beim Start einer neuen Claude-Code-Sitzung auf dem Windows-PC einfügen
> (oder als `CLAUDE.md` in den Projektordner legen).

## Ziel
Ein **realistischer Standseilbahn-Simulator** – kein Arcade-Spiel – nach dem Vorbild des
**Gletscherexpress am Pitztaler Gletscher**. Schwerpunkt: möglichst echte Seilbahnsteuerung
(Vorbild für die Tiefe: Winter Resort Simulator mit seiner Doppelmayr-Steuerung).
Nur für den privaten Gebrauch, wird nie veröffentlicht – echte Namen und Logos dürfen verwendet werden.

## Rahmenbedingungen
- **Engine:** Unreal Engine 5 (aktuelle 5.x), Projekt in **C++** (Logik) + **Python-Editor-Skripte**
  (Level/Assets automatisiert aufbauen). Blueprints nur als dünne Schicht, weil sie binär sind.
- **Rechner:** Windows-PC, RTX 5080, starke CPU, 32 GB RAM.
- **3D-Modelle:** Blender (per Skript/MCP), Texturen von Fab/Megascans oder Poly Haven.
- **Budget:** Claude Pro (20 $). Daher: kleine, abgeschlossene Etappen, Sonnet für Routinearbeit,
  dieses Briefing + `CLAUDE.md` aktuell halten, damit neue Sitzungen nicht alles neu lesen müssen.

## Reales Vorbild – Eckdaten (recherchiert)
- Baujahr 2022, Doppelmayr/Garaventa; **Steuerung von Frey Austria** (ersetzt Waagner-Biro-Bahn von 1983)
- Schräglänge ca. **3.786 m**, Talstation ca. 1.740 m → Bergstation ca. 2.840 m (≈ 1.100 Hm)
- Fahrzeit ca. **8 min**, v_max ca. **12 m/s (43,2 km/h)** (nur eine Quelle)
- **1.600 P/h**, bis zu **200 Personen pro Zug**
- Züge knapp **29 m** lang, ca. **2,10 m** breit, **8 Abteile**, 4 Motoren / 2 Getriebe (Antrieb)
- **Eingleisig mit Ausweiche** in der Mitte, fast komplett **im Tunnel**

## Steuerung – was simuliert werden soll
- **Betriebsarten:** Automatik, Halbautomatik (Start per Knopf, Beschleunigen/Verzögern selbsttätig),
  Hand, Revisionsfahrt (Schleichgeschwindigkeit), Notbetrieb mit unabhängigem Notantrieb
- **Fahrkurve:** Weg-/Geschwindigkeitsüberwachung, redundante Positionsmessung,
  Verzögerungszonen vor den Stationen, Endfeldüberwachung
- **Bremsen:** Betriebsbremse, Sicherheitsbremse am Antrieb, Schienenzangenbremse am Fahrzeug
- **Freigaben/Verriegelungen:** Fahrzeug- und Bahnsteigtüren, Seilüberwachung, Überdrehzahl, Not-Halt
- **Störungen:** Meldungen mit Codes, Quittieren/Rücksetzen, einspielbare Übungsfehler, Störprotokoll,
  Gegensprechanlage
- **Physik:** Seilkräfte, Gegengewicht beider Züge, Beladung, Steigung → Antriebsleistung und Bremswege

## PRIORITÄT: So schnell wie möglich ein spielbarer MVP
Erst ein durchgehend spielbarer Kern, dann ausbauen. MVP-Umfang:
- Eine Fahrt Tal → Berg und zurück: gerade Tunnelröhre mit Steigung, Ausweiche als einfache Gleisverzweigung,
  zwei schlichte Stationen (Grau-Boxen + Licht reicht vorerst)
- Zwei Züge am gemeinsamen Seil (einfache Physik: Masse, Steigung, Beladung, Antriebskraft, Bremsen)
- Steuerpult als 2D-Bildschirm-UI: Betriebsart (Automatik/Hand), Start, Halt, Not-Halt, Fahrhebel/Sollgeschwindigkeit,
  Türen auf/zu, Quittieren; Anzeigen für Position, Geschwindigkeit, Fahrkurve, Bremsenstatus, Störmeldungen
- Sicherheitslogik: Start nur bei geschlossenen Türen, automatische Verzögerung vor Station, Überdrehzahl → Sicherheitsbremse,
  2–3 auslösbare Störungen
- Kamera: freie Ansicht + Fahrstand-Ansicht im Zug
Danach erst Optik, Blender-Modelle, echte Pult-Layouts, Sound.

## Etappen
1. **Setup:** UE5-C++-Projekt anlegen, Git, `CLAUDE.md`, Build per Kommandozeile lauffähig
2. **Steuerungskern (C++):** Zustandsautomat, Fahrkurve, Bremsen, Störungen – unabhängig von der Grafik testbar
3. **Steuerpult (UI):** bedienbares Kommandopult im Stil der Frey-Steuerung
4. **Strecke:** Tunnel, Gleis, Ausweiche, Stationen (Spline-basiert, per Python-Skript erzeugt)
5. **Fahrzeug + Fahrstand:** Mitfahren, alle Knöpfe funktionsfähig
6. **Feinschliff:** Licht (Lumen), Sound, Durchsagen, Übungsszenarien

## Was der Nutzer beisteuert
- Fotos/Videos vom Steuerpult, Fahrstand, Stationen und Fahrzeug (z. B. YouTube-Mitfahrten)
- Anmeldung im Epic Games Launcher (macht der Nutzer selbst)

## Quellen
- https://www.pitztaler-gletscher.at/media/pm_pitzal_start_neuer_gletscherexpress_150722_1.pdf
- https://www.schneehoehen.de/artikel/neuer-pitztal-gletscherexpress
- https://snowindustrynews.com/articles/new-pitztaler-gletscherexpress-solar-energy-from-the-roof-of-tyrol
- https://www.wko.at/oe/transport-verkehr/seilbahnen/pitztaler-gletscher.pdf
- https://bauministerium.bayern.de/assets/stmi/vum/fussundradverkehr/vorschriften_für_den_bau_und_betrieb_von_seilbahnen_teil_ii.pdf
