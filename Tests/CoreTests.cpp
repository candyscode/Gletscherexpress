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
void CheckFullTrip(FunicularSim& sim, double expectedEnd, const char* label)
{
	sim.PressStart();
	Expect(sim.GetState() == OpState::Anfahren, std::string(label) + ": Anfahren nach Start");
	double vMax = 0.0;
	Run(sim, 2.0);
	const bool arrived = RunUntil(sim, [&] { return InStillstand(sim); }, 900.0, &vMax);
	Expect(arrived, std::string(label) + ": Fahrt endet im Stillstand");
	Expect(std::fabs(sim.GetPosition() - expectedEnd) <= sim.GetParams().StationTolerance,
		std::string(label) + Fmt(": Haltepunkt erreicht (s = %.2f m)", sim.GetPosition()));
	Expect(vMax <= sim.GetParams().VMax + 0.1, std::string(label) + Fmt(": v_max eingehalten (%.2f m/s)", vMax));
	Expect(vMax >= sim.GetParams().VMax - 0.3, std::string(label) + Fmt(": Höchstgeschwindigkeit erreicht (%.2f m/s)", vMax));
	Expect(sim.GetTripTime() > 330.0 && sim.GetTripTime() < 600.0,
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
	RunUntil(sim, [&] { return sim.GetVelocity() > 11.9; }, 120.0);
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
	CheckFullTrip(sim, sim.GetParams().TrackLength, "Weiterfahrt nach Not-Halt");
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
	std::printf("Test: Handbetrieb mit Fahrhebel\n");
	FunicularSim sim;
	sim.SetMode(Mode::Hand);
	sim.SetLever(0.5);
	sim.PressStart();
	Expect(InStillstand(sim), "Start nur mit Fahrhebel in Null");
	sim.SetLever(0.0);
	sim.PressStart();
	sim.SetLever(0.5);
	RunUntil(sim, [&] { return sim.GetTime() > 60.0; }, 60.0);
	Expect(std::fabs(sim.GetVelocity() - 6.0) < 0.2, Fmt("Hebel 50%% -> 6 m/s (%.2f)", sim.GetVelocity()));
	sim.SetLever(1.0);
	double vMax = 0.0;
	Expect(RunUntil(sim, [&] { return InStillstand(sim); }, 900.0, &vMax), "selbsttätige Zielbremsung");
	Expect(std::fabs(sim.GetPosition() - sim.GetParams().TrackLength) < 0.3, Fmt("Halt in Station Berg (s = %.2f)", sim.GetPosition()));
	Expect(vMax <= 12.1, Fmt("v_max %.2f", vMax));
	// Halt mit Hebel 0 auf der Strecke
	sim.SetLever(0.0);
	sim.PressStart();
	sim.SetLever(1.0);
	Run(sim, 40.0);
	sim.SetLever(0.0);
	Expect(RunUntil(sim, [&] { return InStillstand(sim); }, 120.0), "Hebel 0 -> Halt auf der Strecke");
	Expect(sim.GetPosition() > 100.0 && sim.GetPosition() < 3700.0, Fmt("Halt auf der Strecke (s = %.1f)", sim.GetPosition()));
}

void TestRevision()
{
	std::printf("Test: Revisionsfahrt\n");
	FunicularSim sim;
	sim.SetMode(Mode::Revision);
	sim.PressStart();
	sim.SetLever(1.0);
	double vMax = 0.0;
	RunUntil(sim, [] { return false; }, 120.0, &vMax);
	Expect(vMax <= 1.05, Fmt("Schleichgeschwindigkeit (%.2f m/s)", vMax));
	Expect(vMax >= 0.95, Fmt("Revisionsgeschwindigkeit erreicht (%.2f m/s)", vMax));
	sim.SetLever(0.0);
	RunUntil(sim, [&] { return InStillstand(sim); }, 30.0);
	sim.ToggleDirection();
	Expect(sim.GetDirection() == Direction::Tal, "Richtungswahl in Revision");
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
	TestRevision();
	TestAutomatic();
	TestModeLock();
	TestEnergyAndPanel();
	TestIntercomCall();
	TestPassengerEmergency();
	TestPassengerEmergencyDuringTrip();

	std::printf("\n%d Prüfungen, %d Fehler\n", Checks, Failures);
	return Failures == 0 ? 0 : 1;
}
