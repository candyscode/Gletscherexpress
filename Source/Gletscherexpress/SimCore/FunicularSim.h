// Gletscherexpress – Steuerungskern und Fahrphysik
//
// Koordinate: s = Position von Zug 1 auf der Strecke ab Haltepunkt Tal (0 .. TrackLength).
// Zug 2 hängt am gleichen Seil und steht immer bei TrackLength - s.
// Geschwindigkeit v = ds/dt (positiv = Zug 1 fährt bergwärts).
#pragma once

#include "Faults.h"
#include "SimParams.h"
#include "SimTypes.h"

#include <array>
#include <string>
#include <vector>

namespace gex
{
struct Brake
{
	bool Commanded = false;
	double Applied = 0.0; // 0 = gelöst, 1 = voll angelegt
};

struct TrainState
{
	int Passengers = 0;
	DoorState Door = DoorState::Zu;
	double DoorProgress = 0.0; // 0 = zu, 1 = offen
	DoorSide Side = DoorSide::Rechts;  // Seite, zu der Door/DoorProgress gehören (die andere Seite ist zu)
	Brake TrackBrake;          // Schienenzangenbremse
	std::array<double, 4> BatterySoc{{0.82, 0.8, 0.84, 0.79}}; // Ladezustand der 4 Batteriesysteme (0..1)
	// Fahrertüren (Drehtür zum Kommandostand, Bahnsteigseite): 0 = bergseitiges, 1 = talseitiges Zugende
	std::array<DoorState, 2> CabDoor{{DoorState::Zu, DoorState::Zu}};
	std::array<double, 2> CabDoorProgress{{0.0, 0.0}}; // 0 = zu, 1 = offen
};

struct StationState
{
	DoorState PlatformDoor = DoorState::Zu;
	double DoorProgress = 0.0;
	DoorSide Side = DoorSide::Rechts;  // Bahnsteig, dessen Sperren Door/DoorProgress beschreiben
};

struct Permission
{
	const char* Name = "";
	bool Ok = false;
};

/** Stand einer Übung: Aufgaben (Reihenfolge), erledigt, Bewertung. */
struct ScenarioStatus
{
	ScenarioId Id = ScenarioId::Keins;
	bool Running = false;
	bool Finished = false;
	int Score = 100;
	double StartTime = 0.0;
	double EndTime = 0.0;
	std::vector<std::string> Tasks;
	std::vector<bool> Done;
	std::vector<std::string> Notes;   // Zeiten, Abzüge, Ergebnis
};

struct CurveSample
{
	float S = 0.0f;
	float V = 0.0f;
};

class FunicularSim
{
public:
	explicit FunicularSim(const Params& params = Params());

	void Reset();

	// Simuliert dt Sekunden (intern in festen Teilschritten).
	void Advance(double dt);

	// --- Bedienung ---
	void SetMode(Mode mode);
	void PressStart();
	void PressHalt();
	void ToggleNotHalt();
	void Acknowledge();
	/** Taste TÜR AUF: öffnet die Ausstiegsseite, solange jemand aussteigen muss, sonst die Einstiegsseite. */
	void DoorsOpen();
	/** Türen beider Züge und Bahnsteige der Ausstiegsseite (Tal links, Berg rechts) öffnen; ist die andere Seite
	 *  offen, schließt sie zuerst (Seitenwechsel). */
	void OpenExitSide();
	/** Wie OpenExitSide für die Einstiegsseite (Tal rechts, Berg links). */
	void OpenEntrySide();
	/** Taste FAHRGASTWECHSEL: ganzer Ablauf automatisch (Ausstieg, Seitenwechsel, Einstieg), Türen bleiben danach
	 *  offen. In der Automatik läuft er ohnehin bei jedem Halt. */
	void StartExchange();
	void DoorsClose();
	void ToggleDirection();
	void SetPassengers(int train, int count);
	void SetTrainingFault(TrainingFault fault, bool active);
	void Announce(Announcement kind);
	// Wahl-/Schlüsselschalter und Bremsprobe
	/** Fahrertür öffnen/schließen (nur im Stillstand). end: 0 = bergseitig, 1 = talseitig. */
	void ToggleCabDoor(int train, int end);
	bool AllCabDoorsClosed() const;
	void SetSwitch(CabSwitch which, int position);
	void ToggleSwitch(CabSwitch which); // nächste Stellung (zyklisch)
	void StartBrakeTest();
	// Gegensprechanlage
	void IntercomCall(IntercomPartner target);
	void IntercomAnswer();
	void IntercomHangUp();
	/** Übung starten (nur im Stillstand in einer Station, ohne anstehende Störung). */
	bool StartScenario(ScenarioId id);
	void StopScenario();
	const ScenarioStatus& GetScenario() const { return Scen; }
	/** Haltefehler des letzten Halts in einer Station [m] (Restweg zum Haltepunkt). */
	double GetLastStopError() const { return LastStopError; }
	/** Liefert die seit dem letzten Aufruf aufgetretenen Ereignisse und leert die Liste. */
	std::vector<SimEvent> PopEvents();

	// --- Abfragen ---
	const Params& GetParams() const { return P; }
	double GetTime() const { return Time; }
	double GetPosition() const { return S; }
	double GetTrainPosition(int train) const { return train == 0 ? S : P.TrackLength - S; }
	/** Längsschwingung des Zuges am elastischen Seil [m, + = bergwärts] gegenüber der Seilstellung am Antrieb
	 *  (nur Darstellung/Fahrgefühl, die Regelung sieht die Seilstellung). */
	double GetTrainSurge(int train) const { return Surge[train == 0 ? 0 : 1]; }
	double GetVelocity() const { return V; }
	double GetAcceleration() const { return A; }
	double GetVelocitySetpoint() const { return VSet; }
	double GetDriveForce() const { return DriveForce; }
	/** Antriebsmoment in Prozent des Nennmoments (positiv = treibt Zug 1 bergwärts). */
	double GetDriveTorquePercent() const { return 100.0 * DriveForce / P.DriveNominalForce; }
	/** Spannung eines Batteriesystems [V] (train 0/1, system 0..3). */
	double GetBatteryVoltage(int train, int system) const;
	/** Spannung an der Ladeschiene [V] (nur im Stillstand in der Station). */
	double GetChargingRailVoltage() const;
	bool IsBatteryCharging(int train) const;
	double GetGravityForce() const { return GravityForce; }
	/** Geber 1 an der Treibscheibe (läuft bei Seilschlupf weg), Geber 2 an der Strecke (Übungsfehler Drift). */
	double GetEncoder(int index) const { return index == 0 ? SheaveS : S + EncoderDrift; }
	/** Schlupf Seil gegen Treibscheibe [m/s] (0 = Haftung). */
	double GetSheaveSlip() const { return SheaveV - V; }
	/** Seilzugkraft am Auflauf zur Treibscheibe je Zugseite [N] und Grenze der übertragbaren Umfangskraft [N]. */
	double GetRopeTension(int train) const { return RopeTension[train]; }
	double GetSheaveCapacity() const { return SheaveCapacity; }
	/** Energie des Hauptantriebs seit dem Einschalten [kWh]: Bezug aus dem Netz, Rückspeisung bei Bremsbetrieb. */
	double GetDriveEnergyIn() const { return DriveEnergyIn / 3.6e6; }
	double GetDriveEnergyOut() const { return DriveEnergyOut / 3.6e6; }
	/** Antriebsleistung am Netz [W], positiv = Bezug, negativ = Rückspeisung. */
	double GetDrivePower() const { return DrivePower; }
	double GetDistanceToGo() const;
	double GetPlanSpeedAt(double s, Direction dir) const;
	double GetSupervisionSpeedAt(double s, Direction dir) const;
	double GetModeMaxSpeed() const;

	Mode GetMode() const { return CurrentMode; }
	Direction GetDirection() const { return Dir; }
	OpState GetState() const { return State; }
	AutoPhase GetAutoPhase() const { return Phase; }
	double GetPhaseTimeLeft() const { return PhaseTimer; }
	bool IsAutoRunning() const { return AutoRunning; }
	bool IsNotHaltPressed() const { return NotHaltPressed; }
	bool IsDriveOn() const { return DriveOn; }
	bool IsDriveTripped() const { return DriveTripped; }
	bool IsSafetyBrakeTripped() const { return SafetyTripped; }
	bool IsTrackBrakeTripped() const { return TrackBrakeTripped; }
	bool IsAtStation() const;
	bool IsTrainingFaultActive(TrainingFault fault) const { return TrainingFaults[static_cast<int>(fault)]; }
	int GetSwitch(CabSwitch which) const { return Switches[static_cast<int>(which)]; }
	/** Fahrgäste, die in der Station (0 = Tal, 1 = Berg) auf den nächsten Zug warten. */
	int GetWaitingPassengers(int station) const;
	/** Uhrzeit im Simulationstag [s ab Mitternacht] (Start DayStartHour, läuft mit Zeitraffer mit). */
	double GetTimeOfDay() const { return P.DayStartHour * 3600.0 + Time; }
	/** Andrang 0..1 je Station zur aktuellen Uhrzeit (Vormittag bergwärts, Nachmittag talwärts). */
	double GetDemand(int station) const;
	Exchange GetExchange() const { return ExchangeStep; }
	/** Fahrgäste, die beim aktuellen Halt noch aussteigen müssen (beim Halt in der Station gesetzt). */
	int GetToAlight(int train) const { return ToAlight[train == 0 ? 0 : 1]; }
	/** Beim aktuellen Halt bereits eingestiegene Fahrgäste. */
	int GetBoarded(int train) const { return Boarded[train == 0 ? 0 : 1]; }
	/** Ablauf der Taste FAHRGASTWECHSEL läuft (außerhalb der Automatik). */
	bool IsExchangeRunning() const { return SeqActive; }
	/** Seitenwechsel: Türen schließen nur, um danach die andere Seite zu öffnen (keine Abfahrt). */
	bool IsSideChangePending() const { return PendingSide >= 0; }
	/** Türseite (links/rechts), die gerade offen ist oder öffnet; false wenn alle Fahrgasttüren zu sind. */
	bool GetOpenSide(DoorSide& side) const;
	static DoorSide ExitSide(int station) { return station == 0 ? DoorSide::Links : DoorSide::Rechts; }
	static DoorSide EntrySide(int station) { return station == 0 ? DoorSide::Rechts : DoorSide::Links; }
	/** Zählt die Fahrgastwechsel eines Zuges (alle aus, Wartende ein) – zum Erkennen in der Darstellung. */
	int GetExchangeCount(int train) const { return ExchangeCount[train == 0 ? 0 : 1]; }
	/** Station, an der ein Zug steht (0 = Tal, 1 = Berg), sonst -1. */
	int StationOfTrain(int train) const;
	// --- Fahrgastanzeige (Zustand je Zug aus dem Betriebszustand abgeleitet) ---
	InfoScreen GetInfoScreen(int train) const;
	/** Station, zu der der Zug fährt bzw. als Nächstes fährt (0 = Tal, 1 = Berg). */
	int GetTrainDestination(int train) const;
	/** Höhe des Zuges in m ü. A. (Zugmitte). */
	double GetTrainAltitude(int train) const;
	/** Geschätzte Restfahrzeit bis zum Halt [s] (0 im Stillstand in der Station). */
	double GetTimeToArrival() const;
	bool IsBrakeTestRunning() const { return BrakeTestTimer > 0.0; }
	/** Verbrauch eines Batteriesystems nach Schalterstellungen [W]. */
	double GetBatteryLoadW() const;
	IntercomState GetIntercomState() const { return Intercom; }
	IntercomPartner GetIntercomPartner() const { return IntercomWith; }
	/** Fahrgastnotruf steht an (bis er angenommen und beendet wurde). */
	bool IsPassengerEmergency() const { return EmergencyActive; }
	int GetEmergencyTrain() const { return EmergencyTrain; }             // 0/1
	int GetEmergencyCompartment() const { return EmergencyCompartment; } // 1..Compartments

	const Brake& GetServiceBrake() const { return ServiceBrake; }
	const Brake& GetSafetyBrake() const { return SafetyBrake; }
	const TrainState& GetTrain(int index) const { return Trains[index]; }
	const StationState& GetStation(int index) const { return Stations[index]; } // 0 = Tal, 1 = Berg
	bool IsDoorLocked(int train) const;
	bool AllDoorsLocked() const;

	std::vector<Permission> GetPermissions() const;
	bool StartPermitted() const;
	const FaultManager& GetFaults() const { return Faults; }
	const std::vector<CurveSample>& GetTripSamples() const { return TripSamples; }
	const std::string& GetHint() const { return Hint; }
	double GetHintTime() const { return HintTime; }
	double GetTripTime() const { return TripTime; }
	double GetMaxTripSpeed() const { return MaxTripSpeed; }

	double TrainMass(int train) const;
	double TotalMass() const;
	double RopeSystemMass() const;   // Züge + Seile (ohne Antriebsdrehmasse)
	void UpdateSheaveTensions();

	static constexpr double StepSize = 0.01;

private:
	void Step(double h);
	void UpdateDoors(double h);
	void UpdateBrakes(double h);
	void UpdateSupervision(double h);
	void UpdateControl(double h);
	void UpdateAutomatic(double h);
	void UpdatePhysics(double h);
	void UpdateSurge(double h);
	void UpdateEnergy(double h);
	void UpdateIntercom(double h);
	void UpdateBrakeTest(double h);
	void UpdatePassengerExchange(double h);
	void Emit(SimEvent e);
	void UpdateScenario(double h);
	void OnScenarioEvent(SimEvent e);
	void ScenDone(int task, const std::string& note = std::string());
	void ScenPenalty(int points, const std::string& note);
	void ScenFinish();
	int ScenInjectedCode() const;
	bool CanOpenDoors();
	void OpenSide(bool exitSide);
	void OpenSideNow(bool exitSide);
	void CloseAllDoors();
	bool DoorCommandAllowed();
	int RandomLoad(int station);

	void React(int code);
	void BeginTrip();
	void BeginStop();
	void FinishStop();
	void SetHint(const std::string& text);
	void Info(const std::string& text);
	double DistanceToGo(double s, Direction dir) const;
	double ComputeGravityForce() const;
	double ResistanceMagnitude(double v) const;
	bool IsMovingState() const;

	Params P;
	FaultManager Faults;

	double Time = 0.0;
	double Accumulator = 0.0;
	double S = 0.0;
	double V = 0.0;
	double A = 0.0;
	double VSet = 0.0;      // Sollgeschwindigkeit (vorzeichenbehaftet)
	double VSetAbs = 0.0;
	double Integrator = 0.0;
	double DriveForce = 0.0;
	double GravityForce = 0.0;
	double EncoderDrift = 0.0;
	double SheaveS = 0.0;            // Umfangsweg der Treibscheibe (Geber 1)
	double SheaveV = 0.0;            // Umfangsgeschwindigkeit der Treibscheibe
	bool Slipping = false;
	double SlipDir = 0.0;            // Richtung der Umfangskraft beim Rutschen (+ = Seil bergwärts für Zug 1)
	std::array<double, 2> RopeTension{};
	double SheaveCapacity = 0.0;
	double DriveEnergyIn = 0.0;      // J
	double DriveEnergyOut = 0.0;     // J
	double DrivePower = 0.0;         // W
	double StandstillTimer = 0.0;
	double PhaseTimer = 0.0;
	double TripTime = 0.0;
	double MaxTripSpeed = 0.0;
	double LastSampleS = 0.0;
	double HintTime = -1.0;
	unsigned RandomState = 12345u;

	Mode CurrentMode = Mode::Halbautomatik;
	Direction Dir = Direction::Berg;
	OpState State = OpState::Stillstand;
	AutoPhase Phase = AutoPhase::Aus;
	bool AutoRunning = false;
	bool DriveOn = false;
	bool DriveTripped = false;
	bool SafetyTripped = false;
	bool TrackBrakeTripped = false;
	bool NotHaltPressed = false;

	std::array<int, static_cast<int>(CabSwitch::Count)> Switches{};
	double SupervisedModeMax = 12.0;   // überwachte Modus-Höchstgeschwindigkeit, folgt Herabsetzungen mit Rampe
	double BrakeTestTimer = 0.0;
	double BrakeTestApplyTime = -1.0;
	bool ArrivalAnnounced = false;
	std::array<int, 2> NextLoad{{0, 0}};       // Wartende je Station
	Exchange ExchangeStep = Exchange::Keiner;
	std::array<double, 2> ExchangeAcc{{0.0, 0.0}};   // Bruchteile beim schrittweisen Aus-/Einsteigen
	std::array<bool, 2> Exchanged{{false, false}};
	std::array<int, 2> ExchangeCount{{0, 0}};
	std::array<int, 2> ToAlight{{0, 0}};
	std::array<int, 2> Boarded{{0, 0}};
	int PendingSide = -1;    // Seitenwechsel: 0 = Ausstieg, 1 = Einstieg öffnen, sobald alle Türen zu sind
	bool SeqActive = false;  // Taste FAHRGASTWECHSEL
	ScenarioStatus Scen;
	bool ScenInjected = false;     // Übungsfehler eingespielt
	bool ScenCleared = false;      // Übungsfehler nach dem Ruf an den Leitstand zurückgenommen
	double ScenMark = 0.0;         // Zeitpunkt des Einspielens
	double ScenStopTime = -1.0;    // Zeitpunkt des Stillstands danach
	double ScenTripStartS = 0.0;
	bool ScenTripStarted = false;
	std::array<int, 2> ScenExchangeBase{{0, 0}};
	double LastStopError = 0.0;
	std::array<double, 2> Surge{{0.0, 0.0}};
	std::array<double, 2> SurgeV{{0.0, 0.0}};

	IntercomState Intercom = IntercomState::Ruhe;
	IntercomPartner IntercomWith = IntercomPartner::Keiner;
	double IntercomTimer = 0.0;
	bool EmergencyActive = false;
	int EmergencyTrain = 0;
	int EmergencyCompartment = 1;

	Brake ServiceBrake;
	Brake SafetyBrake;
	std::array<TrainState, 2> Trains;
	std::array<StationState, 2> Stations;
	std::array<bool, static_cast<int>(TrainingFault::Count)> TrainingFaults{};

	std::vector<CurveSample> TripSamples;
	std::vector<SimEvent> Events;
	std::string Hint;
};
} // namespace gex
