// Lernmodus: Erklärung je Bedienelement (Id aus GECabControls, Komponenten-Tag "GE:<Id>"). Wird angezeigt, wenn die Maus
// im Fahrstand oder Leitstand auf einem Element steht (Taste H schaltet den Lernmodus).
#pragma once

#include "CoreMinimal.h"

namespace GEHelp
{
	struct FEntry
	{
		const TCHAR* Id;
		const TCHAR* Title;
		const TCHAR* Text;
	};

	inline const FEntry Entries[] = {
		{TEXT("START"), TEXT("START"), TEXT("Abfahrt. Nur möglich, wenn alle Startfreigaben grün sind (Türen verriegelt, Not-Halt entriegelt, keine Störung, Antrieb ein). In der Automatik startet der Umlauf.")},
		{TEXT("HALT"), TEXT("HALT"), TEXT("Betriebshalt: der Zug bremst mit der normalen Betriebsbremse auf der Fahrkurve ab. Beendet auch die Automatik.")},
		{TEXT("QUITT"), TEXT("QUITTIEREN"), TEXT("Störungen bestätigen. Blinkt, solange eine Störung ansteht. Bremsen lassen sich erst im Stillstand und nach Wegfall der Ursache zurücksetzen.")},
		{TEXT("RICHTUNG"), TEXT("RICHTUNG"), TEXT("Fahrtrichtung umkehren – nur in Hand und Revision und nur im Stillstand.")},
		{TEXT("HUPE"), TEXT("SIGNAL"), TEXT("Signalhorn, z. B. als Warnung vor der Einfahrt oder für Personal im Tunnel.")},
		{TEXT("FG_WECHSEL"), TEXT("FG-WECHSEL"), TEXT("Ganzer Fahrgastwechsel automatisch: Ausstiegsseite auf, alle steigen aus, Seitenwechsel, Einstiegsseite auf, alle steigen ein. Danach TÜREN ZU und START.")},
		{TEXT("AUSSTIEG"), TEXT("AUSSTIEG"), TEXT("Türen der Ausstiegsseite öffnen (Tal links, Berg rechts). Ist die andere Seite offen, schließt sie zuerst.")},
		{TEXT("EINSTIEG"), TEXT("EINSTIEG"), TEXT("Türen der Einstiegsseite öffnen (Tal rechts, Berg links). Wer hier einsteigt, bleibt beim Öffnen der Ausstiegsseite im Zug.")},
		{TEXT("TUER_ZU"), TEXT("TÜREN ZU"), TEXT("Alle Fahrgasttüren und Bahnsteigsperren schließen. Leuchtet, wenn alles verriegelt ist – Voraussetzung für START.")},
		{TEXT("DS_TUER"), TEXT("DURCHSAGE TÜREN"), TEXT("Durchsage „Bitte die Türen freigeben“ – wenn jemand die Türen blockiert.")},
		{TEXT("DS_STOER"), TEXT("DURCHSAGE STÖRUNG"), TEXT("Durchsage an die Fahrgäste bei einem Halt auf der Strecke. Nach jedem außerplanmäßigen Halt als Erstes durchführen.")},
		{TEXT("LAMPTEST"), TEXT("LAMPENTEST"), TEXT("Alle Leuchtmelder kurz einschalten, um defekte Lampen zu erkennen.")},
		{TEXT("L_TUER_L"), TEXT("OFFEN LINKS"), TEXT("Leuchtet, wenn die Fahrgasttüren auf der linken Seite (bergwärts gesehen) offen sind.")},
		{TEXT("L_TUER_R"), TEXT("OFFEN RECHTS"), TEXT("Leuchtet, wenn die Fahrgasttüren auf der rechten Seite (bergwärts gesehen) offen sind.")},
		{TEXT("L_AUTO"), TEXT("AUTOMATIK"), TEXT("Betriebsart Automatik: Fahrt, Türen und Fahrgastwechsel laufen selbsttätig im Umlauf.")},
		{TEXT("L_HALB"), TEXT("HALBAUTOMATIK"), TEXT("Fahrt automatisch nach Fahrkurve; Türen und Abfahrt bedient der Fahrdienstleiter.")},
		{TEXT("L_HAND"), TEXT("HAND"), TEXT("Handbetrieb: Geschwindigkeit über den Langsamfahrschalter, Start und Halt von Hand.")},
		{TEXT("L_REV"), TEXT("REVISION"), TEXT("Revisionsfahrt mit stark begrenzter Geschwindigkeit, kein Fahrgastbetrieb (z. B. nach einer Seilstörung).")},
		{TEXT("L_STOER"), TEXT("STÖRUNG"), TEXT("Eine Störung steht an. Details im FREY-Panel (Störungen) bzw. im Störprotokoll des Leitstands.")},
		{TEXT("KEY_MODE"), TEXT("BETRIEBSART"), TEXT("Schlüsselschalter Betriebsart: Automatik – Halbautomatik – Hand – Revision. Nur im Stillstand.")},
		{TEXT("SW_ANTRIEB"), TEXT("ANTRIEB"), TEXT("Hauptantrieb ein/aus. Während der Fahrt nicht ausschaltbar.")},
		{TEXT("SW_TUER"), TEXT("TÜRFREIGABE"), TEXT("Schlüsselschalter: gibt das Öffnen der Fahrgasttüren frei. Gesperrt öffnet keine Tür, auch nicht in der Automatik.")},
		{TEXT("BREMSPROBE"), TEXT("BREMSPROBE"), TEXT("Prüft die Sicherheitsbremse am Antrieb im Stillstand (täglich vor Betriebsbeginn).")},
		{TEXT("KNOB_CAM"), TEXT("KAMERA"), TEXT("Bild des Kameramonitors: Frontkamera, Bahnsteig Tal, Bergkaverne, Fahrgastraum, Ausweiche.")},
		{TEXT("SW_LICHT_FG"), TEXT("LICHT FAHRGASTRAUM"), TEXT("Beleuchtung der Abteile.")},
		{TEXT("SW_LICHT_KAB"), TEXT("LICHT KABINE"), TEXT("Beleuchtung des Kommandostands. Im Tunnel aus, damit die Frontscheibe nicht spiegelt.")},
		{TEXT("SW_SCHEINW"), TEXT("SCHEINWERFER"), TEXT("Aus – Abblendlicht – Fernlicht. Leuchtet nur am führenden Zugende, hinten rote Schlusslichter.")},
		{TEXT("SW_HEIZUNG"), TEXT("HEIZUNG"), TEXT("Aus – Automatik – Ein. Belastet die Batterien.")},
		{TEXT("SW_LAUTSPR"), TEXT("LAUTSPRECHER FAHRGASTRAUM"), TEXT("Ohne Lautsprecher keine Durchsagen (auch keine Ankunftsdurchsage).")},
		{TEXT("L_FAHRT"), TEXT("FAHRT"), TEXT("Leuchtet, solange der Zug fährt.")},
		{TEXT("L_BREMSE"), TEXT("BREMSE"), TEXT("Betriebsbremse eingefallen oder Sicherheitsbremse ausgelöst.")},
		{TEXT("L_ANTRIEB"), TEXT("ANTRIEB"), TEXT("Antrieb eingeschaltet und bereit (kein Umrichterfehler).")},
		{TEXT("L_TUERFREI"), TEXT("TÜREN FREI"), TEXT("Türfreigabe ist erteilt.")},
		{TEXT("SW_LADEN"), TEXT("LADESCHIENE"), TEXT("Laden der Bordbatterien über die Ladeschiene – nur im Stillstand in der Station.")},
		{TEXT("NOTHALT"), TEXT("NOT-HALT"), TEXT("Sofortiger Halt mit Sicherheitsbremse. Zum Entriegeln erneut drücken, danach QUITTIEREN.")},
		{TEXT("SW_LANGSAM"), TEXT("LANGSAMFAHRSCHALTER"), TEXT("N normal (12 m/s), L1 6 m/s, L2 2,5 m/s. Nach Störungen mit L1/L2 weiterfahren. Tasten W/S.")},
		{TEXT("SW_TUNNEL"), TEXT("TUNNELLICHT"), TEXT("Beleuchtung der ganzen Tunnelstrecke (nur im Leitstand).")},
		{TEXT("SW_STATION"), TEXT("STATIONSLICHT"), TEXT("Hallenbeleuchtung beider Stationen (nur im Leitstand).")},
		{TEXT("SPR_BERG"), TEXT("RUF LEITSTAND"), TEXT("Gegensprechanlage: Ruf an den Leitstand. Bei Störungen auf der Strecke immer melden.")},
		{TEXT("SPR_TAL"), TEXT("RUF TALSTATION"), TEXT("Gegensprechanlage: Ruf an die Talstation (Kassa).")},
		{TEXT("SPR_AN"), TEXT("ANNEHMEN"), TEXT("Ankommenden Ruf annehmen – blinkt bei einem Fahrgastnotruf, der nicht abgewiesen werden kann.")},
		{TEXT("SPR_ENDE"), TEXT("ENDE"), TEXT("Gespräch beenden. Ein Fahrgastnotruf gilt danach als bearbeitet (Meldung F701 noch quittieren).")},
		{TEXT("SCREEN"), TEXT("FREY-TOUCHPANEL"), TEXT("Bedienbildschirm: Übersicht, Störungen, Fahrzeug, Energie, Bremsen, Durchsagen. Taste F zeigt ihn groß.")},
	};

	inline const FEntry* Find(FName Id)
	{
		const FString S = Id.ToString();
		for (const FEntry& E : Entries)
		{
			if (S == E.Id)
			{
				return &E;
			}
		}
		return nullptr;
	}
}
