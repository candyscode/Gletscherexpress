#include "Game/GERailwayActor.h"

#include "Camera/CameraComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Game/GEFreyPanel.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "RenderDeferredCleanup.h"
#include "Slate/WidgetRenderer.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

// Hinweis Koordinaten: Blender (rechtshändig) +Y wird beim FBX-Import zu Unreal -Y.
// Bahnsteig, Fahrzeugtüren und Wartungstreppe liegen daher auf der Unreal-(-Y)-Seite.
namespace GERailway
{
constexpr double CmPerM = 100.0;
constexpr double SegmentLength = 10.0;   // m, Länge der Tunnel-/Gleismodule
constexpr double TalHallEnd = 36.0;      // m, Portal der Talstation (bergseitig)
constexpr double BergCavernStart = 36.0; // m vor dem Haltepunkt Berg
constexpr double LoopMargin = 15.0;      // m Felskaverne über die Weichen hinaus
constexpr double RopeHeight = 0.085;     // m über Schienenoberkante (auf den Seilrollen)
constexpr double PlatformEdge = 1.30;    // m von Gleismitte
constexpr double StepAboveRail = 0.95;   // m, mittlere Stufenhöhe über der Schienenlinie
constexpr double LightSpacing = 30.0;    // m
constexpr double TrainHalf = 14.5;       // m

double SmoothStep(double T)
{
	const double C = FMath::Clamp(T, 0.0, 1.0);
	return C * C * (3.0 - 2.0 * C);
}

bool IsCorrugated(double X, double L)
{
	return (X > 300.0 && X < 700.0) || (X > L - 700.0 && X < L - 300.0);
}

double DoorCenter(int32 K, int32 Count, double CompartmentLength)
{
	double C = -TrainHalf + (K + 0.5) * CompartmentLength;
	if (K == 0)
	{
		C += 0.35;
	}
	else if (K == Count - 1)
	{
		C -= 0.35;
	}
	return C;
}

const FVector HiddenScale(0.0001, 0.0001, 0.0001);
} // namespace GERailway

AGERailwayActor::AGERailwayActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Sim = MakeUnique<gex::FunicularSim>();

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> RopeFinder(TEXT("/Game/Art/Materials/MI_RopeSteel.MI_RopeSteel"));
	RopeMaterial = RopeFinder.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> ScreenFinder(TEXT("/Game/Art/Materials/M_ScreenRT.M_ScreenRT"));
	ScreenMaterial = ScreenFinder.Object;
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> BezelFinder(TEXT("/Game/Art/Materials/MI_FrameBlack.MI_FrameBlack"));
	BezelMaterial = BezelFinder.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> PlaneFinder(TEXT("/Engine/BasicShapes/Plane.Plane"));
	PlaneMesh = PlaneFinder.Object;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	CubeMesh = CubeFinder.Object;

	TunnelBoredIsm = CreateIsm(TEXT("TunnelBored"), TEXT("/Game/Art/Meshes/SM_TunnelBored.SM_TunnelBored"));
	TunnelCorrIsm = CreateIsm(TEXT("TunnelCorrugated"), TEXT("/Game/Art/Meshes/SM_TunnelCorrugated.SM_TunnelCorrugated"));
	TunnelLoopIsm = CreateIsm(TEXT("TunnelLoop"), TEXT("/Game/Art/Meshes/SM_TunnelLoop.SM_TunnelLoop"));
	LoopPortalIsm = CreateIsm(TEXT("LoopPortal"), TEXT("/Game/Art/Meshes/SM_LoopPortal.SM_LoopPortal"));
	TrackIsm = CreateIsm(TEXT("Track"), TEXT("/Game/Art/Meshes/SM_TrackSingle.SM_TrackSingle"));
	StairIsm = CreateIsm(TEXT("Stairs"), TEXT("/Game/Art/Meshes/SM_StairRun.SM_StairRun"));
	FlightIsm = CreateIsm(TEXT("PlatformFlights"), TEXT("/Game/Art/Meshes/SM_PlatformFlight.SM_PlatformFlight"));
	GatePostIsm = CreateIsm(TEXT("GatePosts"), TEXT("/Game/Art/Meshes/SM_PlatformGate.SM_PlatformGate"));
	GateArmIsm = CreateIsm(TEXT("GateArms"), TEXT("/Game/Art/Meshes/SM_GateArm.SM_GateArm"));
	TrainDoorIsm = CreateIsm(TEXT("TrainDoors"), TEXT("/Game/Art/Meshes/SM_TrainDoor.SM_TrainDoor"));
	RopeIsm = CreateIsm(TEXT("Rope"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), false);
	if (RopeMaterial)
	{
		RopeIsm->SetMaterial(0, RopeMaterial);
	}

	TalHall = CreateMeshComponent(TEXT("TalHall"), TEXT("/Game/Art/Meshes/SM_TalHall.SM_TalHall"));
	BergCavern = CreateMeshComponent(TEXT("BergCavern"), TEXT("/Game/Art/Meshes/SM_BergCavern.SM_BergCavern"));
	for (int32 Train = 0; Train < 2; ++Train)
	{
		TrainBodies.Add(CreateMeshComponent(*FString::Printf(TEXT("TrainBody%d"), Train + 1),
			TEXT("/Game/Art/Meshes/SM_TrainBody.SM_TrainBody")));
		UStaticMeshComponent* Glass = CreateMeshComponent(*FString::Printf(TEXT("TrainGlass%d"), Train + 1),
			TEXT("/Game/Art/Meshes/SM_TrainGlass.SM_TrainGlass"));
		Glass->SetupAttachment(TrainBodies[Train]);
		Glass->SetCastShadow(false);
		TrainGlass.Add(Glass);
	}

	CabCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CabCamera"));
	CabCamera->SetupAttachment(SceneRoot);
	CabCamera->SetFieldOfView(85.0f);

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(SceneRoot);
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(SceneRoot);
}

UInstancedStaticMeshComponent* AGERailwayActor::CreateIsm(FName Name, const TCHAR* MeshPath, bool bShadows)
{
	ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(MeshPath);
	UInstancedStaticMeshComponent* Ism = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	Ism->SetupAttachment(SceneRoot);
	Ism->SetStaticMesh(Finder.Object);
	Ism->SetMobility(EComponentMobility::Movable);
	Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Ism->SetCastShadow(bShadows);
	return Ism;
}

UStaticMeshComponent* AGERailwayActor::CreateMeshComponent(FName Name, const TCHAR* MeshPath)
{
	ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(MeshPath);
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetStaticMesh(Finder.Object);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return Mesh;
}

// ---------------------------------------------------------------------------
// Geometrie-Hilfen
// ---------------------------------------------------------------------------

FVector AGERailwayActor::TrackForward() const
{
	const gex::Params& P = Sim->GetParams();
	const double SinA = P.HeightDiff / P.TrackLength;
	return FVector(FMath::Sqrt(1.0 - SinA * SinA), 0.0, SinA);
}

FVector AGERailwayActor::TrackUp() const
{
	const FVector F = TrackForward();
	return FVector(-F.Z, 0.0, F.X);
}

FVector AGERailwayActor::TrackPoint(double X, double Lateral, double Height) const
{
	const FVector Local = TrackForward() * X + FVector(0.0, Lateral, 0.0) + TrackUp() * Height;
	return GetActorLocation() + Local * GERailway::CmPerM;
}

double AGERailwayActor::LoopOffset(double X) const
{
	const gex::Params& P = Sim->GetParams();
	const double Dx = FMath::Abs(X - 0.5 * P.TrackLength);
	const double HalfStraight = 0.5 * P.PassingLoopLength;
	const double Half = 0.5 * P.TrackSpacingLoop;
	if (Dx <= HalfStraight)
	{
		return Half;
	}
	if (Dx <= HalfStraight + P.PassingLoopTransition)
	{
		return Half * GERailway::SmoothStep(1.0 - (Dx - HalfStraight) / P.PassingLoopTransition);
	}
	return 0.0;
}

double AGERailwayActor::TrainLateral(int32 TrainIndex, double X) const
{
	return (TrainIndex == 0 ? -1.0 : 1.0) * LoopOffset(X);
}

double AGERailwayActor::TrainYaw(int32 TrainIndex, double X) const
{
	const double Slope = (TrainLateral(TrainIndex, X + 0.5) - TrainLateral(TrainIndex, X - 0.5)) / TrackForward().X;
	return FMath::RadiansToDegrees(FMath::Atan(Slope));
}

bool AGERailwayActor::IsLoopZone(double X) const
{
	const gex::Params& P = Sim->GetParams();
	const double Half = 0.5 * P.PassingLoopLength + P.PassingLoopTransition + GERailway::LoopMargin;
	return FMath::Abs(X - 0.5 * P.TrackLength) <= Half;
}

void AGERailwayActor::AddModule(UInstancedStaticMeshComponent* Ism, double X, double Lateral, double YawDeg, const FVector& Scale,
	double ExtraZ)
{
	const FVector Location = TrackPoint(X, Lateral, 0.0) + FVector(0.0, 0.0, ExtraZ * GERailway::CmPerM);
	Ism->AddInstance(FTransform(FRotator(0.0, YawDeg, 0.0), Location, Scale), true);
}

void AGERailwayActor::AddPointLight(USceneComponent* Parent, const FVector& Location, float Lumen, float RadiusMeters,
	const FLinearColor& Color, bool bShadows, float SourceRadius)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(Parent ? Parent : SceneRoot.Get());
	Light->SetMobility(EComponentMobility::Movable);
	Light->IntensityUnits = ELightUnits::Lumens;
	Light->Intensity = Lumen;
	Light->AttenuationRadius = RadiusMeters * GERailway::CmPerM;
	Light->SourceRadius = SourceRadius;
	Light->LightColor = Color.ToFColor(true);
	Light->CastShadows = bShadows;
	Light->VolumetricScatteringIntensity = 0.6f;
	Light->RegisterComponent();
	if (Parent)
	{
		Light->SetRelativeLocation(Location);
	}
	else
	{
		Light->SetWorldLocation(Location);
	}
}

void AGERailwayActor::AddSign(const FVector& Location, const FRotator& Rotation, const FString& Text, float SizeCm, const FColor& Color)
{
	UTextRenderComponent* Sign = NewObject<UTextRenderComponent>(this);
	Sign->SetupAttachment(SceneRoot);
	Sign->SetText(FText::FromString(Text));
	Sign->SetWorldSize(SizeCm);
	Sign->SetTextRenderColor(Color);
	Sign->SetHorizontalAlignment(EHTA_Center);
	Sign->SetVerticalAlignment(EVRTA_TextCenter);
	Sign->RegisterComponent();
	Sign->SetWorldLocationAndRotation(Location, Rotation);
}

// ---------------------------------------------------------------------------
// Aufbau
// ---------------------------------------------------------------------------

void AGERailwayActor::BeginPlay()
{
	Super::BeginPlay();
	BuildStatic();
	bBuilt = true;
	UpdateDynamic();
}

void AGERailwayActor::BuildStatic()
{
	BuildTrackAndTunnel();
	BuildStations();
	BuildTrains();
	BuildAtmosphere();
	BuildCabScreens();
}

void AGERailwayActor::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (ScreenRenderer)
	{
		BeginCleanup(ScreenRenderer);
		ScreenRenderer = nullptr;
	}
	FreyScreenWidget.Reset();
	Super::EndPlay(EndPlayReason);
}

void AGERailwayActor::BuildCabScreens()
{
	using namespace GERailway;
	if (!ScreenMaterial || !PlaneMesh)
	{
		return;
	}
	ScreenTarget = NewObject<UTextureRenderTarget2D>(this);
	ScreenTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
	ScreenTarget->ClearColor = FLinearColor::Black;
	ScreenTarget->InitAutoFormat(static_cast<uint32>(SGEFreyPanel::BaseWidth), static_cast<uint32>(SGEFreyPanel::BaseHeight));
	ScreenTarget->UpdateResourceImmediate(true);
	ScreenRenderer = new FWidgetRenderer(true, true);
	FreyScreenWidget = SNew(SGEFreyPanel).Railway(this).Interactive(false);

	ScreenMid = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
	ScreenMid->SetTextureParameterValue(TEXT("ScreenTex"), ScreenTarget);
	ScreenMid->SetScalarParameterValue(TEXT("Brightness"), 0.65f);
	ScreenMid->SetScalarParameterValue(TEXT("Roughness"), 0.45f);

	const FVector F = TrackForward();
	const double ScreenW = 0.36;
	const double ScreenH = 0.225;
	for (UStaticMeshComponent* Body : TrainBodies)
	{
		for (const double Sign : {1.0, -1.0})
		{
			// Pultmonitor im Kommandostand, leicht nach hinten geneigt, zum Fahrer gedreht
			const double U = Sign * (TrainHalf - 0.72);
			const double Floor = Sign > 0.0 ? TrainHalf * F.Z + 0.5 : (-TrainHalf + 1.5) * F.Z + 0.5;
			const FVector Pos(U * F.X * CmPerM, -0.05 * CmPerM, (U * F.Z + 0.0) * CmPerM + (Floor - U * F.Z + 1.52) * CmPerM);
			const FRotator Rot(62.0, Sign > 0.0 ? 0.0 : 180.0, 0.0);

			UStaticMeshComponent* Screen = NewObject<UStaticMeshComponent>(this);
			Screen->SetupAttachment(Body);
			Screen->SetStaticMesh(PlaneMesh);
			Screen->SetMobility(EComponentMobility::Movable);
			Screen->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Screen->SetCastShadow(false);
			Screen->SetMaterial(0, ScreenMid);
			Screen->RegisterComponent();
			// Ebene um ihre Normale drehen, damit die Bild-U-Achse seitlich (Fahrersicht: nach rechts) liegt
			const FQuat ScreenQuat = Rot.Quaternion() * FQuat(FVector::UpVector, FMath::DegreesToRadians(90.0));
			Screen->SetRelativeLocationAndRotation(Pos, ScreenQuat);
			Screen->SetRelativeScale3D(FVector(ScreenW, ScreenH, 1.0));
			CabScreens.Add(Screen);

			UStaticMeshComponent* Bezel = NewObject<UStaticMeshComponent>(this);
			Bezel->SetupAttachment(Screen);
			Bezel->SetStaticMesh(CubeMesh);
			Bezel->SetMobility(EComponentMobility::Movable);
			Bezel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Bezel->SetMaterial(0, BezelMaterial);
			Bezel->RegisterComponent();
			// Würfel 100 cm: relativ zur (skalierten) Ebene etwas größer und dahinter
			Bezel->SetRelativeLocation(FVector(0.0, 0.0, -1.6));
			Bezel->SetRelativeScale3D(FVector(1.06, 1.09, 0.025));
		}
	}
}

void AGERailwayActor::RenderCabScreens(float DeltaSeconds)
{
	if (!ScreenRenderer || !ScreenTarget || !FreyScreenWidget.IsValid())
	{
		return;
	}
	// Im Fahrstand mit 30 Hz, sonst mit 5 Hz aktualisieren
	ScreenTimer += DeltaSeconds;
	const float Interval = CabTrain >= 0 ? 1.0f / 30.0f : 0.2f;
	if (ScreenTimer < Interval)
	{
		return;
	}
	ScreenRenderer->DrawWidget(ScreenTarget, FreyScreenWidget.ToSharedRef(),
		FVector2D(SGEFreyPanel::BaseWidth, SGEFreyPanel::BaseHeight), ScreenTimer);
	ScreenTimer = 0.0f;
}

void AGERailwayActor::BuildTrackAndTunnel()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double L = P.TrackLength;
	double LoopMin = TNumericLimits<double>::Max();
	double LoopMax = TNumericLimits<double>::Lowest();
	int32 Index = 0;

	for (double X0 = -30.0; X0 < L + 30.0; X0 += SegmentLength, ++Index)
	{
		const double Xc = X0 + 0.5 * SegmentLength;
		const bool bLoopTrack = LoopOffset(X0) > 0.01 || LoopOffset(X0 + SegmentLength) > 0.01;

		// Gleis
		if (bLoopTrack)
		{
			for (int32 Branch = 0; Branch < 2; ++Branch)
			{
				AddModule(TrackIsm, Xc, TrainLateral(Branch, Xc), TrainYaw(Branch, Xc));
			}
		}
		else
		{
			AddModule(TrackIsm, Xc, 0.0, 0.0);
		}

		// Tunnelröhre und Wartungstreppe nur zwischen den Stationen
		if (X0 < TalHallEnd - 0.01 || X0 >= L - BergCavernStart)
		{
			continue;
		}
		const bool bLoopZone = IsLoopZone(Xc);
		if (bLoopZone)
		{
			AddModule(TunnelLoopIsm, Xc, 0.0, 0.0);
			LoopMin = FMath::Min(LoopMin, X0);
			LoopMax = FMath::Max(LoopMax, X0 + SegmentLength);
		}
		else if (IsCorrugated(Xc, L))
		{
			AddModule(TunnelCorrIsm, Xc, 0.0, 0.0);
		}
		else
		{
			AddModule(TunnelBoredIsm, Xc, 0.0, 0.0);
		}

		if (bLoopTrack)
		{
			AddModule(StairIsm, Xc, TrainLateral(0, Xc), TrainYaw(0, Xc));
			AddModule(StairIsm, Xc, TrainLateral(1, Xc), TrainYaw(1, Xc), FVector(1.0, -1.0, 1.0));
		}
		else
		{
			AddModule(StairIsm, Xc, 0.0, 0.0);
		}

		// Tunnelleuchten (Leuchtenkörper sind Teil der Module, hier nur das Licht)
		if (Index % 3 == 0)
		{
			if (bLoopZone)
			{
				AddPointLight(nullptr, TrackPoint(Xc, -3.0, 3.75), 2200.0f, 22.0f, FLinearColor(1.0f, 0.86f, 0.65f));
				AddPointLight(nullptr, TrackPoint(Xc + 5.0, 3.0, 3.75), 2200.0f, 22.0f, FLinearColor(1.0f, 0.86f, 0.65f));
			}
			else
			{
				const bool bCorr = IsCorrugated(Xc, L);
				AddPointLight(nullptr, TrackPoint(Xc, bCorr ? -1.5 : -1.8, bCorr ? 3.2 : 2.85), 1800.0f, 20.0f,
					FLinearColor(1.0f, 0.86f, 0.65f));
			}
		}
	}

	if (LoopMin < LoopMax)
	{
		AddModule(LoopPortalIsm, LoopMin, 0.0, 0.0);
		AddModule(LoopPortalIsm, LoopMax, 0.0, 0.0);
	}

	// Streckenkilometer-Tafeln an der linken Tunnelwand
	for (int32 Meter = 500; Meter < static_cast<int32>(L); Meter += 500)
	{
		const double Lat = IsLoopZone(Meter) ? 4.2 : 1.75;
		AddSign(TrackPoint(Meter, Lat, 1.7), FRotator(0.0, -90.0, 0.0), FString::Printf(TEXT("%d"), Meter), 55.0f,
			FColor(255, 220, 60));
	}
}

void AGERailwayActor::BuildStations()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double L = P.TrackLength;
	const double Cl = P.TrainLength / P.Compartments;

	TalHall->SetWorldLocationAndRotation(TrackPoint(0.0, 0.0, 0.0), FRotator::ZeroRotator);
	BergCavern->SetWorldLocationAndRotation(TrackPoint(L, 0.0, 0.0), FRotator::ZeroRotator);

	for (const double Us : {0.0, L})
	{
		for (const double M : {-25.0, -15.0, -5.0, 5.0, 15.0, 25.0, 31.0})
		{
			AddModule(FlightIsm, Us + M, -PlatformEdge, 0.0);
			AddModule(FlightIsm, Us + M, PlatformEdge, 0.0, FVector(1.0, -0.333, 1.0));
		}
		// Bahnsteigsperren je Abteiltür
		for (int32 K = 0; K < P.Compartments; ++K)
		{
			const double U = Us + DoorCenter(K, P.Compartments, Cl) - 0.6;
			AddModule(GatePostIsm, U, -1.45, 0.0, FVector::OneVector, StepAboveRail - 0.05);
			GateArmIsm->AddInstance(FTransform(FRotator::ZeroRotator, TrackPoint(U, -1.45, 0.0), FVector::OneVector), true);
		}
	}

	// Hallenbeleuchtung Talstation (Pendelleuchten aus dem Modell)
	for (const double Lat : {1.6, -2.8, -5.8})
	{
		for (double U = -21.0; U < 34.0; U += 7.5)
		{
			const FVector Pos = GetActorLocation() + FVector(U * TrackForward().X, Lat, U * TrackForward().Z + 4.65) * CmPerM;
			AddPointLight(nullptr, Pos, 4500.0f, 18.0f, FLinearColor(1.0f, 0.95f, 0.88f), FMath::IsNearlyEqual(Lat, -2.8), 12.0f);
		}
	}
	// Kavernenbeleuchtung Bergstation
	for (const double Lat : {0.0, -3.5})
	{
		for (double U = -30.0; U < 23.0; U += 8.0)
		{
			const FVector Pos = TrackPoint(L + U, Lat, 7.6) - FVector(0.0, 0.0, 1.75 * CmPerM);
			AddPointLight(nullptr, Pos, 5000.0f, 22.0f, FLinearColor(1.0f, 0.93f, 0.82f), FMath::IsNearlyZero(Lat), 12.0f);
		}
	}

	// Stationstafeln
	AddSign(TrackPoint(-23.4, -1.0, 4.2), FRotator(0.0, 0.0, 0.0), TEXT("TALSTATION  1.740 m"), 70.0f, FColor(255, 255, 255));
	AddSign(TrackPoint(L + 25.4, 1.5, 4.2), FRotator(0.0, 180.0, 0.0), TEXT("BERGSTATION  2.840 m"), 70.0f, FColor(255, 255, 255));
}

void AGERailwayActor::BuildTrains()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const double SlopeDeg = FMath::RadiansToDegrees(FMath::Asin(F.Z));

	for (int32 I = 0; I < 2 * P.Compartments; ++I)
	{
		TrainDoorIsm->AddInstance(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale), true);
	}
	RopeSegments = FMath::CeilToInt((P.TrackLength + 2.0 * BergCavernStart) / SegmentLength);
	for (int32 I = 0; I < 2 * RopeSegments; ++I)
	{
		RopeIsm->AddInstance(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale), true);
	}

	for (UStaticMeshComponent* Body : TrainBodies)
	{
		// Innenbeleuchtung (warme LED-Bänder, Licht zusätzlich zum Emissive)
		for (const double U : {-10.0, -3.5, 3.5, 10.0})
		{
			AddPointLight(Body, FVector(U * F.X, 0.0, U * F.Z + 2.9) * CmPerM, 650.0f, 5.0f, FLinearColor(1.0f, 0.72f, 0.45f), false, 30.0f);
		}
		// Scheinwerfer an beiden Enden (mit Schatten)
		for (const double Sign : {1.0, -1.0})
		{
			USpotLightComponent* Spot = NewObject<USpotLightComponent>(this);
			Spot->SetupAttachment(Body);
			Spot->SetMobility(EComponentMobility::Movable);
			Spot->IntensityUnits = ELightUnits::Lumens;
			Spot->Intensity = 9000.0f;
			Spot->AttenuationRadius = 22000.0f;
			Spot->InnerConeAngle = 8.0f;
			Spot->OuterConeAngle = 26.0f;
			Spot->SourceRadius = 8.0f;
			Spot->CastShadows = true;
			Spot->VolumetricScatteringIntensity = 1.5f;
			Spot->LightColor = FColor(255, 246, 232);
			Spot->RegisterComponent();
			const double U = Sign * (TrainHalf + 0.15);
			Spot->SetRelativeLocationAndRotation(FVector(U * F.X, 0.0, U * F.Z + 0.75) * CmPerM,
				FRotator(Sign * SlopeDeg, Sign > 0.0 ? 0.0 : 180.0, 0.0));
		}
	}
}

void AGERailwayActor::BuildAtmosphere()
{
	const gex::Params& P = Sim->GetParams();
	// Gleichmäßiger, leichter Tunnelnebel mit Volumennebel (Lichtkegel der Scheinwerfer und Lampen)
	Fog->SetWorldLocation(GetActorLocation() + FVector(0.0, 0.0, 0.5 * P.HeightDiff * GERailway::CmPerM));
	Fog->SetFogDensity(0.035f);
	Fog->SetFogHeightFalloff(0.0005f);
	Fog->SetFogInscatteringColor(FLinearColor(0.012f, 0.012f, 0.014f));
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogScatteringDistribution(0.75f);
	Fog->SetVolumetricFogExtinctionScale(1.2f);
	Fog->SetVolumetricFogAlbedo(FColor(230, 225, 215));

	PostProcess->bUnbound = true;
	FPostProcessSettings& S = PostProcess->Settings;
	S.bOverride_AutoExposureMinBrightness = true;
	// Untergrenze hoch: im dunklen Tunnel nicht aufhellen, damit Lichtinseln und Dunkelheit erhalten bleiben
	S.AutoExposureMinBrightness = 1.0f;
	S.bOverride_AutoExposureMaxBrightness = true;
	S.AutoExposureMaxBrightness = 7.0f;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = -0.3f;
	S.bOverride_AutoExposureSpeedUp = true;
	S.AutoExposureSpeedUp = 2.5f;
	S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedDown = 1.2f;
	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 0.55f;
	S.bOverride_LensFlareIntensity = true;
	S.LensFlareIntensity = 0.12f;
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.35f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.05f;
	S.bOverride_SceneFringeIntensity = true;
	S.SceneFringeIntensity = 0.12f;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.25f;
	S.bOverride_LumenSceneLightingQuality = true;
	S.LumenSceneLightingQuality = 2.0f;
	S.bOverride_LumenFinalGatherQuality = true;
	S.LumenFinalGatherQuality = 2.0f;
	S.bOverride_LumenReflectionQuality = true;
	S.LumenReflectionQuality = 2.0f;
	S.bOverride_LumenSceneViewDistance = true;
	S.LumenSceneViewDistance = 40000.0f;
}

// ---------------------------------------------------------------------------
// Laufzeit
// ---------------------------------------------------------------------------

void AGERailwayActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Sim->Advance(static_cast<double>(DeltaSeconds) * FMath::Max(0.0f, TimeScale));
	// Im Zeitraffer würde die Bewegungsunschärfe alles verwischen
	PostProcess->Settings.MotionBlurAmount = TimeScale > 1.01f ? 0.0f : 0.25f;
	if (bBuilt)
	{
		UpdateDynamic();
		RenderCabScreens(DeltaSeconds);
	}
}

FTransform AGERailwayActor::TrainTransform(int32 TrainIndex) const
{
	const double Xc = Sim->GetTrainPosition(TrainIndex);
	return FTransform(FRotator(0.0, TrainYaw(TrainIndex, Xc), 0.0), TrackPoint(Xc, TrainLateral(TrainIndex, Xc), 0.0));
}

void AGERailwayActor::UpdateDynamic()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const double Cl = P.TrainLength / P.Compartments;
	const double SlopeDeg = FMath::RadiansToDegrees(FMath::Asin(F.Z));

	// Züge und Türen
	TArray<FTransform> Doors;
	Doors.Reserve(2 * P.Compartments);
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const FTransform Tf = TrainTransform(Train);
		TrainBodies[Train]->SetWorldTransform(Tf);
		const double Slide = Sim->GetTrain(Train).DoorProgress * 0.95;
		for (int32 K = 0; K < P.Compartments; ++K)
		{
			const double U = DoorCenter(K, P.Compartments, Cl) + Slide;
			const FVector Local(U * F.X * CmPerM, 0.0, U * F.Z * CmPerM);
			Doors.Add(FTransform(Tf.GetRotation(), Tf.TransformPosition(Local)));
		}
	}
	TrainDoorIsm->BatchUpdateInstancesTransforms(0, Doors, true, true, true);

	// Bahnsteigsperren: Schwenkarm öffnet zur Bahnsteigseite
	TArray<FTransform> Arms;
	Arms.Reserve(2 * P.Compartments);
	for (int32 Station = 0; Station < 2; ++Station)
	{
		const double Us = Station == 0 ? 0.0 : P.TrackLength;
		const double Yaw = -90.0 * Sim->GetStation(Station).DoorProgress;
		for (int32 K = 0; K < P.Compartments; ++K)
		{
			const double U = Us + DoorCenter(K, P.Compartments, Cl) - 0.6;
			const FVector Pivot = TrackPoint(U, -1.45, 0.0) + FVector(0.0, 0.0, (StepAboveRail + 0.85) * CmPerM);
			Arms.Add(FTransform(FRotator(0.0, Yaw, 0.0), Pivot));
		}
	}
	GateArmIsm->BatchUpdateInstancesTransforms(0, Arms, true, true, true);

	// Seile: vom bergseitigen Zugende über die Seilrollen bis zur Bergstation
	TArray<FTransform> Rope;
	Rope.Reserve(2 * RopeSegments);
	const double RopeEnd = P.TrackLength + BergCavernStart - 12.0;
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const double RopeStart = Sim->GetTrainPosition(Train) + TrainHalf + 0.5;
		const double Shift = Train == 0 ? -0.05 : 0.05;
		for (int32 J = 0; J < RopeSegments; ++J)
		{
			const double SegA = -BergCavernStart + J * SegmentLength;
			const double A = FMath::Max(SegA, RopeStart);
			const double B = FMath::Min(SegA + SegmentLength, RopeEnd);
			if (B - A < 0.01)
			{
				Rope.Add(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale));
				continue;
			}
			const FVector Pa = TrackPoint(A, TrainLateral(Train, A) + Shift, RopeHeight);
			const FVector Pb = TrackPoint(B, TrainLateral(Train, B) + Shift, RopeHeight);
			const FVector D = Pb - Pa;
			const FRotator Rot = FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator();
			Rope.Add(FTransform(Rot, 0.5 * (Pa + Pb), FVector(0.026, 0.026, D.Size() / CmPerM)));
		}
	}
	RopeIsm->BatchUpdateInstancesTransforms(0, Rope, true, true, true);

	// Fahrstandskamera im vorderen Kommandostand (in Fahrtrichtung)
	if (CabTrain >= 0)
	{
		const bool bTrainGoesUp = (CabTrain == 0) == (Sim->GetDirection() == gex::Direction::Berg);
		const double Sign = bTrainGoesUp ? 1.0 : -1.0;
		// Fußboden des Kommandostands (bergseitig = Abteilboden, talseitig eine Stufe tiefer, siehe build_train.py)
		const double Floor = bTrainGoesUp ? TrainHalf * F.Z + 0.5 : (-TrainHalf + 1.5) * F.Z + 0.5;
		const double Ueye = Sign * (TrainHalf - 1.25);
		const FVector Local(Ueye * F.X * CmPerM, 0.25 * CmPerM, (Floor + 1.7) * CmPerM);
		const FTransform Tf = TrainTransform(CabTrain);
		const FRotator Look(Sign * SlopeDeg * 0.85 - 9.0 + CabPitch, (bTrainGoesUp ? 0.0 : 180.0) + CabYaw, 0.0);
		CabCamera->SetWorldLocationAndRotation(Tf.TransformPosition(Local), Tf.GetRotation() * Look.Quaternion());
	}
}

void AGERailwayActor::SetCabTrain(int32 TrainIndex)
{
	CabTrain = TrainIndex;
	CabYaw = 0.0f;
	CabPitch = 0.0f;
	if (bBuilt)
	{
		UpdateDynamic();
	}
}

void AGERailwayActor::AddCabLook(float DeltaYaw, float DeltaPitch)
{
	CabYaw = FMath::Clamp(CabYaw + DeltaYaw, -170.0f, 170.0f);
	CabPitch = FMath::Clamp(CabPitch + DeltaPitch, -60.0f, 60.0f);
}

FTransform AGERailwayActor::GetDefaultViewpoint() const
{
	// Blick vom Bahnsteig der Talstation schräg auf die Kanzel von Zug 1
	const FVector Pos = TrackPoint(22.0, -4.2, 2.6);
	const FVector Target = TrackPoint(9.0, 0.0, 1.8);
	return FTransform((Target - Pos).Rotation(), Pos);
}
