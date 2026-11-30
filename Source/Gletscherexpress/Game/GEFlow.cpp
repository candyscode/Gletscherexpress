// Fahrgastfluss mit den City-Sample-Figuren: Die Zahlen kommen aus dem Steuerungskern (Aussteigende, Eingestiegene,
// Wartende), hier wird nur dargestellt, wer gerade geht. Getrennte Ströme wie im Original:
//   Tal:  Ausstieg links -> linker Bahnsteig talwärts -> Querung -> Ausgangsgang -> Parkplatz
//         Warteraum -> Glasschiebetür -> rechter Bahnsteig bergwärts -> Einstieg rechts
//   Berg: Ausstieg rechts -> rechter Bahnsteig bergwärts -> Ausgangsstollen -> Terrasse
//         Terrasse -> Stollen -> obere Querung -> linker Bahnsteig (Warteplätze) -> Einstieg links
// Wege sind Weltpunkte; die Höhe kommt per Strahl vom echten Boden (Bahnsteige, Querungen, Gebäude).
#include "Game/GERailwayActor.h"

#include "Game/GECrowd.h"
#include "Game/GERailwayConst.h"

#include "Algo/Reverse.h"
#include "Animation/AnimSequence.h"
#include "Camera/PlayerCameraManager.h"
#include "CollisionQueryParams.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "WorldCollision.h"

namespace
{
constexpr float WalkSpeed = 125.0f;          // cm/s
constexpr double DoorLat = 1.25;             // Türschwelle ab Gleismitte [m]
constexpr double LandingLat = 2.0;           // Podest vor der Tür
constexpr int32 MaxWaitTal = 10;
constexpr int32 MaxWaitBerg = 8;

double SideSign(gex::DoorSide Side)
{
	return Side == gex::DoorSide::Links ? 1.0 : -1.0;   // Links = Unreal +Y (Blender -Y)
}

/** Gehlinie auf dem Bahnsteig je Station und Seite (Abstand zu Kante, Zaun und Hallenstützen). */
double WalkLine(int32 Station, gex::DoorSide Side)
{
	if (Station == 0)
	{
		return Side == gex::DoorSide::Links ? 3.0 : -3.2;
	}
	return Side == gex::DoorSide::Links ? 3.0 : -3.4;
}

double PathLength(const TArray<FVector>& Path)
{
	double Len = 0.0;
	for (int32 I = 1; I < Path.Num(); ++I)
	{
		Len += FVector::Dist(Path[I - 1], Path[I]);
	}
	return Len;
}
}

int32 AGERailwayActor::AddFlowPerson(USceneComponent* Root, UAnimSequence* Idle, UAnimSequence* Walk)
{
	if (!Root)
	{
		return INDEX_NONE;
	}
	FGEFlowPerson P;
	P.Root = Root;
	P.Idle = Idle;
	P.Walk = Walk;
	P.Speed = WalkSpeed * FMath::FRandRange(0.88f, 1.12f);
	P.Lane = FMath::FRandRange(-0.45f, 0.45f);
	FlowAnims.AddUnique(Idle);
	FlowAnims.AddUnique(Walk);
	return Flow.Add(P);
}

FVector AGERailwayActor::FlowPoint(int32 Station, double X, double Y, double ZGuess) const
{
	using namespace GERailway;
	const FVector O = Station == 0 ? TrackPoint(0.0, 0.0, 0.0) : TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
	const FVector Guess = O + FVector(X, Y, ZGuess) * CmPerM;
	double Z = 0.0;
	return FlowFloorAt(Guess, Z) ? FVector(Guess.X, Guess.Y, Z) : Guess;
}

bool AGERailwayActor::FlowFloorAt(const FVector& Guess, double& OutZ) const
{
	// alle Treffer entlang des Strahls, nur echte Böden zählen (keine Geländer, Sperren, Figuren, Züge)
	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(TEXT("GEFlowFloor"), true);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	GetWorld()->LineTraceMultiByObjectType(Hits, Guess + FVector(0.0, 0.0, 150.0), Guess - FVector(0.0, 0.0, 250.0), Objects, Params);
	double Best = -1e30;
	for (const FHitResult& H : Hits)
	{
		const UPrimitiveComponent* C = H.GetComponent();
		const bool bFloor = C && (Platforms.Contains(C) || C == TalHall || C == TalEntrance || C == TalOutside ||
			C == BergCavern || C == BergExit);
		if (bFloor && H.ImpactNormal.Z > 0.5 && H.ImpactPoint.Z > Best)
		{
			Best = H.ImpactPoint.Z;
		}
	}
	OutZ = Best;
	return Best > -1e29;
}

FVector AGERailwayActor::FlowPointU(int32 Station, double U, double Y) const
{
	using namespace GERailway;
	const FVector F = TrackForward();
	return FlowPoint(Station, U * F.X, Y, U * F.Z + StepAboveRail);
}

void AGERailwayActor::FlowTrainPath(int32 Train, int32 Station, const FVector& SlotLocal, bool bExitSide, bool bOut,
	double Lane, TArray<FVector>& Out, double& OutDoorAlong) const
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const double Cl = P.TrainLength / P.Compartments;
	const double U = SlotLocal.X / CmPerM / F.X;
	const int32 K = FMath::Clamp(static_cast<int32>((U + TrainHalf) / Cl), 0, P.Compartments - 1);
	const double Ud = DoorCenter(K, P.Compartments, Cl);
	const double Zk = FloorOf(K, Cl, F.Z);
	const gex::DoorSide Side = bExitSide ? gex::FunicularSim::ExitSide(Station) : gex::FunicularSim::EntrySide(Station);
	const double Sg = SideSign(Side);
	const FTransform Tf = TrainBodies[Train]->GetComponentTransform();
	TArray<FVector> Pts;
	Pts.Add(Tf.TransformPosition(SlotLocal));
	Pts.Add(Tf.TransformPosition(FVector(Ud * F.X, 0.55 * Sg, Zk) * CmPerM));
	Pts.Add(Tf.TransformPosition(FVector(Ud * F.X, DoorLat * Sg, Zk) * CmPerM));
	Pts.Add(FlowPointU(Station, Ud, LandingLat * Sg));
	Pts.Add(FlowPointU(Station, Ud + (Station == 0 ? -0.3 : 0.3) * (bOut ? 1.0 : -1.0), WalkLine(Station, Side) + Lane));
	if (!bOut)
	{
		Algo::Reverse(Pts);
	}
	// Weg bis zur Türschwelle (Index 2 von innen gezählt)
	// Weg im Zug bis zur Türschwelle (hinaus: vom Anfang, hinein: bis zum Ende)
	OutDoorAlong = bOut ? FVector::Dist(Pts[0], Pts[1]) + FVector::Dist(Pts[1], Pts[2])
		: FVector::Dist(Pts[2], Pts[3]) + FVector::Dist(Pts[3], Pts[4]);
	Out.Append(Pts);
}

void AGERailwayActor::FlowLeaveRoute(int32 Station, double DoorU, double Lane, TArray<FVector>& Out) const
{
	using namespace GERailway;
	const FVector F = TrackForward();
	if (Station == 0)
	{
		// linker Bahnsteig talwärts bis zur Querung, hinüber zur Ausgangstür (Blender-Y 2,79), Ausgangsgang, Parkplatz
		const double Wl = WalkLine(0, gex::DoorSide::Links) + Lane;
		for (double U = DoorU - 0.9; U > -22.4; U -= 0.8)
		{
			Out.Add(FlowPointU(0, U, Wl));
		}
		const double X0 = TalHallU0 * F.X;
		const double Zb = TalHallU0 * F.Z + StepAboveRail;
		const double Xe = X0 - TalEntrD;
		Out.Add(FlowPointU(0, -22.8, 1.2));
		Out.Add(FlowPointU(0, -22.8, -1.4));
		Out.Add(FlowPoint(0, X0 + 0.7, -2.79, Zb));
		Out.Add(FlowPoint(0, X0 - 1.2, -2.79, Zb));
		Out.Add(FlowPoint(0, X0 - 5.0, -2.0 + FMath::FRandRange(-0.4f, 0.4f), Zb));
		Out.Add(FlowPoint(0, Xe + 4.0, -1.6 + FMath::FRandRange(-0.4f, 0.4f), Zb));
		Out.Add(FlowPoint(0, Xe + 1.0, -1.6, Zb));
		Out.Add(FlowPoint(0, Xe - 1.8, -1.6, Zb - 0.15));
		Out.Add(FlowPoint(0, Xe - 9.0, -1.6 + FMath::FRandRange(-3.0f, 3.0f), Zb - 0.15));
	}
	else
	{
		// rechter Bahnsteig bergwärts bis zum Ausgangsstollen, durch den Stollen und die Glastür auf die Terrasse
		const double Wl = WalkLine(1, gex::DoorSide::Rechts) + Lane;
		for (double U = DoorU + 0.9; U < ExitU - 0.6; U += 0.8)
		{
			Out.Add(FlowPointU(1, U, Wl));
		}
		const double Xc = ExitU * F.X;
		const double Zf = ExitU * F.Z + StepAboveRail;
		Out.Add(FlowPointU(1, ExitU, -5.2));
		for (const double Y : {-7.6, -12.0, -18.0, -24.0, -26.2, -28.0})
		{
			Out.Add(FlowPoint(1, Xc + FMath::FRandRange(-0.4f, 0.4f), Y, Zf));
		}
		Out.Add(FlowPoint(1, Xc + FMath::FRandRange(-4.0f, 4.0f), -33.0, Zf));
	}
}

void AGERailwayActor::FlowEntryRoute(int32 Station, const FVector& From, double DoorU, double Lane, TArray<FVector>& Out) const
{
	using namespace GERailway;
	const FVector F = TrackForward();
	Out.Add(From);
	if (Station == 0)
	{
		// Warteraum -> Glasschiebetür (Blender-Y 6,78) -> rechter Bahnsteig bergwärts
		const double X0 = TalHallU0 * F.X;
		const double Zb = TalHallU0 * F.Z + StepAboveRail;
		const double Wl = WalkLine(0, gex::DoorSide::Rechts) + Lane;
		Out.Add(FlowPoint(0, X0 - 1.4, -6.78 + FMath::FRandRange(-0.3f, 0.3f), Zb));
		Out.Add(FlowPoint(0, X0 + 0.9, -6.78, Zb));
		for (double U = -22.0; U < DoorU - 0.6; U += 0.8)
		{
			Out.Add(FlowPointU(0, U, Wl));
		}
	}
	else
	{
		// Warteplatz am oberen Ende des linken Bahnsteigs -> talwärts zur Tür
		const double Wl = WalkLine(1, gex::DoorSide::Links) + Lane;
		const double Us = (From.X - TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0).X) / CmPerM / F.X;
		for (double U = Us - 0.8; U > DoorU + 0.6; U -= 0.8)
		{
			Out.Add(FlowPointU(1, U, Wl));
		}
	}
}

void AGERailwayActor::FlowArriveRoute(int32 Station, const FVector& Spot, double Lane, TArray<FVector>& Out) const
{
	using namespace GERailway;
	const FVector F = TrackForward();
	if (Station == 0)
	{
		// kommt durch eine Zutrittsschranke in den Warteraum
		const double X0 = TalHallU0 * F.X;
		const double Zb = TalHallU0 * F.Z + StepAboveRail;
		const double Lane = TalGateLanes[FMath::RandRange(0, UE_ARRAY_COUNT(TalGateLanes) - 1)];
		Out.Add(FlowPoint(0, X0 - TalGateX - 0.5, -Lane, Zb));   // in der Schrankenspur (davor Absperrband der Schlange)
		Out.Add(FlowPoint(0, X0 - TalGateX + 0.9, -Lane, Zb));
	}
	else
	{
		// von der Terrasse durch den Stollen, über die obere Querung auf den linken Bahnsteig
		const double Xc = ExitU * F.X;
		const double Zf = ExitU * F.Z + StepAboveRail;
		Out.Add(FlowPoint(1, Xc + FMath::FRandRange(-3.0f, 3.0f), -33.0, Zf));
		for (const double Y : {-28.0, -26.2, -20.0, -13.0, -7.6})
		{
			Out.Add(FlowPoint(1, Xc + FMath::FRandRange(-0.4f, 0.4f), Y, Zf));
		}
		Out.Add(FlowPointU(1, ExitU + 0.6, -4.6 + Lane));
		Out.Add(FlowPointU(1, 21.5, -3.2 + Lane));
		Out.Add(FlowPointU(1, 21.5 + Lane, 0.0));
		Out.Add(FlowPointU(1, 21.0, 3.0 + Lane));
	}
	Out.Add(Spot);
}

void AGERailwayActor::FlowRefine(TArray<FVector>& Path, int32 From, int32 To) const
{
	TArray<FVector> Out;
	for (int32 I = 0; I < Path.Num(); ++I)
	{
		Out.Add(Path[I]);
		if (I < From || I >= To || I + 1 >= Path.Num())
		{
			continue;
		}
		const FVector A = Path[I];
		const FVector B = Path[I + 1];
		const int32 N = FMath::FloorToInt(FVector::Dist2D(A, B) / 70.0);
		for (int32 K = 1; K <= N; ++K)
		{
			const FVector G = FMath::Lerp(A, B, K / static_cast<double>(N + 1));
			double Z = 0.0;
			Out.Add(FlowFloorAt(G, Z) ? FVector(G.X, G.Y, Z) : G);
		}
	}
	Path = MoveTemp(Out);
}

FVector AGERailwayActor::FlowNewSlot(int32 Train) const
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const double Cl = P.TrainLength / P.Compartments;
	// Abteil mit den wenigsten Figuren (Endabteile höchstens eine, der Kommandostand bleibt frei)
	TArray<int32> Count;
	Count.Init(0, P.Compartments);
	TArray<FVector> Used;
	for (const FGEFlowPerson& Q : Flow)
	{
		if (Q.Train == Train && (Q.State == EGEFlowState::Riding || Q.Goal == EGEFlowGoal::Board))
		{
			const double U = Q.SlotLocal.X / CmPerM / F.X;
			++Count[FMath::Clamp(static_cast<int32>((U + TrainHalf) / Cl), 0, P.Compartments - 1)];
			Used.Add(Q.SlotLocal);
		}
	}
	int32 BestK = 1;
	for (int32 K = 0; K < P.Compartments; ++K)
	{
		const int32 Cap = (K == 0 || K == P.Compartments - 1) ? 1 : 4;
		const double Score = Count[K] / static_cast<double>(Cap) + FMath::FRand() * 0.2;
		const double BestScore = Count[BestK] / ((BestK == 0 || BestK == P.Compartments - 1) ? 1.0 : 4.0);
		if (Count[K] < Cap && Score < BestScore + 0.1)
		{
			BestK = K;
		}
	}
	const double U0 = FMath::Max(-TrainHalf + BestK * Cl + 0.7, -TrainHalf + CabLen + 0.5);
	const double U1 = FMath::Min(-TrainHalf + (BestK + 1) * Cl - 0.7, TrainHalf - CabLen - 0.5);
	const double Floor = FloorOf(BestK, Cl, F.Z);
	FVector Best = FVector((U0 + U1) * 0.5 * F.X, 0.45, Floor) * CmPerM;
	double BestDist = -1.0;
	for (int32 Try = 0; Try < 12; ++Try)
	{
		const double Y = FMath::FRandRange(0.38f, 0.55f) * (FMath::RandBool() ? 1.0 : -1.0);
		const FVector C = FVector(FMath::FRandRange(U0, U1) * F.X, Y, Floor) * CmPerM;
		double MinD = 1e9;
		for (const FVector& Q : Used)
		{
			MinD = FMath::Min(MinD, FVector::Dist(Q, C));
		}
		if (MinD > BestDist)
		{
			BestDist = MinD;
			Best = C;
		}
	}
	return Best;
}

void AGERailwayActor::FlowStartWalk(FGEFlowPerson& Person, EGEFlowGoal Goal)
{
	Person.State = EGEFlowState::Walking;
	Person.Goal = Goal;
	Person.Along = 0.0;
	if (Person.Root)
	{
		Person.Root->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		Person.Root->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
		if (Person.Path.Num() > 0)
		{
			Person.Root->SetWorldLocation(Person.Path[0]);
		}
		GECrowd::SetAnimation(Person.Root, Person.Walk, Person.Speed / WalkSpeed * FMath::Clamp(TimeScale, 1.0f, 3.0f));
	}
}

void AGERailwayActor::FlowStand(FGEFlowPerson& Person)
{
	Person.Path.Reset();
	Person.Along = 0.0;
	Person.Goal = EGEFlowGoal::None;
	if (Person.Root)
	{
		GECrowd::SetAnimation(Person.Root, Person.Idle, FMath::FRandRange(0.9f, 1.08f));
	}
}

void AGERailwayActor::UpdateFlow(float DeltaSeconds)
{
	using namespace GERailway;
	if (Flow.Num() == 0)
	{
		return;
	}
	const float Dt = DeltaSeconds * FMath::Clamp(TimeScale, 1.0f, 20.0f);
	const gex::FunicularSim& S = *Sim;

	// --- Halt erkennen: Aussteigende und Figuren im Zug merken; bei Abfahrt Einstiegsmarke löschen ---
	for (int32 T = 0; T < 2; ++T)
	{
		const int32 St = S.StationOfTrain(T);
		if (St != FlowStop[T])
		{
			FlowStop[T] = St;
			FlowSeenExchange[T] = S.GetExchangeCount(T);
			int32 Riders = 0;
			for (FGEFlowPerson& Q : Flow)
			{
				if (Q.Train == T && Q.State == EGEFlowState::Riding)
				{
					Q.bNew = false;
					++Riders;
				}
			}
			FlowRiderBase[T] = Riders;
			FlowAlightBase[T] = FMath::Max(1, S.GetToAlight(T));
			if (St >= 0)
			{
				FlowWaitBase[St] = -1;   // wird bei Einstiegsbeginn gesetzt
			}
		}
		// Zug fährt los, während noch jemand im Türbereich ist: zurück auf den Platz bzw. Einsteigende warten weiter
		if (St < 0)
		{
			for (FGEFlowPerson& Q : Flow)
			{
				if (Q.State != EGEFlowState::Walking || Q.Train != T)
				{
					continue;
				}
				const bool bInside = Q.Goal == EGEFlowGoal::Leave ? Q.Along < Q.DoorAlong
					: Q.Along > PathLength(Q.Path) - Q.DoorAlong;
				if (bInside && TrainBodies.IsValidIndex(T))
				{
					Q.State = EGEFlowState::Riding;
					Q.Root->AttachToComponent(TrainBodies[T], FAttachmentTransformRules::KeepRelativeTransform);
					Q.Root->SetRelativeLocationAndRotation(Q.SlotLocal, FRotator(0.0, FMath::FRandRange(-180.0f, 180.0f), 0.0));
					FlowStand(Q);
				}
				else if (Q.Goal == EGEFlowGoal::Board)
				{
					Q.State = EGEFlowState::Waiting;
					Q.Train = -1;
					Q.Spot = -1;
					FlowStand(Q);
				}
			}
		}
	}

	// --- Volle Züge: während der Fahrt Figuren aus dem Vorrat auf freie Plätze stellen (etwa jede achte Person im
	// Steuerungskern eine Figur), nur wo die Kamera nicht hinsieht, damit niemand sichtbar auftaucht ---
	if (const APlayerController* Pc = GetWorld()->GetFirstPlayerController(); Pc && Pc->PlayerCameraManager)
	{
		const FVector CamPos = Pc->PlayerCameraManager->GetCameraLocation();
		const FVector CamDir = Pc->PlayerCameraManager->GetCameraRotation().Vector();
		for (int32 T = 0; T < 2; ++T)
		{
			if (FlowStop[T] >= 0 || !TrainBodies.IsValidIndex(T))
			{
				continue;
			}
			const int32 Target = FMath::Clamp(FMath::RoundToInt32(S.GetTrain(T).Passengers / 8.0), 0, 22);
			int32 Riders = 0;
			int32 Pool = INDEX_NONE;
			for (int32 I = 0; I < Flow.Num(); ++I)
			{
				Riders += Flow[I].Train == T && Flow[I].State == EGEFlowState::Riding ? 1 : 0;
				if (Pool == INDEX_NONE && Flow[I].State == EGEFlowState::Pooled && Flow[I].Root)
				{
					Pool = I;
				}
			}
			if (Riders >= Target || Pool == INDEX_NONE)
			{
				continue;
			}
			const FVector Slot = FlowNewSlot(T);
			const FVector To = TrainBodies[T]->GetComponentTransform().TransformPosition(Slot) + FVector(0.0, 0.0, 100.0) - CamPos;
			if (To.Size() < 3000.0 && FVector::DotProduct(To.GetSafeNormal(), CamDir) > 0.2)
			{
				continue;                 // würde sichtbar auftauchen
			}
			FGEFlowPerson& Q = Flow[Pool];
			Q.State = EGEFlowState::Riding;
			Q.Train = T;
			Q.Station = -1;
			Q.Spot = -1;
			Q.bNew = false;
			Q.SlotLocal = Slot;
			Q.Root->AttachToComponent(TrainBodies[T], FAttachmentTransformRules::KeepRelativeTransform);
			Q.Root->SetRelativeLocationAndRotation(Slot, FRotator(0.0, FMath::FRandRange(-180.0f, 180.0f), 0.0));
			Q.Root->SetHiddenInGame(false, true);
			Q.Root->SetHiddenInGame(true, false);   // Führungsskelett bleibt unsichtbar
			FlowStand(Q);
		}
	}

	// --- Aussteigen / Einsteigen nach der offenen Türseite ---
	for (int32 T = 0; T < 2; ++T)
	{
		const int32 St = FlowStop[T];
		if (St < 0 || !TrainBodies.IsValidIndex(T))
		{
			continue;
		}
		const gex::TrainState& Ts = S.GetTrain(T);
		FlowReleaseTimer[T] -= Dt;
		if (Ts.Door != gex::DoorState::Offen || FlowReleaseTimer[T] > 0.0f)
		{
			continue;
		}
		const bool bExitOpen = Ts.Side == gex::FunicularSim::ExitSide(St);
		if (bExitOpen)
		{
			// so viele Figuren hinaus, wie es dem Anteil der schon Ausgestiegenen entspricht
			const int32 Remain = FMath::CeilToInt(FlowRiderBase[T] * S.GetToAlight(T) / static_cast<double>(FlowAlightBase[T]));
			TArray<int32> Riders;
			for (int32 I = 0; I < Flow.Num(); ++I)
			{
				if (Flow[I].Train == T && Flow[I].State == EGEFlowState::Riding && !Flow[I].bNew)
				{
					Riders.Add(I);
				}
			}
			if (Riders.Num() > Remain)
			{
				FGEFlowPerson& Q = Flow[Riders[FMath::RandRange(0, Riders.Num() - 1)]];
				Q.Path.Reset();
				FlowTrainPath(T, St, Q.SlotLocal, true, true, Q.Lane, Q.Path, Q.DoorAlong);
				const double U = Q.SlotLocal.X / CmPerM / TrackForward().X;
				const gex::Params& P = S.GetParams();
				const double Cl = P.TrainLength / P.Compartments;
				const int32 K = FMath::Clamp(static_cast<int32>((U + TrainHalf) / Cl), 0, P.Compartments - 1);
				FlowLeaveRoute(St, DoorCenter(K, P.Compartments, Cl), Q.Lane, Q.Path);
				FlowRefine(Q.Path, 3, Q.Path.Num() - 1);
				FlowStartWalk(Q, EGEFlowGoal::Leave);
				FlowReleaseTimer[T] = FMath::FRandRange(0.35f, 0.8f);
			}
		}
		else
		{
			// Einstieg: Anteil der Eingestiegenen an allen, die mit diesem Zug fahren wollen
			TArray<int32> Waiting;
			for (int32 I = 0; I < Flow.Num(); ++I)
			{
				if (Flow[I].Station == St && Flow[I].State == EGEFlowState::Waiting)
				{
					Waiting.Add(I);
				}
			}
			int32 Started = 0;
			for (const FGEFlowPerson& Q : Flow)
			{
				Started += Q.Train == T && Q.bNew ? 1 : 0;
			}
			if (FlowWaitBase[St] < 0)
			{
				FlowWaitBase[St] = Waiting.Num();
			}
			const bool bDone = S.GetExchangeCount(T) != FlowSeenExchange[T];
			const int32 Boarded = S.GetBoarded(T);
			const int32 Total = Boarded + S.GetWaitingPassengers(St);
			const int32 Target = bDone ? FlowWaitBase[St]
				: FMath::CeilToInt(FlowWaitBase[St] * Boarded / static_cast<double>(FMath::Max(1, Total)));
			if (Started < Target && Waiting.Num() > 0)
			{
				// wer am nächsten zur Bahnsteigtür steht, geht zuerst
				FGEFlowPerson& Q = Flow[Waiting[FMath::RandRange(0, Waiting.Num() - 1)]];
				const FVector From = Q.Root ? Q.Root->GetComponentLocation() : FVector::ZeroVector;
				Q.SlotLocal = FlowNewSlot(T);
				Q.Train = T;
				Q.bNew = true;
				Q.Station = -1;
				Q.Spot = -1;
				const gex::Params& P = S.GetParams();
				const double Cl = P.TrainLength / P.Compartments;
				const double U = Q.SlotLocal.X / CmPerM / TrackForward().X;
				const int32 K = FMath::Clamp(static_cast<int32>((U + TrainHalf) / Cl), 0, P.Compartments - 1);
				Q.Path.Reset();
				FlowEntryRoute(St, From, DoorCenter(K, P.Compartments, Cl), Q.Lane, Q.Path);
				TArray<FVector> In;
				double DoorAlong = 0.0;
				FlowTrainPath(T, St, Q.SlotLocal, false, false, Q.Lane, In, DoorAlong);
				Q.Path.Append(In);
				FlowRefine(Q.Path, 0, Q.Path.Num() - 4);
				Q.DoorAlong = DoorAlong;
				FlowStartWalk(Q, EGEFlowGoal::Board);
				FlowReleaseTimer[T] = FMath::FRandRange(0.5f, 1.1f);
			}
		}
	}

	// --- Neue Wartende (aus dem Vorrat der Ausgestiegenen), solange an der Station kein Einstieg läuft ---
	for (int32 St = 0; St < 2; ++St)
	{
		bool bBoarding = false;
		for (int32 T = 0; T < 2; ++T)
		{
			bBoarding = bBoarding || (FlowStop[T] == St && S.GetTrain(T).Door != gex::DoorState::Zu &&
				S.GetTrain(T).Side == gex::FunicularSim::EntrySide(St));
		}
		FlowSpawnTimer[St] -= Dt;
		if (bBoarding || FlowSpawnTimer[St] > 0.0f || FlowSpots[St].Num() == 0)
		{
			continue;
		}
		TArray<bool> Taken;
		Taken.Init(false, FlowSpots[St].Num());
		int32 Have = 0;
		for (const FGEFlowPerson& Q : Flow)
		{
			if (Q.Station == St && (Q.State == EGEFlowState::Waiting || Q.Goal == EGEFlowGoal::Wait))
			{
				++Have;
				if (Taken.IsValidIndex(Q.Spot))
				{
					Taken[Q.Spot] = true;
				}
			}
		}
		const int32 Cap = St == 0 ? MaxWaitTal : MaxWaitBerg;
		const int32 Want = FMath::Clamp(FMath::CeilToInt(S.GetWaitingPassengers(St) / 8.0), 1, Cap);
		if (Have >= Want)
		{
			continue;
		}
		int32 Free = INDEX_NONE;
		for (int32 I = 0; I < Taken.Num(); ++I)
		{
			if (!Taken[I])
			{
				Free = I;
				break;
			}
		}
		int32 Pool = INDEX_NONE;
		for (int32 I = 0; I < Flow.Num() && Pool == INDEX_NONE; ++I)
		{
			Pool = Flow[I].State == EGEFlowState::Pooled ? I : INDEX_NONE;
		}
		if (Free == INDEX_NONE || Pool == INDEX_NONE)
		{
			continue;
		}
		FGEFlowPerson& Q = Flow[Pool];
		Q.Station = St;
		Q.Spot = Free;
		Q.Train = -1;
		Q.bNew = false;
		Q.Path.Reset();
		FlowArriveRoute(St, FlowSpots[St][Free], Q.Lane, Q.Path);
		FlowRefine(Q.Path, 0, Q.Path.Num() - 1);
		Q.Root->SetHiddenInGame(false, true);
		Q.Root->SetHiddenInGame(true, false);   // Führungsskelett bleibt unsichtbar
		FlowStartWalk(Q, EGEFlowGoal::Wait);
		FlowSpawnTimer[St] = FMath::FRandRange(2.0f, 4.0f);
	}

	// --- Am Wegende Stehende verbergen, sobald die Kamera weit weg ist oder nicht hinsieht ---
	{
		const APlayerController* Pc = GetWorld()->GetFirstPlayerController();
		const bool bCam = Pc && Pc->PlayerCameraManager;
		const FVector CamPos = bCam ? Pc->PlayerCameraManager->GetCameraLocation() : FVector::ZeroVector;
		const FVector CamDir = bCam ? Pc->PlayerCameraManager->GetCameraRotation().Vector() : FVector::ForwardVector;
		for (FGEFlowPerson& Q : Flow)
		{
			if (Q.State != EGEFlowState::Leaving || !Q.Root)
			{
				continue;
			}
			const FVector To = Q.Pos + FVector(0.0, 0.0, 100.0) - CamPos;
			const bool bSeen = bCam && To.Size() < 4500.0 && FVector::DotProduct(To.GetSafeNormal(), CamDir) > 0.35;
			if (!bSeen)
			{
				Q.State = EGEFlowState::Pooled;
				Q.Root->SetHiddenInGame(true, true);
			}
		}
	}

	// --- Gehen ---
	FlowWalkers.Reset();
	TArray<const FGEFlowPerson*> Moving;
	for (const FGEFlowPerson& Q : Flow)
	{
		if (Q.State == EGEFlowState::Walking)
		{
			Moving.Add(&Q);
		}
	}
	for (FGEFlowPerson& Q : Flow)
	{
		if (Q.State != EGEFlowState::Walking || !Q.Root || Q.Path.Num() < 2)
		{
			continue;
		}
		// Abstand zum Vordermann (gleiche Gehrichtung): kurz warten statt durch ihn hindurch zu laufen
		bool bBlocked = false;
		if (Q.Wait < 4.0f && Q.Along > 1.0)
		{
			for (const FGEFlowPerson* R : Moving)
			{
				if (R == &Q)
				{
					continue;
				}
				const FVector D = R->Pos - Q.Pos;
				const double Ahead = FVector::DotProduct(D, Q.Heading);
				if (Ahead > 10.0 && Ahead < 105.0 && FVector::Dist2D(R->Pos, Q.Pos) < 105.0 && FMath::Abs(D.Z) < 80.0 &&
					FVector::DotProduct(R->Heading, Q.Heading) > 0.3 && (D - Q.Heading * Ahead).Size2D() < 45.0)
				{
					bBlocked = true;
					break;
				}
			}
		}
		Q.Wait = bBlocked ? Q.Wait + Dt : 0.0f;
		if (!bBlocked)
		{
			Q.Along += Q.Speed * Dt;
		}
		double Rest = Q.Along;
		int32 Seg = 0;
		while (Seg < Q.Path.Num() - 1 && Rest > FVector::Dist(Q.Path[Seg], Q.Path[Seg + 1]))
		{
			Rest -= FVector::Dist(Q.Path[Seg], Q.Path[Seg + 1]);
			++Seg;
		}
		if (Seg >= Q.Path.Num() - 1)
		{
			// Ziel erreicht
			const FVector End = Q.Path.Last();
			switch (Q.Goal)
			{
			case EGEFlowGoal::Board:
				Q.State = EGEFlowState::Riding;
				Q.Station = -1;
				if (TrainBodies.IsValidIndex(Q.Train))
				{
					Q.Root->AttachToComponent(TrainBodies[Q.Train], FAttachmentTransformRules::KeepRelativeTransform);
					Q.Root->SetRelativeLocationAndRotation(Q.SlotLocal, FRotator(0.0, FMath::FRandRange(-180.0f, 180.0f), 0.0));
				}
				FlowStand(Q);
				break;
			case EGEFlowGoal::Leave:
				// nicht vor den Augen des Spielers verschwinden: erst stehen bleiben, verborgen wird später (s. o.)
				Q.State = EGEFlowState::Leaving;
				Q.Train = -1;
				Q.Station = -1;
				Q.Pos = End;
				FlowStand(Q);
				break;
			default:
				Q.State = EGEFlowState::Waiting;
				Q.Root->SetWorldLocation(End);
				FlowStand(Q);
				break;
			}
			continue;
		}
		const FVector A = Q.Path[Seg];
		const FVector B = Q.Path[Seg + 1];
		const double Len = FMath::Max(1.0, FVector::Dist(A, B));
		const FVector Pos = FMath::Lerp(A, B, Rest / Len);
		const FVector D = (B - A).GetSafeNormal2D();
		Q.Pos = Pos;
		if (!D.IsNearlyZero())
		{
			Q.Heading = D;
			const float Want = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X)));
			Q.Yaw = FMath::FixedTurn(Q.Yaw, Want, 300.0f * Dt);
		}
		// MetaHuman-Meshes blicken entlang +Y -> Mesh-Yaw = Blickrichtung - 90
		Q.Root->SetWorldLocationAndRotation(Pos, FRotator(0.0, Q.Yaw - 90.0, 0.0));
		FlowWalkers.Add(Pos);
	}
}
