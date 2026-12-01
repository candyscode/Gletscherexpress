// Ausstattung aus Fab-Paketen (nicht im Git, siehe Docs/Lizenzen.md): NY-Subway-Automaten in der Talstation,
// Quixel-Lagerhallenteile in der Maschinenhalle, Abziehbilder (Wasser-/Schmutzfahnen im Tunnel, Matsch an Eingängen).
// Fehlt ein Paket, wird der Teil übersprungen. Abschaltbar mit -GENoProps.
#include "Game/GERailwayActor.h"

#include "Game/GERailwayConst.h"

#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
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
}
