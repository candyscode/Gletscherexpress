#include "Game/GERailwayActor.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Game/GEFreyPanel.h"
#include "Kismet/GameplayStatics.h"
#include "Kismet/KismetRenderingLibrary.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "RenderDeferredCleanup.h"
#include "Slate/WidgetRenderer.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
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
constexpr double FenceLine = 1.42;       // m von Gleismitte (Bahnsteigseite = Unreal -Y)
constexpr double StepAboveRail = 1.28;   // m, mittlere Stufenhöhe über der Schienenlinie (= Abteilboden an den Türen)
constexpr double TrainHalf = 14.5;       // m
constexpr float MasterGain = 1.8f;       // Gesamtlautstärke aller Töne (+5 dB, per Tonaufnahme F10 abgestimmt)
constexpr double FloorOff = 0.75;        // m, Abteilboden über Schienenlinie am bergseitigen Abteilende (build_train.py)
constexpr double CabLen = 2.15;          // m, Länge des Kommandostands (build_train.py)
constexpr double ConsoleU = 13.30;       // m, Pultvorderkante ab Zugmitte
constexpr int32 PicketsPerGate = 7;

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
		C += 0.85;
	}
	else if (K == Count - 1)
	{
		C -= 0.85;
	}
	return C;
}

double FloorOf(int32 K, double CompartmentLength, double SinA)
{
	return (-TrainHalf + (K + 1) * CompartmentLength) * SinA + FloorOff;
}

const FVector HiddenScale(0.0001, 0.0001, 0.0001);

const TCHAR* SoundNames[] = {TEXT("Rolling"), TEXT("Hum"), TEXT("Chime"), TEXT("DoorMotor"), TEXT("GateBeep"), TEXT("Brake"),
	TEXT("Alarm"), TEXT("Click"), TEXT("Horn"), TEXT("Ann_Abfahrt"), TEXT("Ann_Berg"), TEXT("Ann_Tal"), TEXT("Ann_Tueren"),
	TEXT("Ann_Stoerung"), TEXT("AmbTunnel"), TEXT("AmbCabin"), TEXT("SprechRuf"), TEXT("SprechNotruf"), TEXT("Sprech_Leitstand"),
	TEXT("Sprech_Tal"), TEXT("Sprech_Notruf"), TEXT("ClickKey"), TEXT("ClickKnob")};
const FVector IntercomSpeaker(36.0, 73.0, 96.0); // Lautsprecher der Gegensprechstelle am Pult [cm]
} // namespace GERailway

AGERailwayActor::AGERailwayActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Sim = MakeUnique<gex::FunicularSim>();

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	auto LoadMat = [](const TCHAR* Path) { return ConstructorHelpers::FObjectFinder<UMaterialInterface>(Path).Object; };
	auto LoadMesh = [](const TCHAR* Path) { return ConstructorHelpers::FObjectFinder<UStaticMesh>(Path).Object; };
	RopeMaterial = LoadMat(TEXT("/Game/Art/Materials/MI_RopeSteel.MI_RopeSteel"));
	ScreenMaterial = LoadMat(TEXT("/Game/Art/Materials/M_ScreenRT.M_ScreenRT"));
	BezelMaterial = LoadMat(TEXT("/Game/Art/Materials/MI_FrameBlack.MI_FrameBlack"));
	EmissiveMaterial = LoadMat(TEXT("/Game/Art/Materials/MI_LedWhite.MI_LedWhite"));
	MetalMaterial = LoadMat(TEXT("/Game/Art/Materials/MI_BrushedAlu.MI_BrushedAlu"));
	YellowMaterial = LoadMat(TEXT("/Game/Art/Materials/MI_YellowMark.MI_YellowMark"));
	PlaneMesh = LoadMesh(TEXT("/Engine/BasicShapes/Plane.Plane"));
	CubeMesh = LoadMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	CylinderMesh = LoadMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	SphereMesh = LoadMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	ConsoleMesh = LoadMesh(TEXT("/Game/Art/Meshes/SM_CabConsole.SM_CabConsole"));

	TunnelBoredIsm = CreateIsm(TEXT("TunnelBored"), TEXT("/Game/Art/Meshes/SM_TunnelBored.SM_TunnelBored"));
	TunnelCorrIsm = CreateIsm(TEXT("TunnelCorrugated"), TEXT("/Game/Art/Meshes/SM_TunnelCorrugated.SM_TunnelCorrugated"));
	TunnelLoopIsm = CreateIsm(TEXT("TunnelLoop"), TEXT("/Game/Art/Meshes/SM_TunnelLoop.SM_TunnelLoop"));
	LoopPortalIsm = CreateIsm(TEXT("LoopPortal"), TEXT("/Game/Art/Meshes/SM_LoopPortal.SM_LoopPortal"));
	TrackIsm = CreateIsm(TEXT("Track"), TEXT("/Game/Art/Meshes/SM_TrackSingle.SM_TrackSingle"));
	StairIsm = CreateIsm(TEXT("Stairs"), TEXT("/Game/Art/Meshes/SM_StairRun.SM_StairRun"));
	FlightIsm = CreateIsm(TEXT("PlatformFlights"), TEXT("/Game/Art/Meshes/SM_PlatformFlight.SM_PlatformFlight"));
	GatePedestalIsm = CreateIsm(TEXT("GatePedestals"), TEXT("/Game/Art/Meshes/SM_GatePedestal.SM_GatePedestal"));
	GateLedIsm.Add(CreateIsm(TEXT("GateLedTal"), TEXT("/Game/Art/Meshes/SM_GateLed.SM_GateLed"), false, false));
	GateLedIsm.Add(CreateIsm(TEXT("GateLedBerg"), TEXT("/Game/Art/Meshes/SM_GateLed.SM_GateLed"), false, false));
	GateBoomIsm = CreateIsm(TEXT("GateBooms"), TEXT("/Game/Art/Meshes/SM_GateBoom.SM_GateBoom"));
	GatePicketIsm = CreateIsm(TEXT("GatePickets"), TEXT("/Game/Art/Meshes/SM_GatePicket.SM_GatePicket"));
	FenceIsm = CreateIsm(TEXT("Fences"), TEXT("/Game/Art/Meshes/SM_Fence.SM_Fence"));
	TrainDoorIsm = CreateIsm(TEXT("TrainDoors"), TEXT("/Game/Art/Meshes/SM_TrainDoor.SM_TrainDoor"));
	RopeIsm = CreateIsm(TEXT("Rope"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), false, false);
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
		Glass->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);   // Klicks gehen durch Scheiben, Figur nicht
		TrainGlass.Add(Glass);
	}

	CabCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CabCamera"));
	CabCamera->SetupAttachment(SceneRoot);
	CabCamera->SetFieldOfView(80.0f);

	TrackCamera = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("TrackCamera"));
	TrackCamera->SetupAttachment(SceneRoot);
	TrackCamera->bCaptureEveryFrame = false;
	TrackCamera->bCaptureOnMovement = false;
	TrackCamera->FOVAngle = 72.0f;
	TrackCamera->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	Fog->SetupAttachment(SceneRoot);
	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(SceneRoot);
}

UInstancedStaticMeshComponent* AGERailwayActor::CreateIsm(FName Name, const TCHAR* MeshPath, bool bShadows, bool bCollision)
{
	ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(MeshPath);
	UInstancedStaticMeshComponent* Ism = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	Ism->SetupAttachment(SceneRoot);
	Ism->SetStaticMesh(Finder.Object);
	Ism->SetMobility(EComponentMobility::Movable);
	Ism->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (bCollision)
	{
		Ism->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
	Ism->SetCastShadow(bShadows);
	return Ism;
}

UStaticMeshComponent* AGERailwayActor::CreateMeshComponent(FName Name, const TCHAR* MeshPath, bool bCollision)
{
	ConstructorHelpers::FObjectFinder<UStaticMesh> Finder(MeshPath);
	UStaticMeshComponent* Mesh = CreateDefaultSubobject<UStaticMeshComponent>(Name);
	Mesh->SetupAttachment(SceneRoot);
	Mesh->SetStaticMesh(Finder.Object);
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (bCollision)
	{
		Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
	return Mesh;
}

UStaticMeshComponent* AGERailwayActor::AddMeshComponent(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Material,
	const FVector& Location, const FRotator& Rotation, const FVector& Scale, bool bCollision)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
	C->SetupAttachment(Parent);
	C->SetStaticMesh(Mesh);
	C->SetMobility(EComponentMobility::Movable);
	if (Material)
	{
		C->SetMaterial(0, Material);
	}
	C->SetCollisionEnabled(bCollision ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
	if (bCollision)
	{
		C->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
	}
	C->RegisterComponent();
	C->SetRelativeLocationAndRotation(Location, Rotation);
	C->SetRelativeScale3D(Scale);
	return C;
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

double AGERailwayActor::CabFloor(bool bUphillEnd) const
{
	const double SinA = TrackForward().Z;
	return bUphillEnd ? GERailway::TrainHalf * SinA + GERailway::FloorOff
					  : (-GERailway::TrainHalf + GERailway::CabLen) * SinA + GERailway::FloorOff;
}

void AGERailwayActor::AddModule(UInstancedStaticMeshComponent* Ism, double X, double Lateral, double YawDeg, const FVector& Scale,
	double ExtraZ)
{
	const FVector Location = TrackPoint(X, Lateral, 0.0) + FVector(0.0, 0.0, ExtraZ * GERailway::CmPerM);
	Ism->AddInstance(FTransform(FRotator(0.0, YawDeg, 0.0), Location, Scale), true);
}

UPointLightComponent* AGERailwayActor::AddPointLight(USceneComponent* Parent, const FVector& Location, float Lumen, float RadiusMeters,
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
	return Light;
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
	UpdateDynamic(0.0f);
}

void AGERailwayActor::BuildStatic()
{
	BuildTrackAndTunnel();
	BuildStations();
	BuildTrains();
	BuildCabs();
	BuildAtmosphere();
	BuildSound();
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

	for (int32 Station = 0; Station < 2; ++Station)
	{
		const double Us = Station == 0 ? 0.0 : L;
		for (const double M : {-25.0, -15.0, -5.0, 5.0, 15.0, 25.0, 31.0})
		{
			AddModule(FlightIsm, Us + M, -PlatformEdge, 0.0);
			AddModule(FlightIsm, Us + M, PlatformEdge, 0.0, FVector(1.0, -0.333, 1.0));
		}
		// Bahnsteigsperren (Schranke je Fahrgasttür) und feste Zaunfelder dazwischen
		TArray<TPair<double, double>> Gaps;
		for (int32 K = 0; K < P.Compartments; ++K)
		{
			const double C = Us + DoorCenter(K, P.Compartments, Cl);
			const double Up = C - 0.62;
			AddModule(GatePedestalIsm, Up, -FenceLine, 0.0, FVector::OneVector, StepAboveRail - 0.09);
			AddModule(GateLedIsm[Station], Up, -FenceLine, 0.0, FVector::OneVector, StepAboveRail - 0.09);
			GateBoomIsm->AddInstance(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale), true);
			for (int32 I = 0; I < PicketsPerGate; ++I)
			{
				GatePicketIsm->AddInstance(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale), true);
			}
			Gaps.Add(TPair<double, double>(C - 0.74, C + 0.72));
		}
		// Zugang zu den Fahrertüren (Kommandostand) an beiden Zugenden
		Gaps.Add(TPair<double, double>(Us + TrainHalf - 2.15, Us + TrainHalf - 1.30));
		Gaps.Add(TPair<double, double>(Us - TrainHalf + 1.30, Us - TrainHalf + 2.15));
		for (double U = Us - 20.0; U < Us + 20.0; U += 1.0)
		{
			const double Uc = U + 0.5;
			bool bGap = false;
			for (const TPair<double, double>& G : Gaps)
			{
				bGap = bGap || (U + 1.0 > G.Key && U < G.Value);
			}
			if (!bGap)
			{
				AddModule(FenceIsm, Uc, -FenceLine, 0.0, FVector::OneVector, StepAboveRail - 0.09);
			}
			AddModule(FenceIsm, Uc, FenceLine, 0.0, FVector::OneVector, StepAboveRail - 0.09);
		}
		// LED-Köpfe der Sperren: eigene Materialinstanz je Station (rot geschlossen, grün offen)
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(GateLedIsm[Station]->GetMaterial(0), this);
		GateLedIsm[Station]->SetMaterial(0, Mid);
		GateLedMid.Add(Mid);
	}

	for (const double Lat : {1.6, -2.8, -5.8})
	{
		for (double U = -21.0; U < 34.0; U += 7.5)
		{
			const FVector Pos = GetActorLocation() + FVector(U * TrackForward().X, Lat, U * TrackForward().Z + 4.65) * CmPerM;
			AddPointLight(nullptr, Pos, 4500.0f, 18.0f, FLinearColor(1.0f, 0.95f, 0.88f), FMath::IsNearlyEqual(Lat, -2.8), 12.0f);
		}
	}
	for (const double Lat : {0.0, -3.5})
	{
		for (double U = -30.0; U < 23.0; U += 8.0)
		{
			const FVector Pos = TrackPoint(L + U, Lat, 7.6) - FVector(0.0, 0.0, 1.75 * CmPerM);
			AddPointLight(nullptr, Pos, 5000.0f, 22.0f, FLinearColor(1.0f, 0.93f, 0.82f), FMath::IsNearlyZero(Lat), 12.0f);
		}
	}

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
		for (const double U : {-10.0, -3.5, 3.5, 10.0})
		{
			InteriorLights.Add(AddPointLight(Body, FVector(U * F.X, 0.0, U * F.Z + 3.2) * CmPerM, 650.0f, 5.0f,
				FLinearColor(1.0f, 0.72f, 0.45f), false, 30.0f));
		}
		for (const double Sign : {1.0, -1.0})
		{
			// Kabinenlicht im Kommandostand
			const double Uc = Sign * (TrainHalf - 1.1);
			CabLights.Add(AddPointLight(Body, FVector(Uc * F.X, 0.0, (CabFloor(Sign > 0.0) + 2.3) * 1.0) * CmPerM, 350.0f, 3.5f,
				FLinearColor(1.0f, 0.95f, 0.9f), false, 20.0f));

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
			Spot->SetRelativeLocationAndRotation(FVector(U * F.X, 0.0, U * F.Z + 0.6) * CmPerM,
				FRotator(Sign * SlopeDeg, Sign > 0.0 ? 0.0 : 180.0, 0.0));
			Headlights.Add(Spot);
		}
	}
}

void AGERailwayActor::BuildCabs()
{
	using namespace GERailway;
	const FVector F = TrackForward();

	// FREY-Panel: Slate-Widget -> Render-Target, Kamera-Monitor: Szenen-Capture -> Render-Target
	// keine Gamma-Korrektur im Renderer: das sRGB-Render-Target wandelt selbst (sonst doppelt -> blasses Bild)
	ScreenRenderer = new FWidgetRenderer(false, true);
	FreyScreenWidget = SNew(SGEFreyPanel).Railway(this).Interactive(false);
	FreyTarget = NewObject<UTextureRenderTarget2D>(this);
	FreyTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
	FreyTarget->ClearColor = FLinearColor::Black;
	FreyTarget->InitAutoFormat(static_cast<uint32>(SGEFreyPanel::BaseWidth), static_cast<uint32>(SGEFreyPanel::BaseHeight));
	FreyTarget->UpdateResourceImmediate(true);
	CameraTarget = NewObject<UTextureRenderTarget2D>(this);
	CameraTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
	CameraTarget->ClearColor = FLinearColor::Black;
	CameraTarget->InitAutoFormat(640, 360);
	CameraTarget->UpdateResourceImmediate(true);
	TrackCamera->TextureTarget = CameraTarget;
	TrackCamera->bAlwaysPersistRenderingState = true;   // Belichtung/Temporal-Effekte zwischen den Aufnahmen behalten
	TrackCamera->ShowFlags.SetMotionBlur(false);
	TrackCamera->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
	TrackCamera->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	TrackCamera->PostProcessSettings.bOverride_ReflectionMethod = true;
	TrackCamera->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;
	TrackCamera->PostProcessSettings.bOverride_AutoExposureBias = true;
	TrackCamera->PostProcessSettings.AutoExposureBias = 0.7f;

	UMaterialInstanceDynamic* FreyMid = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
	FreyMid->SetTextureParameterValue(TEXT("ScreenTex"), FreyTarget);
	FreyMid->SetScalarParameterValue(TEXT("Brightness"), 4.0f);
	FreyMid->SetScalarParameterValue(TEXT("Roughness"), 0.25f);
	UMaterialInstanceDynamic* CamMid = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
	CamMid->SetTextureParameterValue(TEXT("ScreenTex"), CameraTarget);
	CamMid->SetScalarParameterValue(TEXT("Brightness"), 1.6f);
	CamMid->SetScalarParameterValue(TEXT("Roughness"), 0.85f);

	FGECabAssets Assets;
	Assets.Cylinder = CylinderMesh;
	Assets.Cube = CubeMesh;
	Assets.Sphere = SphereMesh;
	Assets.Emissive = EmissiveMaterial;
	Assets.Dark = BezelMaterial;
	Assets.Metal = MetalMaterial;
	Assets.Yellow = YellowMaterial;
	auto Ctl = [](const TCHAR* Name)
	{
		return LoadObject<UStaticMesh>(nullptr, *FString::Printf(TEXT("/Game/Art/Meshes/%s.%s"), Name, Name));
	};
	Assets.Bezel = Ctl(TEXT("SM_CtlBezel"));
	Assets.Lens = Ctl(TEXT("SM_CtlLens"));
	Assets.Selector = Ctl(TEXT("SM_CtlSelector"));
	Assets.KeyBarrel = Ctl(TEXT("SM_CtlKeyBarrel"));
	Assets.Key = Ctl(TEXT("SM_CtlKey"));
	Assets.MushroomHead = Ctl(TEXT("SM_CtlMushroomHead"));
	Assets.MushroomCollar = Ctl(TEXT("SM_CtlMushroomCollar"));
	Assets.Legend = Ctl(TEXT("SM_CtlLegend"));
	Assets.LeverGate = Ctl(TEXT("SM_CtlLeverGate"));
	Assets.LeverKnob = Ctl(TEXT("SM_CtlLeverKnob"));

	CabControls.SetNum(4);
	for (int32 Train = 0; Train < 2; ++Train)
	{
		for (const bool bUp : {true, false})
		{
			const double Sign = bUp ? 1.0 : -1.0;
			const FVector Loc(Sign * ConsoleU * F.X * CmPerM, 0.0, CabFloor(bUp) * CmPerM);
			UStaticMeshComponent* Console = AddMeshComponent(TrainBodies[Train], ConsoleMesh, nullptr, Loc,
				FRotator(0.0, bUp ? 0.0 : 180.0, 0.0), FVector::OneVector, true);
			Consoles.Add(Console);

			// Bildschirme: Ebene um ihre Normale drehen, damit die Bild-U-Achse für den Fahrer nach rechts zeigt
			auto AddScreen = [&](UMaterialInterface* Mat, const FVector& Pos, double LeanDeg, double W, double H, bool bClickable,
				bool bBezel)
			{
				const FQuat Q = FRotator(90.0 - LeanDeg, 0.0, 0.0).Quaternion() * FQuat(FVector::UpVector, FMath::DegreesToRadians(90.0));
				UStaticMeshComponent* Screen = AddMeshComponent(Console, PlaneMesh, Mat, Pos, Q.Rotator(), FVector(W, H, 1.0), false);
				Screen->SetCastShadow(false);
				if (bClickable)
				{
					// Die Engine-Ebene hat keine Kollision: unsichtbarer, flacher Klick-Quader mit gleichen Koordinaten (-50..50)
					UStaticMeshComponent* Touch = AddMeshComponent(Screen, CubeMesh, nullptr, FVector::ZeroVector, FRotator::ZeroRotator,
						FVector(1.0, 1.0, 0.02), false);
					Touch->SetHiddenInGame(true);
					Touch->SetCastShadow(false);
					Touch->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
					Touch->SetCollisionResponseToAllChannels(ECR_Ignore);
					Touch->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
					Touch->ComponentTags.Add(TEXT("GE:SCREEN"));
				}
				if (bBezel)
				{
					UStaticMeshComponent* Bezel = AddMeshComponent(Screen, CubeMesh, BezelMaterial, FVector(0.0, 0.0, -1.6),
						FRotator::ZeroRotator, FVector(1.06, 1.09, 0.025), false);
					Bezel->SetCastShadow(false);
				}
			};
			// FREY-Panel auf dem HMI-Touchpanel in der Mitte der Tasterplatte (flach, Rahmen aus build_cab.py)
			AddScreen(FreyMid, FVector(26.0, -3.0, 93.72), 90.0, 0.26, 0.1625, true, false);
			// Kameramonitor am Gelenkarm links
			AddScreen(CamMid, FVector(40.0, -60.0, 119.0), 14.0, 0.40, 0.25, false, true);

			FGECabControls& Controls = CabControls[CabIndex(Train, bUp)];
			Controls.Build(this, Console, Assets, 3, CabControlMids);
		}
	}
}

void AGERailwayActor::BuildAtmosphere()
{
	const gex::Params& P = Sim->GetParams();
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

void AGERailwayActor::BuildSound()
{
	using namespace GERailway;
	for (const TCHAR* Name : SoundNames)
	{
		const FString Path = FString::Printf(TEXT("/Game/Art/Sounds/SW_%s.SW_%s"), Name, Name);
		if (USoundBase* S = LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
		{
			Sounds.Add(FName(Name), S);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("GESound: %d von %d Toenen geladen"), Sounds.Num(), static_cast<int32>(UE_ARRAY_COUNT(SoundNames)));
	NearAttenuation = NewObject<USoundAttenuation>(this);
	NearAttenuation->Attenuation.bAttenuate = true;
	NearAttenuation->Attenuation.bSpatialize = true;
	NearAttenuation->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
	// Innenradius über die ganze Zuglänge (29 m): Durchsagen und Fahrgeräusch im Fahrstand so laut wie im Abteil
	NearAttenuation->Attenuation.AttenuationShapeExtents = FVector(1500.0f);
	NearAttenuation->Attenuation.FalloffDistance = 4000.0f;
	FarAttenuation = NewObject<USoundAttenuation>(this);
	FarAttenuation->Attenuation = NearAttenuation->Attenuation;
	FarAttenuation->Attenuation.AttenuationShapeExtents = FVector(2000.0f);
	FarAttenuation->Attenuation.FalloffDistance = 12000.0f;

	auto MakeLoop = [this](USceneComponent* Parent, FName Name, const FVector& Rel, USoundAttenuation* Att) -> UAudioComponent*
	{
		TObjectPtr<USoundBase>* S = Sounds.Find(Name);
		if (!S)
		{
			return nullptr;
		}
		UAudioComponent* A = NewObject<UAudioComponent>(this);
		A->SetupAttachment(Parent);
		A->bAutoActivate = false;
		A->SetSound(*S);
		A->AttenuationSettings = Att;
		A->RegisterComponent();
		A->SetRelativeLocation(Rel);
		A->SetVolumeMultiplier(0.0f);
		A->Play();
		return A;
	};
	for (UStaticMeshComponent* Body : TrainBodies)
	{
		RollingAudio.Add(MakeLoop(Body, TEXT("Rolling"), FVector(0.0, 0.0, 120.0), NearAttenuation));
	}
	// Antrieb (Treibscheibe und Getriebe) in der Bergstation
	DriveAudio = MakeLoop(SceneRoot, TEXT("Hum"), TrackPoint(Sim->GetParams().TrackLength + 20.0, 0.0, 4.0) - GetActorLocation(),
		FarAttenuation);

	// Grundgeräusch: Lüftung/Luftzug in Talstation, Ausweichkaverne und Bergstation, Lüfter in den Fahrzeugen
	const double L = Sim->GetParams().TrackLength;
	for (const double U : {0.0, 0.5 * L, L})
	{
		if (UAudioComponent* A = MakeLoop(SceneRoot, TEXT("AmbTunnel"), TrackPoint(U, -1.5, 3.0) - GetActorLocation(), FarAttenuation))
		{
			A->SetVolumeMultiplier(0.5f * MasterGain);
			AmbientAudio.Add(A);
		}
	}
	for (UStaticMeshComponent* Body : TrainBodies)
	{
		if (UAudioComponent* A = MakeLoop(Body, TEXT("AmbCabin"), FVector(0.0, 0.0, 230.0), NearAttenuation))
		{
			A->SetVolumeMultiplier(0.45f * MasterGain);
			AmbientAudio.Add(A);
		}
	}
	// Gegensprechstelle: Rufton und Notrufton (laufen stumm, Lautstärke nach Zustand)
	IntercomRingAudio = MakeLoop(SceneRoot, TEXT("SprechRuf"), FVector::ZeroVector, NearAttenuation);
	IntercomAlarmAudio = MakeLoop(SceneRoot, TEXT("SprechNotruf"), FVector::ZeroVector, NearAttenuation);
}

// ---------------------------------------------------------------------------
// Laufzeit
// ---------------------------------------------------------------------------

void AGERailwayActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	RealTime += DeltaSeconds;
	Sim->Advance(static_cast<double>(DeltaSeconds) * FMath::Max(0.0f, TimeScale));
	PostProcess->Settings.MotionBlurAmount = TimeScale > 1.01f ? 0.0f : 0.25f;
	LampTestTimer = FMath::Max(0.0f, LampTestTimer - DeltaSeconds);
	if (bBuilt)
	{
		UpdateDynamic(DeltaSeconds);
		UpdateMonitors(DeltaSeconds);
		UpdateSound();
		UpdateLights();
	}
}

void AGERailwayActor::UpdateLights()
{
	// Licht nach Schalterstellung; Scheinwerfer nur am führenden Ende jedes Zuges
	const int32 Fg = Sim->GetSwitch(gex::CabSwitch::LichtFahrgast);
	const int32 Kab = Sim->GetSwitch(gex::CabSwitch::LichtKabine);
	const int32 Sw = Sim->GetSwitch(gex::CabSwitch::Scheinwerfer);
	const bool bBerg = Sim->GetDirection() == gex::Direction::Berg;
	const int32 Key = Fg + 2 * Kab + 4 * Sw + 16 * (bBerg ? 1 : 0);
	if (Key == LightStateKey)
	{
		return;
	}
	LightStateKey = Key;
	for (UPointLightComponent* L : InteriorLights)
	{
		if (L)
		{
			L->SetIntensity(Fg ? 650.0f : 0.0f);
		}
	}
	for (UPointLightComponent* L : CabLights)
	{
		if (L)
		{
			L->SetIntensity(Kab ? 350.0f : 0.0f);
		}
	}
	for (int32 I = 0; I < Headlights.Num(); ++I)
	{
		USpotLightComponent* S = Headlights[I];
		if (!S)
		{
			continue;
		}
		const int32 Train = I / 2;
		const bool bUphillEnd = (I % 2) == 0;
		const bool bTrainGoesUp = (Train == 0) == bBerg;
		const bool bLeading = bUphillEnd == bTrainGoesUp;
		S->SetIntensity(bLeading && Sw > 0 ? (Sw == 2 ? 24000.0f : 9000.0f) : 0.0f);
		S->SetInnerConeAngle(Sw == 2 ? 5.0f : 8.0f);
		S->SetOuterConeAngle(Sw == 2 ? 15.0f : 26.0f);
	}
}

FTransform AGERailwayActor::TrainTransform(int32 TrainIndex) const
{
	const double Xc = Sim->GetTrainPosition(TrainIndex);
	return FTransform(FRotator(0.0, TrainYaw(TrainIndex, Xc), 0.0), TrackPoint(Xc, TrainLateral(TrainIndex, Xc), 0.0));
}

int32 AGERailwayActor::ActiveCabIndex() const
{
	if (CabTrain < 0)
	{
		return -1;
	}
	const bool bTrainGoesUp = (CabTrain == 0) == (Sim->GetDirection() == gex::Direction::Berg);
	return CabIndex(CabTrain, bTrainGoesUp);
}

UPrimitiveComponent* AGERailwayActor::GetTrainBody(int32 TrainIndex) const
{
	return TrainBodies.IsValidIndex(TrainIndex) ? TrainBodies[TrainIndex].Get() : nullptr;
}

void AGERailwayActor::UpdateDynamic(float DeltaSeconds)
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const double Cl = P.TrainLength / P.Compartments;
	const double SlopeDeg = FMath::RadiansToDegrees(FMath::Asin(F.Z));

	// Züge und Fahrgasttüren (waagrechte Schiebetüren, öffnen zur Zugmitte)
	TArray<FTransform> Doors;
	Doors.Reserve(2 * P.Compartments);
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const FTransform Tf = TrainTransform(Train);
		TrainBodies[Train]->SetWorldTransform(Tf);
		const double Slide = Sim->GetTrain(Train).DoorProgress * 0.95 * F.X;
		for (int32 K = 0; K < P.Compartments; ++K)
		{
			const double C = DoorCenter(K, P.Compartments, Cl);
			const double Dir = C > 0.0 ? -1.0 : 1.0;
			const FVector Local((C * F.X + Dir * Slide) * CmPerM, 0.0, FloorOf(K, Cl, F.Z) * CmPerM);
			Doors.Add(FTransform(Tf.GetRotation(), Tf.TransformPosition(Local)));
		}
	}
	TrainDoorIsm->BatchUpdateInstancesTransforms(0, Doors, true, true, true);

	// Bahnsteigsperren: Schrankenbaum schwenkt hoch, Gitterstäbe bleiben senkrecht, LED rot/grün
	TArray<FTransform> Booms;
	TArray<FTransform> Pickets;
	for (int32 Station = 0; Station < 2; ++Station)
	{
		const double Us = Station == 0 ? 0.0 : P.TrackLength;
		const double Progress = Sim->GetStation(Station).DoorProgress;
		const double Pitch = SlopeDeg + 62.0 * Progress;
		const FVector BoomDir = FRotator(Pitch, 0.0, 0.0).Vector();
		for (int32 K = 0; K < P.Compartments; ++K)
		{
			const double Up = Us + DoorCenter(K, P.Compartments, Cl) - 0.62;
			const FVector Pivot = TrackPoint(Up, -FenceLine + 0.18, 0.0) + FVector(0.0, 0.0, (StepAboveRail - 0.09 + 0.95) * CmPerM);
			Booms.Add(FTransform(FRotator(Pitch, 0.0, 0.0), Pivot));
			for (int32 I = 0; I < PicketsPerGate; ++I)
			{
				Pickets.Add(FTransform(FRotator::ZeroRotator, Pivot + BoomDir * (18.0 + I * 17.0)));
			}
		}
		if (GateLedMid.IsValidIndex(Station))
		{
			const bool bOpen = Progress > 0.05;
			const FLinearColor Col = bOpen ? FLinearColor(0.1f, 1.0f, 0.35f) : FLinearColor(1.0f, 0.06f, 0.04f);
			GateLedMid[Station]->SetVectorParameterValue(TEXT("Color"), Col);
			GateLedMid[Station]->SetVectorParameterValue(TEXT("EmissiveColor"), Col);
		}
	}
	GateBoomIsm->BatchUpdateInstancesTransforms(0, Booms, true, true, true);
	GatePicketIsm->BatchUpdateInstancesTransforms(0, Pickets, true, true, true);

	// Seile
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
			Rope.Add(FTransform(FRotationMatrix::MakeFromZ(D.GetSafeNormal()).Rotator(), 0.5 * (Pa + Pb),
				FVector(0.026, 0.026, D.Size() / CmPerM)));
		}
	}
	RopeIsm->BatchUpdateInstancesTransforms(0, Rope, true, true, true);

	// Bedienelemente aller Kommandostände
	for (FGECabControls& Controls : CabControls)
	{
		Controls.Update(*Sim, DeltaSeconds, RealTime, LampTestTimer > 0.0f, CameraSource);
	}

	// Fahrstandskamera: Fahrersitz im Kommandostand in Fahrtrichtung
	const int32 Cab = ActiveCabIndex();
	if (Cab >= 0 && Consoles.IsValidIndex(Cab))
	{
		const bool bUp = (Cab % 2) == 0;
		const FTransform Ct = Consoles[Cab]->GetComponentTransform();
		CabLean = FMath::FInterpTo(CabLean, CabLeanTarget, DeltaSeconds, 6.0f);
		// Sitz -> über die Pultvorderkante gebeugt (FREY-Panel und Schilder lesbar)
		const FVector Eye = Ct.TransformPosition(FMath::Lerp(FVector(-42.0, 0.0, 128.0), FVector(-4.0, 0.0, 116.0), CabLean));
		// beim Vorbeugen den Blick auf Pult und FREY-Panel senken
		const float BasePitch = (bUp ? -13.0f : -19.0f) - 24.0f * CabLean;
		const FRotator Look(BasePitch + CabPitch, CabYaw, 0.0f);
		CabCamera->SetWorldLocationAndRotation(Eye, Ct.GetRotation() * Look.Quaternion());
	}
}

void AGERailwayActor::UpdateMonitors(float DeltaSeconds)
{
	using namespace GERailway;
	const bool bInCab = CabTrain >= 0;
	MonitorTimer += DeltaSeconds;
	if (ScreenRenderer && FreyTarget && FreyScreenWidget.IsValid() && MonitorTimer >= (bInCab ? 1.0f / 30.0f : 0.25f))
	{
		ScreenRenderer->DrawWidget(FreyTarget, FreyScreenWidget.ToSharedRef(),
			FVector2D(SGEFreyPanel::BaseWidth, SGEFreyPanel::BaseHeight), MonitorTimer);
		MonitorTimer = 0.0f;
	}

	CaptureTimer += DeltaSeconds;
	if (!bInCab || CaptureTimer < 0.2f)
	{
		return;
	}
	CaptureTimer = 0.0f;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	FVector Loc;
	FRotator Rot;
	if (CameraSource == 0)
	{
		// Frontkamera des eigenen Zuges in Fahrtrichtung
		const bool bUp = (ActiveCabIndex() % 2) == 0;
		const double Sign = bUp ? 1.0 : -1.0;
		const FTransform Tf = TrainTransform(CabTrain);
		const double U = Sign * (TrainHalf + 0.4);
		Loc = Tf.TransformPosition(FVector(U * F.X, 0.0, U * F.Z + 1.1) * CmPerM);
		Rot = (Tf.GetRotation() * FRotator(Sign * FMath::RadiansToDegrees(FMath::Asin(F.Z)) - 3.0, bUp ? 0.0 : 180.0, 0.0).Quaternion()).Rotator();
	}
	else
	{
		// Bahnsteigkameras Tal (1) und Berg (2)
		const double Us = CameraSource == 1 ? 0.0 : P.TrackLength;
		Loc = TrackPoint(Us + 24.0, -3.2, 5.2);
		Rot = (TrackPoint(Us - 4.0, 0.0, 1.5) - Loc).Rotation();
	}
	TrackCamera->SetWorldLocationAndRotation(Loc, Rot);
	TrackCamera->CaptureScene();
}

USceneComponent* AGERailwayActor::IntercomConsole() const
{
	int32 Cab = ActiveCabIndex();
	if (Cab < 0)
	{
		Cab = CabIndex(0, Sim->GetDirection() == gex::Direction::Berg);
	}
	return Consoles.IsValidIndex(Cab) ? Consoles[Cab].Get() : nullptr;
}

void AGERailwayActor::PlayAt(USoundBase* Sound, USceneComponent* AttachTo, const FVector& Location, float Volume)
{
	if (!Sound)
	{
		return;
	}
	UE_LOG(LogTemp, Log, TEXT("GESound: %s"), *Sound->GetName());
	if (AttachTo)
	{
		UGameplayStatics::SpawnSoundAttached(Sound, AttachTo, NAME_None, Location, EAttachLocation::KeepRelativeOffset, true,
			Volume * GERailway::MasterGain, 1.0f,
			0.0f, NearAttenuation);
	}
	else
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Location, Volume * GERailway::MasterGain, 1.0f, 0.0f, NearAttenuation);
	}
}

void AGERailwayActor::UpdateSound()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double V = FMath::Abs(Sim->GetVelocity());
	const float Speed01 = static_cast<float>(FMath::Clamp(V / P.VMax, 0.0, 1.2));
	for (UAudioComponent* A : RollingAudio)
	{
		if (A)
		{
			A->SetVolumeMultiplier(FMath::Pow(Speed01, 0.7f) * 0.9f * MasterGain);
			A->SetPitchMultiplier(0.55f + 0.6f * Speed01);
		}
	}
	if (DriveAudio)
	{
		DriveAudio->SetVolumeMultiplier((0.15f + 0.85f * Speed01) * MasterGain);
		DriveAudio->SetPitchMultiplier(0.6f + 0.55f * Speed01);
	}

	auto S = [this](const TCHAR* Name) -> USoundBase*
	{
		TObjectPtr<USoundBase>* Found = Sounds.Find(FName(Name));
		return Found ? Found->Get() : nullptr;
	};

	// Gegensprechstelle am aktiven Pult
	USceneComponent* Desk = IntercomConsole();
	const gex::IntercomState Talk = Sim->GetIntercomState();
	for (UAudioComponent* A : {IntercomRingAudio.Get(), IntercomAlarmAudio.Get()})
	{
		if (A && Desk && A->GetAttachParent() != Desk)
		{
			A->AttachToComponent(Desk, FAttachmentTransformRules::KeepRelativeTransform);
			A->SetRelativeLocation(IntercomSpeaker);
		}
	}
	if (IntercomRingAudio)
	{
		IntercomRingAudio->SetVolumeMultiplier(Talk == gex::IntercomState::Rufen ? 0.8f * MasterGain : 0.0f);
	}
	if (IntercomAlarmAudio)
	{
		IntercomAlarmAudio->SetVolumeMultiplier(Talk == gex::IntercomState::Eingehend ? 1.0f * MasterGain : 0.0f);
	}
	const FVector InTrain(0.0, 0.0, 250.0);
	for (const gex::SimEvent Ev : Sim->PopEvents())
	{
		for (int32 Train = 0; Train < 2; ++Train)
		{
			USceneComponent* Body = TrainBodies[Train];
			switch (Ev)
			{
			case gex::SimEvent::TuerenOeffnen:
				PlayAt(S(TEXT("Chime")), Body, InTrain);
				PlayAt(S(TEXT("DoorMotor")), Body, FVector(0.0, -110.0, 150.0), 0.7f);
				break;
			case gex::SimEvent::TuerenSchliessen:
				if (Sim->GetSwitch(gex::CabSwitch::Lautsprecher) == 1)
				{
					PlayAt(S(TEXT("Ann_Abfahrt")), Body, InTrain);
				}
				PlayAt(S(TEXT("DoorMotor")), Body, FVector(0.0, -110.0, 150.0), 0.7f);
				break;
			case gex::SimEvent::Abfahrtssignal:
				PlayAt(S(TEXT("Chime")), Body, InTrain);
				break;
			case gex::SimEvent::Abfahrt:
				// Halbautomatik/Hand: kein vorgeschaltetes Abfahrtssignal -> Gong beim Anfahren
				if (!bDepartureSignalled)
				{
					PlayAt(S(TEXT("Chime")), Body, InTrain);
				}
				break;
			case gex::SimEvent::DurchsageAnkunft:
			{
				// Zug 1 fährt in Fahrtrichtung, Zug 2 entgegengesetzt
				const bool bToBerg = (Train == 0) == (Sim->GetDirection() == gex::Direction::Berg);
				PlayAt(S(bToBerg ? TEXT("Ann_Berg") : TEXT("Ann_Tal")), Body, InTrain);
				break;
			}
			case gex::SimEvent::Sicherheitsbremse:
			case gex::SimEvent::Schienenbremse:
				PlayAt(S(TEXT("Brake")), Body, FVector(0.0, 0.0, 50.0));
				break;
			case gex::SimEvent::NotHalt:
				PlayAt(S(TEXT("Alarm")), Body, InTrain, 0.8f);
				break;
			case gex::SimEvent::DurchsageTueren:
				PlayAt(S(TEXT("Ann_Tueren")), Body, InTrain);
				break;
			case gex::SimEvent::DurchsageStoerung:
				PlayAt(S(TEXT("Ann_Stoerung")), Body, InTrain);
				break;
			default:
				break;
			}
		}
		if (Ev == gex::SimEvent::Abfahrtssignal)
		{
			bDepartureSignalled = true;
		}
		else if (Ev == gex::SimEvent::Abfahrt)
		{
			bDepartureSignalled = false;
		}
		if (Ev == gex::SimEvent::Bremsprobe)
		{
			// Sicherheitsbremse an der Treibscheibe (Bergstation) fällt ein
			PlayAt(S(TEXT("Brake")), nullptr, TrackPoint(P.TrackLength + 20.0, 0.0, 4.0), 1.0f);
		}
		// Gegensprechstelle: Stimme der Gegenstelle bzw. Klick beim Auflegen
		if (Ev == gex::SimEvent::SprechVerbunden)
		{
			const gex::IntercomPartner With = Sim->GetIntercomPartner();
			const TCHAR* Voice = With == gex::IntercomPartner::Leitstand ? TEXT("Sprech_Leitstand")
				: (With == gex::IntercomPartner::Talstation ? TEXT("Sprech_Tal") : TEXT("Sprech_Notruf"));
			PlayAt(S(TEXT("Click")), Desk, IntercomSpeaker, 0.6f);
			PlayAt(S(Voice), Desk, IntercomSpeaker);
		}
		else if (Ev == gex::SimEvent::SprechEnde)
		{
			PlayAt(S(TEXT("Click")), Desk, IntercomSpeaker, 0.6f);
		}
		// Sperren piepen beim Öffnen und Schließen
		if (Ev == gex::SimEvent::TuerenOeffnen || Ev == gex::SimEvent::TuerenSchliessen)
		{
			PlayAt(S(TEXT("GateBeep")), nullptr, TrackPoint(0.0, -FenceLine, 2.0), 0.8f);
			PlayAt(S(TEXT("GateBeep")), nullptr, TrackPoint(P.TrackLength, -FenceLine, 2.0), 0.8f);
		}
	}
}

// ---------------------------------------------------------------------------
// Bedienung
// ---------------------------------------------------------------------------

bool AGERailwayActor::HandleControlHit(const FHitResult& Hit)
{
	UPrimitiveComponent* Comp = Hit.GetComponent();
	const FName Id = FGECabControls::IdFromComponent(Comp);
	if (Id.IsNone())
	{
		return false;
	}
	const int32 Cab = ActiveCabIndex();
	if (CabControls.IsValidIndex(Cab))
	{
		CabControls[Cab].Press(Id);
	}
	const EGECabKind Kind = CabControls.IsValidIndex(Cab) ? CabControls[Cab].KindOf(Id) : EGECabKind::Push;
	const TCHAR* ClickName = Kind == EGECabKind::Key ? TEXT("ClickKey") : (Kind == EGECabKind::Knob ? TEXT("ClickKnob") : TEXT("Click"));
	TObjectPtr<USoundBase>* Click = Sounds.Find(ClickName);
	PlayAt(Click ? Click->Get() : nullptr, nullptr, Hit.ImpactPoint, 0.6f);

	gex::FunicularSim& S = *Sim;
	const FString Name = Id.ToString();
	if (Name == TEXT("SCREEN"))
	{
		// Trefferpunkt -> Bildkoordinaten des FREY-Panels (Ebene 100 x 100 Einheiten, um die Normale gedreht)
		const FVector Local = Comp->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint);
		const FVector2f Uv((Local.X + 50.0f) / 100.0f, (Local.Y + 50.0f) / 100.0f);
		UE_LOG(LogTemp, Log, TEXT("GECab: Bildschirm lokal=%s UV=%s"), *Local.ToString(), *Uv.ToString());
		if (FreyScreenWidget.IsValid())
		{
			FreyScreenWidget->ClickAt(FVector2f(Uv.X * SGEFreyPanel::BaseWidth, Uv.Y * SGEFreyPanel::BaseHeight));
		}
	}
	else if (Name == TEXT("START")) S.PressStart();
	else if (Name == TEXT("HALT")) S.PressHalt();
	else if (Name == TEXT("QUITT")) S.Acknowledge();
	else if (Name == TEXT("TUER_AUF")) S.DoorsOpen();
	else if (Name == TEXT("TUER_ZU")) S.DoorsClose();
	else if (Name == TEXT("RICHTUNG")) S.ToggleDirection();
	else if (Name == TEXT("DS_TUER")) S.Announce(gex::Announcement::Tueren);
	else if (Name == TEXT("DS_STOER")) S.Announce(gex::Announcement::Stoerung);
	else if (Name == TEXT("LAMPTEST")) LampTestTimer = 2.5f;
	else if (Name == TEXT("NOTHALT")) S.ToggleNotHalt();
	else if (Name == TEXT("KEY_MODE")) S.SetMode(static_cast<gex::Mode>((static_cast<int32>(S.GetMode()) + 1) % 4));
	else if (Name == TEXT("KNOB_CAM")) CameraSource = (CameraSource + 1) % 3;
	else if (Name == TEXT("LEVER")) S.SetLever(0.0);
	else if (Name == TEXT("SW_ANTRIEB")) S.ToggleSwitch(gex::CabSwitch::Antrieb);
	else if (Name == TEXT("SW_TUER")) S.ToggleSwitch(gex::CabSwitch::Tuerfreigabe);
	else if (Name == TEXT("SW_LICHT_FG")) S.ToggleSwitch(gex::CabSwitch::LichtFahrgast);
	else if (Name == TEXT("SW_LICHT_KAB")) S.ToggleSwitch(gex::CabSwitch::LichtKabine);
	else if (Name == TEXT("SW_SCHEINW")) S.ToggleSwitch(gex::CabSwitch::Scheinwerfer);
	else if (Name == TEXT("SW_HEIZUNG")) S.ToggleSwitch(gex::CabSwitch::Heizung);
	else if (Name == TEXT("SW_LAUTSPR")) S.ToggleSwitch(gex::CabSwitch::Lautsprecher);
	else if (Name == TEXT("SW_LADEN")) S.ToggleSwitch(gex::CabSwitch::Ladeschiene);
	else if (Name == TEXT("BREMSPROBE")) S.StartBrakeTest();
	else if (Name == TEXT("SPR_BERG")) S.IntercomCall(gex::IntercomPartner::Leitstand);
	else if (Name == TEXT("SPR_TAL")) S.IntercomCall(gex::IntercomPartner::Talstation);
	else if (Name == TEXT("SPR_AN")) S.IntercomAnswer();
	else if (Name == TEXT("SPR_ENDE")) S.IntercomHangUp();
	else if (Name == TEXT("HUPE"))
	{
		TObjectPtr<USoundBase>* Horn = Sounds.Find(TEXT("Horn"));
		const int32 Train = FMath::Max(0, CabTrain);
		PlayAt(Horn ? Horn->Get() : nullptr, TrainBodies[Train], FVector(0.0, 0.0, 100.0));
	}
	return true;
}

void AGERailwayActor::DebugExportMonitors()
{
	if (TrackCamera && CameraTarget)
	{
		const int32 SavedCab = CabTrain;
		if (CabTrain < 0)
		{
			CabTrain = 0;
		}
		CaptureTimer = 1.0f;
		UpdateMonitors(0.0f);
		CabTrain = SavedCab;
		UKismetRenderingLibrary::ExportRenderTarget(this, CameraTarget, FPaths::ProjectSavedDir(), TEXT("monitor_kamera.png"));
	}
	if (FreyTarget)
	{
		UKismetRenderingLibrary::ExportRenderTarget(this, FreyTarget, FPaths::ProjectSavedDir(), TEXT("monitor_frey.png"));
	}
	UE_LOG(LogTemp, Log, TEXT("GEDebug: Monitorbilder nach %s geschrieben"), *FPaths::ProjectSavedDir());
}

void AGERailwayActor::ToggleAudioRecording()
{
	if (!bRecordingAudio)
	{
		UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 600.0f);
		bRecordingAudio = true;
		UE_LOG(LogTemp, Log, TEXT("GEDebug: Tonaufnahme gestartet"));
		return;
	}
	bRecordingAudio = false;
	const FString Name = FString::Printf(TEXT("aufnahme_%d"), ++RecordingCount);
	const FString Dir = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Audio"));
	UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, Name, Dir);
	UE_LOG(LogTemp, Log, TEXT("GEDebug: Tonaufnahme %s/%s.wav"), *Dir, *Name);
}

void AGERailwayActor::AdjustLever(float Delta)
{
	Sim->SetLever(Sim->GetLever() + Delta);
}

bool AGERailwayActor::FindNearbyCab(const FVector& Position, int32& OutTrain) const
{
	using namespace GERailway;
	const FVector F = TrackForward();
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const FTransform Tf = TrainTransform(Train);
		for (const bool bUp : {true, false})
		{
			const double U = (bUp ? 1.0 : -1.0) * (TrainHalf - 1.7);
			const FVector Door = Tf.TransformPosition(FVector(U * F.X * CmPerM, -115.0, (CabFloor(bUp) + 1.0) * CmPerM));
			if (FVector::Dist(Door, Position) < 220.0)
			{
				OutTrain = Train;
				return true;
			}
		}
	}
	return false;
}

FVector AGERailwayActor::GetCabExitPoint(int32 TrainIndex) const
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const double Cl = P.TrainLength / P.Compartments;
	const bool bTrainGoesUp = (TrainIndex == 0) == (Sim->GetDirection() == gex::Direction::Berg);
	const double U = (bTrainGoesUp ? 1.0 : -1.0) * (TrainHalf - CabLen - 1.0);
	const int32 K = bTrainGoesUp ? P.Compartments - 1 : 0;
	return TrainTransform(TrainIndex).TransformPosition(FVector(U * F.X * CmPerM, 0.0, (FloorOf(K, Cl, F.Z) + 1.0) * CmPerM));
}

void AGERailwayActor::SetCabTrain(int32 TrainIndex)
{
	CabTrain = TrainIndex;
	CabYaw = 0.0f;
	CabPitch = 0.0f;
	if (bBuilt)
	{
		UpdateDynamic(0.0f);
	}
}

void AGERailwayActor::AddCabLook(float DeltaYaw, float DeltaPitch)
{
	CabYaw = FMath::Clamp(CabYaw + DeltaYaw, -170.0f, 170.0f);
	CabPitch = FMath::Clamp(CabPitch + DeltaPitch, -60.0f, 60.0f);
}

FTransform AGERailwayActor::GetDefaultViewpoint() const
{
	const FVector Pos = TrackPoint(22.0, -4.2, 2.6);
	const FVector Target = TrackPoint(9.0, 0.0, 1.8);
	return FTransform((Target - Pos).Rotation(), Pos);
}

FTransform AGERailwayActor::GetWalkStart() const
{
	// Bahnsteig Talstation vor der Tür von Abteil 5 (Zug 1), Blick zum Zug
	const gex::Params& P = Sim->GetParams();
	const double U = GERailway::DoorCenter(4, P.Compartments, P.TrainLength / P.Compartments);
	const FVector Pos = TrackPoint(U, -2.7, 0.0) + FVector(0.0, 0.0, (GERailway::StepAboveRail + 1.0) * GERailway::CmPerM);
	return FTransform(FRotator(0.0, 90.0, 0.0), Pos);
}
