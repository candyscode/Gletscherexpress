// Automatischer Prüflauf (Startoption -GECheck, Skript Scripts\check.ps1): sucht in der aufgebauten Welt nach
// - schwebenden Teilen (nichts in 3 cm Umkreis der Hülle),
// - Türflügeln (zu und offen) und Fahrgästen, die in anderer Geometrie stecken oder schweben,
// - Lichtraumverletzungen: Querschnitt beider Züge über die ganze Strecke gegen Tunnel, Stationen, Ausweiche,
// - Ersatzmaterialien (graues Gitter).
// Abfragen laufen gegen die genaue Dreiecksgeometrie (Kollision "complex as simple" aus dem Import).
#include "Game/GERailwayActor.h"

#include "CollisionQueryParams.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "WorldCollision.h"

namespace
{
	constexpr double Cm = 100.0;

	FCollisionObjectQueryParams StaticObjects()
	{
		FCollisionObjectQueryParams O;
		O.AddObjectTypesToQuery(ECC_WorldStatic);
		O.AddObjectTypesToQuery(ECC_WorldDynamic);
		return O;
	}

	FString ShortName(const UPrimitiveComponent* C)
	{
		if (!C)
		{
			return TEXT("?");
		}
		if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(C))
		{
			if (S->GetStaticMesh())
			{
				return S->GetStaticMesh()->GetName();
			}
		}
		return C->GetName();
	}

	void IgnoreAll(FCollisionQueryParams& Params, const TArray<const UPrimitiveComponent*>& List)
	{
		for (const UPrimitiveComponent* C : List)
		{
			Params.AddIgnoredComponent(C);
		}
	}

	/** Ein prüfbares Teil: Komponente oder einzelne Instanz einer ISM. */
	struct FUnit
	{
		UStaticMeshComponent* Comp = nullptr;
		int32 Item = INDEX_NONE;
		FTransform Tf;
		FBox Local;
	};
}

void AGERailwayActor::PrepareChecks()
{
	TArray<UPrimitiveComponent*> Prims;
	GetComponents<UPrimitiveComponent>(Prims);
	TSet<const USceneComponent*> Crowd;
	for (const TObjectPtr<USceneComponent>& C : CrowdComps)
	{
		Crowd.Add(C.Get());
	}
	int32 N = 0;
	for (UPrimitiveComponent* C : Prims)
	{
		if (Crowd.Contains(C))
		{
			continue;
		}
		if (!C->IsVisible() || C->bHiddenInGame)
		{
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);    // unsichtbare Klickflächen tragen nichts
			continue;
		}
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		C->SetCollisionResponseToAllChannels(ECR_Block);
		++N;
	}
	UE_LOG(LogTemp, Log, TEXT("GECheck: %d Komponenten für Abfragen vorbereitet"), N);
}

FTransform AGERailwayActor::FindingView(const FVector& Loc) const
{
	FCollisionQueryParams Params(TEXT("GECheckView"), true);
	for (const double D : {260.0, 170.0, 110.0})
	{
		for (int32 K = 0; K < 8; ++K)
		{
			const double A = FMath::DegreesToRadians(25.0 + 45.0 * K);
			const FVector Cam = Loc + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, 70.0);
			FHitResult Hit;
			const bool bBlocked = GetWorld()->LineTraceSingleByObjectType(Hit, Loc, Cam, StaticObjects(), Params)
				&& Hit.Distance > 35.0;
			FHitResult Up;
			const bool bInside = GetWorld()->LineTraceSingleByObjectType(Up, Cam, Cam + FVector(0, 0, 400.0), StaticObjects(), Params)
				&& Up.Distance < 30.0;
			if (!bBlocked && !bInside)
			{
				return FTransform((Loc - Cam).Rotation(), Cam);
			}
		}
	}
	return FTransform(FRotator(-60.0, 0.0, 0.0), Loc + FVector(-120.0, 0.0, 220.0));
}

void AGERailwayActor::RunChecks(TArray<FGECheckFinding>& Out)
{
	UWorld* World = GetWorld();
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const FCollisionObjectQueryParams Objects = StaticObjects();

	TSet<const USceneComponent*> Crowd;
	TArray<const UPrimitiveComponent*> CrowdPrims;
	for (const TObjectPtr<USceneComponent>& C : CrowdComps)
	{
		Crowd.Add(C.Get());
		if (const UPrimitiveComponent* Pc = Cast<UPrimitiveComponent>(C.Get()))
		{
			CrowdPrims.Add(Pc);
		}
	}
	auto Add = [&](const TCHAR* Kind, const FString& Text, const FVector& Loc, float Sev)
	{
		FGECheckFinding Fd;
		Fd.Kind = Kind;
		Fd.Text = Text;
		Fd.Location = Loc;
		Fd.Severity = Sev;
		Out.Add(Fd);
	};

	// ---- 1. Schwebende Teile -------------------------------------------------------------------------------
	TArray<UStaticMeshComponent*> Meshes;
	GetComponents<UStaticMeshComponent>(Meshes);
	TArray<FUnit> Units;
	for (UStaticMeshComponent* C : Meshes)
	{
		// GEResting: steht auf Teilen ohne Kollisionsgeometrie (Fahrzeugkarosserie auf ihren Rädern, GEProps.cpp)
		if (Crowd.Contains(C) || !C->GetStaticMesh() || !C->IsVisible() || C->bHiddenInGame
			|| C->GetCollisionEnabled() == ECollisionEnabled::NoCollision || C->ComponentHasTag(TEXT("GEResting")))
		{
			continue;
		}
		const FBox Local = C->GetStaticMesh()->GetBoundingBox();
		if (UInstancedStaticMeshComponent* Ism = Cast<UInstancedStaticMeshComponent>(C))
		{
			for (int32 I = 0; I < Ism->GetInstanceCount(); ++I)
			{
				FUnit U;
				U.Comp = C;
				U.Item = I;
				Ism->GetInstanceTransform(I, U.Tf, true);
				U.Local = Local;
				Units.Add(U);
			}
		}
		else
		{
			FUnit U;
			U.Comp = C;
			U.Tf = C->GetComponentTransform();
			U.Local = Local;
			Units.Add(U);
		}
	}
	int32 Floating = 0;
	for (const FUnit& U : Units)
	{
		const FVector Half = U.Local.GetExtent() * U.Tf.GetScale3D().GetAbs();
		if (Half.GetMax() > 1500.0 || Half.GetMax() < 0.5)
		{
			continue;                   // Hüllen/Gelände bzw. winzige Teile
		}
		const FVector Center = U.Tf.TransformPosition(U.Local.GetCenter());
		TArray<FOverlapResult> Hits;
		FCollisionQueryParams Params(TEXT("GECheckFloat"), true);
		if (U.Item == INDEX_NONE)
		{
			Params.AddIgnoredComponent(U.Comp);
		}
		World->OverlapMultiByObjectType(Hits, Center, U.Tf.GetRotation(), Objects,
			FCollisionShape::MakeBox(Half + FVector(3.0)), Params);
		bool bSupported = false;
		for (const FOverlapResult& H : Hits)
		{
			if (H.GetComponent() == U.Comp && H.ItemIndex == U.Item)
			{
				continue;
			}
			if (Crowd.Contains(H.GetComponent()))
			{
				continue;
			}
			bSupported = true;
			break;
		}
		if (!bSupported)
		{
			++Floating;
			Add(TEXT("Schwebt"), FString::Printf(TEXT("%s%s berührt nichts (3 cm Umkreis)"), *ShortName(U.Comp),
				U.Item == INDEX_NONE ? TEXT("") : *FString::Printf(TEXT(" [Instanz %d]"), U.Item)), Center, 50.0f);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("GECheck: %d Teile geprüft, %d schweben"), Units.Num(), Floating);

	// ---- 2. Schiebetüren der Talstation: Flügel zu und offen -------------------------------------------------
	TArray<const UPrimitiveComponent*> AllLeaves;
	for (const FSlideDoor& D : TalDoors)
	{
		for (const TObjectPtr<UStaticMeshComponent>& L : D.Leaves)
		{
			AllLeaves.Add(L.Get());
		}
	}
	for (int32 Di = 0; Di < TalDoors.Num(); ++Di)
	{
		const FSlideDoor& D = TalDoors[Di];
		for (int32 I = 0; I < D.Leaves.Num() && I < D.Closed.Num(); ++I)
		{
			const UStaticMeshComponent* Leaf = D.Leaves[I];
			if (!Leaf || !Leaf->GetStaticMesh())
			{
				continue;
			}
			const FBox Local = Leaf->GetStaticMesh()->GetBoundingBox();
			for (const double Open : {0.0, 1.0})
			{
				FTransform Tf = Leaf->GetComponentTransform();
				Tf.SetLocation(D.Closed[I] + D.Slide[I] * Open);
				const FVector Half = (Local.GetExtent() * Tf.GetScale3D().GetAbs() - FVector(1.5)).ComponentMax(FVector(0.3));
				TArray<FOverlapResult> Hits;
				FCollisionQueryParams Params(TEXT("GECheckDoor"), true);
				IgnoreAll(Params, AllLeaves);
				IgnoreAll(Params, CrowdPrims);
				World->OverlapMultiByObjectType(Hits, Tf.TransformPosition(Local.GetCenter()), Tf.GetRotation(), Objects,
					FCollisionShape::MakeBox(Half), Params);
				for (const FOverlapResult& H : Hits)
				{
					Add(TEXT("Tür"), FString::Printf(TEXT("Schiebetür %d Flügel %d (%s) steckt in %s"), Di, I,
						Open > 0.5 ? TEXT("offen") : TEXT("zu"), *ShortName(H.GetComponent())),
						Tf.TransformPosition(Local.GetCenter()), 80.0f);
				}
			}
		}
	}

	// ---- 3. Fahrgäste: stehen auf dem Boden, stecken nirgends drin, nicht ineinander -------------------------
	TArray<FVector> People;
	for (const TObjectPtr<USceneComponent>& C : CrowdComps)
	{
		if (!C || Crowd.Contains(C->GetAttachParent()))
		{
			continue;                   // nur Wurzeln (Basisskelett)
		}
		if (C->GetNumChildrenComponents() > 0 && C->GetChildComponent(0)->bHiddenInGame)
		{
			continue;                   // Vorrat des Fahrgastflusses (verborgen)
		}
		const FVector Loc = C->GetComponentLocation();
		FCollisionQueryParams Params(TEXT("GECheckPerson"), true);
		IgnoreAll(Params, CrowdPrims);
		FHitResult Floor;
		if (World->LineTraceSingleByObjectType(Floor, Loc + FVector(0, 0, 60.0), Loc - FVector(0, 0, 80.0), Objects, Params))
		{
			const double Gap = Loc.Z - Floor.ImpactPoint.Z;
			if (FMath::Abs(Gap) > 4.0)
			{
				Add(TEXT("Fahrgast"), FString::Printf(TEXT("Fahrgast %s %.0f cm (Boden %s)"), Gap > 0 ? TEXT("schwebt") : TEXT("sinkt ein"),
					FMath::Abs(Gap), *ShortName(Floor.GetComponent())), Loc + FVector(0, 0, 90.0), 40.0f + float(FMath::Abs(Gap)));
			}
		}
		else
		{
			Add(TEXT("Fahrgast"), TEXT("Fahrgast ohne Boden darunter"), Loc + FVector(0, 0, 90.0), 90.0f);
		}
		TArray<FOverlapResult> Hits;
		World->OverlapMultiByObjectType(Hits, Loc + FVector(0, 0, 95.0), FQuat::Identity, Objects,
			FCollisionShape::MakeCapsule(17.0f, 70.0f), Params);
		for (const FOverlapResult& H : Hits)
		{
			Add(TEXT("Fahrgast"), FString::Printf(TEXT("Fahrgast steckt in %s"), *ShortName(H.GetComponent())),
				Loc + FVector(0, 0, 95.0), 70.0f);
		}
		for (const FVector& Q : People)
		{
			if (FVector::Dist2D(Q, Loc) < 45.0 && FMath::Abs(Q.Z - Loc.Z) < 100.0)
			{
				Add(TEXT("Fahrgast"), TEXT("Zwei Fahrgäste stehen ineinander"), Loc + FVector(0, 0, 95.0), 60.0f);
			}
		}
		People.Add(Loc);
	}

	// ---- 3b. Laufwege der Fahrgäste (GEFlow.cpp): je Station, Tür und Weg -------------------------------------
	// Jeder Weg wird alle 25 cm mit einer Figurkapsel (Radius 20 cm, 30..174 cm über dem Weg) abgetastet; Züge,
	// Schiebetüren, Sperren und Figuren sind ausgenommen (öffnen bzw. bewegen sich). Wegpunkte ohne Boden = Fund.
	{
		TArray<const UPrimitiveComponent*> Skip = CrowdPrims;
		auto SkipComp = [&Skip](const UPrimitiveComponent* C) { if (C) { Skip.Add(C); } };
		for (const auto& C : TrainBodies) { SkipComp(C); }
		for (const auto& C : TrainGlass) { SkipComp(C); }
		for (const auto& C : TrainDoorLeaves) { SkipComp(C); }
		for (const auto& C : CabDoorLeaves) { SkipComp(C); }
		for (const auto& C : Consoles) { SkipComp(C); }
		for (const auto& C : ExitDoorLeaves) { SkipComp(C); }
		for (const auto& C : GateFlaps) { SkipComp(C); }
		for (const FSlideDoor& D : TalDoors) { for (const auto& L : D.Leaves) { SkipComp(L); } }
		SkipComp(GateBoomIsm);
		SkipComp(GatePicketIsm);
		SkipComp(GateLowerIsm);
		SkipComp(ServiceGate);
		for (const auto& C : CabGateIsm) { SkipComp(C); }
		TSet<FString> Seen;
		int32 Paths = 0;
		auto CheckPath = [&](const TArray<FVector>& Path, double SkipStart, double SkipEnd, const FString& Label)
		{
			++Paths;
			FCollisionQueryParams Params(TEXT("GECheckFlow"), true);
			IgnoreAll(Params, Skip);
			double Total = 0.0;
			for (int32 I = 1; I < Path.Num(); ++I)
			{
				Total += FVector::Dist(Path[I - 1], Path[I]);
			}
			double Along = 0.0;
			for (int32 I = 1; I < Path.Num(); ++I)
			{
				const FVector A = Path[I - 1];
				const FVector B = Path[I];
				const double Len = FVector::Dist(A, B);
				for (double T = 0.0; T < Len; T += 25.0)
				{
					const double S = Along + T;
					if (S < SkipStart || S > Total - SkipEnd)
					{
						continue;
					}
					const FVector Pt = FMath::Lerp(A, B, T / FMath::Max(1.0, Len));
					TArray<FOverlapResult> Hits;
					World->OverlapMultiByObjectType(Hits, Pt + FVector(0, 0, 102.0), FQuat::Identity, Objects,
						FCollisionShape::MakeCapsule(20.0f, 72.0f), Params);
					for (const FOverlapResult& H : Hits)
					{
						const FString Key = Label + ShortName(H.GetComponent());
						if (!Seen.Contains(Key))
						{
							Seen.Add(Key);
							Add(TEXT("Laufweg"), FString::Printf(TEXT("%s: Figur stößt an %s"), *Label, *ShortName(H.GetComponent())),
								Pt + FVector(0, 0, 100.0), 65.0f);
						}
					}
				}
				Along += Len;
			}
			for (int32 I = 0; I < Path.Num(); ++I)
			{
				double Z = 0.0;
				const bool bInTrain = I < 3 && SkipStart > 0.0;
				const bool bInTrainEnd = I >= Path.Num() - 3 && SkipEnd > 0.0;
				if (bInTrain || bInTrainEnd)
				{
					continue;
				}
				if (!FlowFloorAt(Path[I], Z) || FMath::Abs(Z - Path[I].Z) > 15.0)
				{
					const FString Key = Label + TEXT("Boden");
					if (!Seen.Contains(Key))
					{
						Seen.Add(Key);
						Add(TEXT("Laufweg"), FString::Printf(TEXT("%s: Wegpunkt %d ohne Boden"), *Label, I), Path[I] + FVector(0, 0, 100.0), 75.0f);
					}
				}
			}
		};
		const double Cl = P.TrainLength / P.Compartments;
		for (int32 T = 0; T < 2 && TrainBodies.IsValidIndex(T); ++T)
		{
			const int32 St = Sim->StationOfTrain(T);
			if (St < 0)
			{
				continue;
			}
			for (int32 K = 0; K < P.Compartments; ++K)
			{
				const double U0 = FMath::Max(-14.5 + K * Cl + 0.7, -14.5 + 2.15 + 0.5);
				const double U1 = FMath::Min(-14.5 + (K + 1) * Cl - 0.7, 14.5 - 2.15 - 0.5);
				const FVector Slot = FVector((U0 + U1) * 0.5 * F.X, 0.45, (-14.5 + (K + 1) * Cl) * F.Z + 0.75) * Cm;
				const double Ud = -14.5 + (K + 0.5) * Cl + (K == 0 ? 0.92 : (K == P.Compartments - 1 ? -0.92 : 0.0));
				for (const double Lane : {-0.45, 0.45})
				{
					TArray<FVector> Leave;
					double DoorAlong = 0.0;
					FlowTrainPath(T, St, Slot, true, true, Lane, Leave, DoorAlong);
					FlowLeaveRoute(St, Ud, Lane, Leave);
					FlowRefine(Leave, 3, Leave.Num() - 1);
					CheckPath(Leave, DoorAlong, 0.0, FString::Printf(TEXT("%s Ausstieg Abteil %d"), St == 0 ? TEXT("Tal") : TEXT("Berg"), K + 1));
					if (FlowSpots[St].Num() > 0)
					{
						TArray<FVector> Board;
						FlowEntryRoute(St, FlowSpots[St][K % FlowSpots[St].Num()], Ud, Lane, Board);
						TArray<FVector> In;
						FlowTrainPath(T, St, Slot, false, false, Lane, In, DoorAlong);
						Board.Append(In);
						FlowRefine(Board, 0, Board.Num() - 4);
						CheckPath(Board, 0.0, DoorAlong, FString::Printf(TEXT("%s Einstieg Abteil %d"), St == 0 ? TEXT("Tal") : TEXT("Berg"), K + 1));
					}
				}
			}
		}
		for (int32 St = 0; St < 2; ++St)
		{
			for (int32 I = 0; I < FlowSpots[St].Num(); ++I)
			{
				TArray<FVector> Arrive;
				FlowArriveRoute(St, FlowSpots[St][I], 0.0, Arrive);
				FlowRefine(Arrive, 0, Arrive.Num() - 1);
				CheckPath(Arrive, 0.0, 0.0, FString::Printf(TEXT("%s Zugang Warteplatz %d"), St == 0 ? TEXT("Tal") : TEXT("Berg"), I + 1));
			}
		}
		UE_LOG(LogTemp, Log, TEXT("GECheck: %d Laufwege geprüft"), Paths);
	}

	// ---- 4. Lichtraum der Züge über die ganze Strecke -----------------------------------------------------------
	// Querschnitt je Zug einmal ausmessen (Zugkoordinaten: X waagrecht entlang Zug, Z mit Neigung), dann für jede
	// Streckenposition von der Zugachse nach außen messen: Abstand Umgebung minus Abstand Zughülle.
	const FVector Y(0, 1, 0);
	const FVector Nrm(-F.Z, 0.0, F.X);                       // senkrecht zum Gleis nach oben (Zugkoordinaten)
	const FVector Along(F.X, 0.0, F.Z);
	const double TrainHalfLen = P.TrainLength / 2.0;
	struct FRay { FVector A; FVector Dir; double R; int32 Deg; };
	for (int32 T = 0; T < 2 && TrainBodies.IsValidIndex(T); ++T)
	{
		TArray<const UPrimitiveComponent*> Parts;
		TArray<USceneComponent*> TrainKids;
		TrainBodies[T]->GetChildrenComponents(true, TrainKids);
		Parts.Add(TrainBodies[T]);
		for (USceneComponent* Ch : TrainKids)
		{
			if (const UPrimitiveComponent* Pc = Cast<UPrimitiveComponent>(Ch); Pc && !Crowd.Contains(Pc)
				&& Pc->GetCollisionEnabled() != ECollisionEnabled::NoCollision)
			{
				Parts.Add(Pc);
			}
		}
		const FTransform Tf0 = TrainBodies[T]->GetComponentTransform();
		TArray<FRay> Rays;
		for (double U = -TrainHalfLen + 0.4; U <= TrainHalfLen - 0.4; U += 1.5)
		{
			const FVector A = (Along * U + Nrm * 1.5) * Cm;
			for (int32 Deg = -40; Deg <= 220; Deg += 12)
			{
				const double Th = FMath::DegreesToRadians(double(Deg));
				const FVector Dir = Y * FMath::Cos(Th) + Nrm * FMath::Sin(Th);
				const FVector Wa = Tf0.TransformPosition(A);
				const FVector Wo = Tf0.TransformPosition(A + Dir * 500.0);
				double Best = -1.0;
				for (const UPrimitiveComponent* Pc : Parts)
				{
					FHitResult Hit;
					if (const_cast<UPrimitiveComponent*>(Pc)->LineTraceComponent(Hit, Wo, Wa, FCollisionQueryParams(TEXT("GECheckProfile"), true)))
					{
						Best = FMath::Max(Best, FVector::Dist(Hit.ImpactPoint, Wa));
					}
				}
				if (Best > 0.0)
				{
					Rays.Add({A, Dir, Best, Deg});
				}
			}
		}
		FCollisionQueryParams Params(TEXT("GECheckGauge"), true);
		for (int32 T2 = 0; T2 < 2 && TrainBodies.IsValidIndex(T2); ++T2)
		{
			Params.AddIgnoredComponent(TrainBodies[T2].Get());
			TArray<USceneComponent*> Ch2;
			TrainBodies[T2]->GetChildrenComponents(true, Ch2);
			for (USceneComponent* C : Ch2)
			{
				if (UPrimitiveComponent* Pc = Cast<UPrimitiveComponent>(C))
				{
					Params.AddIgnoredComponent(Pc);
				}
			}
		}
		IgnoreAll(Params, CrowdPrims);
		// Türflügel der Züge und Fahrertüren sind eigene Komponenten (nicht am Zugkörper angehängt)
		for (UStaticMeshComponent* M : Meshes)
		{
			const FString Mn = ShortName(M);
			if (Mn.StartsWith(TEXT("SM_Train")) || Mn.StartsWith(TEXT("SM_Cab")))
			{
				Params.AddIgnoredComponent(M);
			}
		}
		// Verdichten: je Hindernis zusammenhängende Streckenabschnitte mit kleinstem Abstand
		struct FRun { FString What; double X0 = 0, X1 = 0, Min = 1e9; FVector At; int32 Deg = 0; };
		TArray<FRun> Runs;
		int32 Traces = 0;
		for (double X = 0.0; X <= P.TrackLength; X += 2.0)
		{
			const FTransform Tf(FRotator(0.0, TrainYaw(T, X), 0.0), TrackPoint(X, TrainLateral(T, X), 0.0));
			for (const FRay& R : Rays)
			{
				const FVector Wa = Tf.TransformPosition(R.A);
				const FVector Wb = Tf.TransformPosition(R.A + R.Dir * (R.R + 40.0));
				FHitResult Hit;
				++Traces;
				if (!World->LineTraceSingleByObjectType(Hit, Wa, Wb, Objects, Params))
				{
					continue;
				}
				const double Clear = Hit.Distance - R.R;
				if (Clear >= 3.0)
				{
					continue;
				}
				const FString What = ShortName(Hit.GetComponent());
				FRun* Run = Runs.FindByPredicate([&](const FRun& Q) { return Q.What == What && X - Q.X1 <= 4.01; });
				if (!Run)
				{
					Run = &Runs.AddDefaulted_GetRef();
					Run->What = What;
					Run->X0 = X;
				}
				Run->X1 = X;
				if (Clear < Run->Min)
				{
					Run->Min = Clear;
					Run->At = Hit.ImpactPoint;
					Run->Deg = R.Deg;
				}
			}
		}
		for (const FRun& R : Runs)
		{
			Add(TEXT("Lichtraum"), FString::Printf(TEXT("Zug %d, Strecke %.0f-%.0f m: %s %.0f cm an %s (Richtung %d°: 0/180 = Seiten, 90 = Dach)"),
				T + 1, R.X0, R.X1, R.Min < 0.0 ? TEXT("Kollision, Eindringtiefe") : TEXT("Abstand nur"), FMath::Abs(R.Min), *R.What, R.Deg),
				R.At, R.Min < 0.0 ? 100.0f + float(-R.Min) : 30.0f);
		}
		UE_LOG(LogTemp, Log, TEXT("GECheck: Zug %d Lichtraum: %d Strahlen je Position, %d Abfragen, %d Abschnitte"),
			T + 1, Rays.Num(), Traces, Runs.Num());
	}

	// ---- 6. Bedienelemente: jeder Taster/Schalter von der Sitzposition aus per Sichtlinie anklickbar ------------
	{
		int32 Tested = 0;
		for (int32 Ci = 0; Ci < Consoles.Num(); ++Ci)
		{
			UStaticMeshComponent* Console = Consoles[Ci];
			if (!Console)
			{
				continue;
			}
			TArray<USceneComponent*> Parts;
			Console->GetChildrenComponents(true, Parts);
			TMap<FName, const UPrimitiveComponent*> Targets;
			for (USceneComponent* Part : Parts)
			{
				const UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(Part);
				const FName Id = FGECabControls::IdFromComponent(Prim);
				if (!Id.IsNone() && Id != FName(TEXT("SCREEN")) && Prim->IsVisible() && !Targets.Contains(Id))
				{
					Targets.Add(Id, Prim);
				}
			}
			const FVector Eye = Console->GetComponentTransform().TransformPosition(FVector(-32.0, 0.0, 136.0));
			FCollisionQueryParams Params(TEXT("GECheckClick"), true);
			IgnoreAll(Params, CrowdPrims);
			for (const TPair<FName, const UPrimitiveComponent*>& T : Targets)
			{
				++Tested;
				const FVector Target = T.Value->Bounds.Origin;
				FHitResult Hit;
				const bool bHit = World->LineTraceSingleByChannel(Hit, Eye, Eye + (Target - Eye) * 1.3, ECC_Visibility, Params);
				const FName Got = bHit ? FGECabControls::IdFromComponent(Hit.GetComponent()) : NAME_None;
				if (Got != T.Key)
				{
					Add(TEXT("Bedienung"), FString::Printf(TEXT("Pult %d (%s): %s nicht anklickbar, Treffer %s"), Ci + 1,
						Ci == 4 ? TEXT("Leitstand") : TEXT("Fahrstand"), *T.Key.ToString(),
						bHit ? *ShortName(Hit.GetComponent()) : TEXT("nichts")), Target, 70.0f);
				}
			}
		}
		UE_LOG(LogTemp, Log, TEXT("GECheck: %d Bedienelemente geprüft"), Tested);
	}

	// ---- 5. Ersatzmaterialien ---------------------------------------------------------------------------------
	TArray<UMeshComponent*> AllMeshes;
	GetComponents<UMeshComponent>(AllMeshes);
	for (UMeshComponent* M : AllMeshes)
	{
		if (!M->IsVisible())
		{
			continue;
		}
		for (int32 I = 0; I < M->GetNumMaterials(); ++I)
		{
			UMaterialInterface* Mat = M->GetMaterial(I);
			if (!Mat || Mat->GetMaterial()->IsDefaultMaterial())
			{
				Add(TEXT("Material"), FString::Printf(TEXT("%s Slot %d: Ersatzmaterial (%s)"), *ShortName(Cast<UPrimitiveComponent>(M)), I,
					Mat ? *Mat->GetPathName() : TEXT("kein Material")),
					M->Bounds.Origin, 60.0f);
			}
		}
	}

	Out.Sort([](const FGECheckFinding& A, const FGECheckFinding& B) { return A.Severity > B.Severity; });
	UE_LOG(LogTemp, Log, TEXT("GECheck: %d Funde"), Out.Num());
}
