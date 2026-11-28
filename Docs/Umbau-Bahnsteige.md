# Umbau Bahnsteige, Türen beidseitig, Seilführung (Entwurf 2026-11-28)

Grundlage: Referenzbilder `References/` (Nummern = Übersicht in der Sitzung) und Nutzer-Feedback 4, 5, 8, 10, 14, 15, 16, 22, 25, 29, 30.

## Befunde aus den Referenzen
- FREY-Panel (Screenshots 170612/170626): „TÜREN GESCHLOSSEN – LINKS / RECHTS, Fahrzeug 1 / 2“ → echter Zug hat
  Türen auf beiden Seiten.
- Bahnsteig (2022_07_15_..._6_, 170249/170300/170313): eine durchgehende Treppe längs des Zuges, gelbe Stufenkanten,
  vor jeder Tür ein ebenes Podest mit Sperrsäule (Edelstahl, LED rot/grün) an der Kante.
- Tal (images.jpg): Seil läuft mittig zwischen den Schienen über Seilrollen und taucht am Gleisende in eine Grube ab
  (Umlenk-/Spannstation unter Flur). Seilrollen im Gleis (170534): Rolle im Rahmen auf Gitterrost.
- Berg (170454/170505): über dem oberen Gleisende große Umlenkscheibe in weißem Gehäuse (Seil zum Antrieb nach oben).
  Antrieb laut Hersteller: 4 Motoren, 2 Getriebe; Antrieb bei Standseilbahnen üblicherweise in der Bergstation.

## Bahnsteige (beide Stationen gleich aufgebaut)
- Zwei Bahnsteige: Ausstiegsseite und Einstiegsseite (Fahrgastströme getrennt).
  - Tal: Einstieg = bisherige Seite (Blender +Y, Warteraum/Sperren), Ausstieg = Gegenseite (Blender -Y), Querung am
    unteren Ende vor den Prellböcken zum Ausgangsgang.
  - Berg: Ausstieg = Seite des Ausgangsstollens (Blender +Y, oberes Ende), Einstieg = Gegenseite, Querung am oberen
    Ende hinter dem Gleisende.
- Profil über die ganze Bahnsteigbreite (keine Kantenstreifen mehr): je Tür ein ebenes Podest auf Türschwellenhöhe
  (`train_floor(k)`), dazwischen gleichmäßige Stufen. Mittlere Läufe 7 Stufen (Steigung ≈ 0,150 m, Auftritt ≈ 0,345 m),
  erster/letzter Lauf (Endabteil + Fahrertür teilen ein Podest) 5 Stufen (≈ 0,21 / 0,30 m).
- Kante: Sperre (Säule + Flügel) vor jeder Tür, dazwischen Geländerfelder auf Podest-/Stufenhöhe; KEINE Geländer in
  der Bahnsteigmitte. Außenwand mit Handlauf.
- Schiebetüren in den Gebäuden: zweiflügelig, öffnen von der Mitte zu beiden Seiten.

## Zug
- Fahrgasttüren und Fahrertüren auf beiden Seiten; Türsteuerung im SimCore je Seite (Ausstieg zuerst, dann Einstieg).
- Schriftzug/Steinbock: flache Linien auf der Außenhaut; Teile auf einer Tür gehören zum Türblatt und fahren mit.

## Gleisende / Seil / Maschinenraum
- Tal: Prellböcke am unteren Gleisende, Seilrollen im Gleis, Seil taucht in Grube mit Umlenkscheibe ab, Spanngewicht.
- Berg: Prellböcke oben, große Umlenkscheibe, Maschinenraum (begehbar) über/hinter der Kaverne: 4 Motoren, 2 Getriebe,
  Treibscheibe, Betriebs-/Sicherheitsbremse, Schaltschränke.
- Ausweiche kürzer bei gleichen Kurvenradien.
