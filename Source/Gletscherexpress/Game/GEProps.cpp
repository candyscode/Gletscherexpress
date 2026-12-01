// Ausstattung aus Fab-Paketen (nicht im Git, siehe Docs/Lizenzen.md): NY-Subway-Automaten in der Talstation,
// Quixel-Lagerhallenteile in der Maschinenhalle, Abziehbilder (Wasser-/Schmutzfahnen im Tunnel, Matsch an Eingängen).
// Außen an den Aufstellpunkten aus build_world.py (GEPropSpots.h): City-Sample-Autos und Bus am Parkplatz Tal,
// Megaplant-Fichten, Motorschlitten der Pistenrettung an der Bergstation.
// Fehlt ein Paket, wird der Teil übersprungen. Abschaltbar mit -GENoProps.
#include "Game/GERailwayActor.h"

#include "Game/GEPropSpots.h"
#include "Game/GERockData.h"
#include "Game/GERailwayConst.h"

#include "Components/DecalComponent.h"
#include "Components/InstancedSkinnedMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"

namespace
{
const TCHAR* Subway = TEXT("/Game/NY_Subway/Meshes/");
const TCHAR* Ware = TEXT("/Game/Scene_Warehouse/Assets/MS/3D/");
const TCHAR* Decals = TEXT("/Game/Scene_Warehouse/Assets/MS/Decals/");
}

UStaticMeshComponent* AGERailwayActor::PlaceProp(const FString& Path, const FVector& World, double Yaw, double Scale, bool bCollision)
{
	FString Full = Path;
	if (!Full.Contains(TEXT(".")))
	{
		Full += TEXT(".") + FPaths::GetBaseFilename(Path);
	}
	UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Full);
	if (!Mesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("GEProps: fehlt %s"), *Full);
		return nullptr;
	}
	UStaticMeshComponent* C = AddMeshComponent(SceneRoot, Mesh, nullptr, FVector::ZeroVector, FRotator::ZeroRotator, FVector(Scale), bCollision);
	C->SetWorldLocationAndRotation(World, FRotator(0.0, Yaw, 0.0));
	return C;
}

void AGERailwayActor::PlaceDecal(const FString& Name, const FVector& World, const FRotator& Rot, const FVector& SizeCm)
{
	// Quixel-Decals liegen je in einem eigenen Ordner: MI_Decal_Leak_Grime_01_A -> Decals/Decal_Leak_Grime_01/
	FString Folder = Name;
	Folder.RemoveFromStart(TEXT("MI_"));
	if (Folder.Len() > 2 && Folder[Folder.Len() - 2] == TCHAR('_') && FChar::IsUpper(Folder[Folder.Len() - 1]))
	{
		Folder.LeftChopInline(2);
	}
	UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s%s/%s.%s"), Decals, *Folder, *Name, *Name));
	if (!Mat)
	{
		UE_LOG(LogTemp, Warning, TEXT("GEProps: Decal fehlt %s"), *Name);
		return;
	}
	UDecalComponent* D = NewObject<UDecalComponent>(this);
	D->SetupAttachment(SceneRoot);
	D->SetDecalMaterial(Mat);
	D->DecalSize = SizeCm * 0.5;            // halbe Ausdehnung
	D->RegisterComponent();
	D->SetWorldLocationAndRotation(World, Rot);
	D->SetFadeScreenSize(0.002f);
	PropDecals.Add(D);
}

void AGERailwayActor::BuildProps()
{
	using namespace GERailway;
	if (FParse::Param(FCommandLine::Get(), TEXT("GENoProps")))
	{
		return;
	}
	const FVector F = TrackForward();
	const FVector OTal = TrackPoint(0.0, 0.0, 0.0);
	// Blender-Koordinaten (Ursprung Haltepunkt Tal, waagrecht) -> Welt; Blender +Y = Unreal -Y
	auto T = [&](double X, double Yb, double Z) { return OTal + FVector(X, -Yb, Z) * CmPerM; };

	// --- Talstation: Kassenhalle (Fassade xe .. Schranken xg) und Warteraum (xg .. Glasfront) ---
	{
		const double X0 = TalHallU0 * F.X;
		const double Zb = TalHallU0 * F.Z + StepAboveRail;
		const double Xe = X0 - TalEntrD;
		const double Xg = X0 - TalGateX;
		// Fahrkartenautomaten an der rechten Wand zwischen Kasse und Schranken, Blick in die Halle (Blender -Y)
		for (const double Dx : {12.8, 14.15})
		{
			PlaceProp(FString(Subway) + TEXT("SM_RSG_Subway_Ticket_Vending_01"), T(Xe + Dx, TalEntrY1 - 0.34, Zb), PropYawWall, 1.0, true);
		}
		// Getränkeautomat im Warteraum an der rechten Wand hinter den Bänken
		PlaceProp(FString(Subway) + TEXT("SM_RSG_Subway_Vending_Machine_Water"), T(Xg + 6.9, TalEntrY1 - 0.5, Zb), PropYawWall, 1.0, true);
		// Matsch- und Schmutzspuren an den Eingängen (Skischuhe), Kassenhalle Boden
		const FRotator Down(-90.0, 0.0, 0.0);
		PlaceDecal(TEXT("MI_Decal_Stain_Mud_01_A"), T(Xe + 4.2, 6.2, Zb), Down, FVector(60.0, 300.0, 240.0));
		PlaceDecal(TEXT("MI_Decal_Stain_Mud_01_B"), T(Xe + 4.0, 1.6, Zb), Down, FVector(60.0, 280.0, 220.0));
		PlaceDecal(TEXT("MI_Decal_Stain_Mud_01_C"), T(Xg - 0.8, 7.2, Zb), Down, FVector(60.0, 260.0, 300.0));
	}

	// --- Maschinenhalle (Hallenboden zf, Hallenanfang x0, Wände Blender-Y -5,0 / 8,2; Weg zum Leitstand Y 6,15–8,05) ---
	{
		const double X0 = TalHallEnd * F.X;
		const double Zf = TalHallEnd * F.Z + StepAboveRail;
		// Palettenregal (Bauteile A–H teilen sich den Ursprung) mit Kartons und Kanister
		const FVector Rack = T(X0 + 1.6, 2.5, Zf);
		for (const TCHAR* Part : {TEXT("A"), TEXT("B"), TEXT("C"), TEXT("D"), TEXT("E"), TEXT("F"), TEXT("G"), TEXT("H")})
		{
			PlaceProp(FString(Ware) + TEXT("Ind_War_Pallet_Shelf_Metal_Modular_01/SM_Ind_War_Pallet_Shelf_Metal_Modular_01_") + Part, Rack, 0.0, 1.0, true);
		}
		// Holzpaletten über Vorder- und Hinterholm (das Regal hat keine Fachböden), Oberkante +14 cm
		for (const double Lz : {41.0, 135.0})
		{
			PlaceProp(FString(Ware) + TEXT("Ind_War_Storage_Pallet_Wood_Worn_04/SM_Ind_War_Storage_Pallet_Wood_Worn_04"), Rack + FVector(0.0, 0.0, Lz), 0.0, 1.0, false);
		}
		for (int32 K = 0; K < 2; ++K)
		{
			PlaceProp(FString(Ware) + TEXT("Ind_War_Storage_Box_Cardboard_S_05/SM_Ind_War_Storage_Box_Cardboard_S_05"),
				Rack + FVector(-35.0 + K * 62.0, 0.0, 55.0), 8.0 * K, 1.0, false);
			PlaceProp(FString(Ware) + TEXT("Ind_War_Storage_Box_Cardboard_S_05/SM_Ind_War_Storage_Box_Cardboard_S_05"),
				Rack + FVector(-30.0 + K * 58.0, 2.0, 69.0), -6.0 * K, 1.0, false);
		}
		PlaceProp(FString(Ware) + TEXT("Ind_War_Container_Jerrycan_Metal_Red_03/SM_Ind_War_Container_Jerrycan_Metal_Red_03"),
			Rack + FVector(10.0, 0.0, 149.0), 20.0, 1.0, false);
		PlaceProp(FString(Ware) + TEXT("Ind_Aba_Box_Dusty_Metal_Pristine_01/SM_Ind_Aba_Box_Dusty_Metal_Pristine_01"),
			Rack + FVector(-40.0, 0.0, 149.0), 0.0, 1.0, false);
		// Fässer (Öl, Hydraulik) neben dem Regal
		PlaceProp(FString(Ware) + TEXT("Ind_Aba_Storage_Barrel_Metal_Blue_01/SM_Ind_Aba_Storage_Barrel_Metal_Blue_01"), T(X0 + 4.6, 2.2, Zf), 0.0, 1.0, true);
		PlaceProp(FString(Ware) + TEXT("Ind_Aba_Storage_Barrel_Metal_Green_01/SM_Ind_Aba_Storage_Barrel_Metal_Green_01"), T(X0 + 5.25, 2.45, Zf), 40.0, 1.0, true);
		PlaceProp(FString(Ware) + TEXT("Ind_Fac_Container_Drum_Metal_Worn_01/SM_Ind_Fac_Container_Drum_Metal_Worn_01"), T(X0 + 4.85, 3.05, Zf), 110.0, 1.0, true);
		// Sackkarre am Rolltor, Stehleiter auf der linken Seite
		const FVector Truck = T(X0 + 10.6, 5.4, Zf);
		for (const TCHAR* Part : {TEXT("A"), TEXT("B"), TEXT("C")})
		{
			PlaceProp(FString(Ware) + TEXT("Ind_War_Equipment_Handtruck_Metal_Worn_02/SM_Ind_War_Equipment_Handtruck_Metal_Worn_02_") + Part, Truck, 70.0, 1.0, true);
		}
		PlaceProp(FString(Ware) + TEXT("Ind_War_Equipment_Ladder_Metal_03/SM_Ind_War_Equipment_Ladder_Metal_03"), T(X0 + 6.0, -2.3, Zf), 90.0, 1.0, true);
		// Bodenflecken, Gummimatte vor der Leitstandtür, Schmutzfahnen an der weißen Wand
		const FRotator Down(-90.0, 0.0, 0.0);
		PlaceDecal(TEXT("MI_Decal_Mat_Rubber_Worn_01_A"), T(X0 + 12.0, 7.4, Zf), Down, FVector(40.0, 120.0, 100.0));
		PlaceDecal(TEXT("MI_Decal_Stain_Mud_01_B"), T(X0 + 10.6, 7.0, Zf), Down, FVector(40.0, 300.0, 250.0));
		PlaceDecal(TEXT("MI_Decal_Patch_Concrete_01_A"), T(X0 + 3.0, 4.5, Zf), Down, FVector(40.0, 260.0, 200.0));
		PlaceDecal(TEXT("MI_Decal_Crack_Asphalt_01_A"), T(X0 + 7.5, 3.2, Zf), Down, FVector(40.0, 300.0, 120.0));
		// Wand links (Blender-Y -5,0 = Unreal +Y): Projektion nach +Y
		PlaceDecal(TEXT("MI_Decal_Leak_Grime_01_A"), T(X0 + 14.0, -4.9, Zf + 3.0), FRotator(0.0, 90.0, 0.0), FVector(40.0, 180.0, 400.0));
		PlaceDecal(TEXT("MI_Decal_Leak_Grime_02_A"), T(X0 + 2.5, -4.9, Zf + 4.0), FRotator(0.0, 90.0, 0.0), FVector(40.0, 160.0, 350.0));
	}

	// --- Tunnel: Wasser- und Kalkfahnen an den Röhrenwänden (unregelmäßig, beide Seiten) ---
	{
		const double L = Sim->GetParams().TrackLength;
		FRandomStream Rng(3786);
		int32 N = 0;
		for (double U = 70.0; U < L - 70.0; U += Rng.FRandRange(22.0, 48.0))
		{
			if (U < MachineHallEnd + 4.0 || U > L - BergCavernStart - 4.0 || IsLoopZone(U))
			{
				continue;
			}
			const bool bCorr = IsCorrugated(U, L);
			const double Cy = bCorr ? 0.5 : 0.55, Ch = bCorr ? 1.7 : 1.55, R = bCorr ? 2.85 : 2.95;
			const double H = Rng.FRandRange(2.0, 3.2);
			const double Half = FMath::Sqrt(FMath::Max(R * R - (H - Ch) * (H - Ch), 0.0));
			const bool bStair = Rng.FRand() < 0.5;
			const double Lat = bStair ? -(Cy + Half) : (Half - Cy);
			// Decal-X zeigt in die Wand (Unreal Y-Richtung der Wand), kurze Tiefe: der Zug bleibt außerhalb des Kastens
			const FRotator Rot(0.0, bStair ? -90.0 : 90.0, 0.0);
			const TCHAR* Name = (N % 3 == 0) ? TEXT("MI_Decal_Leak_Grime_01_A") : ((N % 3 == 1) ? TEXT("MI_Decal_Leak_Grime_02_A") : TEXT("MI_Decal_Leak_Grime_01_B"));
			PlaceDecal(Name, TrackPoint(U, Lat, H), Rot, FVector(50.0, Rng.FRandRange(120.0, 220.0), Rng.FRandRange(220.0, 380.0)));
			++N;
		}
		UE_LOG(LogTemp, Log, TEXT("GEProps: %d Tunnel-Abziehbilder, %d gesamt"), N, PropDecals.Num());
	}
	BuildPropSpots();
	BuildTunnelCables();
	BuildRocks();
}

void AGERailwayActor::BuildRocks()
{
	// Felsen, Eisklippen und Schneehaufen um die Bergstation (Plätze: Scripts/blender/build_rocks.py -> GERockData.h).
	// Je Modell eine Instanzkomponente; Neigung nach der Geländenormalen, um einen Anteil der Modellhöhe eingesenkt.
	// Sichtbar wie die Lifte nur, solange die Kamera draußen ist (SkiIsm).
	using namespace GERailway;
	const FString AW = TEXT("/Game/AutomotiveWinterScene/Megascans/3D_Assets/");
	const FString MS = TEXT("/Game/Fab/Megascans/3D/");
	auto Ms = [&MS](const TCHAR* Folder, const TCHAR* Id)
	{
		return MS + Folder + TEXT("/Raw/") + Id + TEXT("_tier_0/StaticMeshes/") + Id + TEXT("_tier_0");
	};
	struct FRockMesh { FString Path; double HeightCm; double YawOffset; };
	const TArray<FRockMesh> Meshes = {
		{AW + TEXT("Quarry_Cliff_01/SM_Quarry_Cliff_01"), 138.0, RockFaceYaw},
		{AW + TEXT("Quarry_Cliff_02/SM_Quarry_Cliff_02"), 661.0, RockFaceYaw},
		{AW + TEXT("Quarry_Cliff_03/SM_Quarry_Cliff_03"), 436.0, RockFaceYaw},
		{AW + TEXT("Rock_Assembly_01/SM_Rock_Assembly_01"), 238.0, RockFaceYaw},
		{AW + TEXT("Outcrop_01/SM_Outcrop_01"), 155.0, RockFaceYaw},
		{AW + TEXT("Quarry_Outcrop_01/SM_Quarry_Outcrop_01"), 95.0, RockFaceYaw},
		{Ms(TEXT("Granite_Rock_pjEr1"), TEXT("pjEr1")), 74.0, 0.0},
		{Ms(TEXT("Icelandic_Rock_skjsL"), TEXT("skjsL")), 87.0, 0.0},
		{Ms(TEXT("Icelandic_Boulder_sjbv4"), TEXT("sjbv4")), 58.0, 0.0},
		{AW + TEXT("Rock_Assembly_02/SM_Rock_Assembly_02"), 97.0, 0.0},
		{AW + TEXT("Rock_Assembly_03/SM_Rock_Assembly_03"), 91.0, 0.0},
		{AW + TEXT("Ice_Cliff_01/SM_Ice_Cliff_01"), 445.0, IceFaceYaw},
		{AW + TEXT("Ice_Cliff_02/SM_Ice_Cliff_02"), 614.0, IceFaceYaw},
		{AW + TEXT("Ice_Cliff_03/SM_Ice_Cliff_03"), 508.0, IceFaceYaw},
		{Ms(TEXT("Ice_Cliff_uhprdg2fa"), TEXT("uhprdg2fa")), 614.0, IceFaceYaw},
		{Ms(TEXT("Snow_Pile_xemmbh2qx"), TEXT("xemmbh2qx")), 49.0, 0.0},
		{Ms(TEXT("Snow_Pile_xeslbfbqx"), TEXT("xeslbfbqx")), 107.0, 0.0},
		{Ms(TEXT("Snow_Pile_xfsgaggab"), TEXT("xfsgaggab")), 68.0, 0.0},
		{Ms(TEXT("Snow_Pile_xftjadtab"), TEXT("xftjadtab")), 46.0, 0.0},
		{Ms(TEXT("Snow_Embankment_uhqffeyfa"), TEXT("uhqffeyfa")), 97.0, 0.0}};
	TArray<UInstancedStaticMeshComponent*> Ism;
	Ism.SetNumZeroed(Meshes.Num());
	const FVector O = TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
	int32 N = 0;
	// Diagnose -GERockLineup: jedes Modell einmal in einer Reihe im Schneefeld vor der Terrasse (Rundgang 101)
	TArray<TArray<float>> Lineup;
	if (FParse::Param(FCommandLine::Get(), TEXT("GERockLineup")))
	{
		for (int32 K = 0; K < Meshes.Num(); ++K)
		{
			const FVector P = ExitDoorCenter + FVector(-6000.0 + K * 900.0, -4500.0, 0.0);
			FHitResult Hit;
			const FVector Start = P + FVector(0, 0, 20000.0);
			FVector G = P;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Start, P - FVector(0, 0, 20000.0), ECC_Visibility))
			{
				G = Hit.ImpactPoint;
			}
			const FVector B = (G - O) / CmPerM;
			Lineup.Add({float(K), float(B.X), float(-B.Y), float(B.Z), 90.0f, 1.0f, 0.0f, 0.0f, 0.1f});
		}
	}
	TArray<TArray<float>> All;
	if (Lineup.Num() == 0)
	{
		for (const auto& Rr : GERockData::Rocks)
		{
			All.Add(TArray<float>(Rr, 9));
		}
	}
	for (const TArray<float>& R : (Lineup.Num() ? Lineup : All))
	{
		const int32 K = int32(R[0]);
		if (!Meshes.IsValidIndex(K))
		{
			continue;
		}
		if (!Ism[K])
		{
			const FString& Path = Meshes[K].Path;
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *(Path + TEXT(".") + FPaths::GetBaseFilename(Path)));
			if (!Mesh)
			{
				UE_LOG(LogTemp, Warning, TEXT("GEProps: fehlt %s"), *Path);
				Ism[K] = nullptr;
				continue;
			}
			UInstancedStaticMeshComponent* C = NewObject<UInstancedStaticMeshComponent>(this);
			C->SetupAttachment(SceneRoot);
			C->SetStaticMesh(Mesh);
			C->SetMobility(EComponentMobility::Movable);
			C->SetLightingChannels(true, true, false);       // Sonne nur draußen (Kanal 1)
			if (K >= RockIceFirst)
			{
				// Megascans-Schneehaufen sind grauer Straßenschnee -> eigener Schnee (MI_SnowPile, CleanSnow); das Eismaterial
				// der Winterszene wird unter unserem Licht fast schwarz -> eigenes Gletschereis (MI_GlacierIce)
				const TCHAR* MatPath = K >= RockSnowFirst ? TEXT("/Game/Art/Materials/MI_SnowPile.MI_SnowPile")
					: TEXT("/Game/Art/Materials/MI_GlacierIce.MI_GlacierIce");
				if (UMaterialInterface* Snow = LoadObject<UMaterialInterface>(nullptr, MatPath))
				{
					for (int32 Slot = 0; Slot < Mesh->GetStaticMaterials().Num(); ++Slot)
					{
						C->SetMaterial(Slot, Snow);
					}
				}
			}
			C->RegisterComponent();
			C->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
			SkiIsm.Add(C);
			Ism[K] = C;
		}
		const double Scale = R[5];
		const double Nx = R[6], Ny = -R[7];                    // Blender-Normale -> Unreal (Y gespiegelt)
		const FVector Up = FVector(Nx, Ny, FMath::Sqrt(FMath::Max(1.0 - Nx * Nx - Ny * Ny, 0.05))).GetSafeNormal();
		const double YawRad = FMath::DegreesToRadians(-R[4] + Meshes[K].YawOffset);
		const FVector Dir(FMath::Cos(YawRad), FMath::Sin(YawRad), 0.0);
		const FRotator Rot = FRotationMatrix::MakeFromZX(Up, Dir).Rotator();
		const double Sink = R[8] * Meshes[K].HeightCm * Scale;
		const FVector P = O + FVector(R[1], -R[2], R[3]) * CmPerM - Up * Sink;
		Ism[K]->AddInstance(FTransform(Rot, P, FVector(Scale)), true);
		++N;
	}
	UE_LOG(LogTemp, Log, TEXT("GEProps: %d Felsen/Eisklippen/Schneehaufen"), N);
}

void AGERailwayActor::BuildTunnelCables()
{
	// Kabelträger und Kabelbündel (Fab „Metro Maintenance Station“) an der Röhrenwand der Gleisseite (gegenüber der
	// Wartungstreppe), in Höhe 2,5 m dem Röhrenquerschnitt folgend geneigt. Mesh: Rückseite bei X = 0 (Wand), Teile
	// ragen nach -X; Länge entlang -Y (Halter 2,5 m, Kabel 3,3 m).
	using namespace GERailway;
	UStaticMesh* HolderMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/MetroMaintenanceStation/Assets/Props/SM_TunnelWireHolders.SM_TunnelWireHolders"));
	UStaticMesh* WireMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/MetroMaintenanceStation/Assets/Props/SM_Wires_01.SM_Wires_01"));
	if (!HolderMesh || !WireMesh)
	{
		return;
	}
	auto MakeIsm = [this](UStaticMesh* Mesh)
	{
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this);
		Ism->SetupAttachment(SceneRoot);
		Ism->SetStaticMesh(Mesh);
		Ism->SetMobility(EComponentMobility::Movable);
		Ism->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Ism->SetCollisionResponseToAllChannels(ECR_Ignore);
		Ism->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Ism->RegisterComponent();
		Ism->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		PropIsm.Add(Ism);
		return Ism;
	};
	UInstancedStaticMeshComponent* Holders = MakeIsm(HolderMesh);
	UInstancedStaticMeshComponent* Wires = MakeIsm(WireMesh);
	const double L = Sim->GetParams().TrackLength;
	auto InTube = [this, L](double U) { return U > MachineHallEnd + 4.0 && U < L - BergCavernStart - 4.0 && !IsLoopZone(U); };
	const double H = CableHeight;
	auto Place = [&](UInstancedStaticMeshComponent* Ism, double Step, double Len)
	{
		for (double U = MachineHallEnd + 4.5; U + Len < L; U += Step)
		{
			if (!InTube(U) || !InTube(U + Len) || IsCorrugated(U, L) != IsCorrugated(U + Len, L))
			{
				continue;
			}
			const bool bCorr = IsCorrugated(U, L);
			const double Cy = bCorr ? 0.5 : 0.55, Ch = bCorr ? 1.7 : 1.55, R = bCorr ? 2.85 : 2.95;
			const double Half = FMath::Sqrt(FMath::Max(R * R - (H - Ch) * (H - Ch), 0.0));
			const FVector P = TrackPoint(U, Half - Cy, H);
			const FVector Fwd = (TrackPoint(U + 1.0, 0.0, 0.0) - TrackPoint(U, 0.0, 0.0)).GetSafeNormal();
			const FVector Right = (TrackPoint(U, 1.0, 0.0) - TrackPoint(U, 0.0, 0.0)).GetSafeNormal();
			const FVector Up = (TrackPoint(U, 0.0, 1.0) - TrackPoint(U, 0.0, 0.0)).GetSafeNormal();
			const FVector Out = (Right * Half + Up * (H - Ch)).GetSafeNormal();     // Wandnormale nach außen
			const FMatrix M = FRotationMatrix::MakeFromXY(Out, -Fwd);
			Ism->AddInstance(FTransform(M.Rotator(), P), true);
		}
	};
	Place(Holders, 2.5, 2.5);
	Place(Wires, 3.3, 3.3);
	UE_LOG(LogTemp, Log, TEXT("GEProps: Kabeltrasse %d Halter, %d Kabelstücke"), Holders->GetInstanceCount(), Wires->GetInstanceCount());
}

void AGERailwayActor::BuildPropSpots()
{
	using namespace GERailway;
	// Fahrzeuge aus City Sample Vehicles: Karosserie ohne Räder + vier Räder (liegen im Mesh schon an ihrem Platz)
	struct FVeh { const TCHAR* Folder; const TCHAR* Tag; };
	// Modelle 02/03/12/13 sind New Yorker Taxi-/Polizei-Limousinen (Lackierung in der Textur) -> nicht verwendet
	static const FVeh Cars[] = {
		{TEXT("vehicle05_Car"), TEXT("vehCar_vehicle05")}, {TEXT("vehicle06_Car"), TEXT("vehCar_vehicle06")},
		{TEXT("vehicle07_Car"), TEXT("vehCar_vehicle07")}, {TEXT("vehicle01_Van"), TEXT("vehVan_vehicle01")},
		{TEXT("vehicle06_Car"), TEXT("vehCar_vehicle06")}, {TEXT("vehicle05_Car"), TEXT("vehCar_vehicle05")},
		{TEXT("vehicle07_Car"), TEXT("vehCar_vehicle07")}, {TEXT("vehicle01_Van"), TEXT("vehVan_vehicle01")},
		{TEXT("vehicle06_Car"), TEXT("vehCar_vehicle06")}};
	static const FVeh Bus = {TEXT("vehicle10_Bus"), TEXT("vehBus_vehicle10")};
	// Lackfarbe: M_Veh_CarPaint liest „Paint Var Lookup“ aus Custom Primitive Data 0 (Zeile im Farbverlauf)
	auto PlaceVehicle = [this](const FVeh& V, const FVector& P, double Yaw, float Paint)
	{
		const FString Dir = FString::Printf(TEXT("/Game/CitySampleVehicles/%s/Mesh/"), V.Folder);
		UStaticMeshComponent* Body = PlaceProp(Dir + TEXT("SM_") + V.Tag + TEXT("_No_Wheel"), P, Yaw, 1.0, true);
		if (!Body)
		{
			return 0;
		}
		Body->SetCustomPrimitiveDataFloat(0, Paint);
		Body->ComponentTags.Add(TEXT("GEResting"));   // ruht auf den Rädern (Prüflauf)
		for (const TCHAR* W : {TEXT("Front_L"), TEXT("Front_R"), TEXT("Rear_L"), TEXT("Rear_R")})
		{
			PlaceProp(Dir + FString::Printf(TEXT("SM_Wheel_%s_%s"), W, V.Tag), P, Yaw, 1.0, false);
		}
		return 1;
	};
	// Fichten (Megaplant, wie der Wald) nach Höhe auf die Varianten A–D verteilt
	static const TCHAR* SprucePaths[] = {
		TEXT("/Game/Megaplant_Library/Tree_Norway_Spruce/Tree_Norway_Spruce_01/Tree_Norway_Spruce_01_A.Tree_Norway_Spruce_01_A"),
		TEXT("/Game/Megaplant_Library/Tree_Norway_Spruce/Tree_Norway_Spruce_01/Tree_Norway_Spruce_01_B.Tree_Norway_Spruce_01_B"),
		TEXT("/Game/Megaplant_Library/Tree_Norway_Spruce/Tree_Norway_Spruce_01/Tree_Norway_Spruce_01_C.Tree_Norway_Spruce_01_C"),
		TEXT("/Game/Megaplant_Library/Tree_Norway_Spruce/Tree_Norway_Spruce_01/Tree_Norway_Spruce_01_D.Tree_Norway_Spruce_01_D")};
	static const double SpruceHeight[] = {26.8, 21.2, 16.1, 6.5};
	TArray<FTransform> SpruceT[4];
	const FVector Frames[2] = {TrackPoint(0.0, 0.0, 0.0), TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0)};
	// Einfache Modelle (Art 4–8): Gierwinkel 0 = Vorderseite blickt nach Blender +Y (= Unreal -Y)
	struct FSimple { const TCHAR* Path; double YawOffset; double ZOffsetCm; };
	static const FSimple Simple[] = {
		{TEXT("/Game/Fab/Modern_Slatted_Wooden_Bench/outdoor_bench/StaticMeshes/outdoor_bench"), BenchYaw, 0.0},
		{TEXT("/Game/Fab/Nelson_Bench/nelson_bench_glb/StaticMeshes/nelson_bench_glb"), 0.0, 0.0},
		{TEXT("/Game/Fab/Snow_covered_sign_scan/snow_covered_sign_scan/StaticMeshes/snow_covered_sign_scan"), 0.0, -2.0},
		{TEXT("/Game/Fab/Megascans/3D/Industrial_Junkyard_Storage_Pallet_Wood_Tarp_xiwcfassc/Raw/xiwcfassc_tier_0/StaticMeshes/xiwcfassc_tier_0"), 0.0, 0.0},
		{TEXT("/Game/MetroMaintenanceStation/Assets/Props/SM_FuseBox"), FuseBoxYaw, 7.0}};
	int32 NCars = 0, NSled = 0, NSimple = 0;
	for (const GEPropSpots::FSpot& S : GEPropSpots::Spots)
	{
		FVector P;
		double Yaw = -S.Yaw;                             // Blender-Gierwinkel -> Unreal (Y gespiegelt)
		if (S.Frame >= 2)
		{
			// Bahnsteig-Mesh (wie die Bahnhofsuhren): Mesh-Koordinaten, Blender +Y = Unreal -Y
			const int32 Pi = S.Frame - 2;
			if (!Platforms.IsValidIndex(Pi) || !Platforms[Pi])
			{
				continue;
			}
			const FTransform Tm = Platforms[Pi]->GetComponentTransform();
			P = Tm.TransformPosition(FVector(S.X, -S.Y, S.Z) * CmPerM);
			Yaw += Tm.Rotator().Yaw;
		}
		else
		{
			P = Frames[S.Frame] + FVector(S.X, -S.Y, S.Z) * CmPerM;
		}
		if (S.Kind >= 4 && S.Kind < 4 + int32(UE_ARRAY_COUNT(Simple)))
		{
			const FSimple& M = Simple[S.Kind - 4];
			NSimple += PlaceProp(M.Path, P + FVector(0.0, 0.0, M.ZOffsetCm), Yaw + M.YawOffset, 1.0, true) ? 1 : 0;
			continue;
		}
		switch (S.Kind)
		{
		case 0:
		{
			// Lackfarben im Verlauf CarPaint_Gradient: Silber, Schwarz, Dunkelgrau, Dunkelblau, Dunkelrot (0,09–0,34 = Taxigelb)
			static const float Paints[] = {0.04f, 0.04f, 0.45f, 0.45f, 0.65f, 0.80f, 0.87f};
			const int32 Pi = int32(FMath::Frac(float(S.X * 0.137 + S.Y * 0.311)) * UE_ARRAY_COUNT(Paints)) % UE_ARRAY_COUNT(Paints);
			NCars += PlaceVehicle(Cars[FMath::Clamp(int32(S.Param), 0, int32(UE_ARRAY_COUNT(Cars)) - 1)], P, Yaw, Paints[Pi]);
			break;
		}
		case 3:
			NCars += PlaceVehicle(Bus, P, Yaw, BusPaint);
			break;
		case 1:
		{
			int32 Best = 0;
			for (int32 K = 1; K < 4; ++K)
			{
				if (FMath::Abs(FMath::Loge(S.Param / SpruceHeight[K])) < FMath::Abs(FMath::Loge(S.Param / SpruceHeight[Best])))
				{
					Best = K;
				}
			}
			SpruceT[Best].Add(FTransform(FRotator(0.0, Yaw, 0.0), P, FVector(S.Param / SpruceHeight[Best])));
			break;
		}
		case 2:
			// Modell: Länge entlang Y, Unterkante 49 cm über dem Ursprung
			if (PlaceProp(TEXT("/Game/Fab/Ski_Patrol_Snowmobile_MEDPOLY/ski_patrol_snowmobile_medpoly/StaticMeshes/ski_patrol_snowmobile_medpoly"),
				P - FVector(0.0, 0.0, 49.0), Yaw + SnowmobileYaw, 1.0, true))
			{
				++NSled;
			}
			break;
		default:
			break;
		}
	}
	for (int32 K = 0; K < 4; ++K)
	{
		if (SpruceT[K].Num() == 0)
		{
			continue;
		}
		USkeletalMesh* M = LoadObject<USkeletalMesh>(nullptr, SprucePaths[K]);
		if (!M)
		{
			continue;
		}
		UInstancedSkinnedMeshComponent* Iskm = NewObject<UInstancedSkinnedMeshComponent>(this);
		Iskm->SetupAttachment(SceneRoot);
		Iskm->SetSkinnedAsset(M);
		Iskm->SetMobility(EComponentMobility::Movable);
		Iskm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Iskm->RegisterComponent();
		Iskm->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
		TArray<int32> Anim;
		Anim.Init(0, SpruceT[K].Num());
		Iskm->AddInstances(SpruceT[K], Anim, false, true);
		PropSkinned.Add(Iskm);
	}
	UE_LOG(LogTemp, Log, TEXT("GEProps: %d Fahrzeuge, %d Motorschlitten, %d Fichten-Gruppen, %d weitere Modelle"), NCars, NSled,
		PropSkinned.Num(), NSimple);
}
