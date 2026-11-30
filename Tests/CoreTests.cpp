// Tests für den Steuerungskern – ohne Unreal Engine lauffähig.
// Bauen und starten: Tests\run_tests.ps1
#include "FunicularSim.h"

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>

using namespace gex;

namespace
{
int Failures = 0;
int Checks = 0;

void Expect(bool condition, const std::string& what)
{
	++Checks;
	if (!condition)
	{
		++Failures;
		std::printf("    FEHLER: %s\n", what.c_str());
	}
}

std::string Fmt(const char* format, double a, double b = 0.0)
{
	char buffer[200];
	std::snprintf(buffer, sizeof(buffer), format, a, b);
	return buffer;
}

// Simuliert, bis die Bedingung erfüllt ist oder maxSeconds vergangen sind. Liefert true bei Erfolg.
bool RunUntil(FunicularSim& sim, const std::function<bool()>& condition, double maxSeconds, double* maxSpeed = nullptr)
{
	const double end = sim.GetTime() + maxSeconds;
	while (sim.GetTime() < end)
	{
		sim.Advance(0.05);
		if (maxSpeed)
		{
			*maxSpeed = std::max(*maxSpeed, std::fabs(sim.GetVelocity()));
		}
		if (condition())
		{
			return true;
		}
	}
	return false;
}

void Run(FunicularSim& sim, double seconds)
{
	RunUntil(sim, [] { return false; }, seconds);
}

bool InStillstand(const FunicularSim& sim)
{
	return sim.GetState() == OpState::Stillstand;
}

[[maybe_unused]] void PrintLog(const FunicularSim& sim)
{
	for (const LogEntry& entry : sim.GetFaults().Log())
	{
		std::printf("      [%7.1f s] %3d %-6s %s\n", entry.Time, entry.Code, entry.Event.c_str(), entry.Text.c_str());
	}
}

// Fährt eine vollständige Fahrt in Halbautomatik und prüft Ankunft.
void CheckFullTrip(FunicularSim& sim, double expectedEnd, const char* label, double minTime = 420.0, double maxTime = 445.0)
{
	sim.PressStart();
	Expect(sim.GetState() == OpState::Anfahren, std::string(label) + ": Anfahren nach Start");
	double vMax = 0.0;
	Run(sim, 2.0);
	const bool arrived = RunUntil(sim, [&] { return InStillstand(sim); }, 900.0, &vMax);
	Expect(arrived, std::string(label) + ": Fahrt endet im Stillstand");
	Expect(std::fabs(sim.GetPosition() - expectedEnd) <= sim.GetParams().StationTolerance,
		std::string(label) + Fmt(": Haltepunkt erreicht (s = %.2f m)", sim.GetPosition()));
	Expect(vMax <= sim.GetParams().VService + 0.1, std::string(label) + Fmt(": v_max eingehalten (%.2f m/s)", vMax));
	Expect(vMax >= sim.GetParams().VService - 0.3, std::string(label) + Fmt(": Höchstgeschwindigkeit erreicht (%.2f m/s)", vMax));
	// Wikipedia: Fahrzeit 432 s (7,2 min) für die ganze Strecke
	Expect(sim.GetTripTime() > minTime && sim.GetTripTime() < maxTime,
		std::string(label) + Fmt(": Fahrzeit plausibel (%.0f s)", sim.GetTripTime()));
	Expect(!sim.GetFaults().AnyPending(), std::string(label) + ": keine Störung");
	std::printf("    %s: Fahrzeit %.0f s, v_max %.2f m/s, Halt bei %.3f m\n", label, sim.GetTripTime(), vMax, sim.GetPosition());
}

void TestFullTrips()
{
	std::printf("Test: Berg- und Talfahrt Halbautomatik\n");
	FunicularSim sim;
	CheckFullTrip(sim, sim.GetParams().TrackLength, "Bergfahrt");
	CheckFullTrip(sim, 0.0, "Talfahrt");
}

void TestLoadExtremes()
{
	std::printf("Test: Extreme Beladung (Zug 1 voll bergauf / Zug 1 leer, Zug 2 voll)\n");
	for (int variant = 0; variant < 2; ++variant)
	{
		FunicularSim sim;
		sim.SetPassengers(0, variant == 0 ? 200 : 0);
		sim.SetPassengers(1, variant == 0 ? 0 : 200);
		CheckFullTrip(sim, sim.GetParams().TrackLength, variant == 0 ? "Zug1 voll bergauf" : "Zug2 voll talwärts");
		sim.SetPassengers(0, variant == 0 ? 0 : 200);
		sim.SetPassengers(1, variant == 0 ? 200 : 0);
		CheckFullTrip(sim, 0.0, variant == 0 ? "Zug2 voll bergauf" : "Zug1 voll talwärts");
	}
}

void TestDoorInterlock()
{
	std::printf("Test: Startsperre bei offenen Türen\n");
	FunicularSim sim;
	sim.DoorsOpen();
	Run(sim, 6.0);
	Expect(sim.GetTrain(0).Door == DoorState::Offen, "Türen Zug 1 offen");
	sim.PressStart();
	Expect(InStillstand(sim), "Start mit offenen Türen gesperrt");
	Expect(sim.GetHint().find("Start gesperrt") != std::string::npos, "Hinweis zur Startsperre");
	sim.DoorsClose();
	Run(sim, 6.0);
	sim.PressStart();
	Expect(sim.GetState() == OpState::Anfahren, "Start nach Türen zu möglich");
	Run(sim, 30.0);
	sim.DoorsOpen();
	Expect(sim.GetTrain(0).Door == DoorState::Zu, "Türen lassen sich während der Fahrt nicht öffnen");
}

void TestNotHalt()
{
	std::printf("Test: Not-Halt während voller Fahrt\n");
	FunicularSim sim;
	sim.PressStart();
	RunUntil(sim, [&] { return sim.GetVelocity() > sim.GetParams().VService - 0.1; }, 120.0);
	const double sAtTrip = sim.GetPosition();
	sim.ToggleNotHalt();
	Run(sim, 0.1);
	Expect(sim.IsSafetyBrakeTripped(), "Sicherheitsbremse ausgelöst");
	Expect(sim.GetFaults().IsPending(FaultCode::NotHaltPult), "Störung 101 steht an");
	Expect(RunUntil(sim, [&] { return InStillstand(sim); }, 60.0), "Stillstand nach Not-Halt");
	const double distance = sim.GetPosition() - sAtTrip;
	std::printf("    Bremsweg %.1f m\n", distance);
	Expect(distance > 10.0 && distance < 80.0, Fmt("Bremsweg plausibel (%.1f m)", distance));
	sim.PressStart();
	Expect(InStillstand(sim), "Start gesperrt solange Not-Halt gedrückt");
	sim.Acknowledge();
	Expect(sim.IsSafetyBrakeTripped(), "Quittieren ohne Entriegeln setzt nicht zurück");
	sim.ToggleNotHalt();
	sim.Acknowledge();
	Expect(!sim.IsSafetyBrakeTripped(), "Sicherheitsbremse nach Entriegeln + Quittieren rückgesetzt");
	Expect(sim.StartPermitted(), "Startfreigabe wieder vorhanden");
	CheckFullTrip(sim, sim.GetParams().TrackLength, "Weiterfahrt nach Not-Halt", 200.0, 445.0);
}

void TestControllerFault()
{
	std::printf("Test: Übungsfehler Drehzahlregler -> Fahrkurvenüberwachung\n");
	FunicularSim sim;
	sim.SetTrainingFault(TrainingFault::Reglerfehler, true);
	sim.PressStart();
	const bool tripped = RunUntil(sim, [&] { return sim.IsSafetyBrakeTripped(); }, 200.0);
	Expect(tripped, "Sicherheitsbremse durch Überwachung ausgelöst");
	Expect(sim.GetFaults().IsPending(FaultCode::Fahrkurve), "Störung 201 Fahrkurve");
	Expect(!sim.GetFaults().IsPending(FaultCode::UeberdrehzahlFahrzeug), "keine Fahrzeug-Übergeschwindigkeit");
	RunUntil(sim, [&] { return InStillstand(sim); }, 60.0);
	Expect(InStillstand(sim), "Stillstand");
}

void TestControllerFaultNearStation()
{
	std::printf("Test: Reglerfehler in der Verzögerung vor der Bergstation\n");
	FunicularSim sim;
	sim.SetPassengers(0, 0);
	sim.SetPassengers(1, 200);
	sim.PressStart();
	RunUntil(sim, [&] { return sim.GetDistanceToGo() < 60.0; }, 900.0);
	sim.SetTrainingFault(TrainingFault::Reglerfehler, true);
	RunUntil(sim, [&] { return InStillstand(sim); }, 120.0);
	Expect(sim.GetFaults().IsPending(FaultCode::Fahrkurve), "Fahrkurvenüberwachung hat angesprochen");
	Expect(sim.GetPosition() <= sim.GetParams().TrackLength + sim.GetParams().EndFieldTolerance,
		Fmt("Endfeld nicht überfahren (s = %.2f)", sim.GetPosition()));
}

void TestDriveTrip()
{
	std::printf("Test: Umrichterstörung bei voller Fahrt, schwerer Zug talwärts\n");
	FunicularSim sim;
	sim.SetPassengers(0, 0);
	sim.SetPassengers(1, 200); // Zug 2 voll fährt talwärts -> Schwerkraft beschleunigt
	sim.PressStart();
	RunUntil(sim, [&] { return sim.GetPosition() > 3000.0; }, 900.0);
	sim.SetTrainingFault(TrainingFault::Umrichter, true);
	Run(sim, 0.1);
	Expect(sim.IsDriveTripped(), "Antrieb abgeschaltet");
	Expect(RunUntil(sim, [&] { return InStillstand(sim); }, 120.0), "Betriebsbremse hält den Zug");
	Expect(!sim.GetFaults().IsPending(FaultCode::Endfeld), "kein Endfeld");
	Run(sim, 10.0);
	Expect(std::fabs(sim.GetVelocity()) < 1e-6, "Zug bleibt stehen");
	sim.SetTrainingFault(TrainingFault::Umrichter, false);
	sim.Acknowledge();
	Expect(sim.StartPermitted(), "Startfreigabe nach Behebung");
	sim.PressStart();
	Expect(RunUntil(sim, [&] { return InStillstand(sim); }, 900.0), "Restfahrt bis Station");
	Expect(std::fabs(sim.GetPosition() - sim.GetParams().TrackLength) < 0.3, Fmt("Ankunft Berg (s = %.2f)", sim.GetPosition()));
}

void TestRopeFault()
{
	std::printf("Test: Seillageüberwachung\n");
	FunicularSim sim;
	sim.PressStart();
	Run(sim, 60.0);
	sim.SetTrainingFault(TrainingFault::Seillage, true);
	Run(sim, 0.1);
	Expect(sim.IsSafetyBrakeTripped(), "Sicherheitsbremse");
	RunUntil(sim, [&] { return InStillstand(sim); }, 60.0);
	sim.Acknowledge();
	Expect(sim.IsSafetyBrakeTripped(), "kein Rücksetzen solange Ursache ansteht");
	sim.SetTrainingFault(TrainingFault::Seillage, false);
	sim.Acknowledge();
	Expect(!sim.IsSafetyBrakeTripped(), "Rücksetzen nach Behebung");
}

void TestEncoderDrift()
{
	std::printf("Test: Geberdrift -> Positionsvergleich -> Betriebshalt\n");
	FunicularSim sim;
	sim.PressStart();
	Run(sim, 30.0);
	sim.SetTrainingFault(TrainingFault::Geberdrift, true);
	Expect(RunUntil(sim, [&] { return sim.GetFaults().IsPending(FaultCode::Positionsvergleich); }, 30.0), "Störung 501");
	Expect(sim.GetState() == OpState::Anhalten, "geregelter Betriebshalt");
	Expect(!sim.IsSafetyBrakeTripped(), "keine Sicherheitsbremse");
	Expect(RunUntil(sim, [&] { return InStillstand(sim); }, 60.0), "Stillstand");
}

void TestDoorContactDuringTrip()
{
	std::printf("Test: Türkontakt Zug 2 fällt während der Fahrt aus\n");
	FunicularSim sim;
	sim.PressStart();
	Run(sim, 40.0);
	sim.SetTrainingFault(TrainingFault::TuerkontaktZug2, true);
	Run(sim, 0.1);
	Expect(sim.GetFaults().IsPending(FaultCode::TuerZug2), "Störung 302");
	Expect(sim.GetState() == OpState::Anhalten, "Betriebshalt");
	RunUntil(sim, [&] { return InStillstand(sim); }, 60.0);
	sim.Acknowledge();
	sim.PressStart();
	Expect(InStillstand(sim), "Start gesperrt solange Kontakt gestört");
}

void TestHandMode()
{
	std::printf("Test: Handbetrieb mit Langsamfahrschalter\n");
	FunicularSim sim;
	sim.SetMode(Mode::Hand);
	sim.SetSwitch(CabSwitch::Langsamfahrt, 1);
	sim.PressStart();
	RunUntil(sim, [&] { return sim.GetTime() > 90.0; }, 90.0);
	Expect(std::fabs(sim.GetVelocity() - sim.GetParams().VSlowL1) < 0.2, Fmt("L1 -> %.1f m/s (%.2f)", sim.GetParams().VSlowL1, sim.GetVelocity()));
	sim.SetSwitch(CabSwitch::Langsamfahrt, 2);
	RunUntil(sim, [&] { return sim.GetTime() > 150.0; }, 60.0);

	Expect(std::fabs(sim.GetVelocity() - sim.GetParams().VSlowL2) < 0.2, Fmt("L2 -> %.1f m/s (%.2f)", sim.GetParams().VSlowL2, sim.GetVelocity()));
	sim.SetSwitch(CabSwitch::Langsamfahrt, 0);
	double vMax = 0.0;
	Expect(RunUntil(sim, [&] { return InStillstand(sim); }, 900.0, &vMax), "selbsttätige Zielbremsung");
	Expect(std::fabs(sim.GetPosition() - sim.GetParams().TrackLength) < 0.3, Fmt("Halt in Station Berg (s = %.2f)", sim.GetPosition()));
	Expect(vMax <= 12.1, Fmt("v_max %.2f", vMax));
}

void TestStationZone()
{
	std::printf("Test: Schleichfahrt am Bahnsteig\n");
	FunicularSim sim;
	sim.PressStart();
	double vOut = 0.0;
	RunUntil(sim, [&] { return sim.GetPosition() > sim.GetParams().StationZone - 1.0; }, 120.0, &vOut);
	Expect(vOut <= sim.GetParams().VStation + 0.1, Fmt("Ausfahrt am Bahnsteig <= %.1f m/s (%.2f)", sim.GetParams().VStation, vOut));
	RunUntil(sim, [&] { return sim.GetPosition() > sim.GetParams().TrackLength - sim.GetParams().StationZone + 1.0; }, 900.0);
	double vIn = 0.0;
	RunUntil(sim, [&] { return InStillstand(sim); }, 200.0, &vIn);
	Expect(vIn <= sim.GetParams().VStation + 0.15, Fmt("Einfahrt am Bahnsteig <= %.1f m/s (%.2f)", sim.GetParams().VStation, vIn));
}

void TestRevision()
{
	std::printf("Test: Revisionsfahrt\n");
	FunicularSim sim;
	sim.SetMode(Mode::Revision);
	sim.PressStart();
	double vMax = 0.0;
	RunUntil(sim, [] { return false; }, 120.0, &vMax);
	Expect(vMax <= 1.05, Fmt("Schleichgeschwindigkeit (%.2f m/s)", vMax));
	Expect(vMax >= 0.95, Fmt("Revisionsgeschwindigkeit erreicht (%.2f m/s)", vMax));
}

void TestAutomatic()
{
	std::printf("Test: Automatikbetrieb, zwei vollständige Umläufe\n");
	FunicularSim sim;
	sim.SetMode(Mode::Automatik);
	sim.PressStart();
	int arrivals = 0;
	Direction lastDir = sim.GetDirection();
	const bool done = RunUntil(sim, [&] {
		if (sim.GetDirection() != lastDir)
		{
			lastDir = sim.GetDirection();
			++arrivals;
		}
		return arrivals >= 4;
	}, 3600.0);
	Expect(done, "vier Fahrten in Automatik");
	Expect(!sim.GetFaults().AnyPending(), "keine Störungen");
	Expect(sim.GetAutoPhase() != AutoPhase::Aus, "Automatik läuft weiter");
	std::printf("    vier Fahrten nach %.0f s Simulationszeit\n", sim.GetTime());
	sim.PressHalt();
	Expect(!sim.IsAutoRunning(), "Halt beendet Automatik");
}

void TestEnergyAndPanel()
{
	std::printf("Test: Energie-Management, Drehmoment, Durchsagen\n");
	FunicularSim sim;
	Run(sim, 5.0);
	Expect(sim.GetChargingRailVoltage() > 28.0, "Ladeschiene in der Station unter Spannung");
	const double before = sim.GetTrain(0).BatterySoc[0];
	Run(sim, 600.0);
	Expect(sim.GetTrain(0).BatterySoc[0] > before, "Batterie lädt in der Station");
	Expect(sim.GetBatteryVoltage(0, 0) > 24.0 && sim.GetBatteryVoltage(0, 0) < 30.0, "Batteriespannung plausibel");
	sim.SetPassengers(0, 200);
	sim.SetPassengers(1, 0);
	sim.PressStart();
	RunUntil(sim, [&] { return sim.GetVelocity() > 5.0; }, 60.0);
	Expect(sim.GetChargingRailVoltage() == 0.0, "keine Ladeschiene während der Fahrt");
	Expect(sim.GetDriveTorquePercent() > 50.0, Fmt("Drehmoment bergwärts positiv (%.0f %%)", sim.GetDriveTorquePercent()));
	Expect(sim.GetDriveTorquePercent() < 260.0, "Drehmoment unter 260 %");
	sim.PopEvents();
	sim.Announce(Announcement::Tueren);
	{
		const std::vector<SimEvent> ev = sim.PopEvents();
		Expect(ev.size() == 1 && ev[0] == SimEvent::DurchsageTueren, "Ereignis Durchsage");
		Expect(sim.PopEvents().empty(), "Ereignisliste nach Abholen leer");
	}
	Expect(sim.GetFaults().Log().back().Text.find("Durchsage") != std::string::npos, "Durchsage im Protokoll");
}

void TestModeLock()
{
	std::printf("Test: Betriebsartwahl nur im Stillstand\n");
	FunicularSim sim;
	sim.PressStart();
	Run(sim, 10.0);
	sim.SetMode(Mode::Hand);
	Expect(sim.GetMode() == Mode::Halbautomatik, "Betriebsart während Fahrt unverändert");
}

bool HasEvent(const std::vector<SimEvent>& events, SimEvent wanted)
{
	for (const SimEvent e : events)
	{
		if (e == wanted)
		{
			return true;
		}
	}
	return false;
}

void TestIntercomCall()
{
	std::printf("Test: Gegensprechen Leitstand\n");
	FunicularSim sim;
	sim.PopEvents();
	sim.IntercomCall(IntercomPartner::Leitstand);
	Expect(sim.GetIntercomState() == IntercomState::Rufen, "Ruf an Leitstand läuft");
	Expect(HasEvent(sim.PopEvents(), SimEvent::SprechRuf), "Ereignis Rufton");
	sim.IntercomCall(IntercomPartner::Talstation);
	Expect(sim.GetIntercomPartner() == IntercomPartner::Leitstand, "zweiter Ruf während Rufen abgewiesen");
	Run(sim, sim.GetParams().IntercomRingTime + 0.5);
	Expect(sim.GetIntercomState() == IntercomState::Verbunden, "Leitstand hebt nach Rufzeit ab");
	Expect(HasEvent(sim.PopEvents(), SimEvent::SprechVerbunden), "Ereignis verbunden");
	Expect(sim.StartPermitted(), "Gespräch mit Leitstand sperrt den Start nicht");
	sim.IntercomHangUp();
	Expect(sim.GetIntercomState() == IntercomState::Ruhe, "aufgelegt");
	Expect(HasEvent(sim.PopEvents(), SimEvent::SprechEnde), "Ereignis Ende");
	sim.IntercomCall(IntercomPartner::Fahrgast);
	Expect(sim.GetIntercomState() == IntercomState::Ruhe, "Fahrgastraum nicht anrufbar");
}

void TestPassengerEmergency()
{
	std::printf("Test: Fahrgastnotruf\n");
	FunicularSim sim;
	sim.PopEvents();
	sim.SetTrainingFault(TrainingFault::Fahrgastnotruf, true);
	Run(sim, 0.5);
	Expect(sim.GetIntercomState() == IntercomState::Eingehend, "Notruf kommt an");
	Expect(sim.GetIntercomPartner() == IntercomPartner::Fahrgast, "Gegenstelle Fahrgast");
	Expect(sim.GetEmergencyCompartment() >= 1 && sim.GetEmergencyCompartment() <= sim.GetParams().Compartments, "Abteil gültig");
	Expect(HasEvent(sim.PopEvents(), SimEvent::SprechNotruf), "Ereignis Notrufton");
	Expect(!sim.StartPermitted(), "Notruf sperrt den Start");
	sim.IntercomHangUp();
	Expect(sim.GetIntercomState() == IntercomState::Eingehend, "Notruf nicht abweisbar");
	sim.IntercomCall(IntercomPartner::Leitstand);
	Expect(sim.GetIntercomState() == IntercomState::Eingehend, "kein Ruf hinaus, solange Notruf ansteht");
	sim.IntercomAnswer();
	Expect(sim.GetIntercomState() == IntercomState::Verbunden, "Notruf angenommen");
	sim.IntercomHangUp();
	Run(sim, 0.5);
	Expect(sim.GetIntercomState() == IntercomState::Ruhe && !sim.IsPassengerEmergency(), "Notruf bearbeitet");
	Expect(!sim.IsTrainingFaultActive(TrainingFault::Fahrgastnotruf), "Übungsfehler zurückgesetzt");
	Expect(!sim.StartPermitted(), "Startsperre bis zum Quittieren");
	sim.Acknowledge();
	Run(sim, 0.2);
	Expect(sim.StartPermitted(), "nach Quittieren startbereit");
}

void TestPassengerEmergencyDuringTrip()
{
	std::printf("Test: Fahrgastnotruf während der Fahrt\n");
	FunicularSim sim;
	sim.PressStart();
	Run(sim, 30.0);
	sim.SetTrainingFault(TrainingFault::Fahrgastnotruf, true);
	Run(sim, 20.0);
	Expect(sim.GetState() == OpState::Fahrt, "Zug fährt bei Notruf weiter zur Station");
	Expect(sim.GetIntercomState() == IntercomState::Eingehend, "Notruf wartet auf Annahme");
	sim.SetTrainingFault(TrainingFault::Fahrgastnotruf, false);
	Expect(sim.GetIntercomState() == IntercomState::Ruhe, "Übungsfehler zurückgenommen beendet den Ruf");
}
void TestCabSwitches()
{
	std::printf("Test: Wahl- und Schlüsselschalter\n");
	FunicularSim sim;
	Expect(sim.GetSwitch(CabSwitch::Antrieb) == 1 && sim.GetSwitch(CabSwitch::Tuerfreigabe) == 1, "Grundstellung: Antrieb ein, Türen frei");
	const double loadOn = sim.GetBatteryLoadW();
	Expect(std::fabs(loadOn - 420.0) < 1.0, Fmt("Grundverbrauch ca. 420 W (%.0f W)", loadOn));
	sim.SetSwitch(CabSwitch::LichtFahrgast, 0);
	sim.SetSwitch(CabSwitch::Heizung, 0);
	Expect(sim.GetBatteryLoadW() < loadOn - 200.0, "Licht und Heizung aus senken den Verbrauch");
	sim.SetSwitch(CabSwitch::Scheinwerfer, 5);
	Expect(sim.GetSwitch(CabSwitch::Scheinwerfer) == 2, "Stellung wird begrenzt (Fernlicht)");
	sim.ToggleSwitch(CabSwitch::Scheinwerfer);
	Expect(sim.GetSwitch(CabSwitch::Scheinwerfer) == 0, "Umschalten ist zyklisch");

	// Antrieb aus -> keine Startfreigabe
	sim.SetSwitch(CabSwitch::Antrieb, 0);
	Expect(!sim.StartPermitted(), "Antrieb aus sperrt den Start");
	sim.PressStart();
	Run(sim, 5.0);
	Expect(sim.GetState() == OpState::Stillstand, "kein Anfahren mit Antrieb aus");
	sim.SetSwitch(CabSwitch::Antrieb, 1);
	Expect(sim.StartPermitted(), "Antrieb ein gibt den Start frei");
	sim.PressStart();
	Run(sim, 20.0);
	sim.SetSwitch(CabSwitch::Antrieb, 0);
	Expect(sim.GetSwitch(CabSwitch::Antrieb) == 1, "Antrieb lässt sich während der Fahrt nicht ausschalten");

	// Türfreigabe gesperrt
	FunicularSim doors;
	doors.SetSwitch(CabSwitch::Tuerfreigabe, 0);
	doors.DoorsOpen();
	Run(doors, 5.0);
	Expect(doors.GetTrain(0).Door == DoorState::Zu, "Türfreigabe gesperrt: Türen bleiben zu");
	doors.SetSwitch(CabSwitch::Tuerfreigabe, 1);
	doors.DoorsOpen();
	Run(doors, 5.0);
	Expect(doors.GetTrain(0).Door == DoorState::Offen, "Türfreigabe frei: Türen öffnen");

	// Lautsprecher aus -> keine Durchsage
	FunicularSim speaker;
	speaker.PopEvents();
	speaker.SetSwitch(CabSwitch::Lautsprecher, 0);
	speaker.PopEvents();
	speaker.Announce(Announcement::Tueren);
	Expect(!HasEvent(speaker.PopEvents(), SimEvent::DurchsageTueren), "Lautsprecher aus: keine Durchsage");

	// Ladeschiene aus -> keine Spannung in der Station
	FunicularSim rail;
	Expect(rail.GetChargingRailVoltage() > 0.0, "Ladeschiene in der Station unter Spannung");
	rail.SetSwitch(CabSwitch::Ladeschiene, 0);
	Expect(rail.GetChargingRailVoltage() == 0.0, "Ladeschienenkontakt aus: keine Spannung");
}

void TestBrakeTest()
{
	std::printf("Test: Bremsprobe Sicherheitsbremse\n");
	FunicularSim sim;
	sim.PopEvents();
	sim.StartBrakeTest();
	Expect(sim.IsBrakeTestRunning() && HasEvent(sim.PopEvents(), SimEvent::Bremsprobe), "Bremsprobe läuft");
	Run(sim, 1.0);
	Expect(sim.GetSafetyBrake().Applied > 0.99, "Sicherheitsbremse angelegt");
	Expect(!sim.StartPermitted(), "kein Start während der Bremsprobe");
	Run(sim, sim.GetParams().BrakeTestTime + 1.5);
	Expect(!sim.IsBrakeTestRunning() && sim.GetSafetyBrake().Applied < 0.01, "Sicherheitsbremse nach der Probe gelöst");
	Expect(!sim.GetFaults().AnyPending(), "Bremsprobe erzeugt keine Störung");
	bool ok = false;
	for (const LogEntry& entry : sim.GetFaults().Log())
	{
		ok = ok || entry.Text.find("Bremsprobe i. O.") != std::string::npos;
	}
	Expect(ok, "Protokoll: Bremsprobe i. O.");
	Expect(sim.StartPermitted(), "nach der Bremsprobe startbereit");
	sim.PressStart();
	Run(sim, 10.0);
	sim.StartBrakeTest();
	Expect(!sim.IsBrakeTestRunning(), "keine Bremsprobe während der Fahrt");
}

void TestArrivalSequence()
{
	std::printf("Test: Ankunftsdurchsage und verzögertes Türöffnen (Automatik)\n");
	FunicularSim sim;
	sim.SetMode(Mode::Automatik);
	sim.PressStart();
	double announceAt = -1.0;
	double arriveAt = -1.0;
	double doorsAt = -1.0;
	RunUntil(sim, [&] {
		for (const SimEvent e : sim.PopEvents())
		{
			if (e == SimEvent::DurchsageAnkunft && announceAt < 0.0) announceAt = sim.GetTime();
			if (e == SimEvent::AnkunftBerg && arriveAt < 0.0) arriveAt = sim.GetTime();
			if (e == SimEvent::TuerenOeffnen && doorsAt < 0.0) doorsAt = sim.GetTime();
		}
		return doorsAt > 0.0;
	}, 900.0);
	Expect(announceAt > 0.0 && arriveAt > announceAt + 8.0, Fmt("Durchsage %.0f s vor der Ankunft", arriveAt - announceAt));
	Expect(doorsAt >= arriveAt + sim.GetParams().DoorOpenDelay - 0.1, "Türen öffnen erst nach der Verzögerung");

	// Türfreigabe gesperrt: Automatik wartet in der Station
	FunicularSim blocked;
	blocked.SetMode(Mode::Automatik);
	blocked.SetSwitch(CabSwitch::Tuerfreigabe, 0);
	blocked.PressStart();
	RunUntil(blocked, [&] { return blocked.GetAutoPhase() == AutoPhase::Ankunft; }, 900.0);
	Run(blocked, 20.0);
	Expect(blocked.GetAutoPhase() == AutoPhase::Ankunft && blocked.GetTrain(0).Door == DoorState::Zu, "Automatik wartet auf Türfreigabe");
	blocked.SetSwitch(CabSwitch::Tuerfreigabe, 1);
	Run(blocked, 6.0);
	Expect(blocked.GetTrain(0).Door == DoorState::Offen, "nach Freigabe öffnen die Türen");
}
// Ein vollständiger Fahrgastwechsel: Ausstiegsseite auf, alle raus, zu, Einstiegsseite auf, einsteigen, zu
void DoExchange(FunicularSim& sim)
{
	const int before0 = sim.GetExchangeCount(0);
	const int before1 = sim.GetExchangeCount(1);
	sim.DoorsOpen();
	Run(sim, 6.0);
	if (sim.GetExchange() == Exchange::Aussteigen)
	{
		Expect(sim.GetTrain(0).Side == FunicularSim::ExitSide(sim.StationOfTrain(0)), "Zug 1: Ausstiegsseite offen");
		Expect(sim.GetTrain(1).Side == FunicularSim::ExitSide(sim.StationOfTrain(1)), "Zug 2: Ausstiegsseite offen");
		RunUntil(sim, [&] { return sim.GetTrain(0).Passengers == 0 && sim.GetTrain(1).Passengers == 0; }, 120.0);
		Expect(sim.GetTrain(0).Passengers == 0 && sim.GetTrain(1).Passengers == 0, "alle ausgestiegen");
		sim.DoorsClose();
		Run(sim, 6.0);
		sim.DoorsOpen();
		Run(sim, 6.0);
	}
	Expect(sim.GetExchange() == Exchange::Einsteigen, "Einstiegsseite offen");
	Expect(sim.GetTrain(0).Side == FunicularSim::EntrySide(sim.StationOfTrain(0)), "Zug 1: Einstiegsseite");
	RunUntil(sim, [&] { return sim.GetExchangeCount(0) > before0 && sim.GetExchangeCount(1) > before1; }, 120.0);
	sim.DoorsClose();
	Run(sim, 6.0);
}

void TestPassengerExchange()
{
	std::printf("Test: Fahrgastwechsel in den Endstationen (getrennte Türseiten)\n");
	FunicularSim sim;
	const int waitingTal = sim.GetWaitingPassengers(0);
	const int waitingBerg = sim.GetWaitingPassengers(1);
	Expect(waitingTal >= 0 && waitingTal <= sim.GetParams().MaxPassengers, "Wartende Tal im Bereich");
	Expect(sim.StationOfTrain(0) == 0 && sim.StationOfTrain(1) == 1, "Zug 1 im Tal, Zug 2 am Berg");
	DoExchange(sim);
	Expect(sim.GetTrain(0).Passengers == waitingTal && sim.GetTrain(1).Passengers == waitingBerg,
		Fmt("Wartende eingestiegen (Zug 1: %.0f, erwartet %.0f)", sim.GetTrain(0).Passengers, waitingTal));
	Expect(sim.GetExchangeCount(0) == 1 && sim.GetExchangeCount(1) == 1, "ein Wechsel je Zug");
	const int nextTal = sim.GetWaitingPassengers(0);
	sim.DoorsOpen();
	Run(sim, 30.0);
	Expect(sim.GetExchangeCount(0) == 1 && sim.GetTrain(0).Passengers == waitingTal, "kein zweiter Wechsel ohne Fahrt");
	sim.DoorsClose();
	Run(sim, 6.0);
	// Fahrt: Zug 1 kommt am Berg an (Fahrgäste steigen dort aus), Zug 2 im Tal übernimmt die neuen Wartenden
	sim.PressStart();
	RunUntil(sim, [&] { return sim.GetState() == OpState::Stillstand && sim.IsAtStation() && sim.GetTime() > 30.0; }, 900.0);
	Expect(sim.StationOfTrain(0) == 1, "Zug 1 am Berg");
	DoExchange(sim);
	Expect(sim.GetTrain(1).Passengers == nextTal, Fmt("Zug 2 nimmt die Wartenden im Tal auf (%.0f, erwartet %.0f)",
		sim.GetTrain(1).Passengers, nextTal));
	Expect(sim.GetExchangeCount(0) == 2 && sim.GetExchangeCount(1) == 2, "je Halt ein Wechsel");
	Expect(sim.StationOfTrain(1) == 0, "Zug 2 steht jetzt im Tal");
}

// Treibscheibe: Haftung im Normalbetrieb (auch Not-Halt voll beladen), Seilschlupf bei verölten Rillen,
// Geberabgleich, Energiebilanz Bezug/Rückspeisung, Gegenseil
void TestSheaveAndEnergy()
{
	std::printf("Test: Treibscheibe (Haftung, Seilschlupf), Gegenseil, Energiebilanz\n");
	{
		// Not-Halt bei Höchstgeschwindigkeit, Zug 2 (talwärts) voll, Zug 1 leer: keine Rutschung
		FunicularSim sim;
		sim.SetPassengers(1, sim.GetParams().MaxPassengers);
		sim.SetPassengers(0, 0);
		sim.PressStart();
		RunUntil(sim, [&] { return sim.GetVelocity() > sim.GetParams().VService - 0.1; }, 120.0);
		sim.ToggleNotHalt();
		double maxSlip = 0.0;
		double minReserve = 1e12;
		RunUntil(sim, [&] {
			maxSlip = std::max(maxSlip, std::fabs(sim.GetSheaveSlip()));
			return InStillstand(sim);
		}, 60.0);
		Expect(maxSlip < 0.01, Fmt("Not-Halt voll beladen: Seil haftet (Schlupf %.3f m/s)", maxSlip));
		Expect(!sim.GetFaults().IsPending(FaultCode::Seilschlupf), "keine Störung Seilschlupf");
		minReserve = sim.GetSheaveCapacity();
		Expect(minReserve > 300000.0, Fmt("Reibungsgrenze Treibscheibe %.0f kN", minReserve / 1000.0));
	}
	{
		// Rillenfutter verölt: Zug 2 voll am Berg -> beim Anfahren/Bremsen rutscht das Seil, Schienenbremsen fallen ein
		FunicularSim sim;
		sim.SetPassengers(1, sim.GetParams().MaxPassengers);
		sim.SetPassengers(0, 0);
		sim.SetTrainingFault(TrainingFault::Rillenfutter, true);
		sim.PressStart();
		const bool slipped = RunUntil(sim, [&] { return sim.GetFaults().IsPending(FaultCode::Seilschlupf); }, 600.0);
		Expect(slipped, "verölte Rillen: Störung F402 Seilschlupf");
		Expect(sim.IsTrackBrakeTripped(), "Reaktion: Schienenzangenbremsen");
		Expect(RunUntil(sim, [&] { return InStillstand(sim) && std::fabs(sim.GetVelocity()) < 0.01; }, 120.0), "Züge stehen");
		Run(sim, 3.0);
		const double dev = std::fabs(sim.GetEncoder(0) - sim.GetEncoder(1));
		std::printf("    Geberabweichung nach Schlupf %.3f m\n", dev);
		Expect(dev > 0.01, Fmt("Treibscheibengeber weicht ab (%.3f m)", dev));
		sim.SetTrainingFault(TrainingFault::Rillenfutter, false);
		sim.Acknowledge();
		Expect(std::fabs(sim.GetEncoder(0) - sim.GetEncoder(1)) < 0.01, "Quittieren im Stillstand gleicht die Geber ab");
		Expect(!sim.GetFaults().IsPending(FaultCode::Positionsvergleich), "Positionsvergleich wieder in Ordnung");
	}
	{
		// Energie: voller Zug talwärts speist zurück, voller Zug bergwärts bezieht
		FunicularSim down;
		down.SetPassengers(1, down.GetParams().MaxPassengers);
		down.SetPassengers(0, 0);
		down.PressStart();
		RunUntil(down, [&] { return InStillstand(down) && down.GetTime() > 30.0; }, 900.0);
		FunicularSim up;
		up.SetPassengers(0, up.GetParams().MaxPassengers);
		up.SetPassengers(1, 0);
		up.PressStart();
		RunUntil(up, [&] { return InStillstand(up) && up.GetTime() > 30.0; }, 900.0);
		std::printf("    voll talwärts: Bezug %.1f kWh, Rückspeisung %.1f kWh; voll bergwärts: Bezug %.1f kWh, Rückspeisung %.1f kWh\n",
			down.GetDriveEnergyIn(), down.GetDriveEnergyOut(), up.GetDriveEnergyIn(), up.GetDriveEnergyOut());
		Expect(down.GetDriveEnergyOut() > down.GetDriveEnergyIn(), "voller Zug talwärts: Rückspeisung überwiegt");
		Expect(up.GetDriveEnergyIn() > up.GetDriveEnergyOut() + 5.0, "voller Zug bergwärts: Bezug überwiegt");
		// Hubarbeit 16 t * 1100 m = 48 kWh; Bezug muss darüber liegen (Verluste), aber nicht unplausibel
		Expect(up.GetDriveEnergyIn() > 40.0 && up.GetDriveEnergyIn() < 120.0, Fmt("Bezug bergwärts plausibel (%.0f kWh)", up.GetDriveEnergyIn()));
	}
	{
		// Gegenseil gleicht das Seilgewicht teilweise aus: gleich schwere Züge, Zug 1 im Tal -> Seil zieht Zug 1 talwärts
		FunicularSim sim;
		sim.SetPassengers(0, 0);
		sim.SetPassengers(1, 0);
		const Params& pr = sim.GetParams();
		const double expect = pr.Gravity * pr.HeightDiff / pr.TrackLength * (pr.RopeMassPerMeter - pr.CounterRopeMassPerMeter) * -pr.TrackLength;
		Run(sim, 0.1);
		Expect(std::fabs(sim.GetGravityForce() - expect) < 100.0, Fmt("Hangabtrieb nur aus Seilgewicht-Differenz (%.0f kN)", sim.GetGravityForce() / 1000.0));
	}
}

// Türbedienung wie am Pult über mehrere Umläufe: AUSSTIEG -> alle aus -> EINSTIEG -> alle Wartenden ein -> TÜREN ZU
// -> START, in Halbautomatik und Hand (Baustelle 1: "von Hand durchspielen"); Automatik über den Fahrgastwechsel.
void TestDoorCyclesAllModes()
{
	std::printf("Test: Türbedienung über drei Umläufe in Halbautomatik, Hand und Automatik\n");
	for (Mode mode : {Mode::Halbautomatik, Mode::Hand})
	{
		const char* name = mode == Mode::Hand ? "Hand" : "Halbautomatik";
		FunicularSim sim;
		sim.SetMode(mode);
		Expect(sim.GetMode() == mode, std::string(name) + " eingestellt");
		for (int stop = 0; stop < 6; ++stop)
		{
			const int st0 = sim.StationOfTrain(0);
			const int st1 = sim.StationOfTrain(1);
			sim.OpenExitSide();
			Run(sim, 6.0);
			DoorSide side;
			Expect(sim.GetOpenSide(side) && side == FunicularSim::ExitSide(st0) && sim.GetTrain(1).Side == FunicularSim::ExitSide(st1),
				std::string(name) + Fmt(" Halt %.0f: Ausstiegsseiten offen", stop));
			Expect(RunUntil(sim, [&] { return sim.GetToAlight(0) == 0 && sim.GetToAlight(1) == 0; }, 120.0),
				std::string(name) + Fmt(" Halt %.0f: alle ausgestiegen", stop));
			const int want0 = std::min(sim.GetParams().MaxPassengers, sim.GetWaitingPassengers(st0));
			const int want1 = std::min(sim.GetParams().MaxPassengers, sim.GetWaitingPassengers(st1));
			const int ex0 = sim.GetExchangeCount(0);
			const int ex1 = sim.GetExchangeCount(1);
			sim.OpenEntrySide();
			Expect(RunUntil(sim, [&] { return sim.GetExchangeCount(0) > ex0 && sim.GetExchangeCount(1) > ex1; }, 240.0),
				std::string(name) + Fmt(" Halt %.0f: Einstieg beendet", stop));
			Expect(sim.GetOpenSide(side) && side == FunicularSim::EntrySide(st0), std::string(name) + Fmt(" Halt %.0f: Einstiegsseite offen", stop));
			Expect(static_cast<int>(sim.GetTrain(0).Passengers) == want0 && static_cast<int>(sim.GetTrain(1).Passengers) == want1,
				std::string(name) + Fmt(" Halt %.0f: Wartende eingestiegen (Zug 1 %.0f", stop, sim.GetTrain(0).Passengers)
					+ Fmt(" von %.0f, Zug 2 %.0f)", want0, sim.GetTrain(1).Passengers));
			sim.DoorsClose();
			Run(sim, 6.0);
			Expect(sim.AllDoorsLocked(), std::string(name) + Fmt(" Halt %.0f: TÜREN ZU verriegelt", stop));
			sim.PressStart();
			Expect(sim.GetState() == OpState::Anfahren, std::string(name) + Fmt(" Halt %.0f: START", stop));
			Run(sim, 5.0);
			Expect(RunUntil(sim, [&] { return InStillstand(sim) && sim.IsAtStation(); }, 900.0), std::string(name) + Fmt(" Halt %.0f: Ankunft", stop));
			Expect(sim.StationOfTrain(0) == st1 && sim.StationOfTrain(1) == st0, std::string(name) + Fmt(" Halt %.0f: Züge getauscht", stop));
			Expect(static_cast<int>(sim.GetTrain(0).Passengers) == want0, std::string(name) + Fmt(" Halt %.0f: Fahrgäste mitgenommen", stop));
		}
		Expect(!sim.GetFaults().AnyPending(), std::string(name) + ": keine Störungen nach drei Umläufen");
		Expect(sim.GetExchangeCount(0) == 6 && sim.GetExchangeCount(1) == 6, std::string(name) + ": je Halt ein Fahrgastwechsel");
	}
	{
		FunicularSim sim;
		sim.SetMode(Mode::Automatik);
		sim.PressStart();
		Expect(RunUntil(sim, [&] { return sim.GetExchangeCount(0) >= 6 && sim.GetExchangeCount(1) >= 6; }, 7200.0),
			"Automatik: sechs Fahrgastwechsel je Zug");
		Expect(!sim.GetFaults().AnyPending(), "Automatik: keine Störungen");
		Expect(sim.IsAutoRunning(), "Automatik läuft weiter");
	}
}

void TestDoorSides()
{
	std::printf("Test: Türseiten von Hand (AUSSTIEG/EINSTIEG), Seitenwechsel, Taste FAHRGASTWECHSEL\n");
	{
		// Halbautomatik: erst Einstieg (falsche Reihenfolge) - die Angekommenen bleiben drin, Wartende steigen zu
		FunicularSim sim;
		sim.SetPassengers(0, 30);
		const int waiting = sim.GetWaitingPassengers(0);
		sim.OpenEntrySide();
		Run(sim, 6.0);
		DoorSide side;
		Expect(sim.GetOpenSide(side) && side == DoorSide::Rechts, "Tal: Einstiegsseite = rechts");
		Expect(sim.GetStation(0).Side == DoorSide::Rechts && sim.GetStation(0).PlatformDoor == DoorState::Offen,
			"Tal: Sperren rechts offen");
		RunUntil(sim, [&] { return sim.GetExchangeCount(0) == 1; }, 120.0);
		Expect(sim.GetToAlight(0) == 30, "Einstieg offen: niemand steigt aus");
		Expect(sim.GetTrain(0).Passengers == std::min(sim.GetParams().MaxPassengers, 30 + waiting),
			Fmt("Wartende steigen zu (%.0f)", sim.GetTrain(0).Passengers));
		// Ausstieg: schließt erst rechts, öffnet dann links; nur die Angekommenen steigen aus
		sim.OpenExitSide();
		Run(sim, 1.0);
		Expect(sim.GetTrain(0).Door == DoorState::Schliesst, "Seitenwechsel: Einstiegsseite schließt zuerst");
		Expect(sim.IsSideChangePending(), "Seitenwechsel angemeldet (keine Abfahrtsdurchsage)");
		Run(sim, 10.0);
		Expect(sim.GetOpenSide(side) && side == DoorSide::Links, "danach Ausstiegsseite links offen");
		RunUntil(sim, [&] { return sim.GetToAlight(0) == 0; }, 120.0);
		Run(sim, 2.0);
		Expect(sim.GetTrain(0).Passengers == sim.GetBoarded(0), "die Eingestiegenen bleiben im Zug");
		sim.DoorsClose();
		Expect(!sim.IsSideChangePending(), "TÜREN ZU ist kein Seitenwechsel");
		Run(sim, 6.0);
		Expect(sim.AllDoorsLocked(), "TÜREN ZU");
	}
	{
		// FAHRGASTWECHSEL: ganzer Ablauf mit einer Taste, Türen bleiben offen, danach Start nach TÜREN ZU
		FunicularSim sim;
		const int waitingTal = sim.GetWaitingPassengers(0);
		sim.StartExchange();
		Expect(sim.IsExchangeRunning(), "Ablauf läuft");
		RunUntil(sim, [&] { return sim.GetAutoPhase() == AutoPhase::Bereit; }, 300.0);
		Expect(sim.GetAutoPhase() == AutoPhase::Bereit, "Fahrgastwechsel beendet");
		Expect(sim.GetToAlight(0) == 0 && sim.GetToAlight(1) == 0, "alle ausgestiegen");
		Expect(sim.GetTrain(0).Passengers == waitingTal, "Wartende im Tal eingestiegen");
		DoorSide side;
		Expect(sim.GetOpenSide(side) && side == DoorSide::Rechts && sim.GetTrain(0).Door == DoorState::Offen,
			"Einstiegsseite bleibt offen");
		sim.PressStart();
		Expect(InStillstand(sim), "Start mit offenen Türen gesperrt");
		sim.DoorsClose();
		Run(sim, 6.0);
		sim.PressStart();
		Expect(sim.GetState() == OpState::Anfahren, "nach TÜREN ZU startet die Fahrt");
	}
	{
		// Hand: Eingriff von Hand beendet den Ablauf; Automatik nimmt keine Türbefehle an; Revision kein Fahrgastbetrieb
		FunicularSim sim;
		sim.SetMode(Mode::Hand);
		sim.StartExchange();
		Run(sim, 4.0);
		sim.DoorsClose();
		Expect(!sim.IsExchangeRunning(), "TÜREN ZU bricht den Fahrgastwechsel ab");
		Run(sim, 6.0);
		Expect(sim.AllDoorsLocked(), "Türen zu");
		sim.SetMode(Mode::Automatik);
		sim.PressStart();
		Run(sim, 1.0);
		sim.OpenExitSide();
		Expect(sim.GetHint().find("Automatik") != std::string::npos, "Automatik: Türtasten gesperrt");
		sim.PressHalt();
		FunicularSim rev;
		rev.SetMode(Mode::Revision);
		rev.StartExchange();
		Expect(!rev.IsExchangeRunning(), "Revision: kein Fahrgastwechsel");
	}
	{
		// Berg: Ausstieg rechts, Einstieg links
		FunicularSim sim;
		DoorSide side;
		sim.OpenExitSide();
		Run(sim, 6.0);
		Expect(sim.GetOpenSide(side) && sim.GetTrain(1).Side == DoorSide::Rechts && sim.GetStation(1).Side == DoorSide::Rechts,
			"Berg: Ausstieg rechts");
		Expect(sim.GetTrain(0).Side == DoorSide::Links, "zugleich Tal: Ausstieg links");
	}
}

void TestScenarios()
{
	std::printf("Test: Übungen (Normalbetrieb, Störung im Tunnel, Fahrgastnotruf, Seilstörung)\n");
	auto Exchange = [](FunicularSim& sim)
	{
		sim.StartExchange();
		RunUntil(sim, [&] { return sim.GetAutoPhase() == AutoPhase::Bereit; }, 300.0);
		sim.DoorsClose();
		Run(sim, 6.0);
	};
	{
		FunicularSim sim;
		Expect(sim.StartScenario(ScenarioId::Normalbetrieb), "Normalbetrieb startet");
		Exchange(sim);
		Expect(sim.GetScenario().Done[0], "Aufgabe Fahrgastwechsel erledigt");
		sim.PressStart();
		RunUntil(sim, [&] { return InStillstand(sim) && sim.IsAtStation() && sim.GetTime() > 60.0; }, 900.0);
		Expect(sim.GetScenario().Done[2] && sim.GetScenario().Done[3], "Fahrt und Halt bewertet");
		sim.StartExchange();
		RunUntil(sim, [&] { return sim.GetScenario().Finished; }, 300.0);
		Expect(sim.GetScenario().Finished, "Normalbetrieb abgeschlossen");
		Expect(sim.GetScenario().Score >= 90, Fmt("Punkte %.0f", sim.GetScenario().Score));
	}
	{
		FunicularSim sim;
		Expect(sim.StartScenario(ScenarioId::StoerungTunnel), "Störung im Tunnel startet");
		sim.PressStart();
		RunUntil(sim, [&] { return sim.GetFaults().IsPending(FaultCode::NotHaltFahrzeug) && InStillstand(sim); }, 600.0);
		Expect(InStillstand(sim) && !sim.IsAtStation(), "Zug steht im Tunnel");
		sim.Announce(Announcement::Stoerung);
		sim.IntercomCall(IntercomPartner::Leitstand);
		RunUntil(sim, [&] { return sim.GetScenario().Done[2]; }, 60.0);
		Expect(sim.GetScenario().Done[1] && sim.GetScenario().Done[2], "Durchsage und Leitstand erledigt");
		sim.IntercomHangUp();
		Run(sim, 1.0);
		sim.Acknowledge();
		Run(sim, 1.0);
		Expect(sim.GetScenario().Done[3], "quittiert");
		sim.SetSwitch(CabSwitch::Langsamfahrt, 1);
		sim.PressStart();
		RunUntil(sim, [&] { return sim.GetScenario().Finished; }, 1500.0);
		Expect(sim.GetScenario().Finished, "Störung im Tunnel abgeschlossen");
		Expect(sim.GetScenario().Score == 100, Fmt("volle Punkte (%.0f)", sim.GetScenario().Score));
	}
	{
		FunicularSim sim;
		Expect(sim.StartScenario(ScenarioId::Fahrgastnotruf), "Fahrgastnotruf startet");
		sim.PressStart();
		RunUntil(sim, [&] { return sim.GetIntercomState() == IntercomState::Eingehend; }, 600.0);
		Run(sim, 3.0);
		sim.IntercomAnswer();
		Run(sim, 5.0);
		sim.IntercomHangUp();
		Run(sim, 1.0);
		sim.Acknowledge();
		RunUntil(sim, [&] { return sim.GetScenario().Finished; }, 900.0);
		Expect(sim.GetScenario().Finished && sim.GetScenario().Score == 100, Fmt("Notruf abgeschlossen (%.0f Punkte)", sim.GetScenario().Score));
	}
	{
		FunicularSim sim;
		Expect(sim.StartScenario(ScenarioId::Seilstoerung), "Seilstörung startet");
		sim.PressStart();
		RunUntil(sim, [&] { return sim.GetFaults().IsPending(FaultCode::Seillage) && InStillstand(sim); }, 900.0);
		sim.Announce(Announcement::Stoerung);
		sim.IntercomCall(IntercomPartner::Leitstand);
		RunUntil(sim, [&] { return sim.GetScenario().Done[2]; }, 60.0);
		sim.IntercomHangUp();
		Run(sim, 1.0);
		sim.Acknowledge();
		Run(sim, 1.0);
		sim.SetMode(Mode::Revision);
		sim.PressStart();
		RunUntil(sim, [&] { return sim.GetScenario().Finished; }, 3000.0);
		Expect(sim.GetScenario().Finished, Fmt("Seilstörung abgeschlossen (%.0f Punkte)", sim.GetScenario().Score));
		// ohne Störung starten geht nicht
		FunicularSim blocked;
		blocked.ToggleNotHalt();
		Expect(!blocked.StartScenario(ScenarioId::Normalbetrieb), "Übung startet nicht bei gedrücktem Not-Halt");
	}
}

void TestDemand()
{
	std::printf("Test: Fahrgastandrang nach Uhrzeit\n");
	FunicularSim sim;
	Expect(std::fabs(sim.GetTimeOfDay() - 8.0 * 3600.0) < 1.0, "Tag beginnt um 8:00");
	Run(sim, 2.0 * 3600.0);   // 10:00
	Expect(sim.GetDemand(0) > 0.8 && sim.GetDemand(1) < 0.2, Fmt("10 Uhr: Andrang Tal %.2f", sim.GetDemand(0)));
	Run(sim, 5.0 * 3600.0);   // 15:00
	Expect(sim.GetDemand(1) > 0.8 && sim.GetDemand(0) < 0.2, Fmt("15 Uhr: Andrang Berg %.2f", sim.GetDemand(1)));
}

void TestRopeSurge()
{
	std::printf("Test: Längsschwingung am elastischen Seil\n");
	FunicularSim sim;
	sim.PressStart();
	double maxSurge = 0.0;
	for (int i = 0; i < 400; ++i)
	{
		Run(sim, 0.1);
		maxSurge = std::max(maxSurge, std::fabs(sim.GetTrainSurge(0)));
	}
	Expect(maxSurge > 0.02 && maxSurge < 1.5, Fmt("Zug federt beim Anfahren nach (%.2f m)", maxSurge));
	RunUntil(sim, [&] { return InStillstand(sim) && sim.IsAtStation(); }, 900.0);
	Run(sim, 15.0);
	Expect(std::fabs(sim.GetTrainSurge(0)) < 0.02 && std::fabs(sim.GetTrainSurge(1)) < 0.02,
		Fmt("im Stillstand abgeklungen (%.3f m)", sim.GetTrainSurge(0)));
}

void TestInfoScreens()
{
	std::printf("Test: Fahrgastanzeige (Zustandsautomat)\n");
	FunicularSim sim;
	sim.SetPassengers(0, 0);
	sim.SetPassengers(1, 0);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Willkommen, "Zug im Tal ohne Fahrgäste: Willkommen");
	Expect(sim.GetTrainDestination(0) == 1 && sim.GetTrainDestination(1) == 0, "Fahrtziel Zug 1 Berg, Zug 2 Tal");
	Expect(std::fabs(sim.GetTrainAltitude(0) - 1740.0) < 1.0, Fmt("Höhe Tal %.0f m", sim.GetTrainAltitude(0)));
	DoExchange(sim);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Willkommen, "nach dem Einsteigen: Willkommen");
	sim.PressStart();
	Run(sim, 5.0);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Willkommen, "erste Sekunden der Fahrt: Willkommen");
	Run(sim, 30.0);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Fahrt, "danach: Fahrtanzeige");
	Expect(sim.GetTrainAltitude(0) > 1745.0 && sim.GetTrainAltitude(1) < 2835.0, "Höhen ändern sich gegenläufig");
	Expect(sim.GetTimeToArrival() > 60.0, Fmt("Restfahrzeit plausibel (%.0f s)", sim.GetTimeToArrival()));
	// Not-Halt auf der Strecke -> Betriebshalt, Quittieren und weiter
	sim.ToggleNotHalt();
	RunUntil(sim, [&] { return std::fabs(sim.GetVelocity()) < 0.01; }, 60.0);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Betriebshalt, "Not-Halt auf der Strecke: Betriebshalt");
	sim.ToggleNotHalt();
	Run(sim, 1.0);
	sim.Acknowledge();
	sim.PressStart();
	RunUntil(sim, [&] { return sim.GetDistanceToGo() < sim.GetParams().ArrivalAnnounceDistance - 5.0; }, 900.0);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Ankunft, "Einfahrt: Ankunft (nächster Halt)");
	RunUntil(sim, [&] { return InStillstand(sim); }, 300.0);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Aussteigen, "Halt am Berg mit Fahrgästen: Aussteigen");
	Expect(sim.GetTrainDestination(0) == 0, "nächstes Ziel Zug 1: Tal");
	DoExchange(sim);
	Expect(sim.GetInfoScreen(0) == InfoScreen::Willkommen, "nach dem Fahrgastwechsel am Berg: Willkommen");
	sim.SetMode(Mode::Revision);
	Expect(sim.GetInfoScreen(1) == InfoScreen::Sonderfahrt, "Revision: Sonderfahrt");
}

void TestPlantSwitches()
{
	std::printf("Test: Leitstand Talstation (Anlagenschalter)\n");
	FunicularSim sim;
	Expect(sim.GetSwitch(CabSwitch::Tunnellicht) == 1 && sim.GetSwitch(CabSwitch::Stationslicht) == 1, "Grundstellung: Licht ein");
	sim.ToggleSwitch(CabSwitch::Tunnellicht);
	Expect(sim.GetSwitch(CabSwitch::Tunnellicht) == 0, "Tunnelbeleuchtung aus");
	Expect(sim.StartPermitted(), "Tunnellicht sperrt den Start nicht");
	sim.ToggleSwitch(CabSwitch::Tunnellicht);
	Expect(sim.GetSwitch(CabSwitch::Tunnellicht) == 1, "Tunnelbeleuchtung wieder ein");
}

void TestCabDoors()
{
	std::printf("Test: Fahrertüren\n");
	FunicularSim sim;
	Expect(sim.AllCabDoorsClosed() && sim.StartPermitted(), "Grundstellung: Fahrertüren zu, startbereit");
	sim.ToggleCabDoor(0, 0);
	Run(sim, 2.0);
	Expect(sim.GetTrain(0).CabDoor[0] == DoorState::Offen, "Fahrertür öffnet");
	Expect(!sim.StartPermitted(), "offene Fahrertür sperrt den Start");
	sim.PressStart();
	Run(sim, 3.0);
	Expect(sim.GetState() == OpState::Stillstand, "kein Anfahren mit offener Fahrertür");
	sim.ToggleCabDoor(0, 0);
	Run(sim, 2.0);
	Expect(sim.GetTrain(0).CabDoor[0] == DoorState::Zu && sim.StartPermitted(), "Fahrertür zu, wieder startbereit");
	sim.PressStart();
	Run(sim, 10.0);
	sim.ToggleCabDoor(1, 1);
	Run(sim, 2.0);
	Expect(sim.GetTrain(1).CabDoor[1] == DoorState::Zu, "Fahrertür lässt sich während der Fahrt nicht öffnen");
	sim.ToggleCabDoor(5, 0);
	Expect(sim.AllCabDoorsClosed(), "ungültiger Zug wird ignoriert");
}
} // namespace

int main()
{
	TestFullTrips();
	TestLoadExtremes();
	TestDoorInterlock();
	TestNotHalt();
	TestControllerFault();
	TestControllerFaultNearStation();
	TestDriveTrip();
	TestRopeFault();
	TestEncoderDrift();
	TestDoorContactDuringTrip();
	TestHandMode();
	TestStationZone();
	TestRevision();
	TestAutomatic();
	TestModeLock();
	TestEnergyAndPanel();
	TestIntercomCall();
	TestPassengerEmergency();
	TestPassengerEmergencyDuringTrip();
	TestCabSwitches();
	TestBrakeTest();
	TestArrivalSequence();
	TestPassengerExchange();
	TestInfoScreens();
	TestPlantSwitches();
	TestCabDoors();
	TestDoorSides();
	TestDoorCyclesAllModes();
	TestSheaveAndEnergy();
	TestScenarios();
	TestDemand();
	TestRopeSurge();

	std::printf("\n%d Prüfungen, %d Fehler\n", Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
