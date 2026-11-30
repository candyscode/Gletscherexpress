#include "FunicularSim.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace gex
{
namespace
{
constexpr double StandstillSpeed = 0.01; // m/s

double ClampValue(double value, double low, double high)
{
	return std::max(low, std::min(high, value));
}

double SignOf(double value)
{
	return value > 0.0 ? 1.0 : (value < 0.0 ? -1.0 : 0.0);
}

Direction Opposite(Direction dir)
{
	return dir == Direction::Berg ? Direction::Tal : Direction::Berg;
}

void MoveDoor(DoorState& state, double& progress, double h, double moveTime)
{
	if (state == DoorState::Oeffnet)
	{
		progress += h / moveTime;
		if (progress >= 1.0)
		{
			progress = 1.0;
			state = DoorState::Offen;
		}
	}
	else if (state == DoorState::Schliesst)
	{
		progress -= h / moveTime;
		if (progress <= 0.0)
		{
			progress = 0.0;
			state = DoorState::Zu;
		}
	}
}

void CommandOpen(DoorState& state)
{
	if (state == DoorState::Zu || state == DoorState::Schliesst)
	{
		state = DoorState::Oeffnet;
	}
}

void CommandClose(DoorState& state)
{
	if (state == DoorState::Offen || state == DoorState::Oeffnet)
	{
		state = DoorState::Schliesst;
	}
}

void UpdateBrake(Brake& brake, double h, double applyTime, double releaseTime)
{
	if (brake.Commanded)
	{
		brake.Applied = std::min(1.0, brake.Applied + h / applyTime);
	}
	else
	{
		brake.Applied = std::max(0.0, brake.Applied - h / releaseTime);
	}
}
} // namespace

FunicularSim::FunicularSim(const Params& params)
	: P(params)
{
	Reset();
}

void FunicularSim::Reset()
{
	Faults.Clear();
	Time = 0.0;
	Accumulator = 0.0;
	S = 0.0;
	V = 0.0;
	A = 0.0;
	VSet = 0.0;
	VSetAbs = 0.0;
	Integrator = 0.0;
	DriveForce = 0.0;
	EncoderDrift = 0.0;
	SheaveS = 0.0;
	SheaveV = 0.0;
	Slipping = false;
	SlipDir = 0.0;
	DriveEnergyIn = 0.0;
	DriveEnergyOut = 0.0;
	DrivePower = 0.0;
	StandstillTimer = 0.0;
	PhaseTimer = 0.0;
	TripTime = 0.0;
	MaxTripSpeed = 0.0;
	LastSampleS = 0.0;
	HintTime = -1.0;
	Hint.clear();

	CurrentMode = Mode::Halbautomatik;
	Dir = Direction::Berg;
	State = OpState::Stillstand;
	Phase = AutoPhase::Aus;
	AutoRunning = false;
	DriveOn = false;
	DriveTripped = false;
	SafetyTripped = false;
	TrackBrakeTripped = false;
	NotHaltPressed = false;
	Intercom = IntercomState::Ruhe;
	IntercomWith = IntercomPartner::Keiner;
	IntercomTimer = 0.0;
	EmergencyActive = false;
	Switches.fill(1); // alles ein, Scheinwerfer Abblendlicht, Heizung Automatik, Türen frei, Antrieb ein
	Switches[static_cast<int>(CabSwitch::Langsamfahrt)] = 0;   // Langsamfahrschalter auf N
	BrakeTestTimer = 0.0;
	BrakeTestApplyTime = -1.0;
	ArrivalAnnounced = false;
	RandomState = 12345u;
	NextLoad = {{RandomLoad(0), RandomLoad(1)}};
	Exchanged = {{false, false}};
	ExchangeCount = {{0, 0}};
	Boarded = {{0, 0}};
	PendingSide = -1;
	SeqActive = false;
	ExchangeStep = Exchange::Keiner;
	Scen = ScenarioStatus{};
	ScenInjected = false;
	ScenCleared = false;
	ScenTripStarted = false;
	LastStopError = 0.0;

	ServiceBrake = Brake{true, 1.0};
	SafetyBrake = Brake{};
	for (TrainState& train : Trains)
	{
		train = TrainState{};
	}
	Trains[0].Passengers = 60;
	Trains[1].Passengers = 20;
	ToAlight = {{60, 20}};   // Züge stehen zu Beginn in den Stationen, ihre Fahrgäste steigen dort aus
	for (StationState& station : Stations)
	{
		station = StationState{};
	}
	TrainingFaults.fill(false);
	TripSamples.clear();
	GravityForce = ComputeGravityForce();

	Info("Steuerung eingeschaltet");
}

// ---------------------------------------------------------------------------
// Abfragen
// ---------------------------------------------------------------------------

double FunicularSim::TrainMass(int train) const
{
	return P.TrainEmptyMass + Trains[train].Passengers * P.PassengerMass;
}

double FunicularSim::RopeSystemMass() const
{
	const double ropeMass = (P.RopeMassPerMeter + P.CounterRopeMassPerMeter) * P.TrackLength;
	return TrainMass(0) + TrainMass(1) + ropeMass;
}

double FunicularSim::TotalMass() const
{
	return RopeSystemMass() + P.DriveInertiaMass;
}

void FunicularSim::UpdateSheaveTensions()
{
	// Seilzug am Auflauf zur Treibscheibe (Berg) je Zugseite: Gegenseil von unten (Spanngewicht + Gewicht des
	// Gegenseils bis zur Seilgrube), Hangabtrieb und Trägheit des Zugs, Gewicht des Zugseils bis zur Treibscheibe.
	// Übertragbare Umfangskraft nach Euler-Eytelwein: (e^(mu*alpha) - 1) * kleinere Seilkraft.
	const double sinA = P.HeightDiff / P.TrackLength;
	const double g = P.Gravity;
	for (int t = 0; t < 2; ++t)
	{
		const double x = GetTrainPosition(t);
		const double aUp = t == 0 ? A : -A;
		RopeTension[t] = P.TensionForce + g * sinA * (P.CounterRopeMassPerMeter * x + TrainMass(t) +
			P.RopeMassPerMeter * (P.TrackLength + 30.0 - x)) + TrainMass(t) * aUp;
	}
	const double mu = TrainingFaults[static_cast<int>(TrainingFault::Rillenfutter)] ? P.SheaveFrictionFault : P.SheaveFriction;
	SheaveCapacity = (std::exp(mu * P.SheaveWrap) - 1.0) * std::max(0.0, std::min(RopeTension[0], RopeTension[1]));
}

double FunicularSim::ComputeGravityForce() const
{
	// Positive Kraft treibt Zug 1 bergwärts.
	const double sinA = P.HeightDiff / P.TrackLength;
	// Seilgewicht: Zugseil hängt auf der Seite des tieferen Zugs länger, das (leichtere) Gegenseil umgekehrt
	const double rope = (P.RopeMassPerMeter - P.CounterRopeMassPerMeter) * (2.0 * S - P.TrackLength);
	return P.Gravity * sinA * (TrainMass(1) - TrainMass(0) + rope);
}

double FunicularSim::ResistanceMagnitude(double v) const
{
	const double sinA = P.HeightDiff / P.TrackLength;
	const double cosA = std::sqrt(1.0 - sinA * sinA);
	const double rolling = P.RollingResistance * (TrainMass(0) + TrainMass(1)) * P.Gravity * cosA;
	const double aero = 2.0 * P.AeroCoeff * v * v;
	return rolling + aero;
}

double FunicularSim::DistanceToGo(double s, Direction dir) const
{
	return dir == Direction::Berg ? P.TrackLength - s : s;
}

double FunicularSim::GetDistanceToGo() const
{
	return DistanceToGo(S, Dir);
}

double FunicularSim::GetModeMaxSpeed() const
{
	double v = CurrentMode == Mode::Revision ? P.VRevision : P.VService;
	const int slow = GetSwitch(CabSwitch::Langsamfahrt);
	if (slow == 1)
	{
		v = std::min(v, P.VSlowL1);
	}
	else if (slow == 2)
	{
		v = std::min(v, P.VSlowL2);
	}
	return v;
}

double FunicularSim::GetPlanSpeedAt(double s, Direction dir) const
{
	const double d = DistanceToGo(s, dir);
	const double vMode = GetModeMaxSpeed();
	if (d <= 0.0)
	{
		return 0.0;
	}
	if (d <= P.CreepZone)
	{
		const double fine = std::sqrt(2.0 * P.DecelFine * d);
		return std::min(vMode, std::min(P.VCreep, fine));
	}
	// Bahnsteigbereich: langsam am Bahnsteig entlang (Ausfahrt: erst nach StationZone beschleunigen, Einfahrt:
	// vorher auf VStation abbremsen), damit der pendelnde Wagen nicht an die Bahnsteigkante schlägt
	const double fromStart = P.TrackLength - d;
	if (d <= P.StationZone || fromStart < P.StationZone)
	{
		const double inZone = d <= P.StationZone
			? std::min(P.VStation, std::sqrt(P.VCreep * P.VCreep + 2.0 * P.Decel * (d - P.CreepZone)))
			: P.VStation;
		return std::min(vMode, inZone);
	}
	const double curve = std::sqrt(P.VStation * P.VStation + 2.0 * P.Decel * (d - P.StationZone));
	return std::min(vMode, curve);
}

double FunicularSim::GetSupervisionSpeedAt(double s, Direction dir) const
{
	const double d = std::max(0.0, DistanceToGo(s, dir));
	// Grenze folgt einer Herabsetzung (Langsamfahrschalter) nur mit der Überwachungsverzögerung (SupervisedModeMax)
	const double limit = std::max(GetModeMaxSpeed(), SupervisedModeMax) + P.SupervisionMargin;
	const double curve = std::sqrt(P.SupervisionVCreep * P.SupervisionVCreep + 2.0 * P.SupervisionDecel * d);
	// Bahnsteigbereich: Schleichfahrt wird mitüberwacht (Ein- und Ausfahrt)
	const double vSt = P.VStation + P.SupervisionMargin;
	const double fromStart = P.TrackLength - d;
	const double station = d <= P.StationZone || fromStart < P.StationZone
		? vSt : std::sqrt(vSt * vSt + 2.0 * P.SupervisionDecel * (d - P.StationZone));
	return std::min(std::min(limit, curve), station);
}

bool FunicularSim::IsAtStation() const
{
	return S <= P.StationTolerance || S >= P.TrackLength - P.StationTolerance;
}

bool FunicularSim::IsDoorLocked(int train) const
{
	if (train == 1 && TrainingFaults[static_cast<int>(TrainingFault::TuerkontaktZug2)])
	{
		return false;
	}
	return Trains[train].Door == DoorState::Zu;
}

bool FunicularSim::AllDoorsLocked() const
{
	return IsDoorLocked(0) && IsDoorLocked(1) && Stations[0].PlatformDoor == DoorState::Zu &&
		   Stations[1].PlatformDoor == DoorState::Zu;
}

bool FunicularSim::IsMovingState() const
{
	return State == OpState::Anfahren || State == OpState::Fahrt || State == OpState::Verzoegerung ||
		   State == OpState::Einfahrt || State == OpState::Anhalten;
}

std::vector<Permission> FunicularSim::GetPermissions() const
{
	std::vector<Permission> list;
	list.push_back({"Not-Halt entriegelt", !NotHaltPressed});
	list.push_back({"Keine Störung anstehend", !Faults.AnyPending()});
	list.push_back({"Türen Zug 1 verriegelt", IsDoorLocked(0)});
	list.push_back({"Türen Zug 2 verriegelt", IsDoorLocked(1)});
	list.push_back({"Bahnsteigtüren Tal zu", Stations[0].PlatformDoor == DoorState::Zu});
	list.push_back({"Bahnsteigtüren Berg zu", Stations[1].PlatformDoor == DoorState::Zu});
	list.push_back({"Sicherheitsbremse bereit", !SafetyTripped});
	list.push_back({"Schienenbremsen gespannt", !TrackBrakeTripped});
	list.push_back({"Antrieb bereit", !DriveTripped && !TrainingFaults[static_cast<int>(TrainingFault::Umrichter)]});
	list.push_back({"Seillage in Ordnung", !TrainingFaults[static_cast<int>(TrainingFault::Seillage)]});
	list.push_back({"Positionsmessung plausibel", std::fabs(GetEncoder(0) - GetEncoder(1)) <= P.EncoderMaxDeviation});
	list.push_back({"Antrieb eingeschaltet", GetSwitch(CabSwitch::Antrieb) == 1});
	list.push_back({"Fahrertüren zu", AllCabDoorsClosed()});
	list.push_back({"Keine Bremsprobe", BrakeTestTimer <= 0.0});
	return list;
}

bool FunicularSim::StartPermitted() const
{
	for (const Permission& permission : GetPermissions())
	{
		if (!permission.Ok)
		{
			return false;
		}
	}
	return true;
}

// ---------------------------------------------------------------------------
// Bedienung
// ---------------------------------------------------------------------------

void FunicularSim::SetHint(const std::string& text)
{
	Hint = text;
	HintTime = Time;
}

void FunicularSim::Info(const std::string& text)
{
	Faults.AddLog(Time, 0, "INFO", text);
}

void FunicularSim::SetMode(Mode mode)
{
	if (mode == CurrentMode)
	{
		return;
	}
	if (State != OpState::Stillstand)
	{
		SetHint("Betriebsart nur im Stillstand wählbar");
		return;
	}
	CurrentMode = mode;
	AutoRunning = false;
	SeqActive = false;
	Phase = AutoPhase::Aus;
	Info(std::string("Betriebsart ") + ToText(mode));
}

void FunicularSim::Emit(SimEvent e)
{
	Events.push_back(e);
	if (Scen.Running)
	{
		OnScenarioEvent(e);
	}
}

void FunicularSim::PressStart()
{
	if (State != OpState::Stillstand)
	{
		SetHint("Start nur aus dem Stillstand");
		return;
	}
	if (CurrentMode == Mode::Automatik)
	{
		if (!AutoRunning)
		{
			AutoRunning = true;
			Info("Automatikbetrieb gestartet");
		}
		if (!AllDoorsLocked())
		{
			CloseAllDoors();
			Phase = AutoPhase::TuerenSchliessen;
		}
		else
		{
			Phase = AutoPhase::Abfahrtssignal;
			PhaseTimer = P.DepartureWarnTime;
			Info("Abfahrtssignal");
			Emit(SimEvent::Abfahrtssignal);
		}
		return;
	}
	if (!StartPermitted())
	{
		for (const Permission& permission : GetPermissions())
		{
			if (!permission.Ok)
			{
				SetHint(std::string("Start gesperrt: ") + permission.Name + " fehlt");
				break;
			}
		}
		return;
	}
	BeginTrip();
}

void FunicularSim::PressHalt()
{
	if (CurrentMode == Mode::Automatik && AutoRunning)
	{
		AutoRunning = false;
		Phase = AutoPhase::Aus;
		Info("Automatikbetrieb angehalten");
	}
	if (IsMovingState() && State != OpState::Anhalten)
	{
		Info("Betriebshalt durch Bediener");
		BeginStop();
	}
}

void FunicularSim::ToggleNotHalt()
{
	NotHaltPressed = !NotHaltPressed;
	if (NotHaltPressed)
	{
		Emit(SimEvent::NotHalt);
	}
	if (!NotHaltPressed)
	{
		Info("Not-Halt entriegelt");
	}
}

void FunicularSim::Acknowledge()
{
	if (std::fabs(V) < StandstillSpeed && std::fabs(SheaveV) < StandstillSpeed && std::fabs(SheaveS - S) > 0.001)
	{
		// Geberabgleich: Treibscheibengeber auf die Streckenposition setzen (nach Seilschlupf)
		char buffer[96];
		std::snprintf(buffer, sizeof(buffer), "Geberabgleich Treibscheibe: %.1f m korrigiert", S - SheaveS);
		Info(buffer);
		SheaveS = S;
	}
	UpdateSupervision(0.0); // aktuellen Ursachenstand übernehmen, bevor quittiert wird
	Faults.AcknowledgeAll(Time);
	if (std::fabs(V) >= StandstillSpeed)
	{
		SetHint("Bremsen lassen sich erst im Stillstand rücksetzen");
		return;
	}
	if (SafetyTripped && !Faults.AnyPendingAtLeast(Reaction::Sicherheitsbremse))
	{
		SafetyTripped = false;
		SafetyBrake.Commanded = false;
		Info("Sicherheitsbremse rückgesetzt");
	}
	if (TrackBrakeTripped && !Faults.AnyPendingAtLeast(Reaction::Schienenbremse))
	{
		TrackBrakeTripped = false;
		for (TrainState& train : Trains)
		{
			train.TrackBrake.Commanded = false;
		}
		Info("Schienenzangenbremsen gespannt");
	}
	if (DriveTripped && !Faults.IsPending(FaultCode::Umrichter))
	{
		DriveTripped = false;
		Info("Antrieb rückgesetzt");
	}
}

bool FunicularSim::DoorCommandAllowed()
{
	if (CurrentMode == Mode::Automatik && AutoRunning)
	{
		SetHint("Türen werden von der Automatik gesteuert (HALT beendet die Automatik)");
		return false;
	}
	if (SeqActive)
	{
		SeqActive = false;      // Eingriff von Hand beendet den Ablauf FAHRGASTWECHSEL
		Phase = AutoPhase::Aus;
		Info("Fahrgastwechsel von Hand übernommen");
	}
	return true;
}

void FunicularSim::DoorsOpen()
{
	if (!DoorCommandAllowed())
	{
		return;
	}
	bool anyToAlight = false;
	for (int t = 0; t < 2; ++t)
	{
		anyToAlight = anyToAlight || (StationOfTrain(t) >= 0 && ToAlight[t] > 0);
	}
	OpenSide(anyToAlight);
}

void FunicularSim::OpenExitSide()
{
	if (DoorCommandAllowed())
	{
		OpenSide(true);
	}
}

void FunicularSim::OpenEntrySide()
{
	if (DoorCommandAllowed())
	{
		OpenSide(false);
	}
}

void FunicularSim::StartExchange()
{
	if (CurrentMode == Mode::Automatik)
	{
		SetHint("In der Automatik läuft der Fahrgastwechsel bei jedem Halt selbst");
		return;
	}
	if (CurrentMode == Mode::Revision)
	{
		SetHint("Revision: kein Fahrgastbetrieb");
		return;
	}
	if (!CanOpenDoors())
	{
		return;
	}
	SeqActive = true;
	Phase = AutoPhase::Ankunft;
	PhaseTimer = 0.0;
	Info("Fahrgastwechsel gestartet");
}

bool FunicularSim::GetOpenSide(DoorSide& side) const
{
	for (const TrainState& train : Trains)
	{
		if (train.Door != DoorState::Zu)
		{
			side = train.Side;
			return true;
		}
	}
	return false;
}

int FunicularSim::GetWaitingPassengers(int station) const
{
	const int st = station == 0 ? 0 : 1;
	for (int t = 0; t < 2; ++t)
	{
		if (StationOfTrain(t) == st && !Exchanged[t])
		{
			return std::max(0, NextLoad[st] - Boarded[t]);   // Einstieg läuft: die schon Eingestiegenen warten nicht mehr
		}
	}
	return NextLoad[st];
}

bool FunicularSim::CanOpenDoors()
{
	if (State != OpState::Stillstand || std::fabs(V) >= StandstillSpeed)
	{
		SetHint("Türen öffnen nur im Stillstand");
		return false;
	}
	if (!IsAtStation())
	{
		SetHint("Türen öffnen nur in der Station");
		return false;
	}
	if (GetSwitch(CabSwitch::Tuerfreigabe) == 0)
	{
		SetHint("Türfreigabe gesperrt (Schlüsselschalter TÜRFREIGABE)");
		return false;
	}
	return true;
}

void FunicularSim::OpenSide(bool exitSide)
{
	if (!CanOpenDoors())
	{
		return;
	}
	const Exchange want = exitSide ? Exchange::Aussteigen : Exchange::Einsteigen;
	bool anyNotClosed = false;
	for (const TrainState& train : Trains)
	{
		anyNotClosed = anyNotClosed || train.Door != DoorState::Zu;
	}
	for (const StationState& station : Stations)
	{
		anyNotClosed = anyNotClosed || station.PlatformDoor != DoorState::Zu;
	}
	if (anyNotClosed && ExchangeStep == want && PendingSide < 0 &&
		(Trains[0].Door == DoorState::Offen || Trains[0].Door == DoorState::Oeffnet))
	{
		return;                                     // diese Seite ist schon offen
	}
	if (anyNotClosed)
	{
		// Seitenwechsel: erst alles schließen, dann die gewünschte Seite öffnen (getrennte Fahrgastströme)
		CloseAllDoors();
		PendingSide = exitSide ? 0 : 1;
		Info(exitSide ? "Seitenwechsel: Einstiegsseite schließt, dann öffnet die Ausstiegsseite"
					  : "Seitenwechsel: Ausstiegsseite schließt, dann öffnet die Einstiegsseite");
		return;
	}
	OpenSideNow(exitSide);
}

void FunicularSim::OpenSideNow(bool exitSide)
{
	PendingSide = -1;
	ExchangeStep = exitSide ? Exchange::Aussteigen : Exchange::Einsteigen;
	for (int t = 0; t < 2; ++t)
	{
		const int station = std::max(0, StationOfTrain(t));
		Trains[t].Side = exitSide ? ExitSide(station) : EntrySide(station);
		CommandOpen(Trains[t].Door);
	}
	for (int st = 0; st < 2; ++st)
	{
		Stations[st].Side = exitSide ? ExitSide(st) : EntrySide(st);
		CommandOpen(Stations[st].PlatformDoor);
	}
	char buffer[120];
	std::snprintf(buffer, sizeof(buffer), "Türen %s öffnen (Tal %s, Berg %s)", exitSide ? "Ausstiegsseite" : "Einstiegsseite",
		ToText(exitSide ? ExitSide(0) : EntrySide(0)), ToText(exitSide ? ExitSide(1) : EntrySide(1)));
	Info(buffer);
	Emit(SimEvent::TuerenOeffnen);
}

void FunicularSim::DoorsClose()
{
	if (CurrentMode == Mode::Automatik && AutoRunning)
	{
		SetHint("Türen werden von der Automatik gesteuert (HALT beendet die Automatik)");
		return;
	}
	if (SeqActive)
	{
		SeqActive = false;
		Info("Fahrgastwechsel abgebrochen");
	}
	if (Phase == AutoPhase::Bereit)
	{
		Phase = AutoPhase::Aus;
	}
	CloseAllDoors();
}

void FunicularSim::CloseAllDoors()
{
	PendingSide = -1;
	bool any = false;
	for (TrainState& train : Trains)
	{
		any = any || train.Door == DoorState::Offen || train.Door == DoorState::Oeffnet;
		CommandClose(train.Door);
	}
	for (StationState& station : Stations)
	{
		any = any || station.PlatformDoor == DoorState::Offen || station.PlatformDoor == DoorState::Oeffnet;
		CommandClose(station.PlatformDoor);
	}
	if (any)
	{
		Info("Türen schließen");
		Emit(SimEvent::TuerenSchliessen);
	}
}

void FunicularSim::ToggleDirection()
{
	if (CurrentMode != Mode::Hand && CurrentMode != Mode::Revision)
	{
		SetHint("Fahrtrichtung nur in Hand/Revision wählbar");
		return;
	}
	if (State != OpState::Stillstand)
	{
		SetHint("Fahrtrichtung nur im Stillstand wählbar");
		return;
	}
	Dir = Opposite(Dir);
	Info(std::string("Fahrtrichtung ") + ToText(Dir));
}

void FunicularSim::SetPassengers(int train, int count)
{
	if (train < 0 || train > 1)
	{
		return;
	}
	if (State != OpState::Stillstand)
	{
		SetHint("Beladung nur im Stillstand änderbar");
		return;
	}
	Trains[train].Passengers = std::max(0, std::min(P.MaxPassengers, count));
	ToAlight[train] = Trains[train].Passengers;
}

void FunicularSim::SetTrainingFault(TrainingFault fault, bool active)
{
	const int index = static_cast<int>(fault);
	if (TrainingFaults[index] == active)
	{
		return;
	}
	TrainingFaults[index] = active;
	if (fault == TrainingFault::Geberdrift && !active)
	{
		EncoderDrift = 0.0;
	}
	if (fault == TrainingFault::Fahrgastnotruf)
	{
		if (active)
		{
			RandomState = RandomState * 1664525u + 1013904223u;
			EmergencyTrain = static_cast<int>((RandomState >> 8) % 2u);
			RandomState = RandomState * 1664525u + 1013904223u;
			EmergencyCompartment = 1 + static_cast<int>((RandomState >> 8) % static_cast<unsigned>(std::max(1, P.Compartments)));
			EmergencyActive = true;
		}
		else
		{
			EmergencyActive = false;
			if (IntercomWith == IntercomPartner::Fahrgast && Intercom != IntercomState::Ruhe)
			{
				Intercom = IntercomState::Ruhe;
				IntercomWith = IntercomPartner::Keiner;
				Emit(SimEvent::SprechEnde);
			}
		}
	}
	Info(std::string(active ? "Übungsfehler eingespielt: " : "Übungsfehler behoben: ") + ToText(fault));
}

void FunicularSim::Announce(Announcement kind)
{
	if (GetSwitch(CabSwitch::Lautsprecher) == 0)
	{
		SetHint("Durchsage nicht möglich: Lautsprecher Fahrgastraum aus");
		return;
	}
	Info(ToText(kind));
	Emit(kind == Announcement::Tueren ? SimEvent::DurchsageTueren : SimEvent::DurchsageStoerung);
}

void FunicularSim::IntercomCall(IntercomPartner target)
{
	if (target != IntercomPartner::Leitstand && target != IntercomPartner::Talstation)
	{
		SetHint("Gegensprechen: nur Leitstand oder Talstation rufbar");
		return;
	}
	if (Intercom != IntercomState::Ruhe)
	{
		SetHint(Intercom == IntercomState::Eingehend ? "Gegensprechen: erst den ankommenden Ruf annehmen"
			: "Gegensprechen: Sprechstelle belegt");
		return;
	}
	Intercom = IntercomState::Rufen;
	IntercomWith = target;
	IntercomTimer = P.IntercomRingTime;
	Info(std::string("Gegensprechen: Ruf an ") + ToText(target));
	Emit(SimEvent::SprechRuf);
}

void FunicularSim::IntercomAnswer()
{
	if (Intercom != IntercomState::Eingehend)
	{
		SetHint("Gegensprechen: kein ankommender Ruf");
		return;
	}
	Intercom = IntercomState::Verbunden;
	Info("Gegensprechen: Fahrgastnotruf Zug " + std::to_string(EmergencyTrain + 1) + ", Abteil " +
		std::to_string(EmergencyCompartment) + " angenommen");
	Emit(SimEvent::SprechVerbunden);
}

void FunicularSim::IntercomHangUp()
{
	switch (Intercom)
	{
	case IntercomState::Ruhe:
		return;
	case IntercomState::Eingehend:
		SetHint("Fahrgastnotruf kann nicht abgewiesen werden – bitte annehmen");
		return;
	case IntercomState::Rufen:
	case IntercomState::Verbunden:
		break;
	}
	if (Intercom == IntercomState::Verbunden && IntercomWith == IntercomPartner::Fahrgast)
	{
		EmergencyActive = false;
		TrainingFaults[static_cast<int>(TrainingFault::Fahrgastnotruf)] = false;
		Info("Fahrgastnotruf bearbeitet");
	}
	Info(std::string("Gegensprechen beendet (") + ToText(IntercomWith) + ")");
	Intercom = IntercomState::Ruhe;
	IntercomWith = IntercomPartner::Keiner;
	Emit(SimEvent::SprechEnde);
}

void FunicularSim::UpdateIntercom(double h)
{
	switch (Intercom)
	{
	case IntercomState::Ruhe:
		if (EmergencyActive)
		{
			Intercom = IntercomState::Eingehend;
			IntercomWith = IntercomPartner::Fahrgast;
			Info("Fahrgastnotruf Zug " + std::to_string(EmergencyTrain + 1) + ", Abteil " + std::to_string(EmergencyCompartment));
			Emit(SimEvent::SprechNotruf);
		}
		break;
	case IntercomState::Rufen:
		IntercomTimer -= h;
		if (IntercomTimer <= 0.0)
		{
			Intercom = IntercomState::Verbunden;
			Info(std::string("Gegensprechen verbunden: ") + ToText(IntercomWith));
			Emit(SimEvent::SprechVerbunden);
		}
		break;
	case IntercomState::Eingehend:
	case IntercomState::Verbunden:
		break;
	}
}

std::vector<SimEvent> FunicularSim::PopEvents()
{
	std::vector<SimEvent> out;
	out.swap(Events);
	return out;
}

double FunicularSim::GetChargingRailVoltage() const
{
	return (State == OpState::Stillstand && IsAtStation() && GetSwitch(CabSwitch::Ladeschiene) == 1) ? P.ChargingRailVoltage : 0.0;
}

bool FunicularSim::IsBatteryCharging(int train) const
{
	(void)train;
	return GetChargingRailVoltage() > 0.0 || std::fabs(V) > 2.0;
}

double FunicularSim::GetBatteryVoltage(int train, int system) const
{
	const double soc = Trains[train].BatterySoc[system];
	const double rest = 23.6 + 3.4 * soc;  // Ruhespannung Blei-Gel 24 V (vereinfacht)
	return rest + (IsBatteryCharging(train) ? 1.2 : 0.0);
}

void FunicularSim::UpdateEnergy(double h)
{
	const double rail = GetChargingRailVoltage() > 0.0 ? P.ChargingRailW : 0.0;
	const double generator = std::fabs(V) > 2.0 ? P.GeneratorWPerMs * std::fabs(V) : 0.0;
	for (TrainState& train : Trains)
	{
		for (int s = 0; s < 4; ++s)
		{
			const double load = GetBatteryLoadW() * (0.9 + 0.05 * s);
			const double net = rail + generator - load;
			double& soc = train.BatterySoc[s];
			soc = ClampValue(soc + net * h / (P.BatteryCapacityWh * 3600.0), 0.0, 1.0);
		}
	}
}

double FunicularSim::GetBatteryLoadW() const
{
	return P.BatteryBaseW + P.LightPassengerW * GetSwitch(CabSwitch::LichtFahrgast) + P.LightCabW * GetSwitch(CabSwitch::LichtKabine) +
		   P.HeadlightW * GetSwitch(CabSwitch::Scheinwerfer) + P.HeatingW * GetSwitch(CabSwitch::Heizung) +
		   P.SpeakerW * GetSwitch(CabSwitch::Lautsprecher);
}

void FunicularSim::ToggleCabDoor(int train, int end)
{
	if (train < 0 || train > 1 || end < 0 || end > 1)
	{
		return;
	}
	if (State != OpState::Stillstand || std::fabs(V) >= StandstillSpeed)
	{
		SetHint("Fahrertür nur im Stillstand öffnen");
		return;
	}
	DoorState& door = Trains[train].CabDoor[end];
	const bool opening = door == DoorState::Zu || door == DoorState::Schliesst;
	if (opening)
	{
		CommandOpen(door);
	}
	else
	{
		CommandClose(door);
	}
	Info(std::string("Fahrertür Zug ") + std::to_string(train + 1) + (end == 0 ? " bergseitig " : " talseitig ") +
		(opening ? "geöffnet" : "geschlossen"));
}

bool FunicularSim::AllCabDoorsClosed() const
{
	for (const TrainState& train : Trains)
	{
		for (const DoorState d : train.CabDoor)
		{
			if (d != DoorState::Zu)
			{
				return false;
			}
		}
	}
	return true;
}

void FunicularSim::SetSwitch(CabSwitch which, int position)
{
	const int index = static_cast<int>(which);
	position = std::clamp(position, 0, SwitchPositions(which) - 1);
	if (Switches[index] == position)
	{
		return;
	}
	if (which == CabSwitch::Antrieb && position == 0 && (IsMovingState() || std::fabs(V) >= StandstillSpeed))
	{
		SetHint("Antrieb nur im Stillstand ausschalten");
		return;
	}
	Switches[index] = position;
	Info(std::string(ToText(which)) + ": " + SwitchPositionText(which, position));
	Emit(SimEvent::Schalter);
}

void FunicularSim::ToggleSwitch(CabSwitch which)
{
	SetSwitch(which, (GetSwitch(which) + 1) % SwitchPositions(which));
}

void FunicularSim::StartBrakeTest()
{
	if (State != OpState::Stillstand || std::fabs(V) >= StandstillSpeed)
	{
		SetHint("Bremsprobe nur im Stillstand");
		return;
	}
	if (SafetyTripped || BrakeTestTimer > 0.0)
	{
		SetHint(SafetyTripped ? "Bremsprobe nicht möglich: Sicherheitsbremse ausgelöst" : "Bremsprobe läuft bereits");
		return;
	}
	BrakeTestTimer = P.BrakeTestTime;
	BrakeTestApplyTime = -1.0;
	SafetyBrake.Commanded = true;
	Info("Bremsprobe Sicherheitsbremse gestartet");
	Emit(SimEvent::Bremsprobe);
}

void FunicularSim::UpdateBrakeTest(double h)
{
	if (BrakeTestTimer <= 0.0)
	{
		return;
	}
	const double elapsed = P.BrakeTestTime - BrakeTestTimer;
	if (BrakeTestApplyTime < 0.0 && SafetyBrake.Applied >= 0.999)
	{
		BrakeTestApplyTime = elapsed;
	}
	BrakeTestTimer -= h;
	if (BrakeTestTimer > 0.0)
	{
		return;
	}
	BrakeTestTimer = 0.0;
	if (!SafetyTripped)
	{
		SafetyBrake.Commanded = false;
	}
	char buffer[160];
	if (BrakeTestApplyTime >= 0.0 && BrakeTestApplyTime <= 2.0 * P.SafetyBrakeApplyTime + 0.05)
	{
		std::snprintf(buffer, sizeof(buffer), "Bremsprobe i. O.: Sicherheitsbremse angelegt nach %.2f s", BrakeTestApplyTime);
	}
	else
	{
		std::snprintf(buffer, sizeof(buffer), "Bremsprobe NICHT i. O.: Sicherheitsbremse nicht rechtzeitig angelegt");
	}
	Info(buffer);
}

double FunicularSim::GetDemand(int station) const
{
	// Skigebiet: vormittags fahren alle hinauf, mittags gemischt, nachmittags bis Betriebsschluss hinunter
	const double hour = std::fmod(GetTimeOfDay() / 3600.0, 24.0);
	struct Point { double Hour; double Tal; double Berg; };
	static const Point Curve[] = {
		{0.0, 0.02, 0.02}, {7.5, 0.05, 0.02}, {8.5, 0.75, 0.05}, {10.0, 0.95, 0.10}, {11.5, 0.45, 0.25},
		{13.0, 0.30, 0.35}, {14.5, 0.15, 0.80}, {15.5, 0.08, 0.95}, {16.5, 0.03, 0.55}, {17.5, 0.02, 0.05}, {24.0, 0.02, 0.02}};
	for (size_t i = 1; i < sizeof(Curve) / sizeof(Curve[0]); ++i)
	{
		if (hour <= Curve[i].Hour)
		{
			const Point& a = Curve[i - 1];
			const Point& b = Curve[i];
			const double t = (hour - a.Hour) / std::max(1e-6, b.Hour - a.Hour);
			return station == 0 ? a.Tal + (b.Tal - a.Tal) * t : a.Berg + (b.Berg - a.Berg) * t;
		}
	}
	return 0.02;
}

int FunicularSim::RandomLoad(int station)
{
	// Wartende für den nächsten Zug: Andrang der Uhrzeit ± 30 % Streuung
	RandomState = RandomState * 1664525u + 1013904223u;
	const double r = static_cast<double>((RandomState >> 8) % 1000u) / 1000.0;
	const double mean = GetDemand(station) * P.MaxPassengers;
	const double v = mean * (0.7 + 0.6 * r);
	return std::max(0, std::min(P.MaxPassengers, static_cast<int>(std::lround(v))));
}

int FunicularSim::GetTrainDestination(int train) const
{
	const int here = StationOfTrain(train);
	if (here >= 0)
	{
		return 1 - here;                     // steht in einer Station: nächste Fahrt geht zur anderen
	}
	const bool up = (train == 0) == (Dir == Direction::Berg);
	return up ? 1 : 0;
}

double FunicularSim::GetTrainAltitude(int train) const
{
	return P.AltitudeTal + P.HeightDiff * std::clamp(GetTrainPosition(train) / P.TrackLength, 0.0, 1.0);
}

double FunicularSim::GetTimeToArrival() const
{
	if (!IsMovingState())
	{
		return 0.0;
	}
	const double d = DistanceToGo(S, Dir);
	const double v = std::max(std::fabs(V), 1.0);
	// grob: Rest mit aktueller Geschwindigkeit, Bahnsteigzone mit Schleichfahrt
	return std::max(0.0, d - P.StationZone) / std::max(v, P.VStation) + std::min(d, P.StationZone) / P.VStation;
}

InfoScreen FunicularSim::GetInfoScreen(int train) const
{
	if (CurrentMode == Mode::Revision)
	{
		return InfoScreen::Sonderfahrt;
	}
	if (EmergencyActive)
	{
		return InfoScreen::Notruf;
	}
	const int here = StationOfTrain(train);
	if (here >= 0)
	{
		// Halt in der Station: Ausstieg läuft (oder steht noch bevor) -> Abschied; sonst Einstieg -> Willkommen
		const bool alighting = ToAlight[train == 0 ? 0 : 1] > 0;
		return alighting ? InfoScreen::Aussteigen : InfoScreen::Willkommen;
	}
	if (!IsMovingState())
	{
		return InfoScreen::Betriebshalt;     // Stillstand auf der Strecke (Störung, Not-Halt, Handbetrieb)
	}
	if (DistanceToGo(S, Dir) <= P.ArrivalAnnounceDistance)
	{
		return InfoScreen::Ankunft;          // Einfahrt (auch das Anhalten am Haltepunkt)
	}
	if (State == OpState::Anhalten)
	{
		return InfoScreen::Betriebshalt;     // Bremsung auf der Strecke
	}
	return TripTime < P.InfoWelcomeTime ? InfoScreen::Willkommen : InfoScreen::Fahrt;
}

int FunicularSim::StationOfTrain(int train) const
{
	if (State != OpState::Stillstand || !IsAtStation())
	{
		return -1;
	}
	const double pos = GetTrainPosition(train);
	return pos < 0.5 * P.TrackLength ? 0 : 1;
}

void FunicularSim::UpdatePassengerExchange(double h)
{
	// Seitenwechsel abschließen, sobald alle Türen zu sind
	if (PendingSide >= 0 && AllDoorsLocked() && State == OpState::Stillstand)
	{
		OpenSideNow(PendingSide == 0);
	}
	// Nach der tatsächlich offenen Seite: Ausstiegsseite -> die Angekommenen steigen aus (wer hier eingestiegen ist,
	// bleibt drin), Einstiegsseite -> die Wartenden steigen ein (auch wenn noch jemand drin ist, bis der Zug voll ist)
	for (int t = 0; t < 2; ++t)
	{
		const int station = StationOfTrain(t);
		TrainState& train = Trains[t];
		if (station < 0 || train.Door != DoorState::Offen)
		{
			continue;
		}
		const bool exitOpen = train.Side == ExitSide(station);
		if (exitOpen && ToAlight[t] > 0)
		{
			ExchangeAcc[t] += P.AlightRate * h;
			const int n = std::min(ToAlight[t], static_cast<int>(ExchangeAcc[t]));
			ToAlight[t] -= n;
			train.Passengers = std::max(0, train.Passengers - n);
			ExchangeAcc[t] -= n;
			if (ToAlight[t] == 0)
			{
				char buffer[100];
				std::snprintf(buffer, sizeof(buffer), "Zug %d in Station %s: alle ausgestiegen", t + 1, station == 0 ? "Tal" : "Berg");
				Info(buffer);
			}
		}
		else if (!exitOpen && !Exchanged[t])
		{
			ExchangeAcc[t] += P.BoardRate * h;
			const int want = NextLoad[station];
			const int room = P.MaxPassengers - train.Passengers;
			const int n = std::max(0, std::min({want - Boarded[t], room, static_cast<int>(ExchangeAcc[t])}));
			train.Passengers += n;
			Boarded[t] += n;
			ExchangeAcc[t] -= n;
			if (Boarded[t] >= want || train.Passengers >= P.MaxPassengers)
			{
				Exchanged[t] = true;
				// wer nicht mehr hineinpasst, wartet auf den nächsten Zug (dazu kommen die Neuen)
				NextLoad[station] = std::min(P.MaxPassengers, want - Boarded[t] + RandomLoad(station));
				++ExchangeCount[t];
				char buffer[120];
				std::snprintf(buffer, sizeof(buffer), "Fahrgastwechsel Zug %d in Station %s: %d Fahrgäste", t + 1,
					station == 0 ? "Tal" : "Berg", train.Passengers);
				Info(buffer);
			}
		}
	}
}

// ---------------------------------------------------------------------------
// Ablaufsteuerung
// ---------------------------------------------------------------------------

void FunicularSim::BeginTrip()
{
	if (DistanceToGo(S, Dir) <= P.StationTolerance)
	{
		Dir = Opposite(Dir);
	}
	State = OpState::Anfahren;
	DriveOn = true;
	ServiceBrake.Commanded = false;
	ArrivalAnnounced = DistanceToGo(S, Dir) <= P.ArrivalAnnounceDistance; // kurze Fahrten ohne Durchsage
	Exchanged = {{false, false}};
	ExchangeStep = Exchange::Keiner;
	ExchangeAcc = {{0.0, 0.0}};
	Boarded = {{0, 0}};
	PendingSide = -1;
	SeqActive = false;
	Integrator = 0.0;
	VSet = 0.0;
	VSetAbs = 0.0;
	StandstillTimer = 0.0;
	TripTime = 0.0;
	MaxTripSpeed = 0.0;
	TripSamples.clear();
	TripSamples.push_back({static_cast<float>(S), 0.0f});
	LastSampleS = S;
	if (CurrentMode == Mode::Automatik)
	{
		Phase = AutoPhase::Fahrt;
	}
	Info(std::string(ToText(Dir)) + " gestartet (" + ToText(CurrentMode) + ")");
	Emit(SimEvent::Abfahrt);
}

void FunicularSim::BeginStop()
{
	State = OpState::Anhalten;
}

void FunicularSim::FinishStop()
{
	State = OpState::Stillstand;
	DriveOn = false;
	DriveForce = 0.0;
	ServiceBrake.Commanded = true;
	VSet = 0.0;
	VSetAbs = 0.0;
	Integrator = 0.0;

	char buffer[160];
	if (DistanceToGo(S, Dir) <= P.StationTolerance)
	{
		LastStopError = DistanceToGo(S, Dir);
		std::snprintf(buffer, sizeof(buffer), "Zug 1 in Station %s, Fahrzeit %.0f s, Haltegenauigkeit %.2f m",
			Dir == Direction::Berg ? "Berg" : "Tal", TripTime, DistanceToGo(S, Dir));
		Info(buffer);
		Emit(Dir == Direction::Berg ? SimEvent::AnkunftBerg : SimEvent::AnkunftTal);
		Dir = Opposite(Dir);
		for (int t = 0; t < 2; ++t)
		{
			ToAlight[t] = Trains[t].Passengers;   // alle Angekommenen steigen hier aus
			Boarded[t] = 0;
			Exchanged[t] = false;
		}
		ExchangeStep = Exchange::Keiner;
		if (CurrentMode == Mode::Automatik && AutoRunning)
		{
			Phase = AutoPhase::Ankunft;
			PhaseTimer = P.DoorOpenDelay;
		}
	}
	else
	{
		std::snprintf(buffer, sizeof(buffer), "Halt auf der Strecke bei s = %.1f m", S);
		Info(buffer);
		if (CurrentMode == Mode::Automatik)
		{
			Phase = AutoPhase::Aus;
			AutoRunning = false;
		}
	}
}

void FunicularSim::React(int code)
{
	const FaultDef* def = Faults.Find(code);
	if (!def)
	{
		return;
	}
	const bool moving = State != OpState::Stillstand;
	switch (def->Effect)
	{
	case Reaction::Info:
	case Reaction::Startsperre:
		return;
	case Reaction::Betriebshalt:
		if (IsMovingState() && State != OpState::Anhalten)
		{
			BeginStop();
		}
		break;
	case Reaction::Antriebsabschaltung:
		DriveTripped = true;
		DriveOn = false;
		ServiceBrake.Commanded = true;
		if (moving)
		{
			State = OpState::Stoerhalt;
		}
		break;
	case Reaction::Schienenbremse:
		TrackBrakeTripped = true;
		Emit(SimEvent::Schienenbremse);
		for (TrainState& train : Trains)
		{
			train.TrackBrake.Commanded = true;
		}
		[[fallthrough]];
	case Reaction::Sicherheitsbremse:
		if (!SafetyTripped)
		{
			Emit(SimEvent::Sicherheitsbremse);
		}
		SafetyTripped = true;
		SafetyBrake.Commanded = true;
		DriveOn = false;
		if (moving)
		{
			// Während der Sicherheitsbremsung wirkt nur die Sicherheitsbremse.
			ServiceBrake.Commanded = false;
			State = OpState::Stoerhalt;
		}
		break;
	}
	if (CurrentMode == Mode::Automatik)
	{
		AutoRunning = false;
		Phase = AutoPhase::Aus;
	}
}

// ---------------------------------------------------------------------------
// Simulation
// ---------------------------------------------------------------------------

void FunicularSim::Advance(double dt)
{
	Accumulator += std::max(0.0, dt);
	while (Accumulator >= StepSize)
	{
		Step(StepSize);
		Accumulator -= StepSize;
	}
}

void FunicularSim::Step(double h)
{
	Time += h;
	if (TrainingFaults[static_cast<int>(TrainingFault::Geberdrift)] && std::fabs(V) > 0.05)
	{
		EncoderDrift += P.EncoderDriftRate * h;
	}
	UpdateDoors(h);
	UpdatePassengerExchange(h);
	UpdateSupervision(h);
	UpdateAutomatic(h);
	UpdateControl(h);
	UpdateBrakes(h);
	UpdatePhysics(h);
	UpdateSurge(h);
	UpdateEnergy(h);
	UpdateIntercom(h);
	UpdateBrakeTest(h);
	UpdateScenario(h);
}

// ---------------------------------------------------------------------------
// Übungen
// ---------------------------------------------------------------------------

int FunicularSim::ScenInjectedCode() const
{
	switch (Scen.Id)
	{
	case ScenarioId::StoerungTunnel: return FaultCode::NotHaltFahrzeug;
	case ScenarioId::Fahrgastnotruf: return FaultCode::Fahrgastnotruf;
	case ScenarioId::Seilstoerung: return FaultCode::Seillage;
	default: return -1;
	}
}

bool FunicularSim::StartScenario(ScenarioId id)
{
	if (State != OpState::Stillstand || !IsAtStation())
	{
		SetHint("Übung nur im Stillstand in einer Station starten");
		return false;
	}
	if (Faults.AnyPending() || NotHaltPressed)
	{
		SetHint("Übung: erst Not-Halt entriegeln und alle Störungen quittieren");
		return false;
	}
	for (bool& f : TrainingFaults)
	{
		f = false;
	}
	SetMode(Mode::Halbautomatik);
	Scen = ScenarioStatus{};
	Scen.Id = id;
	Scen.Running = true;
	Scen.StartTime = Time;
	ScenInjected = false;
	ScenCleared = false;
	ScenStopTime = -1.0;
	ScenTripStarted = false;
	ScenExchangeBase = ExchangeCount;
	switch (id)
	{
	case ScenarioId::Normalbetrieb:
		Scen.Tasks = {"Fahrgastwechsel durchführen (FG-WECHSEL oder AUSSTIEG/EINSTIEG)", "Türen schließen und mit START abfahren",
			"Ohne Störung zur anderen Station fahren", "Genau am Haltepunkt halten (±0,30 m)", "Fahrgastwechsel in der Zielstation"};
		break;
	case ScenarioId::StoerungTunnel:
		Scen.Tasks = {"Abfahren (Türen zu, START)", "Nach dem Not-Halt: Störungsdurchsage (DS STÖR)",
			"Leitstand rufen (RUF BERG) und Rückmeldung abwarten", "Störung quittieren (QUITT)",
			"Mit Langsamfahrt (L1 oder L2) weiterfahren", "Zielstation erreichen"};
		break;
	case ScenarioId::Fahrgastnotruf:
		Scen.Tasks = {"Abfahren (Türen zu, START)", "Fahrgastnotruf annehmen (ANNEHMEN)", "Gespräch beenden (ENDE)",
			"Notrufmeldung quittieren (QUITT)", "Zielstation erreichen"};
		break;
	case ScenarioId::Seilstoerung:
		Scen.Tasks = {"Abfahren (Türen zu, START)", "Nach der Sicherheitsbremsung: Störungsdurchsage (DS STÖR)",
			"Leitstand rufen (RUF BERG) – Seil wird kontrolliert", "Störung quittieren (QUITT)",
			"Betriebsart Revision wählen und langsam weiterfahren", "Zielstation erreichen"};
		break;
	default:
		Scen.Running = false;
		return false;
	}
	Scen.Done.assign(Scen.Tasks.size(), false);
	Info(std::string("Übung gestartet: ") + ToText(id));
	return true;
}

void FunicularSim::StopScenario()
{
	if (Scen.Running)
	{
		Scen.Running = false;
		Scen.Notes.push_back("Übung abgebrochen");
		const int code = ScenInjectedCode();
		if (ScenInjected && !ScenCleared)
		{
			SetTrainingFault(code == FaultCode::NotHaltFahrzeug ? TrainingFault::NotHaltFahrzeug
				: (code == FaultCode::Seillage ? TrainingFault::Seillage : TrainingFault::Fahrgastnotruf), false);
		}
		Info("Übung abgebrochen");
	}
}

void FunicularSim::ScenDone(int task, const std::string& note)
{
	if (task < 0 || task >= static_cast<int>(Scen.Done.size()) || Scen.Done[task])
	{
		return;
	}
	Scen.Done[task] = true;
	if (!note.empty())
	{
		Scen.Notes.push_back(note);
	}
	Info("Übung: erledigt – " + Scen.Tasks[task]);
	bool all = true;
	for (const bool d : Scen.Done)
	{
		all = all && d;
	}
	if (all)
	{
		ScenFinish();
	}
}

void FunicularSim::ScenPenalty(int points, const std::string& note)
{
	Scen.Score = std::max(0, Scen.Score - points);
	Scen.Notes.push_back(note);
}

void FunicularSim::ScenFinish()
{
	Scen.Running = false;
	Scen.Finished = true;
	Scen.EndTime = Time;
	char buffer[120];
	std::snprintf(buffer, sizeof(buffer), "Ergebnis: %d von 100 Punkten, Dauer %.0f s", Scen.Score, Scen.EndTime - Scen.StartTime);
	Scen.Notes.push_back(buffer);
	Info(std::string("Übung beendet – ") + buffer);
}

void FunicularSim::OnScenarioEvent(SimEvent e)
{
	const ScenarioId id = Scen.Id;
	const bool arrival = e == SimEvent::AnkunftBerg || e == SimEvent::AnkunftTal;
	char buffer[160];
	switch (id)
	{
	case ScenarioId::Normalbetrieb:
		if (e == SimEvent::Abfahrt && Scen.Done[0] && !Scen.Done[1])
		{
			ScenTripStarted = true;
			ScenDone(1);
		}
		else if (e == SimEvent::Abfahrt && !Scen.Done[0])
		{
			ScenPenalty(20, "Abfahrt ohne Fahrgastwechsel (-20)");
			Scen.Done[0] = true;
			ScenDone(1);
		}
		if (arrival && Scen.Done[1])
		{
			ScenDone(2);
			std::snprintf(buffer, sizeof(buffer), "Haltegenauigkeit %.2f m", LastStopError);
			if (LastStopError > 0.30)
			{
				const int pts = 10 * static_cast<int>(std::ceil((LastStopError - 0.30) / 0.1));
				std::snprintf(buffer, sizeof(buffer), "Haltegenauigkeit %.2f m (-%d)", LastStopError, pts);
				ScenPenalty(pts, buffer);
				ScenDone(3);
			}
			else
			{
				ScenDone(3, buffer);
			}
			ScenExchangeBase = ExchangeCount;
		}
		break;
	case ScenarioId::StoerungTunnel:
	case ScenarioId::Seilstoerung:
		if (e == SimEvent::Abfahrt && !Scen.Done[0])
		{
			ScenTripStarted = true;
			ScenTripStartS = S;
			ScenDone(0);
		}
		else if (e == SimEvent::Abfahrt && Scen.Done[3] && !Scen.Done[4])
		{
			const bool ok = id == ScenarioId::StoerungTunnel ? GetSwitch(CabSwitch::Langsamfahrt) >= 1 : CurrentMode == Mode::Revision;
			if (!ok)
			{
				ScenPenalty(15, id == ScenarioId::StoerungTunnel ? "Weiterfahrt ohne Langsamfahrt (-15)" : "Weiterfahrt nicht in Revision (-15)");
			}
			ScenDone(4);
		}
		if (e == SimEvent::DurchsageStoerung && ScenInjected && !Scen.Done[1])
		{
			const double t = Time - (ScenStopTime >= 0.0 ? ScenStopTime : ScenMark);
			std::snprintf(buffer, sizeof(buffer), "Störungsdurchsage nach %.0f s%s", t, t > 30.0 ? " (-10)" : "");
			if (t > 30.0)
			{
				ScenPenalty(10, buffer);
				ScenDone(1);
			}
			else
			{
				ScenDone(1, buffer);
			}
		}
		if (e == SimEvent::SprechVerbunden && ScenInjected && IntercomWith == IntercomPartner::Leitstand && !Scen.Done[2])
		{
			ScenDone(2);
			// Rückmeldung des Leitstands: Ursache behoben, Weiterfahrt freigegeben
			ScenCleared = true;
			SetTrainingFault(id == ScenarioId::StoerungTunnel ? TrainingFault::NotHaltFahrzeug : TrainingFault::Seillage, false);
			Info(id == ScenarioId::StoerungTunnel ? "Leitstand: Fahrzeug-Not-Halt zurückgestellt, Weiterfahrt mit Langsamfahrt"
				: "Leitstand: Seil kontrolliert, Weiterfahrt in Revision bis zur Station");
		}
		if (arrival && Scen.Done[4])
		{
			ScenDone(5);
		}
		break;
	case ScenarioId::Fahrgastnotruf:
		if (e == SimEvent::Abfahrt && !Scen.Done[0])
		{
			ScenTripStarted = true;
			ScenTripStartS = S;
			ScenDone(0);
		}
		if (e == SimEvent::SprechVerbunden && IntercomWith == IntercomPartner::Fahrgast && !Scen.Done[1])
		{
			const double t = Time - ScenMark;
			std::snprintf(buffer, sizeof(buffer), "Notruf angenommen nach %.0f s%s", t, t > 20.0 ? " (-10)" : "");
			if (t > 20.0)
			{
				ScenPenalty(10, buffer);
				ScenDone(1);
			}
			else
			{
				ScenDone(1, buffer);
			}
		}
		if (e == SimEvent::SprechEnde && Scen.Done[1] && !Scen.Done[2])
		{
			ScenCleared = true;
			ScenDone(2);
		}
		if (arrival && Scen.Done[0])
		{
			if (!Scen.Done[3])
			{
				ScenPenalty(10, "Notrufmeldung bei Ankunft nicht quittiert (-10)");
			}
			for (int i = 1; i < 4; ++i)
			{
				if (!Scen.Done[i])
				{
					Scen.Done[i] = true;
				}
			}
			ScenDone(4);
		}
		break;
	default:
		break;
	}
}

void FunicularSim::UpdateScenario(double)
{
	if (!Scen.Running)
	{
		return;
	}
	switch (Scen.Id)
	{
	case ScenarioId::Normalbetrieb:
	{
		const bool both = ExchangeCount[0] > ScenExchangeBase[0] && ExchangeCount[1] > ScenExchangeBase[1];
		if (!Scen.Done[0] && both)
		{
			ScenDone(0);
		}
		if (Scen.Done[3] && !Scen.Done[4] && both)
		{
			ScenDone(4);
		}
		break;
	}
	case ScenarioId::StoerungTunnel:
	case ScenarioId::Seilstoerung:
	case ScenarioId::Fahrgastnotruf:
	{
		// Übungsfehler nach einer Strecke einspielen (Not-Halt Fahrzeug 900 m, Notruf 500 m, Seil 1500 m)
		const double at = Scen.Id == ScenarioId::StoerungTunnel ? 900.0 : (Scen.Id == ScenarioId::Fahrgastnotruf ? 500.0 : 1500.0);
		if (ScenTripStarted && !ScenInjected && std::fabs(S - ScenTripStartS) >= at)
		{
			ScenInjected = true;
			ScenMark = Time;
			SetTrainingFault(Scen.Id == ScenarioId::StoerungTunnel ? TrainingFault::NotHaltFahrzeug
				: (Scen.Id == ScenarioId::Seilstoerung ? TrainingFault::Seillage : TrainingFault::Fahrgastnotruf), true);
		}
		if (ScenInjected && ScenStopTime < 0.0 && State == OpState::Stillstand)
		{
			ScenStopTime = Time;
		}
		if (ScenCleared && !Scen.Done[3] && !Faults.AnyPending())
		{
			ScenDone(3);
		}
		break;
	}
	default:
		break;
	}
}

void FunicularSim::UpdateDoors(double h)
{
	for (TrainState& train : Trains)
	{
		MoveDoor(train.Door, train.DoorProgress, h, P.DoorMoveTime);
		for (int e = 0; e < 2; ++e)
		{
			MoveDoor(train.CabDoor[e], train.CabDoorProgress[e], h, P.CabDoorTime);
		}
	}
	for (StationState& station : Stations)
	{
		MoveDoor(station.PlatformDoor, station.DoorProgress, h, P.DoorMoveTime);
	}
}

void FunicularSim::UpdateSupervision(double h)
{
	const double vAbs = std::fabs(V);
	const bool moving = IsMovingState() || vAbs > 0.05;
	const Direction motionDir = V > 0.0 ? Direction::Berg : (V < 0.0 ? Direction::Tal : Dir);
	SupervisedModeMax = std::max(GetModeMaxSpeed(), SupervisedModeMax - 0.5 * P.Decel * h);   // langsamer als die Betriebsbremsung
	const auto tf = [this](TrainingFault fault) { return TrainingFaults[static_cast<int>(fault)]; };

	struct Check
	{
		int Code;
		bool Cause;
	};
	const Check checks[] = {
		{FaultCode::NotHaltPult, NotHaltPressed},
		{FaultCode::NotHaltFahrzeug, tf(TrainingFault::NotHaltFahrzeug)},
		{FaultCode::Fahrkurve, vAbs > 0.05 && vAbs > GetSupervisionSpeedAt(S, motionDir)},
		{FaultCode::UeberdrehzahlAntrieb, std::fabs(SheaveV) > P.VMax * P.OverspeedDrive},
		{FaultCode::UeberdrehzahlFahrzeug, vAbs > P.VMax * P.OverspeedVehicle},
		{FaultCode::Endfeld, S < -P.EndFieldTolerance || S > P.TrackLength + P.EndFieldTolerance},
		{FaultCode::TuerZug1, moving && !IsDoorLocked(0)},
		{FaultCode::TuerZug2, moving && !IsDoorLocked(1)},
		{FaultCode::Seillage, tf(TrainingFault::Seillage)},
		{FaultCode::Seilschlupf, Slipping && std::fabs(SheaveV - V) > P.SlipDetectSpeed},
		{FaultCode::Positionsvergleich, std::fabs(GetEncoder(0) - GetEncoder(1)) > P.EncoderMaxDeviation},
		{FaultCode::Umrichter, tf(TrainingFault::Umrichter)},
		{FaultCode::Fahrgastnotruf, EmergencyActive},
	};
	for (const Check& item : checks)
	{
		if (Faults.Update(item.Code, item.Cause, Time))
		{
			React(item.Code);
			if (Scen.Running && item.Code != ScenInjectedCode())
			{
				const FaultDef* def = Faults.Find(item.Code);
				char buffer[160];
				std::snprintf(buffer, sizeof(buffer), "Zusätzliche Störung F%03d %s (-15)", item.Code, def ? def->Text : "");
				ScenPenalty(15, buffer);
			}
		}
	}
}

void FunicularSim::UpdateAutomatic(double h)
{
	const bool automatic = CurrentMode == Mode::Automatik && AutoRunning;
	if (!automatic && !SeqActive)
	{
		return;
	}
	switch (Phase)
	{
	case AutoPhase::Ankunft:
		PhaseTimer -= h;
		if (PhaseTimer <= 0.0)
		{
			if (GetSwitch(CabSwitch::Tuerfreigabe) == 1)
			{
				bool anyToAlight = false;
				for (int t = 0; t < 2; ++t)
				{
					anyToAlight = anyToAlight || (StationOfTrain(t) >= 0 && ToAlight[t] > 0);
				}
				OpenSide(anyToAlight);
				Phase = anyToAlight ? AutoPhase::TuerenOeffnen : AutoPhase::Seitenwechsel;
			}
			else if (Hint.empty() || Time - HintTime > 10.0)
			{
				SetHint("Automatik wartet auf Türfreigabe");
			}
		}
		break;
	case AutoPhase::TuerenOeffnen:
	{
		bool allOpen = true;
		for (const TrainState& train : Trains)
		{
			allOpen = allOpen && train.Door == DoorState::Offen;
		}
		for (const StationState& station : Stations)
		{
			allOpen = allOpen && station.PlatformDoor == DoorState::Offen;
		}
		if (allOpen)
		{
			Phase = AutoPhase::Fahrgastwechsel;
			PhaseTimer = ExchangeStep == Exchange::Aussteigen ? P.AlightMinTime : P.DwellTime;
		}
		break;
	}
	case AutoPhase::Fahrgastwechsel:
	{
		PhaseTimer -= h;
		bool done = PhaseTimer <= 0.0;
		for (int t = 0; t < 2; ++t)
		{
			if (StationOfTrain(t) < 0)
			{
				continue;
			}
			done = done && (ExchangeStep == Exchange::Aussteigen ? ToAlight[t] == 0 : Exchanged[t]);
		}
		if (done)
		{
			if (ExchangeStep == Exchange::Aussteigen)
			{
				OpenSide(false);                    // schließt die Ausstiegsseite und öffnet dann die Einstiegsseite
				Phase = AutoPhase::Seitenwechsel;
			}
			else if (automatic)
			{
				CloseAllDoors();
				Phase = AutoPhase::TuerenSchliessen;
			}
			else
			{
				SeqActive = false;
				Phase = AutoPhase::Bereit;
				Info("Fahrgastwechsel beendet: TÜREN ZU, dann START");
			}
		}
		break;
	}
	case AutoPhase::Seitenwechsel:
		// wartet, bis die Einstiegsseite tatsächlich öffnet (OpenSide schließt vorher die Ausstiegsseite)
		if (PendingSide < 0 && ExchangeStep == Exchange::Einsteigen && Trains[0].Door != DoorState::Zu)
		{
			Phase = AutoPhase::TuerenOeffnen;
		}
		else if (PendingSide < 0 && AllDoorsLocked())
		{
			OpenSide(false);
		}
		break;
	case AutoPhase::TuerenSchliessen:
		if (AllDoorsLocked())
		{
			Phase = AutoPhase::Abfahrtssignal;
			PhaseTimer = P.DepartureWarnTime;
			Info("Abfahrtssignal");
			Emit(SimEvent::Abfahrtssignal);
		}
		else if (Hint.empty() || Time - HintTime > 10.0)
		{
			SetHint("Automatik wartet auf Türverriegelung");
		}
		break;
	case AutoPhase::Abfahrtssignal:
		PhaseTimer -= h;
		if (PhaseTimer <= 0.0)
		{
			PhaseTimer = 0.0;
			if (StartPermitted())
			{
				BeginTrip();
			}
			else if (Hint.empty() || Time - HintTime > 10.0)
			{
				SetHint("Automatik wartet auf Startfreigabe");
			}
		}
		break;
	case AutoPhase::Aus:
	case AutoPhase::Fahrt:
	case AutoPhase::Bereit:
		break;
	}
}

void FunicularSim::UpdateControl(double h)
{
	GravityForce = ComputeGravityForce();
	const double mass = TotalMass();
	const double prevSet = VSet;
	double command = 0.0;

	switch (State)
	{
	case OpState::Stillstand:
		DriveOn = false;
		DriveForce = 0.0;
		if (!SafetyBrake.Commanded || std::fabs(V) < StandstillSpeed)
		{
			ServiceBrake.Commanded = true;
		}
		VSet = 0.0;
		VSetAbs = 0.0;
		Integrator = 0.0;
		return;

	case OpState::Stoerhalt:
		DriveOn = false;
		DriveForce = 0.0;
		VSet = 0.0;
		VSetAbs = 0.0;
		Integrator = 0.0;
		if (std::fabs(V) < StandstillSpeed)
		{
			ServiceBrake.Commanded = true;
			State = OpState::Stillstand;
			char buffer[96];
			std::snprintf(buffer, sizeof(buffer), "Stillstand nach Störung bei s = %.1f m", S);
			Info(buffer);
		}
		return;

	case OpState::Anfahren:
		command = 0.0;
		if (ServiceBrake.Applied <= 0.0)
		{
			State = OpState::Fahrt;
		}
		break;

	case OpState::Fahrt:
	case OpState::Verzoegerung:
	case OpState::Einfahrt:
	{
		const double vMode = GetModeMaxSpeed();
		const bool handMode = CurrentMode == Mode::Hand || CurrentMode == Mode::Revision;
		const double target = vMode;          // Hand/Revision: Geschwindigkeit über Langsamfahrschalter, Halt per Taster
		const double plan = GetPlanSpeedAt(S, Dir);
		const double d = DistanceToGo(S, Dir);
		command = std::min(target, plan);
		if (!ArrivalAnnounced && d <= P.ArrivalAnnounceDistance)
		{
			ArrivalAnnounced = true;
			if (GetSwitch(CabSwitch::Lautsprecher) == 1)
			{
				Emit(SimEvent::DurchsageAnkunft);
			}
		}

		if (d <= P.CreepZone)
		{
			State = OpState::Einfahrt;
		}
		else if (plan < target - 0.05)
		{
			State = OpState::Verzoegerung;
		}
		else
		{
			State = OpState::Fahrt;
		}

		if (d <= P.StopWindow)
		{
			BeginStop();
			command = 0.0;
		}
		else if (handMode && command <= 0.0 && VSetAbs <= 0.0 && std::fabs(V) < 0.02)
		{
			StandstillTimer += h;
			if (StandstillTimer >= P.HandStopDelay)
			{
				BeginStop();
			}
		}
		else
		{
			StandstillTimer = 0.0;
		}
		break;
	}

	case OpState::Anhalten:
		command = 0.0;
		if (VSetAbs <= 0.0 && std::fabs(V) < 0.02)
		{
			ServiceBrake.Commanded = true;
			if (ServiceBrake.Applied >= 1.0)
			{
				FinishStop();
				return;
			}
		}
		break;
	}

	// Sollwertrampe
	if (command > VSetAbs)
	{
		VSetAbs = std::min(command, VSetAbs + P.Accel * h);
	}
	else
	{
		VSetAbs = std::max(command, VSetAbs - P.Decel * h);
	}
	const double dirSign = Dir == Direction::Berg ? 1.0 : -1.0;
	VSet = dirSign * VSetAbs;

	if (!DriveOn)
	{
		DriveForce = 0.0;
		return;
	}

	double controlSet = VSet;
	if (TrainingFaults[static_cast<int>(TrainingFault::Reglerfehler)] && VSetAbs > 0.0)
	{
		controlSet = VSet * 1.3 + dirSign * 0.3; // Regler übersteuert
	}

	const double error = controlSet - V;
	const double feedForward = mass * (VSet - prevSet) / h;
	const double integratorLimit = 0.3 * P.DriveMaxForce;
	Integrator = ClampValue(Integrator + mass * P.SpeedCtrlKi * error * h, -integratorLimit, integratorLimit);

	double force = feedForward - GravityForce + SignOf(controlSet) * ResistanceMagnitude(V) +
				   mass * P.SpeedCtrlKp * error + Integrator;
	force = ClampValue(force, -P.DriveMaxForce, P.DriveMaxForce);
	if (std::fabs(force * V) > P.DriveMaxPower)
	{
		force = SignOf(force) * P.DriveMaxPower / std::fabs(V);
	}
	DriveForce = force;
}

void FunicularSim::UpdateBrakes(double h)
{
	UpdateBrake(ServiceBrake, h, P.ServiceBrakeApplyTime, P.BrakeReleaseTime);
	UpdateBrake(SafetyBrake, h, P.SafetyBrakeApplyTime, P.BrakeReleaseTime);
	for (TrainState& train : Trains)
	{
		UpdateBrake(train.TrackBrake, h, P.TrackBrakeApplyTime, P.BrakeReleaseTime);
	}
}

void FunicularSim::UpdateSurge(double h)
{
	// Zug am Seil als gedämpfter Einmassenschwinger: Federsteifigkeit EA / Seillänge bis zur Treibscheibe (Berg),
	// angeregt durch die Beschleunigung der Seilstellung (der Zug bleibt beim Anfahren zurück, schwingt beim Bremsen vor)
	const bool still = State == OpState::Stillstand && std::fabs(V) < StandstillSpeed;
	for (int t = 0; t < 2; ++t)
	{
		// oberes Seil bis zur Treibscheibe (Berg), Gegenseil bis zur Spannscheibe (Tal): zwei Federn parallel
		const double upper = std::max(20.0, P.TrackLength - GetTrainPosition(t) + 30.0);
		const double lower = std::max(20.0, GetTrainPosition(t) + 17.0);
		// Spannseil zur Seilgrube Tal (Spannscheibe, build_world.py) mit halber Steifigkeit
		const double k = P.RopeEA / upper + 0.5 * P.RopeEA / lower;
		const double w = std::sqrt(k / TrainMass(t));
		const double zeta = still ? P.SurgeDampingStill : P.SurgeDamping;
		const double aRope = t == 0 ? A : -A;     // Beschleunigung der Seilstellung am Zug, + = bergwärts
		const double acc = -w * w * Surge[t] - 2.0 * zeta * w * SurgeV[t] - aRope;
		SurgeV[t] += acc * h;
		Surge[t] = std::clamp(Surge[t] + SurgeV[t] * h, -1.5, 1.5);
	}
}

void FunicularSim::UpdatePhysics(double h)
{
	// Zwei Körper: Seilsystem (Züge + Seile) und Treibscheibe (Antriebsdrehmasse). Antrieb und Bremsen am Antrieb
	// (Betriebs-/Sicherheitsbremse) wirken auf die Scheibe, die Schienenzangenbremsen auf die Züge. Solange das Seil
	// haftet, bewegen sich beide gemeinsam; übersteigt die nötige Umfangskraft die Reibungsgrenze, rutscht das Seil.
	const double sheaveBrake = ServiceBrake.Applied * P.ServiceBrakeForce + SafetyBrake.Applied * P.SafetyBrakeForce;
	const double trackBrake = Trains[0].TrackBrake.Applied * P.TrackBrakeForce + Trains[1].TrackBrake.Applied * P.TrackBrakeForce;
	const double resistance = ResistanceMagnitude(V);
	const double mRope = RopeSystemMass();
	const double mSheave = P.DriveInertiaMass;
	UpdateSheaveTensions();

	// Bewegung eines Körpers mit Haftreibung im Stillstand: Antrieb 'driving', Bremse/Reibung höchstens 'holding'
	auto Integrate = [h](double vel, double driving, double holding, double m, double& acc) -> double
	{
		if (std::fabs(vel) < 1e-6)
		{
			if (std::fabs(driving) <= holding)
			{
				acc = 0.0;
				return 0.0;
			}
			acc = (driving - SignOf(driving) * holding) / m;
			return acc * h;
		}
		acc = (driving - SignOf(vel) * holding) / m;
		const double nv = vel + acc * h;
		return SignOf(nv) != SignOf(vel) && std::fabs(driving) <= holding ? 0.0 : nv;   // hält im Nulldurchgang
	};

	double newV = V;
	double newSheaveV = SheaveV;
	if (!Slipping)
	{
		// gemeinsam wie bisher (ein Körper)
		newV = Integrate(V, DriveForce + GravityForce, sheaveBrake + trackBrake + resistance, mRope + mSheave, A);
		newSheaveV = newV;
		// Umfangskraft, die die Scheibe dafür auf das Seil übertragen muss
		double needed = 0.0;
		if (std::fabs(newV) > 1e-6 || std::fabs(V) > 1e-6)
		{
			const double dirSign = std::fabs(V) > 1e-6 ? SignOf(V) : SignOf(newV);
			needed = mRope * A - (GravityForce - dirSign * (trackBrake + resistance));
		}
		else
		{
			// Stillstand: was die Schienenbremsen/Reibung nicht halten, muss die Scheibe über das Seil halten
			const double excess = std::fabs(GravityForce) - (trackBrake + resistance);
			needed = excess > 0.0 ? -SignOf(GravityForce) * excess : 0.0;
		}
		if (std::fabs(needed) > SheaveCapacity)
		{
			Slipping = true;
			SlipDir = SignOf(needed);
			Info("Seil rutscht auf der Treibscheibe");
		}
	}
	if (Slipping)
	{
		// Reibkraft zieht das Seil in Richtung der Scheibenbewegung (Gleitreibung = Haftgrenze, vereinfacht)
		const double rel = SheaveV - V;
		const double friction = SlipDir * SheaveCapacity;
		double aRope = 0.0;
		double aSheave = 0.0;
		newV = Integrate(V, GravityForce + friction, trackBrake + resistance, mRope, aRope);
		newSheaveV = Integrate(SheaveV, DriveForce - friction, sheaveBrake, mSheave, aSheave);
		A = aRope;
		if ((newSheaveV - newV) * SlipDir < 0.0 && rel * SlipDir >= 0.0)
		{
			// wieder Haftung: gemeinsame Geschwindigkeit nach Impulserhaltung
			const double common = (mRope * newV + mSheave * newSheaveV) / (mRope + mSheave);
			newV = common;
			newSheaveV = common;
			Slipping = false;
		}
	}

	S += 0.5 * (V + newV) * h;
	SheaveS += 0.5 * (SheaveV + newSheaveV) * h;
	V = newV;
	SheaveV = newSheaveV;

	// Energie des Hauptantriebs: mechanische Leistung an der Scheibe, Netzseite mit Wirkungsgrad
	const double pMech = DriveForce * SheaveV;
	DrivePower = pMech >= 0.0 ? pMech / P.DriveEfficiency : pMech * P.DriveEfficiency;
	if (DrivePower >= 0.0)
	{
		DriveEnergyIn += DrivePower * h;
	}
	else
	{
		DriveEnergyOut -= DrivePower * h;
	}

	// Prellböcke
	bool atBuffer = false;
	if (S < -P.BufferDistance)
	{
		S = -P.BufferDistance;
		V = 0.0;
		atBuffer = true;
	}
	else if (S > P.TrackLength + P.BufferDistance)
	{
		S = P.TrackLength + P.BufferDistance;
		V = 0.0;
		atBuffer = true;
	}
	if (atBuffer && !Slipping)
	{
		SheaveV = 0.0;
	}
	if (Faults.Update(FaultCode::Prellbock, atBuffer, Time))
	{
		React(FaultCode::Prellbock);
	}

	// Aufzeichnung der Fahrt für die Fahrkurvenanzeige
	if (State != OpState::Stillstand)
	{
		TripTime += h;
		MaxTripSpeed = std::max(MaxTripSpeed, std::fabs(V));
		if (std::fabs(S - LastSampleS) >= 2.0 && TripSamples.size() < 5000)
		{
			TripSamples.push_back({static_cast<float>(S), static_cast<float>(std::fabs(V))});
			LastSampleS = S;
		}
	}
}
} // namespace gex
