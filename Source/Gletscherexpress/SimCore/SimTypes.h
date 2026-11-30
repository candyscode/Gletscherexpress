// Gletscherexpress – Steuerungskern: gemeinsame Typen
#pragma once

namespace gex
{
enum class Mode
{
	Automatik,
	Halbautomatik,
	Hand,
	Revision
};

// Fahrtrichtung bezogen auf Zug 1 (Zug 2 fährt immer entgegengesetzt).
enum class Direction
{
	Berg, // Zug 1 fährt bergwärts, Position s steigt
	Tal   // Zug 1 fährt talwärts, Position s fällt
};

enum class OpState
{
	Stillstand,
	Anfahren,
	Fahrt,
	Verzoegerung,
	Einfahrt,
	Anhalten,
	Stoerhalt
};

enum class DoorState
{
	Zu,
	Oeffnet,
	Offen,
	Schliesst
};

// Reaktion der Steuerung auf eine Störung, aufsteigend nach Schwere.
enum class Reaction
{
	Info,
	Startsperre,
	Betriebshalt,        // geregelter Halt mit Antrieb, dann Betriebsbremse
	Antriebsabschaltung, // Antrieb aus, Betriebsbremse fällt ein
	Sicherheitsbremse,   // Antrieb aus, Sicherheitsbremse fällt ein
	Schienenbremse       // zusätzlich Schienenzangenbremsen an den Fahrzeugen
};

enum class AutoPhase
{
	Aus,
	Ankunft, // Halt in der Station, Türen öffnen nach kurzer Verzögerung
	TuerenOeffnen,
	Fahrgastwechsel,
	Seitenwechsel,  // Ausstiegsseite zu, dann Einstiegsseite öffnen
	TuerenSchliessen,
	Abfahrtssignal,
	Fahrt,
	Bereit   // Fahrgastwechsel (Taste FAHRGASTWECHSEL) beendet, Türen bleiben offen bis TÜREN ZU / START
};

// Türseite in Fahrtrichtung bergwärts: Rechts = Seite des ursprünglichen Bahnsteigs (Unreal -Y), Links = Gegenseite.
// Ausstieg Tal links / Berg rechts, Einstieg Tal rechts / Berg links (getrennte Fahrgastströme).
enum class DoorSide
{
	Links,
	Rechts
};

inline const char* ToText(DoorSide value)
{
	return value == DoorSide::Links ? "links" : "rechts";
}

// Fahrgastwechsel in der Station: erst aussteigen (Ausstiegsseite), dann einsteigen (Einstiegsseite)
enum class Exchange
{
	Keiner,
	Aussteigen,
	Einsteigen,
	Fertig
};

// Fahrgastanzeige im Zug (Bildschirme in den Abteilen)
enum class InfoScreen
{
	Willkommen,    // Einsteigen und erste Fahrsekunden: "Herzlich Willkommen", Fahrtziel
	Fahrt,         // aktuelle Höhe, Geschwindigkeit, Restfahrzeit, Streckenband
	Ankunft,       // Einfahrt: "Nächster Halt", Ausstiegsseite
	Aussteigen,    // Halt, Ausstiegsseite offen: "Schönen Skitag!" bzw. "Gute Heimreise!"
	Betriebshalt,  // Halt auf der Strecke (Störung, Not-Halt): Beruhigungstext
	Notruf,        // Fahrgastnotruf aktiv
	Sonderfahrt    // Revision: kein Fahrgastbetrieb
};

// Einspielbare Übungsfehler
enum class TrainingFault
{
	TuerkontaktZug2,
	Seillage,
	Geberdrift,
	Umrichter,
	Reglerfehler,
	NotHaltFahrzeug,
	Fahrgastnotruf,
	Rillenfutter,
	Count
};

// Übungen mit Aufgaben und Bewertung (FunicularSim::StartScenario)
enum class ScenarioId
{
	Keins,
	Normalbetrieb,   // Fahrgastwechsel, Abfahrt, Fahrt ohne Störung, genauer Halt, Fahrgastwechsel am Ziel
	StoerungTunnel,  // Fahrzeug-Not-Halt im Tunnel: Durchsage, Leitstand, Quittieren, Weiterfahrt mit Langsamfahrt
	Fahrgastnotruf,  // Notruf während der Fahrt: annehmen, beenden, quittieren
	Seilstoerung,    // Seillage-Überwachung: Durchsage, Leitstand, Quittieren, Revisionsfahrt bis zur Station
	Count
};

inline const char* ToText(ScenarioId value)
{
	switch (value)
	{
	case ScenarioId::Normalbetrieb: return "Normalbetrieb";
	case ScenarioId::StoerungTunnel: return "Störung im Tunnel";
	case ScenarioId::Fahrgastnotruf: return "Fahrgastnotruf";
	case ScenarioId::Seilstoerung: return "Seilstörung";
	default: return "keine Übung";
	}
}

// Gegensprechanlage im Kommandostand
enum class IntercomState
{
	Ruhe,
	Rufen,     // abgehender Ruf, Gegenstelle klingelt
	Eingehend, // ankommender Ruf (Fahrgastnotruf), wartet auf Annahme
	Verbunden
};

enum class IntercomPartner
{
	Keiner,
	Leitstand,  // Leitstand Bergstation
	Talstation, // Kassa Talstation
	Fahrgast    // Notrufsprechstelle im Fahrgastraum
};

namespace FaultCode
{
constexpr int NotHaltPult = 101;
constexpr int NotHaltFahrzeug = 102;
constexpr int Fahrkurve = 201;
constexpr int UeberdrehzahlAntrieb = 202;
constexpr int UeberdrehzahlFahrzeug = 203;
constexpr int Endfeld = 204;
constexpr int TuerZug1 = 301;
constexpr int TuerZug2 = 302;
constexpr int Seillage = 401;
constexpr int Seilschlupf = 402;
constexpr int Positionsvergleich = 501;
constexpr int Umrichter = 601;
constexpr int Fahrgastnotruf = 701;
constexpr int Prellbock = 901;
} // namespace FaultCode

// Ereignisse für Ton und Animation (werden von der Darstellung abgeholt)
enum class SimEvent
{
	TuerenOeffnen,
	TuerenSchliessen,
	Abfahrtssignal,
	Abfahrt,
	AnkunftBerg,
	AnkunftTal,
	Sicherheitsbremse,
	Schienenbremse,
	NotHalt,
	DurchsageTueren,
	DurchsageStoerung,
	SprechRuf,       // abgehender Ruf beginnt (Rufton)
	SprechNotruf,    // Fahrgastnotruf kommt an (Notrufton)
	SprechVerbunden, // Gegenstelle spricht
	SprechEnde,
	DurchsageAnkunft, // Ankunftsdurchsage während der Einfahrt
	Bremsprobe,       // Bremsprobe Sicherheitsbremse beginnt
	Schalter          // ein Wahl-/Schlüsselschalter wurde umgestellt
};

// Wahl- und Schlüsselschalter am Kommandopult (rechte Schaltergruppe)
enum class CabSwitch
{
	Antrieb,       // Schlüssel: Hauptantrieb aus/ein (Startfreigabe)
	Tuerfreigabe,  // Schlüssel: Türen gesperrt/frei
	LichtFahrgast, // Fahrgastraumbeleuchtung aus/ein
	LichtKabine,   // Kommandostandbeleuchtung aus/ein
	Scheinwerfer,  // aus/Abblend/Fern
	Heizung,       // aus/Auto/ein
	Lautsprecher,  // Fahrgastraum-Lautsprecher aus/ein
	Ladeschiene,   // Ladeschienenkontakt aus/ein
	Langsamfahrt,  // Langsamfahrschalter (Doppelmayr): N / L1 / L2
	Tunnellicht,   // Leitstand Talstation: Tunnelbeleuchtung aus/ein (zugunabhängige Anlage)
	Stationslicht, // Leitstand Talstation: Bahnsteig-/Hallenbeleuchtung beider Stationen aus/ein
	Count
};

inline int SwitchPositions(CabSwitch value)
{
	return (value == CabSwitch::Scheinwerfer || value == CabSwitch::Heizung || value == CabSwitch::Langsamfahrt) ? 3 : 2;
}

inline const char* ToText(CabSwitch value)
{
	switch (value)
	{
	case CabSwitch::Antrieb: return "Antrieb";
	case CabSwitch::Tuerfreigabe: return "Türfreigabe";
	case CabSwitch::LichtFahrgast: return "Licht Fahrgastraum";
	case CabSwitch::LichtKabine: return "Licht Kommandostand";
	case CabSwitch::Scheinwerfer: return "Scheinwerfer";
	case CabSwitch::Heizung: return "Heizung";
	case CabSwitch::Lautsprecher: return "Lautsprecher Fahrgastraum";
	case CabSwitch::Ladeschiene: return "Ladeschiene";
	case CabSwitch::Langsamfahrt: return "Langsamfahrt";
	case CabSwitch::Tunnellicht: return "Tunnelbeleuchtung";
	case CabSwitch::Stationslicht: return "Stationsbeleuchtung";
	case CabSwitch::Count: break;
	}
	return "?";
}

inline const char* SwitchPositionText(CabSwitch value, int position)
{
	if (value == CabSwitch::Scheinwerfer)
	{
		return position == 0 ? "aus" : (position == 1 ? "Abblendlicht" : "Fernlicht");
	}
	if (value == CabSwitch::Heizung)
	{
		return position == 0 ? "aus" : (position == 1 ? "Automatik" : "ein");
	}
	if (value == CabSwitch::Langsamfahrt)
	{
		return position == 0 ? "N" : (position == 1 ? "L1" : "L2");
	}
	if (value == CabSwitch::Tuerfreigabe)
	{
		return position == 0 ? "gesperrt" : "frei";
	}
	return position == 0 ? "aus" : "ein";
}

enum class Announcement
{
	Tueren,
	Stoerung
};

inline const char* ToText(Announcement value)
{
	return value == Announcement::Tueren
		? "Durchsage: Bitte die Türen freigeben, der Zug fährt gleich ab."
		: "Durchsage: Wegen einer technischen Störung verzögert sich die Weiterfahrt.";
}

inline const char* ToText(Mode value)
{
	switch (value)
	{
	case Mode::Automatik: return "Automatik";
	case Mode::Halbautomatik: return "Halbautomatik";
	case Mode::Hand: return "Hand";
	case Mode::Revision: return "Revision";
	}
	return "?";
}

inline const char* ToText(Direction value)
{
	return value == Direction::Berg ? "Bergfahrt" : "Talfahrt";
}

inline const char* ToText(OpState value)
{
	switch (value)
	{
	case OpState::Stillstand: return "Stillstand";
	case OpState::Anfahren: return "Anfahren";
	case OpState::Fahrt: return "Fahrt";
	case OpState::Verzoegerung: return "Verzögerung";
	case OpState::Einfahrt: return "Einfahrt";
	case OpState::Anhalten: return "Anhalten";
	case OpState::Stoerhalt: return "Störungshalt";
	}
	return "?";
}

inline const char* ToText(DoorState value)
{
	switch (value)
	{
	case DoorState::Zu: return "zu";
	case DoorState::Oeffnet: return "öffnet";
	case DoorState::Offen: return "offen";
	case DoorState::Schliesst: return "schließt";
	}
	return "?";
}

inline const char* ToText(Reaction value)
{
	switch (value)
	{
	case Reaction::Info: return "Info";
	case Reaction::Startsperre: return "Startsperre";
	case Reaction::Betriebshalt: return "Betriebshalt";
	case Reaction::Antriebsabschaltung: return "Antrieb aus";
	case Reaction::Sicherheitsbremse: return "Sicherheitsbremse";
	case Reaction::Schienenbremse: return "Schienenbremse";
	}
	return "?";
}

inline const char* ToText(AutoPhase value)
{
	switch (value)
	{
	case AutoPhase::Aus: return "aus";
	case AutoPhase::Ankunft: return "Ankunft";
	case AutoPhase::Seitenwechsel: return "Seitenwechsel";
	case AutoPhase::Bereit: return "Fahrgastwechsel beendet";
	case AutoPhase::TuerenOeffnen: return "Türen öffnen";
	case AutoPhase::Fahrgastwechsel: return "Fahrgastwechsel";
	case AutoPhase::TuerenSchliessen: return "Türen schließen";
	case AutoPhase::Abfahrtssignal: return "Abfahrtssignal";
	case AutoPhase::Fahrt: return "Fahrt";
	}
	return "?";
}

inline const char* ToText(TrainingFault value)
{
	switch (value)
	{
	case TrainingFault::TuerkontaktZug2: return "Türkontakt Zug 2 defekt";
	case TrainingFault::Seillage: return "Seillage-Überwachung";
	case TrainingFault::Geberdrift: return "Positionsgeber 2 driftet";
	case TrainingFault::Umrichter: return "Umrichterstörung";
	case TrainingFault::Reglerfehler: return "Drehzahlregler fehlerhaft";
	case TrainingFault::NotHaltFahrzeug: return "Not-Halt im Fahrzeug";
	case TrainingFault::Fahrgastnotruf: return "Fahrgastnotruf";
	case TrainingFault::Rillenfutter: return "Rillenfutter verölt (Seilschlupf)";
	case TrainingFault::Count: break;
	}
	return "?";
}
inline const char* ToText(IntercomPartner value)
{
	switch (value)
	{
	case IntercomPartner::Keiner: return "-";
	case IntercomPartner::Leitstand: return "Leitstand Bergstation";
	case IntercomPartner::Talstation: return "Talstation";
	case IntercomPartner::Fahrgast: return "Fahrgast";
	}
	return "?";
}

inline const char* ToText(IntercomState value)
{
	switch (value)
	{
	case IntercomState::Ruhe: return "Ruhe";
	case IntercomState::Rufen: return "Rufen";
	case IntercomState::Eingehend: return "Ruf kommt";
	case IntercomState::Verbunden: return "Verbunden";
	}
	return "?";
}
} // namespace gex
