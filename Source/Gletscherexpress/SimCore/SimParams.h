// Gletscherexpress – Steuerungskern (engine-unabhängig, reines C++)
// Alle Größen in SI-Einheiten (m, s, kg, N, W).
// Werte mit "Annahme" sind nicht recherchiert und können angepasst werden.
#pragma once

namespace gex
{
struct Params
{
	// --- Strecke ---
	double TrackLength = 3786.0;       // m, Schräglänge Haltepunkt Tal -> Haltepunkt Berg
	double HeightDiff = 1100.0;        // m, 1.740 m -> 2.840 m
	double AltitudeTal = 1740.0;       // m ü. A. Haltepunkt Tal (Schild Talstation)
	double DayStartHour = 8.0;         // Uhrzeit beim Einschalten (Betrieb ca. 8:30–16:30, Annahme)
	double InfoWelcomeTime = 20.0;     // s "Herzlich Willkommen" nach der Abfahrt, danach Fahrtanzeige
	double PassingLoopLength = 80.0;   // m, gerader Teil der Ausweiche: 2 Zuglängen (29 m) + Reserve, Kreuzung in der Mitte (Annahme)
	double PassingLoopTransition = 60.0; // m, Weichenbereich je Seite (Annahme)
	double TrackSpacingLoop = 5.2;     // m, Gleisabstand in der Ausweiche (Annahme)

	// --- Fahrzeuge ---
	double TrainEmptyMass = 32000.0;   // kg je Zug (Annahme)
	double PassengerMass = 80.0;       // kg je Person
	int MaxPassengers = 200;
	double TrainLength = 29.0;         // m
	double TrainWidth = 2.1;           // m
	int Compartments = 8;

	// --- Seil ---
	double RopeMassPerMeter = 8.5;     // kg/m (Annahme)
	double RopeEA = 1.0e8;             // N, Dehnsteifigkeit Zugseil (Ø ~52 mm, Metallquerschnitt ~1000 mm², Annahme)
	double SurgeDamping = 0.12;        // Dämpfungsgrad der Längsschwingung Zug am Seil während der Fahrt (Annahme)
	double SurgeDampingStill = 0.7;    // im Stillstand (Bremse am Antrieb, Reibung Laufwerk) klingt sie rasch ab
	double CounterRopeMassPerMeter = 3.6; // kg/m Gegenseil über die Spannscheibe in der Seilgrube Tal (leichter als das
	                                      // Zugseil -> gleicht das Seilgewicht nur teilweise aus, Annahme)
	double TensionForce = 80000.0;     // N je Strang aus dem Spanngewicht in der Seilgrube Tal (Annahme)
	double SheaveFriction = 0.25;      // Reibwert Seil/Rillenfutter der Treibscheibe (Annahme)
	double SheaveFrictionFault = 0.03; // Übungsfehler "Rillenfutter verölt"
	double SheaveWrap = 6.2832;        // rad Umschlingung (Treibscheibe + Gegenscheibe, 2 x 180°, Annahme)
	double SlipDetectSpeed = 0.3;      // m/s Unterschied Treibscheibe/Strecke -> Störung Seilschlupf
	double DriveEfficiency = 0.93;     // Wirkungsgrad Motor+Umrichter+Getriebe (Bezug und Rückspeisung, Annahme)

	// --- Antrieb ---
	double DriveMaxForce = 380000.0;   // N an der Treibscheibe (Annahme)
	double DriveMaxPower = 3.6e6;      // W (Annahme, 4 Motoren)
	double DriveInertiaMass = 25000.0; // kg, auf Seil reduzierte Drehmasse (Annahme)
	double DriveNominalForce = 150000.0; // N, entspricht 100 % Drehmoment am FREY-Panel (Annahme)
	double RollingResistance = 0.0025; // Rollwiderstandsbeiwert
	double AeroCoeff = 60.0;           // N/(m/s)^2 je Zug im Tunnel (Annahme)
	double SpeedCtrlKp = 1.5;          // 1/s
	double SpeedCtrlKi = 0.4;          // 1/s^2

	// --- Fahrkurve ---
	double VMax = 12.0;                // m/s Auslegung (43,2 km/h: Wikipedia, WKO 2025, OSM maxspeed=43) -> Überdrehzahl
	double VService = 10.6;            // m/s Plan-Fahrgeschwindigkeit, kalibriert auf die Fahrzeit 432 s (Wikipedia: 7,2 min)
	double VRevision = 1.0;            // m/s Revisionsfahrt
	double VCreep = 0.6;               // m/s Einfahrgeschwindigkeit
	double VSlowL1 = 6.0;              // m/s Langsamfahrschalter L1 (Annahme)
	double VSlowL2 = 2.5;              // m/s Langsamfahrschalter L2 (Annahme)
	double StationZone = 35.0;         // m: Aus-/Einfahrt am Bahnsteig entlang (Zuglänge + Sicherheit, Annahme)
	double VStation = 1.5;             // m/s im Bahnsteigbereich (Pendeln des Wagens, Annahme)
	double CreepZone = 15.0;           // m Einfahrzone vor dem Haltepunkt
	double Accel = 0.5;                // m/s^2 Anfahren (stehende Fahrgäste, Annahme)
	double Decel = 0.5;                // m/s^2 Plan-Verzögerung (Annahme)
	double DecelFine = 0.25;           // m/s^2 Zielbremsung auf den Haltepunkt
	double StopWindow = 0.02;          // m, ab hier wird angehalten

	// --- Überwachung ---
	double SupervisionDecel = 1.0;     // m/s^2, Überwachungskurve
	double SupervisionVCreep = 1.2;    // m/s, Überwachung im Endfeld
	double SupervisionMargin = 0.5;    // m/s über Modus-Höchstgeschwindigkeit
	double OverspeedDrive = 1.10;      // * VMax -> Sicherheitsbremse
	double OverspeedVehicle = 1.20;    // * VMax -> Schienenzangenbremse
	double EndFieldTolerance = 1.0;    // m hinter dem Haltepunkt
	double BufferDistance = 5.0;       // m bis Prellbock
	double EncoderMaxDeviation = 2.0;  // m, Positionsvergleich Geber 1/2
	double EncoderDriftRate = 0.4;     // m/s, Übungsfehler Geberdrift

	// --- Bremsen ---
	double ServiceBrakeForce = 260000.0; // N Betriebsbremse (Antrieb)
	double SafetyBrakeForce = 420000.0;  // N Sicherheitsbremse (Antrieb)
	double TrackBrakeForce = 300000.0;   // N Schienenzangenbremse je Zug
	double ServiceBrakeApplyTime = 0.6;  // s
	double SafetyBrakeApplyTime = 0.3;   // s
	double TrackBrakeApplyTime = 0.2;    // s
	double BrakeReleaseTime = 1.0;       // s

	// --- Türen / Stationen ---
	double DoorMoveTime = 4.0;         // s
	double StationTolerance = 0.3;     // m

	// --- Automatik ---
	double DwellTime = 45.0;           // s Fahrgastwechsel (Mindestzeit Einstieg)
	double AlightRate = 5.0;           // Fahrgäste/s je Zug beim Aussteigen (16 Türen, Annahme)
	double BoardRate = 4.0;            // Fahrgäste/s je Zug beim Einsteigen (Annahme)
	double AlightMinTime = 6.0;        // s Ausstiegsseite mindestens offen
	double DepartureWarnTime = 5.0;    // s Abfahrtssignal
	double IntercomRingTime = 4.0;     // s bis die gerufene Stelle abhebt (Annahme)
	double CabDoorTime = 1.4;          // s Fahrertür auf/zu (Drehtür, von Hand)
	double DoorOpenDelay = 2.5;        // s nach dem Halt, bis die Automatik die Türen öffnet (Annahme)
	double ArrivalAnnounceDistance = 170.0; // m Restweg, ab dem die Ankunftsdurchsage läuft (Annahme)
	double BrakeTestTime = 4.0;        // s Dauer der Bremsprobe Sicherheitsbremse
	double HandStopDelay = 2.0;        // s Stillstand mit Hebel 0 -> Bremse fällt ein

	// --- Energie-Management Fahrzeug (4 Batteriesysteme 24 VDC je Fahrzeug, Generatoren, Ladeschiene) ---
	double BatteryCapacityWh = 2400.0;  // Wh je System (Annahme)
	// Verbrauch je Batteriesystem [W] nach Schalterstellung (Annahmen; Grundstellung ergibt ca. 420 W)
	double BatteryBaseW = 95.0;         // Steuerung, Infotainment, Sprechstellen
	double LightPassengerW = 140.0;     // Fahrgastraumbeleuchtung
	double LightCabW = 25.0;            // Kommandostandbeleuchtung
	double HeadlightW = 55.0;           // je Stufe (Abblend 1x, Fern 2x)
	double HeatingW = 90.0;             // je Stufe (Automatik 1x, ein 2x)
	double SpeakerW = 15.0;             // Lautsprecherverstärker
	double GeneratorWPerMs = 85.0;      // W Ladeleistung je System pro m/s Fahrgeschwindigkeit (Annahme)
	double ChargingRailW = 900.0;       // W je System über die Ladeschiene in der Station (Annahme)
	double ChargingRailVoltage = 28.8;  // V

	double Gravity = 9.81;
};
} // namespace gex
