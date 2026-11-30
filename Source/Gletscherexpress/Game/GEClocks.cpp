// Bahnhofsuhren an den Bahnsteigen: Zifferblatt und Gehäuse sind Teil der Bahnsteig-Meshes (build_world.py), die
// Zeiger (Stunde, Minute, roter Sekundenzeiger) setzt Unreal nach der Simulationsuhr (FunicularSim::GetTimeOfDay).
#include "Game/GERailwayActor.h"

#include "Game/GERailwayConst.h"
#include "Game/GEStationClocks.h"

#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"

void AGERailwayActor::BuildStationClocks()
{
	UMaterialInterface* Black = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Materials/MI_KnobBlack.MI_KnobBlack"));
	UMaterialInterface* Red = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Art/Materials/MI_RedPaint.MI_RedPaint"));
	if (!CubeMesh)
	{
		return;
	}
	for (const GEStationClocks::FClock& C : GEStationClocks::Clocks)
	{
		if (!Platforms.IsValidIndex(C.Platform) || !Platforms[C.Platform])
		{
			continue;
		}
		const FTransform Tm = Platforms[C.Platform]->GetComponentTransform();
		// Blender-Koordinaten des Bahnsteig-Meshes -> Unreal (Y gespiegelt), Blickrichtung ebenso
		ClockCenter.Add(Tm.TransformPosition(FVector(C.X, -C.Y, C.Z) * GERailway::CmPerM));
		ClockNormal.Add(Tm.TransformVectorNoScale(FVector(0.0, -C.FacingY, 0.0)).GetSafeNormal());
		for (int32 H = 0; H < 3; ++H)
		{
			ClockHands.Add(AddMeshComponent(SceneRoot, CubeMesh, H == 2 ? Red : Black, FVector::ZeroVector, FRotator::ZeroRotator,
				FVector(0.01f), false));
		}
	}
	UpdateStationClocks();
}

void AGERailwayActor::UpdateStationClocks()
{
	if (ClockCenter.Num() == 0)
	{
		return;
	}
	const double T = FMath::Fmod(Sim->GetTimeOfDay(), 43200.0);          // 12 h
	const double Ang[3] = {T / 43200.0 * 360.0, FMath::Fmod(T, 3600.0) / 3600.0 * 360.0, FMath::Fmod(T, 60.0) / 60.0 * 360.0};
	// Länge, Breite, Abstand vor dem Zifferblatt [cm]; Überstand nach hinten (Gegengewicht)
	const double Len[3] = {17.0, 25.0, 26.0};
	const double Wid[3] = {2.4, 1.6, 0.6};
	const double Off[3] = {0.8, 1.4, 2.0};
	const double Tail[3] = {3.0, 4.0, 7.0};
	for (int32 C = 0; C < ClockCenter.Num(); ++C)
	{
		const FVector N = ClockNormal[C];
		const FVector Up = FVector::UpVector;
		const FVector Right = FVector::CrossProduct(N, Up).GetSafeNormal();    // rechts aus Sicht des Betrachters
		for (int32 H = 0; H < 3; ++H)
		{
			UStaticMeshComponent* Hand = ClockHands.IsValidIndex(C * 3 + H) ? ClockHands[C * 3 + H].Get() : nullptr;
			if (!Hand)
			{
				continue;
			}
			const double A = FMath::DegreesToRadians(Ang[H]);
			const FVector D = Up * FMath::Cos(A) + Right * FMath::Sin(A);
			const FVector Center = ClockCenter[C] + N * Off[H] + D * (0.5 * (Len[H] - Tail[H]));
			Hand->SetWorldLocationAndRotation(Center, FRotationMatrix::MakeFromXZ(N, D).Rotator());
			Hand->SetWorldScale3D(FVector(0.004, Wid[H] / 100.0, (Len[H] + Tail[H]) / 100.0));
		}
	}
}
