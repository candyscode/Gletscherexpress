// Gemeinsame Maße und Hilfen der Unreal-Schicht (Bahnhöfe, Zug, Töne); genutzt von GERailwayActor.cpp und GEFlow.cpp.
#pragma once

#include "CoreMinimal.h"

namespace GERailway
{
constexpr double CmPerM = 100.0;
constexpr double SegmentLength = 10.0;   // m, Länge der Tunnel-/Gleismodule
constexpr double TalHallEnd = 20.0;      // m, bergseitiges Ende der Talstation (kurz über dem Zugende 14,5 m)
constexpr double MachineHallEnd = 40.0;  // m, Tunnelportal am Ende der Maschinenhalle (build_world.py MH_U1)
constexpr double TalHallU0 = -24.0;      // Stirnwand Talhalle (build_world.py TAL_U0)
constexpr double TalEntrD = 26.0;        // Eingangsgebäude (build_world.py TAL_ENTR_D)
constexpr double TalEntrY0 = -4.2;       // Blender-Y der Kassenwand (TAL_ENTR_Y)
constexpr double TalGateX = 9.5;         // Schrankenlinie ab Stirnwand (TAL_GATE_X)
constexpr double TalGateLanes[] = {5.6, 6.4, 7.2, 8.0, 8.8};   // build_world.py TAL_GATES_Y
constexpr double TalEntrY1 = 14.0;       // Blender-Y der Kassenwand (rechts)  // m, Tunnelportal am Ende der Maschinenhalle (build_world.py MH_U1)
constexpr double BergCavernStart = 36.0; // m vor dem Haltepunkt Berg
constexpr double LoopMargin = 15.0;      // m Felskaverne über die Weichen hinaus
constexpr double RopeHeight = 0.085;     // m über Schienenoberkante (auf den Seilrollen)
constexpr double BergSheaveU = 17.6;     // Umlenkscheibe Berg: Seil verlässt hier das Gleis (build_world.py)
constexpr double TalSheaveU = -17.3;     // Spannscheibe Tal (Seilgrube)
constexpr double TrackStartU = -15.8;    // Gleisbeginn an der Seilgrube Tal (build_world.py TRACK_START_U)
constexpr double MachineRoomU0 = 26.0;   // Maschinenraum Berg ab Kavernen-Stirnwand
constexpr double PlatformEdge = 1.30;    // m von Gleismitte
constexpr double FenceLine = 1.42;       // m von Gleismitte (Bahnsteigseite = Unreal -Y)
constexpr double StepAboveRail = 1.28;   // m, mittlere Stufenhöhe über der Schienenlinie (= Abteilboden an den Türen)
constexpr double TrainHalf = 14.5;       // m
constexpr float MasterGain = 1.8f;       // Gesamtlautstärke aller Töne (+5 dB, per Tonaufnahme F10 abgestimmt)
constexpr double FloorOff = 0.75;        // m, Abteilboden über Schienenlinie am bergseitigen Abteilende (build_train.py)
constexpr double LeitstandX0 = 12.6;     // Leitstand Talstation ab Hallenanfang (build_world.py LS_X0/LS_X1)
constexpr double LeitstandX1 = 18.4;
constexpr double LeitstandY0 = 3.2;      // Blender-Y (= Unreal -Y): Glasfront .. Hallenwand
constexpr double LeitstandY1 = 8.2;
constexpr double LeitstandFloor = 0.12;  // Doppelboden über dem Hallenboden
constexpr int32 CabCameraSources = 5;    // Drehknopf KAMERA: Front, Bahnsteig Tal, Bergkaverne, Fahrgastraum, Ausweiche
constexpr double CabLen = 2.15;          // m, Länge des Kommandostands (build_train.py)
constexpr double ConsoleU = 13.30;
constexpr double CabDoorU0 = TrainHalf - 2.12;   // Fahrertür, Scharnierseite (build_train.py CAB_DOOR)
constexpr double CabDoorU1 = TrainHalf - 1.36;
constexpr double SeatU = ConsoleU - 0.55;        // Fahrersitz (build_cab.py: 0,55 m hinter der Pultkante)       // m, Pultvorderkante ab Zugmitte
constexpr int32 PicketsPerGate = 7;
constexpr bool bShowPassengers = false;  // Figuren aus (Optik passte nicht); Fahrgastwechsel läuft im Kern weiter
constexpr double ExitU = 15.75;          // m, Ausgangsstollen Bergstation ab Haltepunkt (build_world.py EXIT_U)
constexpr double ExitY1 = 27.0;          // m, Glastür am Stollenende (Unreal -Y)

inline double SmoothStep(double T)
{
	const double C = FMath::Clamp(T, 0.0, 1.0);
	return C * C * (3.0 - 2.0 * C);
}

inline bool IsCorrugated(double X, double L)
{
	return (X > 300.0 && X < 700.0) || (X > L - 700.0 && X < L - 300.0);
}

inline double DoorCenter(int32 K, int32 Count, double CompartmentLength)
{
	double C = -TrainHalf + (K + 0.5) * CompartmentLength;
	if (K == 0)
	{
		C += 0.92;   // wie build_train.py door_center (zur Kanzel hin, Bahnsteigtreppe flach genug)
	}
	else if (K == Count - 1)
	{
		C -= 0.92;
	}
	return C;
}

inline double FloorOf(int32 K, double CompartmentLength, double SinA)
{
	return (-TrainHalf + (K + 1) * CompartmentLength) * SinA + FloorOff;
}

inline const FVector HiddenScale(0.0001, 0.0001, 0.0001);

inline const TCHAR* SoundNames[] = {TEXT("RollerThump"), TEXT("SwitchClatter"), TEXT("PassBy"), TEXT("Rolling"), TEXT("Hum"), TEXT("Chime"), TEXT("DoorMotor"), TEXT("GateBeep"), TEXT("Brake"),
	TEXT("Alarm"), TEXT("Click"), TEXT("Horn"), TEXT("Ann_Abfahrt"), TEXT("Ann_Berg"), TEXT("Ann_Tal"), TEXT("Ann_Tueren"),
	TEXT("Ann_Stoerung"), TEXT("AmbTunnel"), TEXT("AmbCabin"), TEXT("SprechRuf"), TEXT("SprechNotruf"), TEXT("Sprech_Leitstand"),
	TEXT("Sprech_Tal"), TEXT("Sprech_Notruf"), TEXT("ClickKey"), TEXT("ClickKnob"), TEXT("DoorOpen"), TEXT("DoorClose"),
	TEXT("CabDoorOpen"), TEXT("CabDoorClose"), TEXT("SlideDoor")};
inline const FVector IntercomSpeaker(36.0, 73.0, 96.0); // Lautsprecher der Gegensprechstelle am Pult [cm]
} // namespace GERailway
