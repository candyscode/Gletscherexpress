// Skigebiet an der Bergstation: Lifte nach OpenStreetMap (Stützen, Seile, Stationen als SM_SkiLifts, erzeugt von
// Scripts/blender/build_skiarea.py) und fahrende Gondeln, Sessel und Schleppbügel entlang der Seilschleifen aus
// GESkiLiftData.h. Läuft nur, solange die Kamera draußen ist (OutsideBlend).
#include "Game/GERailwayActor.h"

#include "Game/GERailwayConst.h"
#include "Game/GEForestData.h"
#include "Game/GESkiLiftData.h"

#include "Algo/BinarySearch.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"

namespace
{
FVector SkiPoint(const FVector& Origin, int32 I)
{
	const double* P = GESkiLiftData::Points[I];
	return Origin + FVector(P[0], -P[1], P[2]) * GERailway::CmPerM;    // Blender +Y = Unreal -Y
}
}

void AGERailwayActor::BuildForest()
{
	// Wald um die Talstation (Scripts/blender/build_forest.py): verschneite Fichten als Instanzen eines 1-m-Baums
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_Conifer.SM_Conifer"));
	if (!Mesh || FParse::Param(FCommandLine::Get(), TEXT("GENoForest")))
	{
		return;
	}
	UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this);
	Ism->SetupAttachment(SceneRoot);
	Ism->SetStaticMesh(Mesh);
	Ism->SetMobility(EComponentMobility::Movable);
	Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ism->SetLightingChannels(true, true, false);
	Ism->RegisterComponent();
	Ism->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
	const FVector Origin = TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
	TArray<FTransform> T;
	T.Reserve(UE_ARRAY_COUNT(GEForestData::Trees));
	for (const auto& Tr : GEForestData::Trees)
	{
		const FVector P = Origin + FVector(Tr[0], -Tr[1], Tr[2]) * GERailway::CmPerM;
		const float S = Tr[3];
		T.Add(FTransform(FRotator(0.0, Tr[4], 0.0), P, FVector(S * 0.9f, S * 0.9f, S)));
	}
	Ism->AddInstances(T, false, true);
	SkiIsm.Add(Ism);       // hält die Komponente; Sichtbarkeit folgt dem Außenbereich wie die Lifte
	UE_LOG(LogTemp, Log, TEXT("GEForest: %d Bäume"), T.Num());
}

void AGERailwayActor::BuildSkiArea()
{
	BuildForest();
	if (FParse::Param(FCommandLine::Get(), TEXT("GENoSki")))
	{
		return;
	}
	const FVector Origin = TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
	if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_SkiLifts.SM_SkiLifts")))
	{
		SkiLifts = AddMeshComponent(SceneRoot, Mesh, nullptr, FVector::ZeroVector, FRotator::ZeroRotator, FVector::OneVector, false);
		SkiLifts->SetWorldLocationAndRotation(Origin, FRotator::ZeroRotator);
		SkiLifts->SetLightingChannels(true, true, false);
	}
	auto MakeIsm = [this](const TCHAR* Path) -> UInstancedStaticMeshComponent*
	{
		UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, Path);
		if (!Mesh)
		{
			return nullptr;
		}
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this);
		Ism->SetupAttachment(SceneRoot);
		Ism->SetStaticMesh(Mesh);
		Ism->SetMobility(EComponentMobility::Movable);
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetLightingChannels(true, true, false);
		Ism->RegisterComponent();
		Ism->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		SkiIsm.Add(Ism);
		return Ism;
	};
	int32 LiftIndex = 0;
	for (const GESkiLiftData::FLift& L : GESkiLiftData::Lifts)
	{
		FGESkiRun Run;
		Run.Lift = LiftIndex++;
		Run.Arc.Reserve(L.Count);
		double S = 0.0;
		for (int32 I = 0; I < L.Count; ++I)
		{
			if (I > 0)
			{
				S += FVector::Dist(SkiPoint(Origin, L.First + I), SkiPoint(Origin, L.First + I - 1));
			}
			Run.Arc.Add(S);
		}
		Run.Length = S + FVector::Dist(SkiPoint(Origin, L.First), SkiPoint(Origin, L.First + L.Count - 1));   // Schleife schließen
		Run.UpLength = Run.Arc[FMath::Clamp(L.UpCount - 1, 0, L.Count - 1)];
		Run.Count = FMath::Max(1, FMath::RoundToInt32(Run.Length / (L.Spacing * GERailway::CmPerM)));
		switch (L.Kind)
		{
		case 0: Run.Body = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiGondola.SM_SkiGondola")); break;
		case 1: Run.Body = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiChair.SM_SkiChair")); break;
		case 2:
			Run.Body = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiTbar.SM_SkiTbar"));
			Run.Line = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiHanger.SM_SkiHanger"));
			Run.End = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiTbarEnd.SM_SkiTbarEnd"));
			break;
		default:
			Run.Body = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiPlatter.SM_SkiPlatter"));
			Run.Line = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiHanger.SM_SkiHanger"));
			Run.End = MakeIsm(TEXT("/Game/Art/Meshes/SM_SkiPlatterEnd.SM_SkiPlatterEnd"));
			break;
		}
		if (Run.Line)
		{
			Run.Line->SetCastShadow(false);
		}
		SkiRuns.Add(MoveTemp(Run));
	}
	UE_LOG(LogTemp, Log, TEXT("GESki: %d Lifte, %d Bauteil-Gruppen"), SkiRuns.Num(), SkiIsm.Num());
}

void AGERailwayActor::UpdateSkiArea(float DeltaSeconds)
{
	if (SkiRuns.Num() == 0)
	{
		return;
	}
	const bool bOn = OutsideBlend > 0.02f;
	if (bOn != bSkiVisible)
	{
		bSkiVisible = bOn;
		for (UInstancedStaticMeshComponent* Ism : SkiIsm)
		{
			if (Ism)
			{
				Ism->SetVisibility(bOn);
			}
		}
		if (SkiLifts)
		{
			SkiLifts->SetVisibility(bOn);
		}
	}
	SkiTime += DeltaSeconds;
	if (!bOn)
	{
		return;
	}
	const FVector Origin = TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
	TArray<FTransform> TBody;
	TArray<FTransform> TLine;
	TArray<FTransform> TEnd;
	for (const FGESkiRun& Run : SkiRuns)
	{
		const GESkiLiftData::FLift& L = GESkiLiftData::Lifts[Run.Lift];
		TBody.Reset();
		TLine.Reset();
		TEnd.Reset();
		const double Step = Run.Length / Run.Count;
		const double Base = FMath::Fmod(SkiTime * L.Speed * GERailway::CmPerM, Run.Length);
		for (int32 K = 0; K < Run.Count; ++K)
		{
			const double S = FMath::Fmod(Base + K * Step, Run.Length);
			// Abschnitt suchen (letzter: Rückweg vom letzten Punkt zum ersten)
			int32 Lo = Algo::UpperBound(Run.Arc, S) - 1;
			Lo = FMath::Clamp(Lo, 0, L.Count - 1);
			const int32 Hi = Lo + 1 < L.Count ? Lo + 1 : 0;
			const double S0 = Run.Arc[Lo];
			const double S1 = Hi == 0 ? Run.Length : Run.Arc[Hi];
			const double T = S1 > S0 ? (S - S0) / (S1 - S0) : 0.0;
			const FVector A = SkiPoint(Origin, L.First + Lo);
			const FVector B = SkiPoint(Origin, L.First + Hi);
			const FVector P = FMath::Lerp(A, B, T);
			FVector Dir = B - A;
			Dir.Z = 0.0;
			const FRotator Rot(0.0, Dir.IsNearlyZero() ? 0.0 : Dir.Rotation().Yaw, 0.0);
			TBody.Add(FTransform(Rot, P));
			if (Run.Line && Run.End)
			{
				const double* Ga = GESkiLiftData::Points[L.First + Lo];
				const double* Gb = GESkiLiftData::Points[L.First + Hi];
				const double Ground = Origin.Z + FMath::Lerp(Ga[3], Gb[3], T) * GERailway::CmPerM;
				const bool bUp = S <= Run.UpLength;
				// Bergfahrt: Bügel auf Hüfthöhe (T) bzw. Teller zwischen den Beinen; Talfahrt: Zugleine eingezogen
				const double Box = P.Z - 75.0;
				const double EndZ = bUp ? Ground + (L.Kind == 2 ? 125.0 : 131.0) : Box - 30.0;
				const double Len = FMath::Max(30.0, Box - EndZ);
				TLine.Add(FTransform(Rot, FVector(P.X, P.Y, Box), FVector(1.0, 1.0, Len / 100.0)));
				TEnd.Add(FTransform(Rot, FVector(P.X, P.Y, Box - Len)));
			}
		}
		auto Apply = [](UInstancedStaticMeshComponent* Ism, const TArray<FTransform>& T)
		{
			if (!Ism || T.Num() == 0)
			{
				return;
			}
			if (Ism->GetInstanceCount() != T.Num())
			{
				Ism->ClearInstances();
				Ism->AddInstances(T, false, true);
			}
			else
			{
				Ism->BatchUpdateInstancesTransforms(0, T, true, true, true);
			}
		};
		Apply(Run.Body, TBody);
		Apply(Run.Line, TLine);
		Apply(Run.End, TEnd);
	}
}
