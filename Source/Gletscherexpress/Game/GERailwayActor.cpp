#include "Game/GERailwayActor.h"

#include "Camera/CameraComponent.h"
#include "Components/AudioComponent.h"
#include "Components/ExponentialHeightFogComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/RectLightComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Components/SkyLightComponent.h"
#include "Components/VolumetricCloudComponent.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Algo/Reverse.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/HitResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Game/GECrowd.h"
#include "Game/GELeitstandDisplay.h"
#include "Game/GEFreyPanel.h"
#include "Game/GEInfoDisplay.h"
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
#include "Game/GERailwayConst.h"
#include "Game/GERockData.h"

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
	GatePedestalIsm = CreateIsm(TEXT("GatePedestals"), TEXT("/Game/Art/Meshes/SM_GatePedestal.SM_GatePedestal"));
	// LED-Köpfe je Station und Bahnsteigseite (Index Station*2 + Seite, Seite 0 = rechts/Bahnsteigseite)
	GateLedIsm.Add(CreateIsm(TEXT("GateLedTalR"), TEXT("/Game/Art/Meshes/SM_GateLed.SM_GateLed"), false, false));
	GateLedIsm.Add(CreateIsm(TEXT("GateLedTalL"), TEXT("/Game/Art/Meshes/SM_GateLed.SM_GateLed"), false, false));
	GateLedIsm.Add(CreateIsm(TEXT("GateLedBergR"), TEXT("/Game/Art/Meshes/SM_GateLed.SM_GateLed"), false, false));
	GateLedIsm.Add(CreateIsm(TEXT("GateLedBergL"), TEXT("/Game/Art/Meshes/SM_GateLed.SM_GateLed"), false, false));
	GateBoomIsm = CreateIsm(TEXT("GateBooms"), TEXT("/Game/Art/Meshes/SM_GateBoom.SM_GateBoom"));
	GatePicketIsm = CreateIsm(TEXT("GatePickets"), TEXT("/Game/Art/Meshes/SM_GatePicket.SM_GatePicket"));
	GateLowerIsm = CreateIsm(TEXT("GateLowerBars"), TEXT("/Game/Art/Meshes/SM_GatePicket.SM_GatePicket"));
	FenceIsm = CreateIsm(TEXT("Fences"), TEXT("/Game/Art/Meshes/SM_Fence.SM_Fence"));
	RopeIsm = CreateIsm(TEXT("Rope"), TEXT("/Engine/BasicShapes/Cylinder.Cylinder"), false, false);
	EscapeSignIsm = CreateIsm(TEXT("EscapeSigns"), TEXT("/Game/Art/Meshes/SM_EscapeSign.SM_EscapeSign"), false, false);
	HmPlateIsm = CreateIsm(TEXT("HmPlates"), TEXT("/Game/Art/Meshes/SM_HmPlate.SM_HmPlate"), false, false);
	MarkerIsm = CreateIsm(TEXT("MarkerLights"), TEXT("/Game/Art/Meshes/SM_MarkerLight.SM_MarkerLight"), false, false);
	StationLightIsm = CreateIsm(TEXT("StationLights"), TEXT("/Game/Art/Meshes/SM_StationLight.SM_StationLight"), true, false);
	HallLightIsm = CreateIsm(TEXT("HallLights"), TEXT("/Game/Art/Meshes/SM_StationLight.SM_StationLight"), true, false);
	if (RopeMaterial)
	{
		RopeIsm->SetMaterial(0, RopeMaterial);
	}

	TalHall = CreateMeshComponent(TEXT("TalHall"), TEXT("/Game/Art/Meshes/SM_TalHall.SM_TalHall"));
	MachineHall = CreateMeshComponent(TEXT("MachineHall"), TEXT("/Game/Art/Meshes/SM_MachineHall.SM_MachineHall"));
	// Bahnsteige: [Station*2 + Seite] (Seite 0 = rechts/Bahnsteigseite, 1 = links), dahinter die Querungen Tal/Berg
	Platforms.Add(CreateMeshComponent(TEXT("PlatformTal"), TEXT("/Game/Art/Meshes/SM_PlatformTal.SM_PlatformTal")));
	Platforms.Add(CreateMeshComponent(TEXT("PlatformTalL"), TEXT("/Game/Art/Meshes/SM_PlatformTalL.SM_PlatformTalL")));
	Platforms.Add(CreateMeshComponent(TEXT("PlatformBerg"), TEXT("/Game/Art/Meshes/SM_PlatformBerg.SM_PlatformBerg")));
	Platforms.Add(CreateMeshComponent(TEXT("PlatformBergL"), TEXT("/Game/Art/Meshes/SM_PlatformBergL.SM_PlatformBergL")));
	Platforms.Add(CreateMeshComponent(TEXT("CrossingTal"), TEXT("/Game/Art/Meshes/SM_CrossingTal.SM_CrossingTal")));
	Platforms.Add(CreateMeshComponent(TEXT("CrossingBerg"), TEXT("/Game/Art/Meshes/SM_CrossingBerg.SM_CrossingBerg")));
	for (int32 Station = 0; Station < 2; ++Station)
	{
		CabGateIsm.Add(CreateIsm(Station == 0 ? FName(TEXT("CabGatesTal")) : FName(TEXT("CabGatesBerg")),
			TEXT("/Game/Art/Meshes/SM_CabGatePanel.SM_CabGatePanel")));
	}
	BergCavern = CreateMeshComponent(TEXT("BergCavern"), TEXT("/Game/Art/Meshes/SM_BergCavern.SM_BergCavern"));
	BergExit = CreateMeshComponent(TEXT("BergExit"), TEXT("/Game/Art/Meshes/SM_BergExit.SM_BergExit"));
	TrackEndTal = CreateMeshComponent(TEXT("TrackEndTal"), TEXT("/Game/Art/Meshes/SM_TrackEndTal.SM_TrackEndTal"));
	TrackEndBerg = CreateMeshComponent(TEXT("TrackEndBerg"), TEXT("/Game/Art/Meshes/SM_TrackEndBerg.SM_TrackEndBerg"));
	MachineRoomBerg = CreateMeshComponent(TEXT("MachineRoomBerg"), TEXT("/Game/Art/Meshes/SM_MachineRoomBerg.SM_MachineRoomBerg"));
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

	TerrainNear = CreateMeshComponent(TEXT("TerrainNear"), TEXT("/Game/Art/Meshes/SM_TerrainNear.SM_TerrainNear"));
	TerrainFar = CreateMeshComponent(TEXT("TerrainFar"), TEXT("/Game/Art/Meshes/SM_TerrainFar.SM_TerrainFar"));
	TerrainTal = CreateMeshComponent(TEXT("TerrainTal"), TEXT("/Game/Art/Meshes/SM_TerrainTal.SM_TerrainTal"));
	TerrainExit = CreateMeshComponent(TEXT("TerrainExit"), TEXT("/Game/Art/Meshes/SM_TerrainExit.SM_TerrainExit"));
	TalEntrance = CreateMeshComponent(TEXT("TalEntrance"), TEXT("/Game/Art/Meshes/SM_TalEntrance.SM_TalEntrance"));
	TalOutside = CreateMeshComponent(TEXT("TalOutside"), TEXT("/Game/Art/Meshes/SM_TalOutside.SM_TalOutside"));
	TalShell = CreateMeshComponent(TEXT("TalShell"), TEXT("/Game/Art/Meshes/SM_TalShell.SM_TalShell"));
	for (UStaticMeshComponent* T : {TerrainNear.Get(), TerrainFar.Get(), TerrainTal.Get(), TerrainExit.Get()})
	{
		if (T)
		{
			T->bCastShadowAsTwoSided = true;     // Sonne trifft das Gelände auch von unten (über den Hohlräumen)
		}
	}
	// Sonne: Spätsommer-Nachmittag aus Südwest, ~40° hoch (Strecke zeigt bergwärts nach SSO, Azimut ~170°)
	Sun = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Sun"));
	Sun->SetupAttachment(SceneRoot);
	Sun->SetMobility(EComponentMobility::Movable);
	Sun->SetUsingAbsoluteRotation(true);
	Sun->SetWorldRotation(FRotator(-38.0f, 235.0f, 0.0f));
	Sun->Intensity = 85000.0f;                    // lux
	Sun->LightSourceAngle = 0.53f;
	Sun->bAtmosphereSunLight = true;
	Sun->CastShadows = true;
	// Volumetrischer Nebel nutzt keine Raytracing-Schatten -> Sonne/Himmel würden den Tunneldunst von innen aufhellen
	Sun->VolumetricScatteringIntensity = 0.0f;
	// Eigener Lichtkanal: transluzentes Glas (Zug, Türen) nutzt ebenfalls keine Raytracing-Schatten und leuchtete unter
	// Tage weiß auf. Nur die Außenobjekte (Gelände, Ausgang, Schiebetür) empfangen Kanal 1.
	Sun->LightingChannels.bChannel0 = false;
	Sun->LightingChannels.bChannel1 = true;
	SkyAtmosphere = CreateDefaultSubobject<USkyAtmosphereComponent>(TEXT("SkyAtmosphere"));
	SkyAtmosphere->SetupAttachment(SceneRoot);
	SkyLight = CreateDefaultSubobject<USkyLightComponent>(TEXT("SkyLight"));
	SkyLight->SetupAttachment(SceneRoot);
	SkyLight->SetMobility(EComponentMobility::Movable);
	SkyLight->bRealTimeCapture = true;
	SkyLight->Intensity = 0.0f;                   // UpdateOutside blendet es draußen ein
	SkyLight->VolumetricScatteringIntensity = 0.0f;
	Clouds = CreateDefaultSubobject<UVolumetricCloudComponent>(TEXT("Clouds"));
	Clouds->SetupAttachment(SceneRoot);
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> CloudMat(
		TEXT("/Engine/EngineSky/VolumetricClouds/m_SimpleVolumetricCloud_Inst.m_SimpleVolumetricCloud_Inst"));
	if (CloudMat.Succeeded())
	{
		Clouds->SetMaterial(CloudMat.Object);
	}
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
	// unten wie Abteil 1 (build_train.py CAB_FLOOR_DN = floor_of(0)): ebenerdig vom gemeinsamen Podest
	return bUphillEnd ? GERailway::TrainHalf * SinA + GERailway::FloorOff
					  : (-GERailway::TrainHalf + GERailway::TrainHalf / 4.0) * SinA + GERailway::FloorOff;
}

void AGERailwayActor::AddModule(UInstancedStaticMeshComponent* Ism, double X, double Lateral, double YawDeg, const FVector& Scale,
	double ExtraZ)
{
	const FVector Location = TrackPoint(X, Lateral, 0.0) + FVector(0.0, 0.0, ExtraZ * GERailway::CmPerM);
	Ism->AddInstance(FTransform(FRotator(0.0, YawDeg, 0.0), Location, Scale), true);
}

void AGERailwayActor::MakeHighBayLight(UPointLightComponent* Light, UInstancedStaticMeshComponent* Ism)
{
	// Hallenstrahler (Foto Bergstation): Lichtpunkt in der Reflektorglocke; die Glocke wirft Schatten und lenkt das
	// Licht nach unten, das Gewölbe darüber bleibt dunkler wie im Original
	if (Light)
	{
		Light->SetSourceRadius(7.0f);
		UInstancedStaticMeshComponent* Target = Ism ? Ism : StationLightIsm.Get();
		if (Target)
		{
			Target->AddInstance(FTransform(FRotator(0.0, TrackForward().Rotation().Yaw, 0.0),
				Light->GetComponentLocation()), true);
		}
		if (!Ism)
		{
			StationLights.Add(Light);
		}
	}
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
	// Alle Leuchten werfen Schatten (Raytracing-Schatten, weich über SourceRadius); bShadows bleibt für Sonderfälle
	Light->CastShadows = true;
	(void)bShadows;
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
	// Diagnose-Startoptionen (Grafikfehler eingrenzen): -GENoSun -GENoClouds -GENoAtmo -GENoTerrain
	const TCHAR* Cmd = FCommandLine::Get();
	if (!FParse::Param(Cmd, TEXT("GENoCrowd")))
	{
		BuildCrowd();
	}
	if (FParse::Param(Cmd, TEXT("GENoSun"))) { Sun->SetVisibility(false); }
	if (FParse::Param(Cmd, TEXT("GENoClouds"))) { Clouds->SetVisibility(false); }
	if (FParse::Param(Cmd, TEXT("GENoAtmo"))) { SkyAtmosphere->SetVisibility(false); SkyLight->SetVisibility(false); }
	if (FParse::Param(Cmd, TEXT("GENoTerrain"))) { TerrainNear->SetVisibility(false); TerrainFar->SetVisibility(false); TerrainExit->SetVisibility(false); }
	if (FParse::Param(Cmd, TEXT("GENoHeadlights"))) { for (USpotLightComponent* L : Headlights) { L->SetVisibility(false); } }
	if (FParse::Param(Cmd, TEXT("GENoCabLights"))) { for (UPointLightComponent* L : CabLights) { L->SetVisibility(false); } }
	if (FParse::Param(Cmd, TEXT("GENoGlass"))) { for (UStaticMeshComponent* G : TrainGlass) { G->SetVisibility(false); } }
}

void AGERailwayActor::BuildStatic()
{
	BuildTrackAndTunnel();
	BuildStations();
	BuildStationClocks();   // nach dem Platzieren der Bahnsteige
	BuildProps();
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

	// Gleis: 10-m-Module von der Seilgrube Tal bis kurz vor die Bergstation; das Reststück bis zum Prellbock steckt in
	// SM_TrackEndBerg (build_world.py track_end_berg_u). Eigenes Raster, unabhängig von den Tunnelmodulen.
	for (double X0 = TrackStartU; X0 + SegmentLength <= L + 16.05 + 1e-3; X0 += SegmentLength)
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
	}
	for (double X0 = -30.0; X0 < L + 30.0; X0 += SegmentLength, ++Index)
	{
		const double Xc = X0 + 0.5 * SegmentLength;
		const bool bLoopTrack = LoopOffset(X0) > 0.01 || LoopOffset(X0 + SegmentLength) > 0.01;   // Wartungstreppen

		if (X0 >= TalHallEnd - 0.01 && X0 < MachineHallEnd - 0.01)
		{
			AddModule(StairIsm, Xc, 0.0, 0.0);     // Wartungstreppe beginnt auf dem Boden der Maschinenhalle
		}
		if (X0 < MachineHallEnd - 0.01 || X0 >= L - BergCavernStart)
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
				TunnelLights.Add(AddPointLight(nullptr, TrackPoint(Xc, -3.25, 4.1), 2200.0f, 22.0f, FLinearColor(1.0f, 0.86f, 0.65f), true, 15.0f));
				TunnelLights.Add(AddPointLight(nullptr, TrackPoint(Xc + 5.0, 3.25, 4.1), 2200.0f, 22.0f, FLinearColor(1.0f, 0.86f, 0.65f), true, 15.0f));
			}
			else
			{
				const bool bCorr = IsCorrugated(Xc, L);
				TunnelLights.Add(AddPointLight(nullptr, TrackPoint(Xc, bCorr ? -2.05 : -2.4, bCorr ? 3.8 : 3.5), 1800.0f, 20.0f,
					FLinearColor(1.0f, 0.86f, 0.65f)));
			}
		}
	}

	if (LoopMin < LoopMax)
	{
		AddModule(LoopPortalIsm, LoopMin, 0.0, 0.0);
		AddModule(LoopPortalIsm, LoopMax, 0.0, 0.0);
	}

	BuildTunnelDetails();
	for (int32 Meter = 500; Meter < static_cast<int32>(L); Meter += 500)
	{
		const double Lat = IsLoopZone(Meter) ? 4.2 : 1.75;
		AddSign(TrackPoint(Meter, Lat, 1.7), FRotator(0.0, -90.0, 0.0), FString::Printf(TEXT("%d"), Meter), 55.0f,
			FColor(255, 220, 60));
	}
}

void AGERailwayActor::BuildTunnelDetails()
{
	using namespace GERailway;
	const double L = Sim->GetParams().TrackLength;
	auto InTube = [this, L](double U) { return U > MachineHallEnd + 4.0 && U < L - BergCavernStart - 4.0 && !IsLoopZone(U); };
	// Orientierungsleuchten am äußeren Treppenholm alle 10 m (beim Fahren gut als Geschwindigkeitseindruck)
	for (double U = MachineHallEnd + 5.0; U < L - BergCavernStart; U += 10.0)
	{
		if (InTube(U))
		{
			MarkerIsm->AddInstance(FTransform(FRotator::ZeroRotator, TrackPoint(U, -2.33, 0.38)), true);
		}
	}
	// Fluchtwegschilder mit Entfernung zu beiden Stationen und Hektometertafeln alle 100 m an der Wand (Treppenseite)
	for (int32 Hm = 1; Hm * 100.0 < L; ++Hm)
	{
		const double U = Hm * 100.0;
		if (!InTube(U))
		{
			continue;
		}
		// Röhrenwand auf der Treppenseite aus dem Querschnitt (build_world.py BORED_C/R bzw. CORR_C/R; Blender +Y = -Y)
		const bool bCorr = IsCorrugated(U, L);
		auto WallAt = [bCorr](double H)
		{
			const double Cy = bCorr ? 0.5 : 0.55, Ch = bCorr ? 1.7 : 1.55, R = bCorr ? 2.85 : 2.95;
			return -(Cy + FMath::Sqrt(FMath::Max(R * R - (H - Ch) * (H - Ch), 0.0)));
		};
		const FVector SignPos = TrackPoint(U, WallAt(2.25) + 0.01, 2.25);
		EscapeSignIsm->AddInstance(FTransform(FRotator::ZeroRotator, SignPos), true);
		const FVector PlatePos = TrackPoint(U, WallAt(1.70) + 0.015, 1.70);
		HmPlateIsm->AddInstance(FTransform(FRotator::ZeroRotator, PlatePos), true);

		// Blick zur Wand (-Y): links = bergwärts, rechts = talwärts
		FString Dist = FString::Printf(TEXT("< %.1f km      %.1f km >"), (L - U) / 1000.0, U / 1000.0).Replace(TEXT("."), TEXT(","));
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(this);
		T->SetupAttachment(SceneRoot);
		T->SetText(FText::FromString(FString(TEXT("NOTAUSGANG\n")) + Dist));
		T->SetWorldSize(5.2f);
		T->SetTextRenderColor(FColor::White);
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetCastShadow(false);
		T->RegisterComponent();
		T->SetWorldLocationAndRotation(SignPos + FVector(0.0, 3.6, 0.0), FRotator(0.0, 90.0, 0.0));

		UTextRenderComponent* H = NewObject<UTextRenderComponent>(this);
		H->SetupAttachment(SceneRoot);
		H->SetText(FText::FromString(FString::Printf(TEXT("%d"), Hm)));
		H->SetWorldSize(11.0f);
		H->SetTextRenderColor(FColor(10, 10, 10));
		H->SetHorizontalAlignment(EHTA_Center);
		H->SetVerticalAlignment(EVRTA_TextCenter);
		H->SetCastShadow(false);
		H->RegisterComponent();
		H->SetWorldLocationAndRotation(PlatePos + FVector(0.0, 2.6, 0.0), FRotator(0.0, 90.0, 0.0));
	}
}

// ---------------------------------------------------------------------------
// Fahrgäste
// ---------------------------------------------------------------------------

int32 AGERailwayActor::VisibleFigures(int32 Passengers) const
{
	// 32 Plätze für Figuren je Zug (eine Figur steht für ca. 6 Personen)
	const int32 Max = Sim->GetParams().MaxPassengers;
	return FMath::Clamp(FMath::RoundToInt(32.0 * Passengers / FMath::Max(1, Max)), 0, 32);
}

FVector AGERailwayActor::TrainSlotLocal(int32 Slot) const
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double Cl = P.TrainLength / P.Compartments;
	const double SinA = P.HeightDiff / P.TrackLength;
	const FVector F = TrackForward();
	const int32 K = FMath::Clamp(Slot / 4, 0, P.Compartments - 1);
	const int32 J = Slot % 4;
	// Endabteile: Kommandostand belegt einen Teil -> enger zur Abteilmitte
	const bool bEnd = K == 0 || K == P.Compartments - 1;
	double Uc = -TrainHalf + (K + 0.5) * Cl + (K == 0 ? 0.92 : (K == P.Compartments - 1 ? -0.92 : 0.0));
	Uc += (J % 2 == 0 ? -1.0 : 1.0) * (bEnd ? 0.32 : 0.62);
	const double Y = J < 2 ? 0.42 : -0.30;
	return FVector(Uc * F.X, Y, FloorOf(K, Cl, SinA)) * CmPerM;
}

FVector AGERailwayActor::StationPoint(int32 Station, double U, double Lat, double ZLocal, bool bTraceFloor) const
{
	// Punkt im Bezugssystem eines in der Station stehenden Zuges (U entlang Zug, Lat quer, ZLocal Höhe in m)
	const FVector F = TrackForward();
	const FVector World = StationFrame[Station].TransformPosition(FVector(U * F.X, Lat, ZLocal) * GERailway::CmPerM);
	if (!bTraceFloor)
	{
		return World;
	}
	// Stufenhöhe per Strahl auf statische Geometrie (Bahnsteigtreppen); Züge sind beweglich und werden nicht getroffen
	FHitResult Hit;
	const FVector Start = World + FVector(0.0, 0.0, 120.0);
	const FVector End = World - FVector(0.0, 0.0, 250.0);
	FCollisionObjectQueryParams Objects(ECC_WorldStatic);
	if (GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Objects, FCollisionQueryParams(TEXT("GEFloor"), true)))
	{
		return Hit.ImpactPoint;
	}
	return World;
}

FGEFigure& AGERailwayActor::AllocFigure()
{
	for (FGEFigure& Fig : Figures)
	{
		if (Fig.State == EGEFigureState::Free)
		{
			Fig.Mesh->SetHiddenInGame(false);
			Fig.Path.Reset();
			Fig.Seg = 0;
			Fig.Delay = 0.0f;
			return Fig;
		}
	}
	FGEFigure& Fig = Figures.AddDefaulted_GetRef();
	UStaticMeshComponent* M = NewObject<UStaticMeshComponent>(this);
	M->SetupAttachment(SceneRoot);
	M->SetMobility(EComponentMobility::Movable);
	M->SetStaticMesh(PersonMeshes.Num() > 0 ? PersonMeshes[FMath::RandRange(0, PersonMeshes.Num() - 1)].Get() : CubeMesh.Get());
	M->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	M->SetCastShadow(true);
	M->RegisterComponent();
	Fig.Mesh = M;
	Fig.Phase = FMath::FRandRange(0.0f, 6.0f);
	return Fig;
}

void AGERailwayActor::ReleaseFigure(FGEFigure& Fig)
{
	if (Fig.Mesh)
	{
		Fig.Mesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
		Fig.Mesh->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
		Fig.Mesh->SetHiddenInGame(true);
	}
	Fig.State = EGEFigureState::Free;
	Fig.Train = -1;
	Fig.Station = -1;
	Fig.Slot = -1;
	Fig.Path.Reset();
}

void AGERailwayActor::UpdatePassengers(float DeltaSeconds)
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double Cl = P.TrainLength / P.Compartments;
	const double SinA = P.HeightDiff / P.TrackLength;
	const float Dt = DeltaSeconds * FMath::Clamp(TimeScale, 1.0f, 20.0f);
	constexpr float WalkSpeed = 125.0f; // cm/s

	if (PersonMeshes.Num() == 0)
	{
		for (int32 I = 0; I < 8; ++I)
		{
			const FString Path = FString::Printf(TEXT("/Game/Art/Meshes/SM_Person%d.SM_Person%d"), I, I);
			if (UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				PersonMeshes.Add(M);
			}
		}
	}
	// Bezugssystem je Station: Lage eines dort haltenden Zuges (bleibt gleich)
	for (int32 T = 0; T < 2; ++T)
	{
		const int32 S = Sim->StationOfTrain(T);
		if (S >= 0 && !bStationFrame[S] && TrainBodies.IsValidIndex(T))
		{
			StationFrame[S] = TrainBodies[T]->GetComponentTransform();
			bStationFrame[S] = true;
		}
	}
	if (!bStationFrame[0] || !bStationFrame[1])
	{
		return;
	}

	auto DoorU = [&](int32 K) { return DoorCenter(K, P.Compartments, Cl); };
	auto ZOf = [&](int32 K) { return FloorOf(K, Cl, SinA); };
	auto WaitSpot = [&](int32 S, int32 I) -> FVector
	{
		const int32 K = (I / 4) % P.Compartments;
		const double U = DoorU(K) + ((I % 2) == 0 ? -0.65 : 0.65);
		const double Lat = (I % 4) < 2 ? -2.55 : -3.25;
		return StationPoint(S, U, Lat, ZOf(K), true);
	};
	auto CountState = [&](EGEFigureState St, int32 Train, int32 Station)
	{
		int32 N = 0;
		for (const FGEFigure& F : Figures)
		{
			N += F.State == St && (Train < 0 || F.Train == Train) && (Station < 0 || F.Station == Station) ? 1 : 0;
		}
		return N;
	};
	auto SlotUsed = [&](int32 Train, int32 Slot)
	{
		for (const FGEFigure& F : Figures)
		{
			if (F.Train == Train && F.Slot == Slot && (F.State == EGEFigureState::InTrain || F.State == EGEFigureState::Board))
			{
				return true;
			}
		}
		return false;
	};
	auto SpotUsed = [&](int32 Station, int32 Spot)
	{
		for (const FGEFigure& F : Figures)
		{
			if (F.Station == Station && F.Slot == Spot && (F.State == EGEFigureState::Waiting || F.State == EGEFigureState::Arrive))
			{
				return true;
			}
		}
		return false;
	};
	auto PlaceInTrain = [&](FGEFigure& Fig, int32 Train, int32 Slot)
	{
		Fig.State = EGEFigureState::InTrain;
		Fig.Train = Train;
		Fig.Station = -1;
		Fig.Slot = Slot;
		Fig.Mesh->AttachToComponent(TrainBodies[Train], FAttachmentTransformRules::KeepRelativeTransform);
		Fig.Mesh->SetRelativeLocationAndRotation(TrainSlotLocal(Slot), FRotator(0.0, FMath::FRandRange(-180.0f, 180.0f), 0.0));
	};
	// Weg Abteil <-> Tür <-> Bahnsteig im Bezugssystem der Station (Zug steht dort)
	auto DoorPath = [&](int32 S, int32 Slot, bool bOut, TArray<FVector>& Out)
	{
		const int32 K = Slot / 4;
		const double Ud = DoorU(K);
		const double Z = ZOf(K);
		const FVector F = TrackForward();
		const FVector SlotW = StationFrame[S].TransformPosition(TrainSlotLocal(Slot));
		TArray<FVector> Pts;
		Pts.Add(SlotW);
		Pts.Add(StationPoint(S, Ud, -0.45, Z, false));
		Pts.Add(StationPoint(S, Ud, -1.20, Z, false));
		Pts.Add(StationPoint(S, Ud, -2.00, Z, true));
		(void)F;
		if (bOut)
		{
			Out.Append(Pts);
		}
		else
		{
			for (int32 I = Pts.Num() - 1; I >= 0; --I)
			{
				Out.Add(Pts[I]);
			}
		}
	};
	// Weg über den Bahnsteig zum Ausgang (Tal: talwärts, Berg: bergwärts), Höhe per Strahl auf die Stufen
	auto PlatformPath = [&](int32 S, double FromU, double ToU, double Lat, TArray<FVector>& Out)
	{
		const double Dir = ToU > FromU ? 1.0 : -1.0;
		for (double U = FromU; Dir * (ToU - U) > 0.0; U += Dir * 0.6)
		{
			const int32 K = FMath::Clamp(static_cast<int32>((U + TrainHalf) / Cl), 0, P.Compartments - 1);
			Out.Add(StationPoint(S, U, Lat, ZOf(K), true));
		}
		Out.Add(StationPoint(S, ToU, Lat, ZOf(Dir > 0 ? P.Compartments - 1 : 0), true));
	};

	// Weg zwischen Tür (Ud) und Stationsausgang: Tal talwärts über den Bahnsteig, Berg durch den Ausgangsstollen
	auto ExitRoute = [&](int32 S, double Ud, double Lat, bool bOut, TArray<FVector>& Out)
	{
		TArray<FVector> Pts;
		if (S == 0)
		{
			PlatformPath(S, Ud, -20.0, Lat, Pts);
		}
		else
		{
			const double Zf = ExitU * SinA + StepAboveRail;
			PlatformPath(S, Ud, ExitU, Lat, Pts);
			for (const double Y : {-6.5, -11.0, -17.0, -23.0, -26.5, -30.0, -34.0})
			{
				Pts.Add(StationPoint(S, ExitU, Y, Zf, true));
			}
		}
		if (!bOut)
		{
			Algo::Reverse(Pts);
		}
		Out.Append(Pts);
	};

	// Startzustand: Züge und Wartebereiche sofort füllen
	if (!bPeopleInit)
	{
		bPeopleInit = true;
		for (int32 T = 0; T < 2; ++T)
		{
			SeenExchange[T] = Sim->GetExchangeCount(T);
		}
	}

	// Fahrgastwechsel erkennen: alle aus, Wartende ein
	for (int32 T = 0; T < 2; ++T)
	{
		const int32 Ex = Sim->GetExchangeCount(T);
		if (Ex == SeenExchange[T])
		{
			continue;
		}
		SeenExchange[T] = Ex;
		const int32 S = Sim->StationOfTrain(T);
		if (S < 0)
		{
			continue;
		}
		ArriveTimer[S] = 10.0f; // neue Wartende kommen erst, wenn der Einstieg im Gang ist
		int32 Order = 0;
		for (FGEFigure& Fig : Figures)
		{
			if (Fig.State != EGEFigureState::InTrain || Fig.Train != T)
			{
				continue;
			}
			const int32 K = Fig.Slot / 4;
			Fig.Mesh->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			Fig.Mesh->AttachToComponent(SceneRoot, FAttachmentTransformRules::KeepWorldTransform);
			Fig.Path.Reset();
			DoorPath(S, Fig.Slot, true, Fig.Path);
			ExitRoute(S, DoorU(K), -2.95, true, Fig.Path);
			Fig.Seg = 0;
			Fig.State = EGEFigureState::Alight;
			Fig.Station = S;
			Fig.Delay = 0.25f * (Order++ % 6) + FMath::FRandRange(0.0f, 0.6f);
		}
		// Einsteigen: Wartende dieser Station auf freie Plätze, Rest kommt vom Ausgang nach
		const int32 Need = VisibleFigures(Sim->GetTrain(T).Passengers);
		int32 Slot = 0;
		int32 Assigned = 0;
		TArray<int32> Slots;
		for (int32 I = 0; I < 32; ++I)
		{
			Slots.Add((I * 7) % 32); // über den Zug verteilt
		}
		for (FGEFigure& Fig : Figures)
		{
			if (Assigned >= Need || Fig.State != EGEFigureState::Waiting || Fig.Station != S)
			{
				continue;
			}
			const int32 SlotI = Slots[Slot++];
			Fig.Path.Reset();
			Fig.Path.Add(Fig.Mesh->GetComponentLocation());
			DoorPath(S, SlotI, false, Fig.Path);
			Fig.Seg = 0;
			Fig.State = EGEFigureState::Board;
			Fig.Train = T;
			Fig.Slot = SlotI;
			Fig.Delay = 3.0f + 0.3f * (Assigned % 8) + FMath::FRandRange(0.0f, 0.8f);
			++Assigned;
		}
		for (; Assigned < Need; ++Assigned)
		{
			const int32 SlotI = Slots[Slot++];
			FGEFigure& Fig = AllocFigure();
			const int32 K = SlotI / 4;
			ExitRoute(S, DoorU(K), -2.7, false, Fig.Path);
			DoorPath(S, SlotI, false, Fig.Path);
			Fig.Mesh->SetWorldLocation(Fig.Path[0]);
			Fig.State = EGEFigureState::Board;
			Fig.Train = T;
			Fig.Station = S;
			Fig.Slot = SlotI;
			Fig.Delay = 4.0f + 0.7f * Assigned;
		}
	}

	// Bestand abgleichen, solange kein Wechsel läuft
	for (int32 T = 0; T < 2; ++T)
	{
		if (CountState(EGEFigureState::Board, T, -1) > 0 || CountState(EGEFigureState::Alight, T, -1) > 0)
		{
			continue;
		}
		const int32 Need = VisibleFigures(Sim->GetTrain(T).Passengers);
		int32 Have = CountState(EGEFigureState::InTrain, T, -1);
		for (int32 Slot = 0; Have < Need && Slot < 32; ++Slot)
		{
			const int32 SlotI = (Slot * 7) % 32;
			if (!SlotUsed(T, SlotI))
			{
				PlaceInTrain(AllocFigure(), T, SlotI);
				++Have;
			}
		}
		for (FGEFigure& Fig : Figures)
		{
			if (Have <= Need)
			{
				break;
			}
			if (Fig.State == EGEFigureState::InTrain && Fig.Train == T)
			{
				ReleaseFigure(Fig);
				--Have;
			}
		}
	}
	for (int32 S = 0; S < 2; ++S)
	{
		const int32 Need = VisibleFigures(Sim->GetWaitingPassengers(S));
		int32 Have = CountState(EGEFigureState::Waiting, -1, S) + CountState(EGEFigureState::Arrive, -1, S);
		ArriveTimer[S] -= Dt;
		const bool bInstant = !bPeopleInit || Sim->GetTime() < 1.0;
		while (Have < Need && (bInstant || ArriveTimer[S] <= 0.0f))
		{
			int32 Spot = 0;
			while (Spot < 32 && SpotUsed(S, Spot))
			{
				++Spot;
			}
			if (Spot >= 32)
			{
				break;
			}
			FGEFigure& Fig = AllocFigure();
			Fig.Station = S;
			Fig.Slot = Spot;
			Fig.Train = -1;
			Fig.Yaw = 90.0f + FMath::FRandRange(-35.0f, 35.0f); // Blick zum Gleis
			if (bInstant)
			{
				Fig.State = EGEFigureState::Waiting;
				Fig.Mesh->SetWorldLocationAndRotation(WaitSpot(S, Spot), StationFrame[S].GetRotation() * FRotator(0.0, Fig.Yaw, 0.0).Quaternion());
			}
			else
			{
				const int32 K = (Spot / 4) % P.Compartments;
				ExitRoute(S, DoorU(K), -3.0, false, Fig.Path);
				Fig.Path.Add(WaitSpot(S, Spot));
				Fig.Mesh->SetWorldLocation(Fig.Path[0]);
				Fig.State = EGEFigureState::Arrive;
				ArriveTimer[S] = FMath::FRandRange(0.5f, 1.8f);
			}
			++Have;
		}
		for (FGEFigure& Fig : Figures)
		{
			if (Have <= Need)
			{
				break;
			}
			if (Fig.State == EGEFigureState::Waiting && Fig.Station == S)
			{
				ReleaseFigure(Fig);
				--Have;
			}
		}
	}

	// Diagnose alle 3 s: Figuren je Zustand
	static double LastPeopleLog = 0.0;
	if (RealTime - LastPeopleLog > 10.0)
	{
		LastPeopleLog = RealTime;
		UE_LOG(LogTemp, Log, TEXT("GEPeople: Zug1 %d/%d Zug2 %d/%d | Tal wart %d+%d/%d Berg wart %d+%d/%d | ein %d aus %d frei %d"),
			CountState(EGEFigureState::InTrain, 0, -1), VisibleFigures(Sim->GetTrain(0).Passengers),
			CountState(EGEFigureState::InTrain, 1, -1), VisibleFigures(Sim->GetTrain(1).Passengers),
			CountState(EGEFigureState::Waiting, -1, 0), CountState(EGEFigureState::Arrive, -1, 0), VisibleFigures(Sim->GetWaitingPassengers(0)),
			CountState(EGEFigureState::Waiting, -1, 1), CountState(EGEFigureState::Arrive, -1, 1), VisibleFigures(Sim->GetWaitingPassengers(1)),
			CountState(EGEFigureState::Board, -1, -1), CountState(EGEFigureState::Alight, -1, -1), CountState(EGEFigureState::Free, -1, -1));
	}

	// Gehen entlang der Wege (Schweben mit leichtem Wippen)
	for (FGEFigure& Fig : Figures)
	{
		if (Fig.State != EGEFigureState::Alight && Fig.State != EGEFigureState::Board && Fig.State != EGEFigureState::Arrive)
		{
			continue;
		}
		if (Fig.Delay > 0.0f)
		{
			Fig.Delay -= Dt;
			continue;
		}
		float Remaining = WalkSpeed * Dt;
		FVector Pos = Fig.Mesh->GetComponentLocation();
		Pos.Z -= 2.0f * FMath::Abs(FMath::Sin(Fig.Phase)); // Wippen herausrechnen
		while (Remaining > 0.0f && Fig.Seg < Fig.Path.Num())
		{
			const FVector Target = Fig.Path[Fig.Seg];
			const FVector D = Target - Pos;
			const float Len = D.Size();
			if (Len <= Remaining)
			{
				Pos = Target;
				Remaining -= Len;
				++Fig.Seg;
			}
			else
			{
				const FVector Dir = D / Len;
				Pos += Dir * Remaining;
				Remaining = 0.0f;
				if (FVector(Dir.X, Dir.Y, 0.0).SizeSquared() > 0.01)
				{
					const float WantYaw = FMath::RadiansToDegrees(FMath::Atan2(Dir.Y, Dir.X));
					Fig.Yaw = FMath::FixedTurn(Fig.Yaw, WantYaw, 360.0f * Dt);
				}
			}
		}
		Fig.Phase += Dt * 9.0f;
		const float Bob = 2.0f * FMath::Abs(FMath::Sin(Fig.Phase));
		Fig.Mesh->SetWorldLocationAndRotation(Pos + FVector(0.0, 0.0, Bob), FRotator(0.0, Fig.Yaw, 0.0));
		if (Fig.Seg < Fig.Path.Num())
		{
			continue;
		}
		// Ziel erreicht
		if (Fig.State == EGEFigureState::Alight)
		{
			ReleaseFigure(Fig);
		}
		else if (Fig.State == EGEFigureState::Board)
		{
			PlaceInTrain(Fig, Fig.Train, Fig.Slot);
		}
		else
		{
			Fig.State = EGEFigureState::Waiting;
			Fig.Yaw = FRotator(StationFrame[Fig.Station].GetRotation()).Yaw + 90.0f + FMath::FRandRange(-35.0f, 35.0f);
			Fig.Mesh->SetWorldRotation(FRotator(0.0, Fig.Yaw, 0.0));
		}
	}
}

void AGERailwayActor::BuildStations()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double L = P.TrackLength;
	const double Cl = P.TrainLength / P.Compartments;

	TalHall->SetWorldLocationAndRotation(TrackPoint(0.0, 0.0, 0.0), FRotator::ZeroRotator);
	if (MachineHall)
	{
		MachineHall->SetWorldLocationAndRotation(TrackPoint(0.0, 0.0, 0.0), FRotator::ZeroRotator);
		// Hallenstrahler unter der Decke (Decke: 7,2 m über der Schiene am Portal, Blender-Y = Unreal -Y)
		const double SinA = P.HeightDiff / L;
		const double CosA = FMath::Sqrt(1.0 - SinA * SinA);
		const double Zc = MachineHallEnd * SinA + 7.2 - 1.1;
		for (const double U : {25.0, 34.0})
		{
			for (const double Yb : {-2.4, 4.6})
			{
				const FVector Pos = TrackPoint(0.0, 0.0, 0.0) + FVector(U * CosA, -Yb, Zc) * CmPerM;
				MakeHighBayLight(AddPointLight(nullptr, Pos, 6000.0f, 20.0f, FLinearColor(1.0f, 0.97f, 0.93f), true, 7.0f), HallLightIsm);
			}
		}
	}
	BergCavern->SetWorldLocationAndRotation(TrackPoint(L, 0.0, 0.0), FRotator::ZeroRotator);
	// Gleisenden (Prellböcke, Seilscheiben) und Maschinenraum hinter der Kavernen-Stirnwand (build_world.py)
	TrackEndTal->SetWorldLocationAndRotation(TrackPoint(0.0, 0.0, 0.0), FRotator::ZeroRotator);
	TrackEndBerg->SetWorldLocationAndRotation(TrackPoint(L, 0.0, 0.0), FRotator::ZeroRotator);
	MachineRoomBerg->SetWorldLocationAndRotation(TrackPoint(L, 0.0, 0.0), FRotator::ZeroRotator);
	{
		const double SinA = P.HeightDiff / P.TrackLength;
		const double CosA = FMath::Sqrt(1.0 - SinA * SinA);
		const double Zf = ExitU * SinA + StepAboveRail;
		const FVector O = TrackPoint(L, 0.0, 0.0);
		for (const double Xr : {MachineRoomU0 + 3.0, MachineRoomU0 + 8.0, MachineRoomU0 + 13.0})
		{
			for (const double Yb : {-2.0, 4.0})
			{
				AddPointLight(nullptr, O + FVector(Xr * CosA, -Yb, Zf + 6.4) * CmPerM, 2400.0f, 12.0f,
					FLinearColor(1.0f, 0.96f, 0.9f), Yb < 0.0, 40.0f);
			}
		}
		// Grubenlicht (die Antriebstechnik steht unter Flur)
		AddPointLight(nullptr, O + FVector((MachineRoomU0 + 6.0) * CosA, 0.0, Zf - 1.0) * CmPerM, 1500.0f, 8.0f,
			FLinearColor(1.0f, 0.95f, 0.88f), true, 40.0f);
	}
	BuildTalEntrance();
	BuildSkiArea();
	// Ausgang: Stollen mit Licht, Tageslicht hinter den Milchglastüren
	{
		const FVector Origin = TrackPoint(L, 0.0, 0.0);
		BergExit->SetWorldLocationAndRotation(Origin, FRotator::ZeroRotator);
		const double SinA = P.HeightDiff / P.TrackLength;
		const double CosA = FMath::Sqrt(1.0 - SinA * SinA);
		const double Zf = ExitU * SinA + StepAboveRail;
		const double Xc = ExitU * CosA;
		auto W = [&](double X, double YBlender, double Z) { return Origin + FVector(X, -YBlender, Z) * CmPerM; };
		// Licht im Stollen (Deckenleuchten) und Tageslicht an der Glastür
		for (const double Yb : {9.5, 15.5, 21.5})
		{
			AddPointLight(nullptr, W(Xc, Yb, Zf + 2.6), 1800.0f, 9.0f, FLinearColor(1.0f, 0.97f, 0.92f));
		}
		// Glas-Schiebetür ins Freie (öffnet automatisch, UpdateOutside); dahinter Terrasse und echtes Gelände
		ExitDoorCenter = W(Xc, ExitY1 - 0.12, Zf + 1.2);
		if (UStaticMesh* LeafMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_ExitDoorLeaf.SM_ExitDoorLeaf")))
		{
			for (int32 Side = 0; Side < 2; ++Side)
			{
				const double Sx = Side == 0 ? -1.0 : 1.0;
				ExitDoorClosed[Side] = W(Xc + Sx * 0.875, ExitY1 - 0.12, Zf);
				ExitDoorLeaves.Add(AddMeshComponent(SceneRoot, LeafMesh, nullptr, ExitDoorClosed[Side] - GetActorLocation(),
					FRotator::ZeroRotator, FVector::OneVector, true));
			}
		}
		for (UStaticMeshComponent* T : {TerrainNear.Get(), TerrainFar.Get(), TerrainTal.Get(), TerrainExit.Get()})
		{
			if (T)
			{
				T->SetWorldLocationAndRotation(Origin, FRotator::ZeroRotator);
			}
		}
		for (UStaticMeshComponent* C : {TerrainNear.Get(), TerrainFar.Get(), TerrainTal.Get(), TerrainExit.Get(), BergExit.Get()})
		{
			if (C)
			{
				C->SetLightingChannels(true, true, false);
			}
		}
		for (UStaticMeshComponent* Leaf : ExitDoorLeaves)
		{
			Leaf->SetLightingChannels(true, true, false);
		}
	}

	for (int32 Station = 0; Station < 2; ++Station)
	{
		const double Us = Station == 0 ? 0.0 : L;
		// Bahnsteige auf beiden Seiten (build_world.py build_platform), Querung über dem Gleisende
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const int32 Idx = Station * 2 + Side;
			if (Platforms.IsValidIndex(Idx) && Platforms[Idx])
			{
				Platforms[Idx]->SetWorldLocationAndRotation(TrackPoint(Us, Side == 0 ? -PlatformEdge : PlatformEdge, 0.0),
					FRotator::ZeroRotator);
			}
		}
		if (Platforms.IsValidIndex(4 + Station) && Platforms[4 + Station])
		{
			Platforms[4 + Station]->SetWorldLocationAndRotation(TrackPoint(Us, 0.0, 0.0), FRotator::ZeroRotator);
		}
		// Bahnsteigsperren (Schranke je Fahrgasttür) auf beiden Seiten; Zaunfelder sind Teil von SM_Platform*
		TArray<TPair<double, double>> Gaps;
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double Lat = Side == 0 ? -FenceLine : FenceLine;
			const FVector Mirror(1.0, Side == 0 ? 1.0 : -1.0, 1.0);
			for (int32 K = 0; K < P.Compartments; ++K)
			{
				const double C = Us + DoorCenter(K, P.Compartments, Cl);
				const double Up = C - 0.62;
				// Sockel steht auf dem Tür-Podest (Höhe = Abteilboden)
				const double PodZ = FloorOf(K, Cl, TrackForward().Z) - (Up - Us) * TrackForward().Z - 0.09;
				AddModule(GatePedestalIsm, Up, Lat, 0.0, Mirror, PodZ);
				AddModule(GateLedIsm[Station * 2 + Side], Up, Lat, 0.0, Mirror, PodZ);
				GateBoomIsm->AddInstance(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale), true);
				for (int32 I = 0; I < PicketsPerGate; ++I)
				{
					GatePicketIsm->AddInstance(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale), true);
				}
				GateLowerIsm->AddInstance(FTransform(FRotator::ZeroRotator, GetActorLocation(), HiddenScale), true);
				if (Side == 0)
				{
					Gaps.Add(TPair<double, double>(C - 0.74, C + 0.72));
				}
			}
		}
		// Zugang zu den Fahrertüren (Kommandostand) an beiden Zugenden
		Gaps.Add(TPair<double, double>(Us + TrainHalf - 2.15, Us + TrainHalf - 1.30));
		Gaps.Add(TPair<double, double>(Us - TrainHalf + 1.30, Us - TrainHalf + 2.15));
		// Zäune sind Teil von SM_Platform* (Pfosten senkrecht, Handlauf folgt dem Boden). Hier nur die Zaunfelder vor
		// den Fahrertüren: waagrecht auf dem Podest, sichtbar solange kein Zug steht (UpdateCabDoors)
		if (CabGateIsm.IsValidIndex(Station))
		{
			for (int32 End = 0; End < 2; ++End)
			{
				const double Uc = End == 0 ? TrainHalf - 1.725 : -TrainHalf + 1.725;
				const double Zl = FloorOf(End == 0 ? P.Compartments - 1 : 0, Cl, TrackForward().Z);
				AddModule(CabGateIsm[Station], Us + Uc, -FenceLine, 0.0, FVector::OneVector, Zl - Uc * TrackForward().Z);
			}
		}
		// LED-Köpfe der Sperren: eigene Materialinstanz je Station und Seite (rot geschlossen, grün offen)
		for (int32 Side = 0; Side < 2; ++Side)
		{
			UInstancedStaticMeshComponent* Led = GateLedIsm[Station * 2 + Side];
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(Led->GetMaterial(0), this);
			Led->SetMaterial(0, Mid);
			GateLedMid.Add(Mid);
		}
	}

	for (const double Lat : {1.6, -2.8, -5.8})
	{
		for (double U = -21.0; U < TalHallEnd - 2.0; U += 7.5)
		{
			const FVector Pos = GetActorLocation() + FVector(U * TrackForward().X, Lat, U * TrackForward().Z + 4.65) * CmPerM;
			MakeHighBayLight(AddPointLight(nullptr, Pos, 4500.0f, 18.0f, FLinearColor(1.0f, 0.97f, 0.93f), FMath::IsNearlyEqual(Lat, -2.8), 12.0f));
		}
	}
	for (const double Lat : {0.0, -3.5})
	{
		for (double U = -30.0; U < 23.0; U += 8.0)
		{
			const FVector Pos = TrackPoint(L + U, Lat, 7.6) - FVector(0.0, 0.0, 1.75 * CmPerM);
			MakeHighBayLight(AddPointLight(nullptr, Pos, 5000.0f, 22.0f, FLinearColor(1.0f, 0.97f, 0.93f), FMath::IsNearlyZero(Lat), 12.0f));
		}
	}

	AddSign(TrackPoint(-21.3, -1.0, 4.4), FRotator(0.0, 0.0, 0.0), TEXT("TALSTATION  1.740 m"), 70.0f, FColor(255, 255, 255));   // TrackPoint-Höhe ist senkrecht zum Gleis
	AddSign(TrackPoint(L + 25.4, 1.5, 4.2), FRotator(0.0, 180.0, 0.0), TEXT("BERGSTATION  2.840 m"), 70.0f, FColor(255, 255, 255));
}

void AGERailwayActor::BuildTrains()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const double SlopeDeg = FMath::RadiansToDegrees(FMath::Asin(F.Z));

	// Fahrgasttüren: je Zug, Seite (R = Bahnsteigseite -Y, L = Gegenseite) und Abteil ein eigenes Türblatt, weil das
	// Stück Lackierung (EXPRESS/Steinbock) auf jeder Tür anders ist und mit der Tür mitfährt
	for (int32 Train = 0; Train < 2 && TrainBodies.IsValidIndex(Train); ++Train)
	{
		for (const TCHAR* SideTag : {TEXT("R"), TEXT("L")})
		{
			for (int32 K = 0; K < P.Compartments; ++K)
			{
				const FString Path = FString::Printf(TEXT("/Game/Art/Meshes/SM_TrainDoor%s%d.SM_TrainDoor%s%d"), SideTag, K, SideTag, K);
				UStaticMesh* DoorMesh = LoadObject<UStaticMesh>(nullptr, *Path);
				TrainDoorLeaves.Add(DoorMesh ? AddMeshComponent(TrainBodies[Train], DoorMesh, nullptr, FVector::ZeroVector,
					FRotator::ZeroRotator, FVector::OneVector, true) : nullptr);
			}
		}
	}
	RopeSegments = FMath::CeilToInt((P.TrackLength + 2.0 * BergCavernStart) / SegmentLength);
	for (int32 I = 0; I < 4 * RopeSegments; ++I)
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

	// Fahrgastanzeigen: je Zug ein Render-Target, Bildebene vor jedem Abteilbildschirm (build_train.py: Trennwand
	// b0 + 0,35 m, Bildfläche 0,56 x 0,31 m, zeigt bergwärts)
	{
		const gex::Params& Pp = Sim->GetParams();
		const double Cl = Pp.TrainLength / Pp.Compartments;
		for (int32 T = 0; T < 2 && TrainBodies.IsValidIndex(T); ++T)
		{
			InfoWidgets.Add(SNew(SGEInfoDisplay).Railway(this).Train(T));
			UTextureRenderTarget2D* Rt = NewObject<UTextureRenderTarget2D>(this);
			Rt->RenderTargetFormat = RTF_RGBA8_SRGB;
			Rt->ClearColor = FLinearColor::Black;
			Rt->InitAutoFormat(static_cast<uint32>(SGEInfoDisplay::BaseWidth), static_cast<uint32>(SGEInfoDisplay::BaseHeight));
			Rt->UpdateResourceImmediate(true);
			InfoTargets.Add(Rt);
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
			Mid->SetTextureParameterValue(TEXT("ScreenTex"), Rt);
			Mid->SetScalarParameterValue(TEXT("Brightness"), 2.4f);
			Mid->SetScalarParameterValue(TEXT("Roughness"), 0.3f);
			// Ebene: lokale X -> -Y (rechts im Bild), lokale Y -> -Z (unten im Bild), Normale +X (bergwärts)
			const FRotator Rot = FMatrix(FVector(0, -1, 0), FVector(0, 0, -1), FVector(1, 0, 0), FVector::ZeroVector).Rotator();
			for (int32 K = 1; K < Pp.Compartments; ++K)
			{
				const double B0 = -TrainHalf + K * Cl;
				const double Xs = (B0 + 0.35) * F.X + 0.037;
				const double Zs = (B0 + 0.35) * F.Z + 3.85 - 0.45;
				if (PlaneMesh)
				{
					UStaticMeshComponent* Pl = AddMeshComponent(TrainBodies[T], PlaneMesh, Mid, FVector(Xs, 0.0, Zs) * CmPerM, Rot,
						FVector(0.56, 0.31, 1.0), false);
					Pl->SetCastShadow(false);
				}
			}
		}
	}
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

	// Bildschirme: Ebene um ihre Normale drehen, damit die Bild-U-Achse für den Fahrer nach rechts zeigt
	auto AddScreen = [this](USceneComponent* Parent, UMaterialInterface* Mat, const FVector& Pos, double LeanDeg, double W, double H, bool bClickable,
		bool bBezel)
	{
		const FQuat Q = FRotator(90.0 - LeanDeg, 0.0, 0.0).Quaternion() * FQuat(FVector::UpVector, FMath::DegreesToRadians(90.0));
		UStaticMeshComponent* Screen = AddMeshComponent(Parent, PlaneMesh, Mat, Pos, Q.Rotator(), FVector(W, H, 1.0), false);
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

			// FREY-Panel auf dem HMI-Touchpanel in der Mitte der Tasterplatte (flach, Rahmen aus build_cab.py)
			AddScreen(Console, FreyMid, FVector(26.0, -3.0, 93.72), 90.0, 0.26, 0.1625, true, false);
			// Kameramonitor am Gelenkarm links
			AddScreen(Console, CamMid, FVector(40.0, -60.0, 119.0), 14.0, 0.40, 0.25, false, true);

			// Fahrertür (Bahnsteigseite, dreht nach außen); Ursprung = Scharnier unten, talseitig gespiegelt
			if (UStaticMesh* LeafMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_CabDoor.SM_CabDoor")))
			{
				UStaticMeshComponent* Leaf = AddMeshComponent(TrainBodies[Train], LeafMesh, nullptr,
					FVector(Sign * CabDoorU0 * F.X * CmPerM, -105.0, CabFloor(bUp) * CmPerM), FRotator::ZeroRotator,
					FVector(Sign, 1.0, 1.0), true);
				CabDoorLeaves.SetNum(4);
				CabDoorLeaves[CabIndex(Train, bUp)] = Leaf;
			}
			FGECabControls& Controls = CabControls[CabIndex(Train, bUp)];
			Controls.Build(this, Console, Assets, CabCameraSources, CabControlMids);
		}
	}
	BuildLeitstand(Assets, FreyMid, CamMid);
}

FVector AGERailwayActor::HallRel(double Xb, double Yb, double Zb) const
{
	return FVector(Xb, -Yb, Zb) * GERailway::CmPerM;   // Hallenmeshes liegen am Haltepunkt Tal (= Actor-Ursprung), ungedreht
}

USceneCaptureComponent2D* AGERailwayActor::MakeCapture(UTextureRenderTarget2D*& OutTarget, int32 Width, int32 Height)
{
	OutTarget = NewObject<UTextureRenderTarget2D>(this);
	OutTarget->RenderTargetFormat = RTF_RGBA8_SRGB;
	OutTarget->ClearColor = FLinearColor::Black;
	OutTarget->InitAutoFormat(Width, Height);
	OutTarget->UpdateResourceImmediate(true);
	USceneCaptureComponent2D* Cap = NewObject<USceneCaptureComponent2D>(this);
	Cap->SetupAttachment(SceneRoot);
	Cap->bCaptureEveryFrame = false;
	Cap->bCaptureOnMovement = false;
	Cap->FOVAngle = 78.0f;
	Cap->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
	Cap->TextureTarget = OutTarget;
	Cap->bAlwaysPersistRenderingState = true;
	Cap->ShowFlags.SetMotionBlur(false);
	Cap->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
	Cap->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
	Cap->PostProcessSettings.bOverride_ReflectionMethod = true;
	Cap->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;
	Cap->PostProcessSettings.bOverride_AutoExposureBias = true;
	Cap->PostProcessSettings.AutoExposureBias = 1.4f;   // ohne indirektes Licht sonst zu dunkel (Kaverne, Maschinenraum)
	Cap->RegisterComponent();
	return Cap;
}

void AGERailwayActor::BuildLeitstand(const FGECabAssets& Assets, UMaterialInterface* FreyMat, UMaterialInterface* CamMat)
{
	using namespace GERailway;
	const FVector F = TrackForward();
	const double Hx0 = TalHallEnd * F.X;                       // Hallenanfang (build_world.py MH_U0 * CA)
	const double Zf = TalHallEnd * F.Z + StepAboveRail;        // Hallenboden
	const double Zr = Zf + LeitstandFloor;
	const double Xa = Hx0 + LeitstandX0;
	const double Xb = Hx0 + LeitstandX1;

	// Pult (wie im Fahrstand, mit den Anlagenschaltern Tunnellicht/Stationslicht), Blick zur Monitorwand
	CabControls.SetNum(5);
	Consoles.SetNum(4);
	UStaticMeshComponent* Console = AddMeshComponent(SceneRoot, ConsoleMesh, nullptr, HallRel(Xa + 3.8, 5.9, Zr),
		FRotator::ZeroRotator, FVector::OneVector, true);
	Consoles.Add(Console);
	auto AddScreen = [this](USceneComponent* Parent, UMaterialInterface* Mat, const FVector& Pos, double LeanDeg, double W, double H,
		bool bClickable)
	{
		const FQuat Q = FRotator(90.0 - LeanDeg, 0.0, 0.0).Quaternion() * FQuat(FVector::UpVector, FMath::DegreesToRadians(90.0));
		UStaticMeshComponent* Screen = AddMeshComponent(Parent, PlaneMesh, Mat, Pos, Q.Rotator(), FVector(W, H, 1.0), false);
		Screen->SetCastShadow(false);
		if (bClickable)
		{
			UStaticMeshComponent* Touch = AddMeshComponent(Screen, CubeMesh, nullptr, FVector::ZeroVector, FRotator::ZeroRotator,
				FVector(1.0, 1.0, 0.02), false);
			Touch->SetHiddenInGame(true);
			Touch->SetCastShadow(false);
			Touch->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
			Touch->SetCollisionResponseToAllChannels(ECR_Ignore);
			Touch->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
			Touch->ComponentTags.Add(TEXT("GE:SCREEN"));
		}
		else
		{
			UStaticMeshComponent* Bezel = AddMeshComponent(Screen, CubeMesh, BezelMaterial, FVector(0.0, 0.0, -1.6),
				FRotator::ZeroRotator, FVector(1.06, 1.09, 0.025), false);
			Bezel->SetCastShadow(false);
		}
	};
	AddScreen(Console, FreyMat, FVector(26.0, -3.0, 93.72), 90.0, 0.26, 0.1625, true);
	AddScreen(Console, CamMat, FVector(40.0, -60.0, 119.0), 14.0, 0.40, 0.25, false);
	CabControls[4].Build(this, Console, Assets, CabCameraSources, CabControlMids, true);

	// Deckenleuchten (LED-Felder build_leitstand)
	for (const double Xl : {Xa + 1.6, Xb - 1.8})
	{
		AddPointLight(nullptr, GetActorLocation() + HallRel(Xl, 5.7, Zf + 2.85), 1700.0f, 8.0f, FLinearColor(1.0f, 0.98f, 0.95f), true, 30.0f);
	}

	// Monitorwand: 2 x 3 Bilder 0,80 x 0,45 m, 5 mm vor den Rahmen; Kamera und Beschriftung je Monitor
	struct FMon { int32 Source; int32 Train; const TCHAR* Caption; };
	static const FMon Mons[] = {
		{1, 0, TEXT("BAHNSTEIG TAL")}, {4, 0, TEXT("AUSWEICHE")}, {2, 0, TEXT("BERGSTATION")},
		{3, 0, TEXT("WAGEN 1 INNEN")}, {5, 0, TEXT("MASCHINENRAUM BERG")}, {3, 1, TEXT("WAGEN 2 INNEN")}};
	const FRotator Facing = FMatrix(FVector(0, 1, 0), FVector(0, 0, -1), FVector(-1, 0, 0), FVector::ZeroVector).Rotator();
	for (int32 I = 0; I < UE_ARRAY_COUNT(Mons); ++I)
	{
		const double Yc = 6.78 - 0.88 * (I % 3);   // von links nach rechts (Blick bergwärts)
		const double Zc = Zr + (I < 3 ? 2.06 : 1.5);
		UTextureRenderTarget2D* Rt = nullptr;
		USceneCaptureComponent2D* Cap = MakeCapture(Rt, 480, 270);
		LeitstandCaptures.Add(Cap);
		LeitstandTargets.Add(Rt);
		LeitstandSources.Add(FIntPoint(Mons[I].Source, Mons[I].Train));
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
		Mid->SetTextureParameterValue(TEXT("ScreenTex"), Rt);
		Mid->SetScalarParameterValue(TEXT("Brightness"), 1.8f);
		Mid->SetScalarParameterValue(TEXT("Roughness"), 0.6f);
		if (PlaneMesh)
		{
			UStaticMeshComponent* Pl = AddMeshComponent(SceneRoot, PlaneMesh, Mid, HallRel(Xb - 0.10, Yc, Zc), Facing,
				FVector(0.80, 0.45, 1.0), false);
			Pl->SetCastShadow(false);
		}
		AddSign(GetActorLocation() + HallRel(Xb - 0.101, Yc, Zc - 0.195), FRotator(0.0, 180.0, 0.0), Mons[I].Caption, 2.6f,
			FColor(255, 255, 255));
	}
	AddSign(GetActorLocation() + HallRel(Xa - 0.13, 7.4, Zr + 2.35), FRotator(0.0, 180.0, 0.0), TEXT("LEITSTAND"), 18.0f,
		FColor(30, 30, 30));

	// Streckenbild als breite Anzeige über der Monitorwand, Störprotokoll als Bildschirm auf dem Seitentisch
	auto MakeDisplay = [&](EGELeitstandView View, const FVector& Rel, const FRotator& Rot, double W, double H, float Bright)
	{
		const FIntPoint Size = SGELeitstandDisplay::BaseSize(View);
		LeitstandDisplays.Add(SNew(SGELeitstandDisplay).Railway(this).View(View));
		UTextureRenderTarget2D* Rt = NewObject<UTextureRenderTarget2D>(this);
		Rt->RenderTargetFormat = RTF_RGBA8_SRGB;
		Rt->ClearColor = FLinearColor::Black;
		Rt->InitAutoFormat(Size.X, Size.Y);
		Rt->UpdateResourceImmediate(true);
		LeitstandDisplayTargets.Add(Rt);
		UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(ScreenMaterial, this);
		Mid->SetTextureParameterValue(TEXT("ScreenTex"), Rt);
		Mid->SetScalarParameterValue(TEXT("Brightness"), Bright);
		Mid->SetScalarParameterValue(TEXT("Roughness"), 0.5f);
		if (PlaneMesh)
		{
			UStaticMeshComponent* Pl = AddMeshComponent(SceneRoot, PlaneMesh, Mid, Rel, Rot, FVector(W, H, 1.0), false);
			Pl->SetCastShadow(false);
			// Rahmen 2 cm hinter der Bildfläche (Würfel 100 cm, flach)
			UStaticMeshComponent* Bezel = AddMeshComponent(Pl, CubeMesh, BezelMaterial, FVector(0.0, 0.0, -2.0),
				FRotator::ZeroRotator, FVector(1.03, 1.08, 0.03), false);
			Bezel->SetCastShadow(false);
		}
	};
	// Wand: 2,90 x 0,48 m zwischen Monitoroberkante (Zr + 2,31) und Decke (Zr + 2,88)
	MakeDisplay(EGELeitstandView::Streckenbild, HallRel(Xb - 0.10, 5.9, Zr + 2.60), Facing, 2.90, 0.48, 1.8f);
	// Seitentisch an der Glasfront (build_leitstand: Tisch x Xa+0,3..2,5, y 3,25..4,0, Platte Zr+0,74): Bild zum Raum
	{
		const FRotator Desk = FMatrix(FVector(-1, 0, 0), FVector(0, 0, -1), FVector(0, -1, 0), FVector::ZeroVector).Rotator();
		const FRotator Tilt = (FQuat(FVector(1, 0, 0), FMath::DegreesToRadians(-12.0)) * Desk.Quaternion()).Rotator();
		MakeDisplay(EGELeitstandView::Stoerprotokoll, HallRel(Xa + 1.9, LeitstandY0 + 0.30, Zr + 0.74 + 0.31), Tilt, 0.60, 0.36, 1.8f);
		// Standfuß
		AddMeshComponent(SceneRoot, CubeMesh, BezelMaterial, HallRel(Xa + 1.9, LeitstandY0 + 0.26, Zr + 0.74 + 0.07),
			FRotator::ZeroRotator, FVector(0.06, 0.04, 0.14), false);
		AddMeshComponent(SceneRoot, CubeMesh, BezelMaterial, HallRel(Xa + 1.9, LeitstandY0 + 0.30, Zr + 0.74 + 0.006),
			FRotator::ZeroRotator, FVector(0.24, 0.18, 0.012), false);
	}
}

bool AGERailwayActor::IsViewerInLeitstand() const
{
	using namespace GERailway;
	const APlayerController* Pc = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Pc || !Pc->PlayerCameraManager)
	{
		return false;
	}
	const FVector F = TrackForward();
	const FVector Local = (Pc->PlayerCameraManager->GetCameraLocation() - GetActorLocation()) / CmPerM;
	const double Hx0 = TalHallEnd * F.X;
	const double Zf = TalHallEnd * F.Z + StepAboveRail;
	return Local.X > Hx0 + LeitstandX0 - 0.5 && Local.X < Hx0 + LeitstandX1 && -Local.Y > LeitstandY0 - 0.2 &&
		-Local.Y < LeitstandY1 && Local.Z > Zf && Local.Z < Zf + 3.2;
}

int32 AGERailwayActor::ControlsIndexOf(const USceneComponent* Comp) const
{
	for (const USceneComponent* C = Comp; C; C = C->GetAttachParent())
	{
		for (int32 I = 0; I < Consoles.Num(); ++I)
		{
			if (Consoles[I] && Consoles[I] == C)
			{
				return I;
			}
		}
	}
	return -1;
}

bool AGERailwayActor::CameraView(int32 Source, int32 Train, FVector& OutLoc, FRotator& OutRot) const
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	const int32 T = FMath::Clamp(Train, 0, 1);
	switch (Source)
	{
	case 0:
	{
		// Frontkamera in Fahrtrichtung (im Fahrstand: am besetzten Ende)
		const int32 Cab = ActiveCabIndex();
		const bool bUp = (Cab >= 0 && CabTrain == T) ? (Cab % 2) == 0 : ((T == 0) == (Sim->GetDirection() == gex::Direction::Berg));
		const double Sign = bUp ? 1.0 : -1.0;
		const FTransform Tf = TrainTransform(T);
		const double U = Sign * (TrainHalf + 0.4);
		OutLoc = Tf.TransformPosition(FVector(U * F.X, 0.0, U * F.Z + 1.1) * CmPerM);
		OutRot = (Tf.GetRotation() * FRotator(Sign * FMath::RadiansToDegrees(FMath::Asin(F.Z)) - 3.0, bUp ? 0.0 : 180.0, 0.0).Quaternion()).Rotator();
		return true;
	}
	case 1: case 2:
	{
		// Bahnsteigkameras Tal und Berg (über dem oberen Bahnsteigende, Blick talwärts)
		const double Us = Source == 1 ? 0.0 : P.TrackLength;
		OutLoc = TrackPoint(Us + 24.0, -3.2, 5.2);
		OutRot = (TrackPoint(Us - 4.0, 0.0, 1.5) - OutLoc).Rotation();
		return true;
	}
	case 3:
	{
		// Fahrgastraum: Kuppelkamera unter der Decke hinter der oberen Kommandostand-Trennwand, Blick talwärts
		if (!TrainBodies.IsValidIndex(T))
		{
			return false;
		}
		const FTransform Tf = TrainTransform(T);
		const double U = TrainHalf - CabLen - 1.1;
		OutLoc = Tf.TransformPosition(FVector(U * F.X, 0.0, U * F.Z + 3.0) * CmPerM);
		const double Ut = U - 9.0;
		OutRot = (Tf.TransformPosition(FVector(Ut * F.X, -0.2, Ut * F.Z + 1.6) * CmPerM) - OutLoc).Rotation();
		return true;
	}
	case 4:
	{
		// Ausweiche: Kamera über der Gleismitte am bergseitigen Ende des geraden Teils, Blick talwärts
		const double Um = 0.5 * P.TrackLength;
		// Gleismitte zwischen beiden Gleisen (±2,6 m), unter den Leuchten (4,1 m): beide Gleise links und rechts im Bild
		// nah an der Kreuzungsstelle und steiler nach unten: beide Gleise füllen das Bild (weiter weg sah man nur den
		// dunklen Kavernenraum und hinten die eingleisige Röhre)
		OutLoc = TrackPoint(Um + 12.0, 0.0, 3.8);
		OutRot = (TrackPoint(Um - 8.0, 0.0, 0.0) - OutLoc).Rotation();
		return true;
	}
	case 5:
	{
		const FTransform W = GetWalkStart(4);
		OutLoc = W.GetLocation() + FVector(0.0, 0.0, 140.0);
		OutRot = FRotator(-24.0, W.Rotator().Yaw + 8.0, 0.0);
		return true;
	}
	default:
		return false;
	}
}

void AGERailwayActor::UpdatePlantLights()
{
	const int32 Tun = Sim->GetSwitch(gex::CabSwitch::Tunnellicht);
	const int32 Sta = Sim->GetSwitch(gex::CabSwitch::Stationslicht);
	const int32 Key = Tun + 2 * Sta;
	if (Key == PlantLightKey)
	{
		return;
	}
	PlantLightKey = Key;
	for (UPointLightComponent* L : TunnelLights)
	{
		if (L)
		{
			L->SetVisibility(Tun != 0);
		}
	}
	for (UPointLightComponent* L : StationLights)
	{
		if (L)
		{
			L->SetVisibility(Sta != 0);
		}
	}
	// Leuchtflächen mitschalten (Materialslots MI_LampTunnel der Röhrenmodule, MI_LedPanel der Hallenstrahler)
	if (TunnelLampMids.Num() == 0)
	{
		for (UInstancedStaticMeshComponent* Ism : {TunnelBoredIsm.Get(), TunnelCorrIsm.Get(), TunnelLoopIsm.Get()})
		{
			const int32 Idx = Ism ? Ism->GetMaterialIndex(TEXT("MI_LampTunnel")) : INDEX_NONE;
			TunnelLampMids.Add(Idx != INDEX_NONE ? Ism->CreateAndSetMaterialInstanceDynamic(Idx) : nullptr);
		}
		const int32 Idx = StationLightIsm ? StationLightIsm->GetMaterialIndex(TEXT("MI_LedPanel")) : INDEX_NONE;
		StationLampMid = Idx != INDEX_NONE ? StationLightIsm->CreateAndSetMaterialInstanceDynamic(Idx) : nullptr;
	}
	for (UMaterialInstanceDynamic* Mid : TunnelLampMids)
	{
		if (Mid)
		{
			Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), Tun ? 40.0f : 0.0f);
		}
	}
	if (StationLampMid)
	{
		StationLampMid->SetScalarParameterValue(TEXT("EmissiveStrength"), Sta ? 5.0f : 0.0f);
	}
}

void AGERailwayActor::SetWeather(int32 Mode)
{
	Weather = FMath::Clamp(Mode, 0, 2);
	bWeatherDirty = true;
	OutsideBlend = -1.0f;   // Außenlicht neu anwenden
}

void AGERailwayActor::UpdateSnow(float DeltaSeconds, const FVector& Cam)
{
	// Schneefall ohne Partikel-Assets: kleine Würfel (1,2 cm) in einem Kasten um die Kamera, fallen mit leichtem Wind,
	// werden oben wieder eingesetzt. Nur draußen und bei Wetter 2.
	const bool bOn = Weather == 2 && OutsideBlend > 0.3f;
	if (!SnowIsm)
	{
		if (!bOn || !CubeMesh)
		{
			return;
		}
		SnowIsm = NewObject<UInstancedStaticMeshComponent>(this);
		SnowIsm->SetupAttachment(SceneRoot);
		SnowIsm->SetStaticMesh(CubeMesh);
		SnowIsm->SetMobility(EComponentMobility::Movable);
		SnowIsm->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		SnowIsm->SetCastShadow(false);
		SnowIsm->SetLightingChannels(true, true, false);
		if (EmissiveMaterial)
		{
			UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(EmissiveMaterial, this);
			Mid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.97f, 1.0f));
			Mid->SetVectorParameterValue(TEXT("EmissiveColor"), FLinearColor(0.9f, 0.93f, 1.0f));
			Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), 1100.0f);   // ~ Leuchtdichte des Schneenebels: helle Punkte, keine Würfel
			SnowIsm->SetMaterial(0, Mid);
		}
		SnowIsm->RegisterComponent();
		FRandomStream Rng(2840);
		for (int32 I = 0; I < 3400; ++I)
		{
			SnowFlakes.Add(FVector(Rng.FRandRange(-1200.0f, 1200.0f), Rng.FRandRange(-1200.0f, 1200.0f), Rng.FRandRange(-400.0f, 700.0f)));
		}
	}
	SnowIsm->SetVisibility(bOn);
	if (!bOn)
	{
		return;
	}
	TArray<FTransform> T;
	T.Reserve(SnowFlakes.Num());
	const float Time = static_cast<float>(RealTime);
	for (int32 I = 0; I < SnowFlakes.Num(); ++I)
	{
		FVector& F = SnowFlakes[I];
		F.Z -= 110.0f * DeltaSeconds;                                     // ~1,1 m/s Fallgeschwindigkeit
		F.X += (60.0f + 25.0f * FMath::Sin(Time * 0.7f + I)) * DeltaSeconds;   // Wind aus Südwest, leicht böig
		F.Y += 35.0f * FMath::Sin(Time * 1.3f + I * 0.37f) * DeltaSeconds;
		if (F.Z < -400.0f) { F.Z += 1100.0f; }
		if (F.X > 1200.0f) { F.X -= 2400.0f; }
		if (F.Y > 1200.0f) { F.Y -= 2400.0f; } else if (F.Y < -1200.0f) { F.Y += 2400.0f; }
		T.Add(FTransform(FRotator(I * 37.0f, I * 11.0f, 0.0f), Cam + F, FVector(0.026f)));   // 2,6 cm: kleiner verschwindet in TSR
	}
	if (SnowIsm->GetInstanceCount() == 0)
	{
		SnowIsm->AddInstances(T, false, true);
	}
	else
	{
		SnowIsm->BatchUpdateInstancesTransforms(0, T, true, true, true);
	}
}

bool AGERailwayActor::GetControlLocation(int32 Console, FName Id, FVector& Out) const
{
	if (!Consoles.IsValidIndex(Console) || !Consoles[Console])
	{
		return false;
	}
	TArray<USceneComponent*> Parts;
	Consoles[Console]->GetChildrenComponents(true, Parts);
	for (const USceneComponent* C : Parts)
	{
		const UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(C);
		if (Prim && Prim->IsVisible() && FGECabControls::IdFromComponent(Prim) == Id)
		{
			Out = Prim->Bounds.Origin;
			return true;
		}
	}
	return false;
}

void AGERailwayActor::ApplyQualityPostProcess(int32 Level)
{
	// Lumen-Sammelqualität: 4 = sehr teuer (Ultra, Standbilder), sonst 1 = Engine-Standard (Bildvergleich Talhalle:
	// 2 sah wie 1 aus, kostete in 4K aber ~3x so viel)
	const float Q = Level <= 0 ? 4.0f : 1.0f;
	FPostProcessSettings& S = PostProcess->Settings;
	S.LumenSceneLightingQuality = Q;
	S.LumenFinalGatherQuality = Q;
	S.LumenReflectionQuality = Level <= 0 ? 4.0f : 1.0f;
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
	S.LensFlareIntensity = 0.0f;   // Geisterbilder wirken in der Kaverne billig
	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.35f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.05f;
	S.bOverride_SceneFringeIntensity = true;
	S.SceneFringeIntensity = 0.12f;
	S.bOverride_MotionBlurAmount = true;
	S.MotionBlurAmount = 0.25f;
	S.bOverride_LumenSceneLightingQuality = true;
	S.LumenSceneLightingQuality = 4.0f;
	S.bOverride_LumenFinalGatherQuality = true;
	S.LumenFinalGatherQuality = 4.0f;
	S.bOverride_LumenReflectionQuality = true;
	S.LumenReflectionQuality = 4.0f;
	FParse::Value(FCommandLine::Get(), TEXT("GEWeather="), Weather);   // Startoption Wetter 0..2
	Weather = FMath::Clamp(Weather, 0, 2);
	int32 Quality = 1;                       // GEQuality::DefaultLevel (Hoch); Startoption -GEQuality=0..2
	FParse::Value(FCommandLine::Get(), TEXT("GEQuality="), Quality);
	ApplyQualityPostProcess(Quality);
	S.bOverride_LumenFrontLayerTranslucencyReflections = true;
	S.LumenFrontLayerTranslucencyReflections = true;   // Spiegelungen auf Zugglas
	S.bOverride_LumenRayLightingMode = true;
	S.LumenRayLightingMode = ELumenRayLightingModeOverride::HitLighting;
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
		UpdateCabDoors();
		UpdateOutside(DeltaSeconds);
		if (GERailway::bShowPassengers)
		{
			UpdatePassengers(DeltaSeconds);
		}
		UpdateFlow(DeltaSeconds);
		UpdateCrowdLod(DeltaSeconds);
	}
}

void AGERailwayActor::BuildTalEntrance()
{
	using namespace GERailway;
	const FVector O = TrackPoint(0.0, 0.0, 0.0);
	for (UStaticMeshComponent* C : {TalEntrance.Get(), TalOutside.Get(), TalShell.Get()})
	{
		if (C)
		{
			C->SetWorldLocationAndRotation(O, FRotator::ZeroRotator);
		}
	}
	for (UStaticMeshComponent* C : {TalOutside.Get(), TalShell.Get()})
	{
		if (C)
		{
			C->SetLightingChannels(true, true, false);
		}
	}
	// Tor im Querzaun Bahnsteig -> Maschinenhalle: Scharnier bei Blender-Y 6,30, Flügel nach Unreal -Y (Klick)
	if (UStaticMesh* GateMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_ServiceGate.SM_ServiceGate")))
	{
		const double Xm = TalHallEnd * TrackForward().X + 0.08;
		const double Zm = TalHallEnd * TrackForward().Z + StepAboveRail;
		ServiceGate = AddMeshComponent(SceneRoot, GateMesh, nullptr, TrackPoint(0.0, 0.0, 0.0) + FVector(Xm, -6.30, Zm) * CmPerM - GetActorLocation(),
			FRotator(0.0, -90.0, 0.0), FVector::OneVector, true);
	}
	const double X0 = TalHallU0 * TrackForward().X;                 // Stirnwand (waagrecht)
	const double Zb = TalHallU0 * TrackForward().Z + StepAboveRail;   // Fußboden = unterste Bahnsteigstufe
	const double Xe = X0 - TalEntrD;
	auto W = [&](double X, double YBlender, double Z) { return O + FVector(X, -YBlender, Z) * CmPerM; };
	// Licht: Deckenpaneele (12), warmweiß, weich
	for (const double Xl : {Xe + 6.0, Xe + 11.0, Xe + 16.0, Xe + 21.0})
	{
		for (const double Yl : {0.0, 5.0, 10.0})
		{
			AddPointLight(nullptr, W(Xl, Yl, Zb + 4.2), 2600.0f, 11.0f, FLinearColor(1.0f, 0.93f, 0.84f), true, 35.0f);
		}
	}
	// Schilder
	AddSign(W(Xe - 0.37, 6.5, Zb + 3.95), FRotator(0.0, 180.0, 0.0), TEXT("PITZTALER GLETSCHERBAHN"), 55.0f, FColor(255, 255, 255));
	AddSign(W(Xe + 3.0 + 5.0, TalEntrY1 - 0.09, Zb + 3.85), FRotator(0.0, 90.0, 0.0), TEXT("KASSA"), 40.0f, FColor(30, 30, 30));
	AddSign(W(X0 - 0.55, 6.78, Zb + 3.0), FRotator(0.0, 180.0, 0.0), TEXT("GLETSCHEREXPRESS  >"), 26.0f, FColor(255, 255, 255));
	AddSign(W(X0 - TalGateX - 0.2, 10.3, Zb + 2.4), FRotator(0.0, 180.0, 0.0), TEXT("Bitte Karte auflegen"), 18.0f, FColor(40, 40, 40));
	AddSign(W(X0 + 0.12, 2.79, Zb + 3.0), FRotator(0.0, 0.0, 0.0), TEXT("AUSGANG"), 30.0f, FColor(40, 220, 90));
	AddSign(W(Xe - 0.37, 1.6, Zb + 3.95), FRotator(0.0, 180.0, 0.0), TEXT("AUSGANG"), 34.0f, FColor(255, 255, 255));
	AddSign(W(Xe + 2.9, 1.6, Zb + 3.2), FRotator(0.0, 180.0, 0.0), TEXT("< AUSGANG"), 24.0f, FColor(40, 220, 90));
	// Schiebetüren (SM_ExitDoorLeaf, Flügel 1,65 m entlang X -> Wand entlang Y: 90° gedreht)
	UStaticMesh* LeafMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_ExitDoorLeaf.SM_ExitDoorLeaf"));
	// Zweiflügelig, öffnen von der Mitte zu beiden Seiten; jede Tür in eigener Ebene (XOff) vor Wand/Glasfront, damit
	// sich die geparkten Flügel benachbarter Türen nicht durchdringen
	constexpr double LeafScale = 0.75;                     // Flügel 1,24 m (SM_ExitDoorLeaf ist 1,65 m breit)
	constexpr double Lw = 1.65 * LeafScale;
	auto MakeDoor = [&](double Xw, const TArray<double>& YCenters, const TArray<double>& SlideY, const TArray<double>& XOff, bool bByTrain)
	{
		FSlideDoor D;
		D.bByTrain = bByTrain;
		double Yc = 0.0;
		for (int32 I = 0; I < YCenters.Num(); ++I)
		{
			const FVector Pos = W(Xw + XOff[I], YCenters[I], Zb);
			D.Closed.Add(Pos);
			D.Slide.Add(FVector(0.0, -SlideY[I] * CmPerM, 0.0));
			if (LeafMesh)
			{
				UStaticMeshComponent* Leaf = AddMeshComponent(SceneRoot, LeafMesh, nullptr, Pos - GetActorLocation(),
					FRotator(0.0, 90.0, 0.0), FVector(LeafScale, 1.0, 1.0), true);
				D.Leaves.Add(Leaf);
			}
			Yc += YCenters[I] / YCenters.Num();
		}
		D.Center = W(Xw, Yc, Zb + 1.2);
		TalDoors.Add(D);
	};
	MakeDoor(X0 - 0.45, {6.78 - Lw / 2, 6.78 + Lw / 2}, {-Lw, Lw}, {-0.17, -0.17}, true);  // Warteraum -> Bahnsteig
	MakeDoor(X0 - 0.45, {2.79 - Lw / 2, 2.79 + Lw / 2}, {-Lw, Lw}, {-0.30, -0.30}, false); // Querung -> Ausgangsgang
	MakeDoor(Xe, {6.2 - Lw / 2, 6.2 + Lw / 2}, {-Lw, Lw}, {0.12, 0.12}, false);            // Eingang Parkplatz
	MakeDoor(Xe, {1.6 - Lw / 2, 1.6 + Lw / 2}, {-Lw, Lw}, {0.25, 0.25}, false);            // Ausgang Parkplatz
	// Zutrittsschranken: je Spur zwei Glasflügel an den Gehäusen
	UStaticMesh* FlapMesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/Art/Meshes/SM_TurnstileFlap.SM_TurnstileFlap"));
	const double Xg = X0 - TalGateX;
	for (const double Yc : TalGateLanes)
	{
		GateLaneCenters.Add(W(Xg, Yc, Zb + 1.0));
		GateOpen.Add(0.0f);
		GateWanted.Add(false);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const double Yh = Side == 0 ? Yc - 0.27 : Yc + 0.27;      // Drehachse an der Gehäusekante
			UStaticMeshComponent* Flap = FlapMesh ? AddMeshComponent(SceneRoot, FlapMesh, nullptr, W(Xg, Yh, Zb) - GetActorLocation(),
				FRotator(0.0, Side == 0 ? 0.0 : 180.0, 0.0), FVector::OneVector, true) : nullptr;
			GateFlaps.Add(Flap);
		}
	}
}

void AGERailwayActor::UpdateCrowdLod(float DeltaSeconds)
{
	// Figuren weit weg (z. B. andere Station, anderer Zug) oder außerhalb des Blickfelds: Animation und Tick aus. Spart
	// den Großteil der Spiel-Thread-Zeit (Messlauf: 60 Figuren ~9 ms). Nahe Figuren laufen immer (Umsehen ohne Ruckeln).
	CrowdLodTimer -= DeltaSeconds;
	if (CrowdLodTimer > 0.0f || CrowdRoots.Num() == 0)
	{
		return;
	}
	CrowdLodTimer = 0.2f;
	const APlayerController* Pc = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!Pc || !Pc->PlayerCameraManager)
	{
		return;
	}
	const FVector Cam = Pc->PlayerCameraManager->GetCameraLocation();
	const FVector Dir = Pc->PlayerCameraManager->GetCameraRotation().Vector();
	const float Fov = Pc->PlayerCameraManager->GetFOVAngle();
	const double CosLimit = FMath::Cos(FMath::DegreesToRadians(FMath::Min(85.0f, 0.5f * Fov * 1.35f + 10.0f)));
	for (int32 I = 0; I < CrowdRoots.Num(); ++I)
	{
		USceneComponent* R = CrowdRoots[I];
		if (!R)
		{
			continue;
		}
		const FVector To = R->GetComponentLocation() + FVector(0.0, 0.0, 100.0) - Cam;
		const double Dist = To.Size();
		// verborgene Figuren (Vorrat des Fahrgastflusses) bleiben aus: erstes Kind (Körper) HiddenInGame
		const USceneComponent* Body = R->GetNumChildrenComponents() > 0 ? R->GetChildComponent(0) : nullptr;
		const bool bPooled = Body && Body->bHiddenInGame;
		const bool bWant = !bPooled && Dist < 8000.0 && (Dist < 800.0 || FVector::DotProduct(To / FMath::Max(1.0, Dist), Dir) > CosLimit);
		if (bWant != CrowdActive[I])
		{
			CrowdActive[I] = bWant;
			GECrowd::SetActive(R, bWant);
		}
	}
}

void AGERailwayActor::BuildCrowd()
{
	using namespace GERailway;
	if (!GECrowd::IsAvailable())
	{
		UE_LOG(LogTemp, Log, TEXT("GECrowd: City Sample Crowds nicht vorhanden - keine Fahrgäste"));
		return;
	}
	FRandomStream Rng(1740);
	const gex::Params& P = Sim->GetParams();
	const FVector F = TrackForward();
	// MetaHuman-Meshes blicken entlang +Y -> Blickrichtung Yaw D braucht Mesh-Yaw D - 90
	UAnimSequence* LastIdle = nullptr;
	UAnimSequence* LastWalk = nullptr;
	USceneComponent* LastRoot = nullptr;
	auto Spawn = [&](USceneComponent* Parent, const FVector& Pos, double Yaw, bool bSun)
	{
		const int32 First = CrowdComps.Num();
		LastIdle = nullptr;
		LastWalk = nullptr;
		LastRoot = GECrowd::SpawnPerson(this, Parent, FTransform(FRotator(0.0, Yaw - 90.0, 0.0), Pos), Rng, CrowdComps,
			&LastIdle, &LastWalk);
		if (bSun)
		{
			for (int32 I = First; I < CrowdComps.Num(); ++I)
			{
				if (UPrimitiveComponent* Prim = Cast<UPrimitiveComponent>(CrowdComps[I]))
				{
					Prim->SetLightingChannels(true, true, false);
				}
			}
		}
	};
	// Punkte mit Mindestabstand in einem Rechteck (Blender-Koordinaten, waagrecht)
	auto Scatter = [&](int32 Count, double X0, double X1, double Y0, double Y1, double MinDist)
	{
		TArray<FVector2D> Pts;
		for (int32 Try = 0; Try < Count * 40 && Pts.Num() < Count; ++Try)
		{
			const FVector2D C(Rng.FRandRange(X0, X1), Rng.FRandRange(Y0, Y1));
			bool bOk = true;
			for (const FVector2D& Q : Pts)
			{
				bOk = bOk && FVector2D::Distance(C, Q) > MinDist;
			}
			if (bOk)
			{
				Pts.Add(C);
			}
		}
		return Pts;
	};

	// Talstation: Warteraum (Blick zur Glasfront), Schlange, Kasse
	{
		const FVector O = TrackPoint(0.0, 0.0, 0.0) - GetActorLocation();
		const double X0 = TalHallU0 * F.X;
		const double Zb = TalHallU0 * F.Z + StepAboveRail;
		const double Xg = X0 - TalGateX;
		auto W = [&](double X, double Yb) { return O + FVector(X, -Yb, Zb) * CmPerM; };
		if (FParse::Param(FCommandLine::Get(), TEXT("GECrowdTest")))
		{
			// Prüfaufbau: vier Figuren mit Rucksack (Profil, von vorn, von hinten, Profil) für Rundgang-Ansicht 52
			GECrowd::bForceBackpack = true;
			for (int32 V = 0; V < 4; ++V)
			{
				Spawn(SceneRoot, W(Xg + 1.6 + 1.3 * V, 8.5), V == 0 ? 0.0 : (V == 1 ? 90.0 : (V == 2 ? -90.0 : 180.0)), false);
			}
			GECrowd::bForceBackpack = false;
			return;
		}
		// Warteraum: Warteplätze für den Fahrgastfluss (GEFlow.cpp), die ersten 9 sind besetzt
		const TArray<FVector2D> Spots = Scatter(10, Xg + 0.9, X0 - 1.4, 4.8, 12.6, 0.85);
		for (int32 I = 0; I < Spots.Num(); ++I)
		{
			FlowSpots[0].Add(GetActorLocation() + W(Spots[I].X, Spots[I].Y));
			if (I >= 9)
			{
				continue;
			}
			const double Yaw = Rng.FRandRange(-45.0, 45.0);
			Spawn(SceneRoot, W(Spots[I].X, Spots[I].Y), Yaw, false);
			const int32 Fi = AddFlowPerson(LastRoot, LastIdle, LastWalk);
			if (Fi != INDEX_NONE)
			{
				Flow[Fi].State = EGEFlowState::Waiting;
				Flow[Fi].Station = 0;
				Flow[Fi].Spot = I;
				Flow[Fi].Yaw = static_cast<float>(Yaw);
			}
		}
		const double Ys = 4.1;
		for (int32 K = 0; K < 5; ++K)
		{
			const double Lane = Ys + 1.35 + 1.3 * (K % 4);
			// Warteschlange: alle blicken nach vorn zu den Zutrittsschranken (+X)
			Spawn(SceneRoot, W(Rng.FRandRange(Xg - 6.3, Xg - 1.6), Lane), Rng.FRandRange(-25.0, 25.0), false);
		}
		// Kassenschalter: Personal hinter dem Tresen (Blick in die Halle), Kunden davor (build_world.py Kassenraum)
		const double Xk0 = X0 - TalEntrD + 3.0 + 1.5 + 0.9;
		for (int32 K = 0; K < 3; ++K)
		{
			Spawn(SceneRoot, W(Xk0 + K * 1.7, TalEntrY1 - 0.95), 90.0 + Rng.FRandRange(-12.0, 12.0), false);
		}
		Spawn(SceneRoot, W(Xk0 + 1.7, TalEntrY1 - 2.6), -90.0 + Rng.FRandRange(-10.0, 10.0), false);
		Spawn(SceneRoot, W(Xk0 + 3.4 + 0.1, TalEntrY1 - 2.65), -90.0 + Rng.FRandRange(-10.0, 10.0), false);
	}
	// Abteile beider Züge: je zwei bis drei Stehende auf dem Abteilboden
	const double Cl = P.TrainLength / P.Compartments;
	for (int32 Train = 0; Train < 2 && TrainBodies.IsValidIndex(Train); ++Train)
	{
		for (int32 K = 0; K < P.Compartments; ++K)
		{
			// Endabteile: Kommandostand (CabLen) ist eigener Raum hinter der Trennwand -> dort niemand
			const double U0 = FMath::Max(-TrainHalf + K * Cl + 0.7, -TrainHalf + CabLen + 0.5);
			const double U1 = FMath::Min(-TrainHalf + (K + 1) * Cl - 0.7, TrainHalf - CabLen - 0.5);
			const double Floor = FloorOf(K, Cl, F.Z);
			const bool bEnd = K == 0 || K == P.Compartments - 1;
			const int32 N = bEnd ? 1 : 2 + (Rng.FRand() < 0.4f ? 1 : 0);
			for (const FVector2D& Pt : Scatter(N, U0, U1, -0.5, 0.5, 0.7))
			{
				// nicht an der Mittelstange (y = 0) stehen
				const double Yp = FMath::Abs(Pt.Y) < 0.3 ? (Pt.Y < 0.0 ? -0.38 : 0.38) : Pt.Y;
				const FVector Local = FVector(Pt.X * F.X, Yp, Floor) * CmPerM;
				Spawn(TrainBodies[Train], Local, Rng.FRandRange(-180.0, 180.0), false);
				const int32 Fi = AddFlowPerson(LastRoot, LastIdle, LastWalk);
				if (Fi != INDEX_NONE)
				{
					Flow[Fi].State = EGEFlowState::Riding;
					Flow[Fi].Train = Train;
					Flow[Fi].SlotLocal = Local;
				}
			}
		}
	}
	// Vorrat für volle Züge (GEFlow.cpp stellt während der Fahrt Figuren auf freie Plätze): verborgen, ohne Animation
	for (int32 I = 0; I < 24; ++I)
	{
		Spawn(SceneRoot, FVector(0.0, I * 100.0, -20000.0), 0.0, false);
		const int32 Fi = AddFlowPerson(LastRoot, LastIdle, LastWalk);
		if (Fi != INDEX_NONE && LastRoot)
		{
			Flow[Fi].State = EGEFlowState::Pooled;
			LastRoot->SetHiddenInGame(true, true);
		}
	}
	// Bergstation: Warteplätze oben auf dem linken Bahnsteig (Einstieg Berg links), fünf davon besetzt
	for (int32 I = 0; I < 8; ++I)
	{
		const double U = 16.4 - 1.05 * (I / 2);
		const double Y = (I % 2) == 0 ? 2.6 : 3.9;
		const FVector Spot = FlowPointU(1, U + Rng.FRandRange(-0.2, 0.2), Y + Rng.FRandRange(-0.15, 0.15));
		FlowSpots[1].Add(Spot);
		if (I < 5)
		{
			const double Yaw = -180.0 + Rng.FRandRange(-40.0, 40.0);   // Blick talwärts zum Zug
			Spawn(SceneRoot, Spot - GetActorLocation(), Yaw, false);
			const int32 Fi = AddFlowPerson(LastRoot, LastIdle, LastWalk);
			if (Fi != INDEX_NONE)
			{
				Flow[Fi].State = EGEFlowState::Waiting;
				Flow[Fi].Station = 1;
				Flow[Fi].Spot = I;
				Flow[Fi].Yaw = static_cast<float>(Yaw);
			}
		}
	}
	// Bergstation-Terrasse: Blick ins Gelände
	{
		const FVector O = TrackPoint(P.TrackLength, 0.0, 0.0) - GetActorLocation();
		const double Zf = ExitU * F.Z + StepAboveRail;
		const double Xc = ExitU * F.X;
		for (const FVector2D& Pt : Scatter(8, Xc - 7.5, Xc + 7.5, ExitY1 + 4.0, ExitY1 + 12.5, 1.2))
		{
			// nur auf der Terrasse selbst (Prüflauf: ein Fahrgast stand im Gelände), Höhe vom echten Boden
			const FVector P0 = O + FVector(Pt.X, -Pt.Y, Zf) * CmPerM + GetActorLocation();
			FHitResult Hit;
			FCollisionQueryParams Q(TEXT("CrowdFloor"), true);
			if (!GetWorld()->LineTraceSingleByChannel(Hit, P0 + FVector(0, 0, 150.0), P0 - FVector(0, 0, 150.0), ECC_Visibility, Q)
				|| !Hit.GetComponent() || !Hit.GetComponent()->GetName().Contains(TEXT("BergExit")))
			{
				continue;
			}
			Spawn(SceneRoot, Hit.ImpactPoint - GetActorLocation(), -90.0 + Rng.FRandRange(-40.0, 40.0), true);
		}
	}
	UE_LOG(LogTemp, Log, TEXT("GECrowd: %d Komponenten für Fahrgäste"), CrowdComps.Num());
	// Detailstufe: Wurzeln (Führungsskelette) sammeln
	{
		TSet<const USceneComponent*> All;
		for (const TObjectPtr<USceneComponent>& C : CrowdComps)
		{
			All.Add(C.Get());
		}
		for (const TObjectPtr<USceneComponent>& C : CrowdComps)
		{
			if (C && !All.Contains(C->GetAttachParent()))
			{
				CrowdRoots.Add(C.Get());
				CrowdActive.Add(true);
			}
		}
	}
}

void AGERailwayActor::UpdateTalEntrance(float DeltaSeconds, const FVector& Cam)
{
	using namespace GERailway;
	// Bahnsteigtür: öffnet, wenn ein Zug weniger als 40 m vor dem Haltepunkt Tal ist und sich nähert oder steht
	const double Pos = FMath::Min(Sim->GetTrainPosition(0), Sim->GetTrainPosition(1));
	const bool bApproach = Pos < 40.0 && (Pos < 1.0 || Pos < LastTalTrainPos - 1e-4);
	LastTalTrainPos = Pos;
	for (FSlideDoor& D : TalDoors)
	{
		bool bWant = D.bByTrain ? bApproach : FVector::Dist(Cam, D.Center) < 320.0;
		for (const FVector& Wk : FlowWalkers)
		{
			bWant = bWant || (FVector::Dist2D(Wk, D.Center) < 450.0 && FMath::Abs(Wk.Z - D.Center.Z) < 300.0);
		}
		if (bWant != D.bWanted)
		{
			D.bWanted = bWant;
			if (TObjectPtr<USoundBase>* Snd = Sounds.Find(FName(TEXT("SlideDoor"))))
			{
				PlayAt(Snd->Get(), nullptr, D.Center + FVector(0.0, 0.0, 100.0), 0.8f);
			}
		}
		D.Open = FMath::FInterpConstantTo(D.Open, bWant ? 1.0f : 0.0f, DeltaSeconds, 1.0f / 1.8f);
		const float E = static_cast<float>(SmoothStep(D.Open));
		for (int32 I = 0; I < D.Leaves.Num(); ++I)
		{
			if (UStaticMeshComponent* Leaf = D.Leaves[I])
			{
				Leaf->SetWorldLocation(D.Closed[I] + D.Slide[I] * E);
				const ECollisionResponse Want = E < 0.5f ? ECR_Block : ECR_Ignore;
				if (Leaf->GetCollisionResponseToChannel(ECC_Pawn) != Want)
				{
					Leaf->SetCollisionResponseToChannel(ECC_Pawn, Want);
				}
			}
		}
	}
	// Zutrittsschranken: öffnen bei Annäherung, solange der nächste Zug noch Platz hat (SimCore: Wartende < Kapazität)
	const bool bRoom = Sim->GetWaitingPassengers(0) < Sim->GetParams().MaxPassengers;
	for (int32 L = 0; L < GateLaneCenters.Num(); ++L)
	{
		const FVector C = GateLaneCenters[L];
		const bool bWant = bRoom && FVector::Dist2D(Cam, C) < 110.0 && FMath::Abs(Cam.Z - C.Z) < 200.0;
		if (bWant && !GateWanted[L])
		{
			if (TObjectPtr<USoundBase>* Snd = Sounds.Find(FName(TEXT("GateBeep"))))
			{
				PlayAt(Snd->Get(), nullptr, C, 0.6f);
			}
		}
		GateWanted[L] = bWant;
		GateOpen[L] = FMath::FInterpConstantTo(GateOpen[L], bWant ? 1.0f : 0.0f, DeltaSeconds, 1.0f / 0.6f);
		const float E = static_cast<float>(SmoothStep(GateOpen[L]));
		for (int32 Side = 0; Side < 2; ++Side)
		{
			if (UStaticMeshComponent* Flap = GateFlaps[L * 2 + Side])
			{
				const double Base = Side == 0 ? 0.0 : 180.0;
				const double Swing = (Side == 0 ? 1.0 : -1.0) * 85.0 * E;   // schwenken zum Warteraum (+X) auf
				Flap->SetWorldRotation(FRotator(0.0, Base + Swing, 0.0));
				const ECollisionResponse Want = E < 0.5f ? ECR_Block : ECR_Ignore;
				if (Flap->GetCollisionResponseToChannel(ECC_Pawn) != Want)
				{
					Flap->SetCollisionResponseToChannel(ECC_Pawn, Want);
				}
			}
		}
	}
}

void AGERailwayActor::UpdateOutside(float DeltaSeconds)
{
	using namespace GERailway;
	APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector Cam = PC->PlayerCameraManager->GetCameraLocation();
	UpdateTalEntrance(DeltaSeconds, Cam);
	UpdateSnow(DeltaSeconds, Cam);
	UpdateSkiArea(DeltaSeconds);
	UpdateStationClocks();
	// Schiebetür: auf, wenn jemand näher als 3,5 m ist
	bool bNear = FVector::Dist(Cam, ExitDoorCenter) < 350.0;
	for (const FVector& Wk : FlowWalkers)
	{
		bNear = bNear || (FVector::Dist2D(Wk, ExitDoorCenter) < 450.0 && FMath::Abs(Wk.Z - ExitDoorCenter.Z) < 300.0);
	}
	if (bNear != bExitDoorWanted)
	{
		bExitDoorWanted = bNear;
		if (TObjectPtr<USoundBase>* Snd = Sounds.Find(FName(TEXT("SlideDoor"))))
		{
			PlayAt(Snd->Get(), nullptr, ExitDoorCenter + FVector(0.0, 0.0, 120.0), 0.8f);
		}
	}
	ExitDoorOpen = FMath::FInterpConstantTo(ExitDoorOpen, bNear ? 1.0f : 0.0f, DeltaSeconds, 1.0f / 1.6f);
	const float Ease = static_cast<float>(SmoothStep(ExitDoorOpen));
	for (int32 Side = 0; Side < ExitDoorLeaves.Num(); ++Side)
	{
		if (UStaticMeshComponent* Leaf = ExitDoorLeaves[Side])
		{
			const double Sx = Side == 0 ? -1.0 : 1.0;
			Leaf->SetWorldLocation(ExitDoorClosed[Side] + FVector(Sx * 165.0 * Ease, 0.0, 0.0));
			const ECollisionResponse Want = Ease < 0.5f ? ECR_Block : ECR_Ignore;
			if (Leaf->GetCollisionResponseToChannel(ECC_Pawn) != Want)
			{
				Leaf->SetCollisionResponseToChannel(ECC_Pawn, Want);
			}
		}
	}
	// Innen (Tunnel/Stationen) dichter Dunst und niedrige Belichtung; draußen klare Bergluft, Tagesbelichtung.
	// Draußen = vor der Glastür (Unreal -Y jenseits ExitY1) in der Nähe der Bergstation
	const FVector Origin = TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
	const double Ybl = -(Cam.Y - Origin.Y) / CmPerM;           // Blender-Y ab Haltepunkt Berg
	const double Dist = FVector::Dist2D(Cam, Origin) / CmPerM;
	float Target = static_cast<float>(FMath::Clamp((Ybl - (ExitY1 - 4.0)) / 5.0, 0.0, 1.0));
	{
		// Talstation: vor der Fassade (Parkplatz) draußen, im Windfang Übergang
		const FVector TalL = (Cam - TrackPoint(0.0, 0.0, 0.0)) / CmPerM;
		const double Xe = TalHallU0 * TrackForward().X - TalEntrD;
		if (TalL.X < Xe + 3.0 && FMath::Abs(TalL.Z) < 60.0 && FMath::Abs(TalL.Y) < 80.0)
		{
			Target = FMath::Max(Target, static_cast<float>(FMath::Clamp((Xe + 2.0 - TalL.X) / 3.0, 0.0, 1.0)));
		}
	}
	// hinter/neben der Kaverne (Skigebiet, Liftstationen): dort gibt es keine Innenräume mehr
	if (Ybl < -16.0 && Cam.Z > Origin.Z - 500.0)
	{
		Target = 1.0f;
	}
	if (Dist > 120.0 && Cam.Z > Origin.Z - 500.0)
	{
		Target = 1.0f;                                          // freie Kamera irgendwo über dem Gelände
	}
	const float Prev = OutsideBlend;
	OutsideBlend = Prev < 0.0f ? Target : FMath::FInterpTo(Prev, Target, DeltaSeconds, 3.0f);
	if (FMath::Abs(OutsideBlend - Prev) < 1e-4f)
	{
		return;
	}
	const float O = OutsideBlend;
	// Wetter: sonnig / bewölkt (diffuses Licht) / Schneefall mit Nebel
	// Bei Bewölkung kommt das meiste Licht vom (grauen) Himmel: Sonne schwächer und weicher, Himmelslicht stärker.
	// Die Nebelfarbe ist eine Leuchtdichte (cd/m²): bei Tageslicht braucht ein heller Hochnebel einige Tausend, sonst
	// erscheint er schwarz und die Atmosphäre mischt ihr Himmelsblau hinein (dunkelblaue Ferne).
	const float SunLux = Weather == 0 ? 85000.0f : (Weather == 1 ? 11000.0f : 2600.0f);
	Sun->SetIntensity(SunLux);
	Sun->SetLightSourceAngle(Weather == 0 ? 0.53f : (Weather == 1 ? 12.0f : 25.0f));
	// Sonnig: heller, himmelblauer Dunst (Leuchtdichte wie der Himmel, sonst werden ferne Berge dunkel)
	const float OutFog = Weather == 0 ? 0.0008f : (Weather == 1 ? 0.010f : 0.06f);
	const FLinearColor OutFogColor = Weather == 0 ? FLinearColor(0.55f, 0.67f, 0.88f) * 4500.0f
		: (Weather == 1 ? FLinearColor(0.72f, 0.76f, 0.82f) * 3000.0f : FLinearColor(0.80f, 0.82f, 0.86f) * 1500.0f);
	SkyAtmosphere->SetHeightFogContribution(Weather == 0 ? 1.0f : 0.0f);
	const float SkyGain = Weather == 0 ? 1.0f : (Weather == 1 ? 1.6f : 1.9f);
	// Unter Tage kein Himmelslicht: Reflexionsstrahlen laufen in der langen Röhre ins Leere und zeigten sonst den
	// Himmel (blaue Flecken auf nassen Flächen)
	SkyLight->SetIntensity(FMath::Lerp(0.0f, SkyGain, O));
	// Intensität 0 reicht nicht: Lumen nutzt Atmosphäre/Echtzeit-Himmelserfassung weiter (Diagnose -GENoAtmo) -> aus
	SkyLight->SetVisibility(O > 0.01f);
	SkyAtmosphere->SetVisibility(O > 0.01f);
	Clouds->SetVisibility(O > 0.01f);
	Fog->SetFogDensity(FMath::Lerp(0.035f, OutFog, O));
	Fog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(0.012f, 0.012f, 0.014f), OutFogColor, O));
	Fog->SetVolumetricFogExtinctionScale(FMath::Lerp(1.2f, 0.15f, O));
	FPostProcessSettings& S = PostProcess->Settings;
	S.AutoExposureMinBrightness = FMath::Lerp(1.0f, 9.0f, O);
	S.AutoExposureMaxBrightness = FMath::Lerp(7.0f, 15.5f, O);
	S.VignetteIntensity = FMath::Lerp(0.35f, 0.25f, O);
}

void AGERailwayActor::UpdateCabDoors()
{
	if (ServiceGate)
	{
		ServiceGateOpen = FMath::FInterpConstantTo(ServiceGateOpen, bServiceGateOpen ? 1.0f : 0.0f, 0.016f, 1.0f / 1.2f);
		ServiceGate->SetWorldRotation(FRotator(0.0, -90.0 + 95.0 * GERailway::SmoothStep(ServiceGateOpen), 0.0));   // schwenkt in die Halle
		const ECollisionResponse Want = ServiceGateOpen < 0.5f ? ECR_Block : ECR_Ignore;
		if (ServiceGate->GetCollisionResponseToChannel(ECC_Pawn) != Want)
		{
			ServiceGate->SetCollisionResponseToChannel(ECC_Pawn, Want);
		}
	}
	// Zaunfelder vor den Fahrertüren: offen nur, wenn ein Zug am Bahnsteig steht
	for (int32 Station = 0; Station < CabGateIsm.Num(); ++Station)
	{
		const double Us = Station == 0 ? 0.0 : Sim->GetParams().TrackLength;
		const bool bTrain = FMath::Abs(Sim->GetTrainPosition(0) - Us) < 1.5 || FMath::Abs(Sim->GetTrainPosition(1) - Us) < 1.5;
		if (UInstancedStaticMeshComponent* Gate = CabGateIsm[Station])
		{
			if (Gate->IsVisible() == bTrain)
			{
				Gate->SetVisibility(!bTrain);
				Gate->SetCollisionEnabled(bTrain ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryAndPhysics);
			}
		}
	}
	for (int32 I = 0; I < CabDoorLeaves.Num(); ++I)
	{
		if (UStaticMeshComponent* Leaf = CabDoorLeaves[I])
		{
			const int32 Train = I / 2;
			const int32 End = I % 2;               // 0 = bergseitig
			const double Sign = End == 0 ? 1.0 : -1.0;
			const double Open = GERailway::SmoothStep(Sim->GetTrain(Train).CabDoorProgress[End]);
			// nach innen an die Trennwand (außen stünde sie in der Treppe). Drehachse = innere Scharnierkante (5 cm
			// hinter dem Mesh-Ursprung an der Außenfläche): so legt sich das Blatt VOR die Trennwand statt hinein
			const double Yaw = Sign * 88.0 * Open;
			const FVector Old = Leaf->GetRelativeLocation();
			const FVector Pivot(Sign * GERailway::CabDoorU0 * TrackForward().X * GERailway::CmPerM, -100.0, Old.Z);
			Leaf->SetRelativeLocationAndRotation(Pivot + FRotator(0.0, Yaw, 0.0).RotateVector(FVector(0.0, -5.0, 0.0)),
				FRotator(0.0, Yaw, 0.0));
			// Figur blockiert nur bei geschlossener Tür (eine schwenkende Tür soll niemanden anheben oder schieben);
			// für Klicks (Sichtbarkeitskanal) bleibt das Türblatt immer treffbar
			const ECollisionResponse Want = Open < 0.02 ? ECR_Block : ECR_Ignore;
			if (Leaf->GetCollisionResponseToChannel(ECC_Pawn) != Want)
			{
				Leaf->SetCollisionResponseToChannel(ECC_Pawn, Want);
			}
		}
	}
}

int32 AGERailwayActor::InteractCab(const FVector& Position, int32& OutTrain, int32& OutEnd)
{
	using namespace GERailway;
	const FVector F = TrackForward();
	for (int32 Train = 0; Train < 2; ++Train)
	{
		if (!TrainBodies.IsValidIndex(Train))
		{
			continue;
		}
		const FTransform Tf = TrainBodies[Train]->GetComponentTransform();
		for (int32 End = 0; End < 2; ++End)
		{
			const bool bUp = End == 0;
			const double S = bUp ? 1.0 : -1.0;
			// Im Kommandostand (Zugkoordinaten: hinter der Trennwand, innerhalb der Seitenwände) -> Platz nehmen
			const FVector Local = Tf.InverseTransformPosition(Position) / CmPerM;
			const double ULocal = S * Local.X / F.X;
			const double ZRel = Local.Z - CabFloor(bUp);
			if (ULocal > TrainHalf - CabLen && ULocal < TrainHalf - 0.2 && FMath::Abs(Local.Y) < 0.98 && ZRel > -0.3 && ZRel < 2.3)
			{
				OutTrain = Train;
				OutEnd = End;
				return 1;
			}
			// Außen vor offener Fahrertür -> einsteigen
			const double Uc = 0.5 * (CabDoorU0 + CabDoorU1);
			const FVector Door = Tf.TransformPosition(FVector(S * Uc * F.X * CmPerM, -105.0, (CabFloor(bUp) + 1.0) * CmPerM));
			if (FVector::Dist(Door, Position) < 170.0 && Local.Y < -0.98 &&
				Sim->GetTrain(Train).CabDoor[End] == gex::DoorState::Offen)
			{
				OutTrain = Train;
				OutEnd = End;
				return 3;
			}
		}
	}
	return 0;
}

FTransform AGERailwayActor::GetCabStandPoint(int32 TrainIndex, int32 End, bool bFaceFront) const
{
	using namespace GERailway;
	const FVector F = TrackForward();
	const bool bUp = End == 0;
	const double S = bUp ? 1.0 : -1.0;
	const FTransform Tf = TrainBodies[TrainIndex]->GetComponentTransform();
	const double Ud = 0.5 * (CabDoorU0 + CabDoorU1);   // vor der Türmitte, neben dem Sitz
	const FVector Pos = Tf.TransformPosition(FVector(S * Ud * F.X * CmPerM, -60.0, (CabFloor(bUp) + 0.95) * CmPerM));
	// Blick zur Fahrertür (Bahnsteigseite = -Y im Zug) oder nach vorn zum Pult
	const double Yaw = bFaceFront ? (bUp ? 0.0 : 180.0) : -90.0;
	const FRotator Rot = (Tf.GetRotation() * FRotator(0.0, Yaw, 0.0).Quaternion()).Rotator();
	return FTransform(FRotator(0.0, Rot.Yaw, 0.0), Pos);
}

int32 AGERailwayActor::GetActiveCabEnd() const
{
	const int32 Cab = ActiveCabIndex();
	return Cab < 0 ? -1 : Cab % 2;
}

void AGERailwayActor::UpdateLights()
{
	UpdatePlantLights();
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
	if (HeadlampMids.Num() == 0)
	{
		for (int32 Train = 0; Train < TrainBodies.Num(); ++Train)
		{
			for (const TCHAR* Slot : {TEXT("MI_HeadlampUp"), TEXT("MI_HeadlampDown")})
			{
				const int32 Idx = TrainBodies[Train]->GetMaterialIndex(FName(Slot));
				HeadlampMids.Add(Idx != INDEX_NONE ? TrainBodies[Train]->CreateAndSetMaterialInstanceDynamic(Idx) : nullptr);
			}
		}
	}
	for (int32 I = 0; I < Headlights.Num(); ++I)
	{
		const int32 TrainOfLamp = I / 2;
		const bool bUp = (I % 2) == 0;
		const bool bLead = bUp == ((TrainOfLamp == 0) == bBerg);
		if (HeadlampMids.IsValidIndex(I) && HeadlampMids[I])
		{
			// vorn: weiß nach Scheinwerferschalter (aus/Abblend/Fern), hinten: rotes Schlusslicht
			const FLinearColor Col = bLead ? FLinearColor(1.0f, 0.97f, 0.92f) : FLinearColor(1.0f, 0.02f, 0.01f);
			const float Strength = bLead ? (Sw == 0 ? 0.0f : (Sw == 2 ? 160.0f : 60.0f)) : 30.0f;
			HeadlampMids[I]->SetVectorParameterValue(TEXT("EmissiveColor"), Col);
			HeadlampMids[I]->SetScalarParameterValue(TEXT("EmissiveStrength"), Strength);
			HeadlampMids[I]->SetVectorParameterValue(TEXT("Color"), bLead ? FLinearColor(0.9f, 0.9f, 0.9f) : FLinearColor(0.35f, 0.02f, 0.02f));
		}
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
	// Seilstellung + Längsschwingung am elastischen Seil (Steuerungskern), sichtbares Nachfedern beim Anfahren/Bremsen
	const double Xc = Sim->GetTrainPosition(TrainIndex) + Sim->GetTrainSurge(TrainIndex);
	// Wanken: leichtes Schlingern mit der Geschwindigkeit (Spurspiel, Seilschwingung) und Neigung in den Bögen der
	// Ausweiche (Fliehkraft ~ v² · Krümmung); höchstens ~0,4°
	const double V = FMath::Abs(Sim->GetVelocity());
	const double Vn = FMath::Clamp(V / Sim->GetParams().VMax, 0.0, 1.0);
	const double Tm = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0;
	const double Ph = TrainIndex * 1.7;
	double Roll = Vn * (0.16 * FMath::Sin(Tm * 1.35 + Ph) + 0.07 * FMath::Sin(Tm * 3.1 + 2.0 * Ph));
	const double Curv = (TrainLateral(TrainIndex, Xc + 3.0) - 2.0 * TrainLateral(TrainIndex, Xc) + TrainLateral(TrainIndex, Xc - 3.0)) / 9.0;
	Roll += FMath::Clamp(-V * V * Curv * 8.0, -0.35, 0.35);
	return FTransform(FRotator(0.0, TrainYaw(TrainIndex, Xc), Roll), TrackPoint(Xc, TrainLateral(TrainIndex, Xc), 0.0));
}

int32 AGERailwayActor::ActiveCabIndex() const
{
	if (CabTrain < 0)
	{
		return -1;
	}
	if (CabEndOverride >= 0)
	{
		return CabIndex(CabTrain, CabEndOverride == 0);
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

	// Züge und Fahrgasttüren (waagrechte Schiebetüren, öffnen zur Zugmitte); es fährt nur die Seite auf, die der
	// Steuerungskern gerade freigibt (Ausstiegs- bzw. Einstiegsseite)
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const FTransform Tf = TrainTransform(Train);
		TrainBodies[Train]->SetWorldTransform(Tf);
		const gex::TrainState& Ts = Sim->GetTrain(Train);
		for (int32 Side = 0; Side < 2; ++Side)          // 0 = rechts, 1 = links
		{
			const bool bActive = (Side == 0) == (Ts.Side == gex::DoorSide::Rechts);
			const double Slide = (bActive ? Ts.DoorProgress : 0.0) * 0.95 * F.X;
			for (int32 K = 0; K < P.Compartments; ++K)
			{
				const int32 Idx = (Train * 2 + Side) * P.Compartments + K;
				UStaticMeshComponent* Leaf = TrainDoorLeaves.IsValidIndex(Idx) ? TrainDoorLeaves[Idx].Get() : nullptr;
				if (!Leaf)
				{
					continue;
				}
				const double C = DoorCenter(K, P.Compartments, Cl);
				const double Dir = C > 0.0 ? -1.0 : 1.0;
				Leaf->SetRelativeLocation(FVector((C * F.X + Dir * Slide) * CmPerM, 0.0, FloorOf(K, Cl, F.Z) * CmPerM));
			}
		}
	}

	// Bahnsteigsperren: Schrankenbaum schwenkt hoch, Gitterstäbe bleiben senkrecht, LED rot/grün
	TArray<FTransform> Booms;
	TArray<FTransform> Pickets;
	TArray<FTransform> Lower;
	for (int32 Station = 0; Station < 2; ++Station)
	{
		const double Us = Station == 0 ? 0.0 : P.TrackLength;
		const gex::StationState& St = Sim->GetStation(Station);
		for (int32 Side = 0; Side < 2; ++Side)
		{
			const bool bActive = (Side == 0) == (St.Side == gex::DoorSide::Rechts);
			const double Progress = bActive ? St.DoorProgress : 0.0;
			const double Pitch = SlopeDeg + 62.0 * Progress;
			const FVector BoomDir = FRotator(Pitch, 0.0, 0.0).Vector();
			const double Lat = Side == 0 ? -FenceLine + 0.18 : FenceLine - 0.18;
			for (int32 K = 0; K < P.Compartments; ++K)
			{
				const double Up = Us + DoorCenter(K, P.Compartments, Cl) - 0.62;
				const double PodZ = FloorOf(K, Cl, F.Z) - (Up - Us) * F.Z - 0.09;
				const FVector Pivot = TrackPoint(Up, Lat, 0.0) + FVector(0.0, 0.0, (PodZ + 0.95) * CmPerM);
				Booms.Add(FTransform(FRotator(Pitch, 0.0, 0.0), Pivot));
				for (int32 I = 0; I < PicketsPerGate; ++I)
				{
					Pickets.Add(FTransform(FRotator::ZeroRotator, Pivot + BoomDir * (18.0 + I * 17.0)));
				}
				// Untere Stange (Parallelogramm): hält die Lamellen unten, Drehpunkt 80 cm unter dem Schrankenbaum
				const double Len = 18.0 + (PicketsPerGate - 1) * 17.0 + 4.0;
				Lower.Add(FTransform(FRotationMatrix::MakeFromZ(-BoomDir).Rotator(), Pivot + FVector(0.0, 0.0, -80.0),
					FVector(1.6, 1.6, Len / 80.0)));
			}
			const int32 MidIdx = Station * 2 + Side;
			if (GateLedMid.IsValidIndex(MidIdx))
			{
				const bool bOpen = Progress > 0.05;
				const FLinearColor Col = bOpen ? FLinearColor(0.1f, 1.0f, 0.35f) : FLinearColor(1.0f, 0.06f, 0.04f);
				GateLedMid[MidIdx]->SetVectorParameterValue(TEXT("Color"), Col);
				GateLedMid[MidIdx]->SetVectorParameterValue(TEXT("EmissiveColor"), Col);
			}
		}
	}
	GateBoomIsm->BatchUpdateInstancesTransforms(0, Booms, true, true, true);
	if (GateLowerIsm)
	{
		GateLowerIsm->BatchUpdateInstancesTransforms(0, Lower, true, true, true);
	}
	GatePicketIsm->BatchUpdateInstancesTransforms(0, Pickets, true, true, true);

	// Seile
	TArray<FTransform> Rope;
	Rope.Reserve(4 * RopeSegments);
	// Oberes Seil: Zugende bergseitig bis zur Umlenkscheibe Berg; unteres Seil: Spannscheibe Tal bis Zugende talseitig
	for (int32 Strand = 0; Strand < 4; ++Strand)
	{
		const int32 Train = Strand % 2;
		const bool bUpper = Strand < 2;
		const double RopeStart = bUpper ? Sim->GetTrainPosition(Train) + TrainHalf + 0.5 : TalSheaveU;
		const double RopeEnd = bUpper ? P.TrackLength + BergSheaveU : Sim->GetTrainPosition(Train) - TrainHalf - 0.5;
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
		// Sitzposition: Augen über der Pultvorderkante, Höhe verstellbar (CabEyeOffset); Vorbeugen bis über die Tasterplatte
		const FVector Seat(-32.0, 0.0, 136.0 + CabEyeOffset);
		const FVector Eye = Ct.TransformPosition(FMath::Lerp(Seat, FVector(6.0, 0.0, 122.0 + 0.5 * CabEyeOffset), CabLean));
		// beim Vorbeugen den Blick auf Pult und FREY-Panel senken
		const float BasePitch = (bUp ? -24.0f : -30.0f) - 20.0f * CabLean;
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

	InfoTimer += DeltaSeconds;
	if (ScreenRenderer && InfoTimer >= 0.5f)
	{
		for (int32 T = 0; T < InfoWidgets.Num() && T < InfoTargets.Num(); ++T)
		{
			if (InfoWidgets[T].IsValid() && InfoTargets[T])
			{
				ScreenRenderer->DrawWidget(InfoTargets[T], InfoWidgets[T].ToSharedRef(),
					FVector2D(SGEInfoDisplay::BaseWidth, SGEInfoDisplay::BaseHeight), InfoTimer);
			}
		}
		InfoTimer = 0.0f;
	}

	// Leitstand: Videoüberwachung nur, solange jemand im Raum ist; je Frame eine Kamera im Rundlauf
	const bool bInLeitstand = !bInCab && IsViewerInLeitstand();
	LeitstandDisplayTimer += DeltaSeconds;
	if (bInLeitstand && ScreenRenderer && LeitstandDisplayTimer >= 0.25f)
	{
		for (int32 I = 0; I < LeitstandDisplays.Num() && I < LeitstandDisplayTargets.Num(); ++I)
		{
			if (LeitstandDisplays[I].IsValid() && LeitstandDisplayTargets[I])
			{
				const FIntPoint Size = SGELeitstandDisplay::BaseSize(I == 0 ? EGELeitstandView::Streckenbild : EGELeitstandView::Stoerprotokoll);
				ScreenRenderer->DrawWidget(LeitstandDisplayTargets[I], LeitstandDisplays[I].ToSharedRef(), FVector2D(Size.X, Size.Y),
					LeitstandDisplayTimer);
			}
		}
		LeitstandDisplayTimer = 0.0f;
	}
	if (bInLeitstand && LeitstandCaptures.Num() > 0)
	{
		LeitstandTimer += DeltaSeconds;
		if (LeitstandTimer >= 0.04f)
		{
			LeitstandTimer = 0.0f;
			const int32 I = LeitstandNext++ % LeitstandCaptures.Num();
			FVector Lv;
			FRotator Rv;
			if (LeitstandCaptures[I] && CameraView(LeitstandSources[I].X, LeitstandSources[I].Y, Lv, Rv))
			{
				LeitstandCaptures[I]->SetWorldLocationAndRotation(Lv, Rv);
				LeitstandCaptures[I]->CaptureScene();
			}
		}
	}

	CaptureTimer += DeltaSeconds;
	if ((!bInCab && !bInLeitstand) || CaptureTimer < 0.2f)
	{
		return;
	}
	CaptureTimer = 0.0f;
	FVector Loc;
	FRotator Rot;
	if (CameraView(CameraSource, FMath::Max(0, CabTrain), Loc, Rot))
	{
		TrackCamera->SetWorldLocationAndRotation(Loc, Rot);
		TrackCamera->CaptureScene();
	}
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
	for (int32 T = 0; T < RollingAudio.Num(); ++T)
	{
		if (UAudioComponent* A = RollingAudio[T])
		{
			// Röhrenklang: Wellblech hallt lauter und heller, in der Ausweichkaverne verteilt sich der Schall
			const double X = Sim->GetTrainPosition(T % 2);
			const bool bCorr = IsCorrugated(X, P.TrackLength);
			const float Tube = bCorr ? 1.3f : (IsLoopZone(X) ? 0.78f : 1.0f);
			A->SetVolumeMultiplier(FMath::Pow(Speed01, 0.7f) * 0.9f * Tube * MasterGain);
			A->SetPitchMultiplier((0.55f + 0.6f * Speed01) * (bCorr ? 1.06f : 1.0f));
		}
	}
	// Seilrollenstationen im 10-m-Takt der Gleismodule, Weichenschläge an der Abt'schen Weiche, Begegnung
	if (UGameplayStatics::GetGlobalTimeDilation(this) > 0.0f)
	{
		auto Snd = [this](const TCHAR* Name) -> USoundBase*
		{
			TObjectPtr<USoundBase>* Found = Sounds.Find(FName(Name));
			return Found ? Found->Get() : nullptr;
		};
		const bool bFast = TimeScale > 2.5f;            // im Zeitraffer keine Einzelstöße (Maschinengewehr)
		for (int32 T = 0; T < 2 && TrainBodies.IsValidIndex(T); ++T)
		{
			const double X = Sim->GetTrainPosition(T);
			const int32 Idx = FMath::FloorToInt32(X / 10.0);
			if (Idx != RollerIdx[T])
			{
				if (RollerIdx[T] != INT32_MIN && V > 0.4 && !bFast)
				{
					PlayAt(Snd(TEXT("RollerThump")), TrainBodies[T], FVector(0.0, 0.0, 30.0), 0.3f + 0.6f * Speed01);
				}
				RollerIdx[T] = Idx;
			}
			const double Dx = FMath::Abs(X - 0.5 * P.TrackLength);
			const bool bIn = Dx < 0.5 * P.PassingLoopLength + P.PassingLoopTransition;
			if (bIn != bInLoopSound[T])
			{
				if (V > 0.4)
				{
					PlayAt(Snd(TEXT("SwitchClatter")), TrainBodies[T], FVector(0.0, 0.0, 30.0), 0.45f + 0.55f * Speed01);
				}
				bInLoopSound[T] = bIn;
			}
		}
		const double Gap = Sim->GetTrainPosition(0) - Sim->GetTrainPosition(1);
		const int32 Side = Gap > 0.0 ? 1 : -1;
		if (PassSide != 0 && Side != PassSide && V > 1.0 && !bFast)
		{
			for (int32 T = 0; T < 2 && TrainBodies.IsValidIndex(T); ++T)
			{
				PlayAt(Snd(TEXT("PassBy")), TrainBodies[T], FVector(0.0, (T == 0 ? -1.0 : 1.0) * 150.0, 120.0), 0.4f + 0.6f * Speed01);
			}
		}
		PassSide = Side;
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
				for (const int32 K : {0, 2, 4, 6})        // jede zweite Tür mit eigenem Antrieb hörbar, auf der offenen Seite
				{
					const double U = DoorCenter(K, P.Compartments, P.TrainLength / P.Compartments);
					const double Lat = Sim->GetTrain(Train).Side == gex::DoorSide::Links ? 110.0 : -110.0;
					PlayAt(S(TEXT("DoorOpen")), Body, FVector(U * TrackForward().X * CmPerM, Lat, (U * TrackForward().Z + 2.2) * CmPerM), 0.55f);
				}
				break;
			case gex::SimEvent::TuerenSchliessen:
				// Abfahrtsdurchsage nur, wenn danach wirklich abgefahren wird (nicht beim Seitenwechsel Ausstieg -> Einstieg)
				if (Sim->GetSwitch(gex::CabSwitch::Lautsprecher) == 1 && !Sim->IsSideChangePending())
				{
					PlayAt(S(TEXT("Ann_Abfahrt")), Body, InTrain);
				}
				for (const int32 K : {0, 2, 4, 6})
				{
					const double U = DoorCenter(K, P.Compartments, P.TrainLength / P.Compartments);
					const double Lat = Sim->GetTrain(Train).Side == gex::DoorSide::Links ? 110.0 : -110.0;
					PlayAt(S(TEXT("DoorClose")), Body, FVector(U * TrackForward().X * CmPerM, Lat, (U * TrackForward().Z + 2.2) * CmPerM), 0.55f);
				}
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

FVector AGERailwayActor::GetCabDoorHandle(int32 TrainIndex, int32 End) const
{
	const int32 I = TrainIndex * 2 + End;
	if (!CabDoorLeaves.IsValidIndex(I) || !CabDoorLeaves[I])
	{
		return FVector::ZeroVector;
	}
	const double HandleX = (GERailway::CabDoorU1 - GERailway::CabDoorU0) * GERailway::CmPerM - 14.0;
	return CabDoorLeaves[I]->GetComponentTransform().TransformPosition(FVector(HandleX, 0.0, 102.0));
}

bool AGERailwayActor::GetTourShot(int32 Index, FString& OutName, FTransform& OutView, int32& OutAction) const
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double L = P.TrackLength;
	const FVector Eye(0.0, 0.0, 70.0);
	auto At = [](const FVector& Pos, double Yaw, double Pitch) { return FTransform(FRotator(Pitch, Yaw, 0.0), Pos); };
	OutAction = 0;
	const FVector Berg = GetWalkStart(1).GetLocation() + Eye;
	const FVector Tal = GetWalkStart(0).GetLocation() + Eye;
	FVector DoorView = FVector::ZeroVector;
	FVector Handle = GetCabDoorHandle(0, 0);
	if (TrainBodies.IsValidIndex(0))
	{
		// 1,6 m vor der Tür auf dem Bahnsteig (Bahnsteig = -Y im Zug), Augenhöhe
		const FVector Out = -TrainBodies[0]->GetComponentTransform().GetUnitAxis(EAxis::Y);
		DoorView = Handle + Out * 160.0 + FVector(0.0, 0.0, 55.0);
	}
	const FRotator ToHandle = (Handle - DoorView).Rotation();
	switch (Index)
	{
	case 0: OutName = TEXT("berg_bahnsteig"); OutView = At(Berg, 90.0, 0.0); return true;
	case 1: OutName = TEXT("berg_leuchten"); OutView = At(Berg, 20.0, 22.0); return true;
	case 2: OutName = TEXT("berg_gewoelbe"); OutView = At(Berg, 160.0, 12.0); return true;
	case 3: OutName = TEXT("tal_bahnsteig"); OutView = At(Tal, 90.0, 0.0); return true;
	case 4: OutName = TEXT("tal_talwaerts"); OutView = At(Tal, 180.0, -12.0); return true;
	case 5: OutName = TEXT("tal_leuchten"); OutView = At(Tal, 40.0, 25.0); return true;
	case 6: OutName = TEXT("tunnel_bergwaerts"); OutView = At(TrackPoint(250.0, 0.0, 2.6), TrackForward().Rotation().Yaw, -2.0); return true;
	case 7: OutName = TEXT("fahrertuer_zu"); OutView = FTransform(ToHandle, DoorView); return true;
	case 8: OutName = TEXT("fahrertuer_offen"); OutView = FTransform(ToHandle, DoorView); OutAction = 1; return true;
	case 9: OutName = TEXT("fahrertuer_wieder_zu"); OutView = FTransform(ToHandle, DoorView); OutAction = 1; return true;
	case 10: OutName = TEXT("fahrstand"); OutAction = 2; return true;
	case 11: OutName = TEXT("tal_oberes_ende"); OutView = At(TrackPoint(12.0, -2.7, StepAboveRail + 1.7), TrackForward().Rotation().Yaw, -8.0); return true;
	case 12: OutName = TEXT("tal_portal_gleis"); OutView = At(TrackPoint(17.0, 0.0, 3.0), TrackForward().Rotation().Yaw, -15.0); return true;
	case 13: OutName = TEXT("tal_unteres_ende"); OutView = At(TrackPoint(-14.0, -2.7, StepAboveRail + 1.7), TrackForward().Rotation().Yaw + 180.0, -15.0); return true;
	case 14: OutName = TEXT("tunnel_steg"); OutView = At(TrackPoint(140.0, -1.5, 2.2), TrackForward().Rotation().Yaw, -10.0); return true;
	case 15: OutName = TEXT("tunnel_steg_quer"); OutView = At(TrackPoint(140.0, -1.5, 2.2), TrackForward().Rotation().Yaw + 70.0, -25.0); return true;
	case 16: OutName = TEXT("berg_oberes_ende"); OutView = At(TrackPoint(L + 18.0, -2.7, StepAboveRail + 1.7), TrackForward().Rotation().Yaw, -12.0); return true;
	case 17: OutName = TEXT("berg_unteres_ende"); OutView = At(TrackPoint(L - 30.0, -2.7, StepAboveRail + 1.7), TrackForward().Rotation().Yaw + 180.0, -15.0); return true;
	case 18: OutName = TEXT("maschinenhalle"); OutView = At(TrackPoint(20.6, -6.0, StepAboveRail + 1.7), TrackForward().Rotation().Yaw + 15.0, 6.0); return true;
	case 19: OutName = TEXT("maschinenhalle_gleis"); OutView = At(TrackPoint(21.0, 2.6, StepAboveRail + 1.7), TrackForward().Rotation().Yaw - 10.0, 2.0); return true;
	case 20: OutName = TEXT("maschinenhalle_zurueck"); OutView = At(TrackPoint(30.0, -6.5, StepAboveRail + 1.7), TrackForward().Rotation().Yaw + 200.0, -8.0); return true;
	case 36: OutName = TEXT("bahnsteig_podeste_unten"); OutView = At(TrackPoint(-9.0, -5.5, StepAboveRail + 2.2), TrackForward().Rotation().Yaw + 205.0, -14.0); return true;
	case 37: OutName = TEXT("bahnsteig_podeste_oben"); OutView = At(TrackPoint(8.0, -5.5, StepAboveRail + 2.0), TrackForward().Rotation().Yaw + 30.0, -12.0); return true;
	case 38: OutName = TEXT("zaun_tor_maschinenhalle"); OutView = At(TrackPoint(12.0, -5.0, StepAboveRail + 1.7), TrackForward().Rotation().Yaw + 10.0, -4.0); return true;
	case 21: OutName = TEXT("ausgang_tuer"); OutView = FTransform(FRotator(-2.0, -90.0, 0.0), ExitDoorCenter + FVector(0.0, 900.0, 40.0)); return true;
	case 22: OutName = TEXT("terrasse_blick"); OutView = FTransform(FRotator(2.0, -90.0, 0.0), ExitDoorCenter + FVector(0.0, -800.0, 50.0)); return true;
	case 23: OutName = TEXT("terrasse_links"); OutView = FTransform(FRotator(4.0, -150.0, 0.0), ExitDoorCenter + FVector(0.0, -1100.0, 50.0)); return true;
	case 24: OutName = TEXT("terrasse_rechts"); OutView = FTransform(FRotator(4.0, -30.0, 0.0), ExitDoorCenter + FVector(0.0, -1100.0, 50.0)); return true;
	case 25: OutName = TEXT("ausgang_von_aussen"); OutView = FTransform(FRotator(-12.0, 90.0, 0.0), ExitDoorCenter + FVector(0.0, -2600.0, 600.0)); return true;
	case 26: OutName = TEXT("ueberblick"); OutView = FTransform(FRotator(-25.0, 200.0, 0.0), ExitDoorCenter + FVector(60000.0, -20000.0, 40000.0)); return true;
	case 31: case 32: case 33: case 34: case 35: case 58:
	{
		const double X0 = TalHallU0 * TrackForward().X;
		const double Zb = TalHallU0 * TrackForward().Z + StepAboveRail;
		const double Xe = X0 - TalEntrD;
		const FVector O = TrackPoint(0.0, 0.0, 0.0);
		auto W = [&](double X, double Yb, double Z) { return O + FVector(X, -Yb, Z) * CmPerM; };
		if (Index == 31) { OutName = TEXT("tal_parkplatz"); OutView = FTransform(FRotator(4.0, 10.0, 0.0), W(Xe - 30.0, -6.0, Zb + 1.7)); }
		if (Index == 32) { OutName = TEXT("tal_kassenhalle"); OutView = FTransform(FRotator(-8.0, 20.0, 0.0), W(Xe + 3.8, 9.5, Zb + 1.7)); }
		if (Index == 33) { OutName = TEXT("tal_schranken"); OutView = FTransform(FRotator(-12.0, 0.0, 0.0), W(X0 - TalGateX - 3.0, 3.5, Zb + 1.7)); }
		if (Index == 34) { OutName = TEXT("tal_warteraum"); OutView = FTransform(FRotator(-5.0, 0.0, 0.0), W(X0 - TalGateX + 1.0, 6.0, Zb + 1.7)); }
		if (Index == 58) { OutName = TEXT("tal_kasse"); OutView = FTransform(FRotator(-8.0, -90.0, 0.0), W(Xe + 7.0, 8.6, Zb + 1.7)); }
		if (Index == 35) { OutName = TEXT("tal_glasfront_vom_bahnsteig"); OutView = FTransform(FRotator(-10.0, 180.0, 0.0), W(X0 + 8.0, 5.0, Zb + 4.0)); }
		return true;
	}
	case 39: OutName = TEXT("tunnel_lampe"); OutView = At(TrackPoint(252.0, 0.0, 2.6), TrackForward().Rotation().Yaw - 60.0, 18.0); return true;
	case 40:
	{
		const double U = DoorCenter(3, P.Compartments, P.TrainLength / P.Compartments) - 0.62;
		OutName = TEXT("sperre_nah"); OutView = At(TrackPoint(U + 1.2, -3.2, StepAboveRail + 1.0), TrackForward().Rotation().Yaw + 215.0, -18.0); return true;
	}
	case 41: OutName = TEXT("maschinenhalle_stuetzen"); OutView = At(TrackPoint(31.0, 2.2, StepAboveRail + 0.5), TrackForward().Rotation().Yaw - 75.0, 2.0); return true;
	case 42:
	{
		const double X0 = TalHallU0 * TrackForward().X;
		const double Zb = TalHallU0 * TrackForward().Z + StepAboveRail;
		const FVector O = TrackPoint(0.0, 0.0, 0.0);
		OutName = TEXT("tal_fassade_innen");
		OutView = FTransform(FRotator(-4.0, 180.0, 0.0), O + FVector(X0 - TalEntrD + 2.6, -4.0, Zb + 1.6) * CmPerM);
		return true;
	}
	case 43: case 44: case 45:
	{
		if (!TrainBodies.IsValidIndex(0))
		{
			return false;
		}
		const FTransform Tf = TrainBodies[0]->GetComponentTransform();
		const double Fx = TrackForward().X;
		const double Zc = CabFloor(true);
		auto Pt = [&](double U, double Y, double Z) { return Tf.TransformPosition(FVector(U * Fx * CmPerM, Y * CmPerM, (Zc + Z) * CmPerM)); };
		const double Yaw = Tf.Rotator().Yaw;
		if (Index == 43) { OutName = TEXT("fahrstand_seitenwand"); OutView = FTransform(FRotator(-12.0, Yaw + 70.0, 0.0), Pt(TrainHalf - 1.9, -0.2, 1.55)); }
		if (Index == 44) { OutName = TEXT("fahrstand_sprechstelle"); OutView = FTransform(FRotator(-70.0, Yaw, 0.0), Pt(ConsoleU + 0.05, 0.69, 1.35)); }
		if (Index == 45) { OutName = TEXT("fahrertuer_innen_offen"); OutView = FTransform(FRotator(-15.0, Yaw - 75.0, 0.0), Pt(TrainHalf - 1.4, 0.5, 1.6)); OutAction = 1; }
		return true;
	}
	case 46: OutName = TEXT("sperren_von_oben"); OutView = At(TrackPoint(3.0, -5.6, StepAboveRail + 2.6), TrackForward().Rotation().Yaw + 120.0, -24.0); return true;
	case 47: OutName = TEXT("zaun_podest_unten"); OutView = At(TrackPoint(-8.5, -4.6, StepAboveRail + 1.4), TrackForward().Rotation().Yaw + 200.0, -16.0); return true;
	case 48: OutName = TEXT("berg_unteres_bahnsteigende"); OutView = At(TrackPoint(L - 24.0, -5.0, StepAboveRail + 1.8), TrackForward().Rotation().Yaw + 180.0, -18.0); return true;
	case 49: OutName = TEXT("gegenseite_zaun"); OutView = At(TrackPoint(0.0, 3.6, StepAboveRail + 1.8), TrackForward().Rotation().Yaw - 60.0, -18.0); return true;
	case 53: OutName = TEXT("tal_seilgrube"); OutView = At(TrackPoint(-21.0, 0.0, 2.1), TrackForward().Rotation().Yaw, -32.0); return true;
	case 54: OutName = TEXT("berg_umlenkscheibe"); OutView = At(TrackPoint(L + 20.0, -0.6, 1.9), TrackForward().Rotation().Yaw + 180.0, -28.0); return true;
	case 55:
	{
		const FTransform W = GetWalkStart(4);
		OutName = TEXT("maschinenraum");
		OutView = FTransform(FRotator(-28.0, 25.0, 0.0), W.GetLocation() + FVector(0.0, 0.0, 70.0));
		return true;
	}
	case 56: OutName = TEXT("tal_bahnsteig_links"); OutView = At(TrackPoint(-9.0, 4.4, 3.6), TrackForward().Rotation().Yaw + 15.0, -14.0); return true;
	case 57: OutName = TEXT("berg_querung_oben"); OutView = At(TrackPoint(L + 10.0, -4.5, 3.4), TrackForward().Rotation().Yaw + 20.0, -6.0); return true;
	case 52:
	{
		// Prüfaufbau -GECrowdTest im Warteraum
		const FVector O = TrackPoint(0.0, 0.0, 0.0);
		const FVector F = TrackForward();
		const double Xg = TalHallU0 * F.X - TalGateX;
		OutName = TEXT("crowd_test");
		OutView = FTransform(FRotator(-6.0, -90.0, 0.0), O + FVector(Xg + 3.5, -4.9, TalHallU0 * F.Z + StepAboveRail + 1.45) * CmPerM);
		return true;
	}
	// Fahrgastwechsel (Taste FAHRGASTWECHSEL in 62, dann Ansichten im Abstand von 4,2 s)
	case 62: case 63: OutName = Index == 62 ? TEXT("fg_tal_aussteigen_a") : TEXT("fg_tal_aussteigen_b");
		OutView = At(TrackPoint(-20.5, 1.6, 3.6), TrackForward().Rotation().Yaw + 14.0, -16.0); OutAction = Index == 62 ? 3 : 0; return true;
	case 64: OutName = TEXT("fg_tal_querung"); OutView = At(TrackPoint(-16.5, 3.4, 4.8), 180.0 + 25.0, -24.0); return true;
	case 65: OutName = TEXT("fg_berg_aussteigen"); OutView = At(TrackPoint(L + 3.0, -2.6, 3.6), TrackForward().Rotation().Yaw - 16.0, -12.0); return true;
	case 66: OutName = TEXT("fg_tal_ausgang"); OutView = At(TrackPoint(-24.0, -1.0, 2.2) + FVector(-600.0, 0.0, 0.0), 180.0, -6.0); return true;
	case 67: case 68: case 69: OutName = FString::Printf(TEXT("fg_tal_einsteigen_%d"), Index - 66);
		OutView = At(TrackPoint(-21.5, -5.2, 3.6), TrackForward().Rotation().Yaw + 16.0, -14.0); return true;
	case 71: case 72: case 74: OutName = FString::Printf(TEXT("fg_tal_einsteigen_spaet_%d"), Index);
		OutView = At(TrackPoint(-21.5, -5.2, 3.6), TrackForward().Rotation().Yaw + 16.0, -14.0); return true;
	case 73: case 75: OutName = FString::Printf(TEXT("fg_tal_ausgangsgang_%d"), Index);
		OutView = At(TrackPoint(-24.0, -1.0, 2.2) + FVector(-600.0, 0.0, 0.0), 180.0, -6.0); return true;
	case 70: OutName = TEXT("fg_berg_einsteigen"); OutView = At(TrackPoint(L + 19.5, 4.2, 3.8), 180.0 - 14.0, -16.0); return true;
	case 80: OutName = TEXT("hauptmenue"); OutView = At(Tal, 180.0, -12.0); OutAction = 6; return true;
	case 81: OutName = TEXT("uebung_normalbetrieb"); OutAction = 7; return true;
	case 82: OutName = TEXT("lernmodus_quitt"); OutAction = 8; return true;   // Fahrstand, Maus über QUITT, Bild mit Oberfläche
	case 86: OutName = TEXT("fahrt_begegnung"); OutAction = 9; return true;   // Fahrstand Zug 1, Fahrt bis zur Ausweiche
	case 92: OutName = TEXT("fab_motorschlitten"); OutView = FTransform(FRotator(-15.0, -30.0, 0.0), ExitDoorCenter + FVector(300.0, -200.0, 300.0)); return true;
	case 93:
	{
		// Skibus und Autos am Parkplatz Tal (GEPropSpots.h)
		const FVector F = TrackForward();
		const FVector O = TrackPoint(0.0, 0.0, 0.0);
		auto T = [&](double X, double Yb, double Z) { return O + FVector(X, -Yb, Z) * CmPerM; };
		const double Xe = TalHallU0 * F.X - TalEntrD;
		const double Zb = TalHallU0 * F.Z + StepAboveRail;
		OutName = TEXT("fab_skibus");
		OutView = FTransform(FRotator(-6.0, -120.0, 0.0), T(Xe - 4.0, 18.0, Zb + 2.2));
		return true;
	}
	case 101: case 102:
	{
		// Felsmodelle in einer Reihe (nur mit -GERockLineup sinnvoll): 0–9 bzw. 10–19
		const double Cx = -6000.0 + (Index == 101 ? 4.5 : 14.5) * 900.0;
		OutName = Index == 101 ? TEXT("fels_reihe_a") : TEXT("fels_reihe_b");
		OutView = FTransform(FRotator(-12.0, -90.0, 0.0), ExitDoorCenter + FVector(Cx, 200.0, 900.0));
		return true;
	}
	case 98: case 99: case 100:
	{
		// Felsabbruch (98), Eisklippe (99), Räumwall (100): das nächste Exemplar zur Terrasse (GERockData.h), Blick
		// von 30 m hangabwärts bzw. seitlich und etwas erhöht
		const int32 K0 = Index == 98 ? 0 : (Index == 99 ? 11 : 15);
		const int32 K1 = Index == 98 ? 5 : (Index == 99 ? 14 : 19);
		const FVector O = TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
		double Best = 1e30;
		FVector Target = ExitDoorCenter;
		double Facing = 0.0;
		for (const auto& R : GERockData::Rocks)
		{
			const int32 K = int32(R[0]);
			const FVector RockPos = O + FVector(R[1], -R[2], R[3]) * CmPerM;
			const double D = FVector::Dist(RockPos, ExitDoorCenter) + (R[5] < 1.6 && Index == 98 ? 1e5 : 0.0);
			if (K >= K0 && K <= K1 && D < Best)
			{
				Best = D;
				Target = RockPos;
				Facing = -R[4];
			}
		}
		const double Yr = FMath::DegreesToRadians(Facing);
		const FVector Cam = Target + FVector(FMath::Cos(Yr), FMath::Sin(Yr), 0.0) * 3000.0 + FVector(0.0, 0.0, 900.0);
		OutName = Index == 98 ? TEXT("fab_felsabbruch") : (Index == 99 ? TEXT("fab_eisklippe") : TEXT("fab_raeumwall"));
		OutView = FTransform((Target + FVector(0.0, 0.0, 300.0) - Cam).Rotation(), Cam);
		return true;
	}
	case 97: OutName = TEXT("fab_terrasse_bank"); OutView = FTransform(FRotator(-12.0, 25.0, 0.0), ExitDoorCenter + FVector(0.0, -900.0, 170.0)); return true;
	case 94: case 95: case 96:
	{
		// Fab-Ausstattung Teil 2: Kabeltrasse im Tunnel (94), Schaltkästen Maschinenraum Berg (95), Werkstatt Tal (96)
		const FVector F = TrackForward();
		if (Index == 94)
		{
			OutName = TEXT("fab_kabeltrasse");
			OutView = FTransform(FRotator(-2.0, F.Rotation().Yaw + 14.0, 0.0), TrackPoint(1003.0, 0.2, 2.2));
			return true;
		}
		const double Lt = Sim->GetParams().TrackLength;
		const double SinA = Sim->GetParams().HeightDiff / Lt;
		const double CosA = FMath::Sqrt(1.0 - SinA * SinA);
		if (Index == 95)
		{
			const FVector O = TrackPoint(Lt, 0.0, 0.0);
			const double Zf = ExitU * SinA + StepAboveRail;
			OutName = TEXT("fab_maschinenraum_berg");
			OutView = FTransform(FRotator(-8.0, 30.0, 0.0), O + FVector(42.0 * CosA - 6.0, -1.5, Zf + 1.7) * CmPerM);
			return true;
		}
		const FVector O = TrackPoint(0.0, 0.0, 0.0);
		const double X0 = TalHallEnd * F.X;
		const double Zf = TalHallEnd * F.Z + StepAboveRail;
		OutName = TEXT("fab_werkstatt_tal");
		OutView = FTransform(FRotator(-10.0, 46.0, 0.0), O + FVector(X0 + 7.5, 1.5, Zf + 1.7) * CmPerM);
		return true;
	}
	case 89: case 90: case 91:
	{
		// Fab-Ausstattung (GEProps.cpp): Fahrkartenautomaten, Getränkeautomat, Maschinenhalle
		const FVector F = TrackForward();
		const FVector O = TrackPoint(0.0, 0.0, 0.0);
		auto T = [&](double X, double Yb, double Z) { return O + FVector(X, -Yb, Z) * CmPerM; };
		const double X0 = TalHallU0 * F.X;
		const double Zb = TalHallU0 * F.Z + StepAboveRail;
		const double Xe = X0 - TalEntrD;
		const double Xg = X0 - TalGateX;
		if (Index == 89) { OutName = TEXT("fab_fahrkartenautomaten"); OutView = FTransform(FRotator(-5.0, -75.0, 0.0), T(Xe + 11.0, 8.5, Zb + 1.7)); }
		else if (Index == 90) { OutName = TEXT("fab_warteraum_automat"); OutView = FTransform(FRotator(-5.0, -70.0, 0.0), T(Xg + 4.5, 8.5, Zb + 1.7)); }
		else
		{
			const double Xm = TalHallEnd * F.X;
			const double Zf = TalHallEnd * F.Z + StepAboveRail;
			OutName = TEXT("fab_maschinenhalle");
			OutView = FTransform(FRotator(-12.0, 125.0, 0.0), T(Xm + 7.5, 6.8, Zf + 1.8));
		}
		return true;
	}
	case 87: OutName = TEXT("stollen_mund_innen"); OutView = FTransform(FRotator(-8.0, -90.0, 0.0), ExitDoorCenter + FVector(0.0, 2650.0, 120.0)); return true;
	case 88: OutName = TEXT("stollen_zur_kaverne"); OutView = FTransform(FRotator(-6.0, 90.0, 0.0), ExitDoorCenter + FVector(0.0, 1500.0, 120.0)); return true;
	case 83: case 84: case 85:
	{
		// Skigebiet (GESkiArea.cpp): Blender-Koordinaten ab Haltepunkt Berg, Blender +Y = Unreal -Y
		const FVector O = TrackPoint(Sim->GetParams().TrackLength, 0.0, 0.0);
		auto B = [&](double X, double Y, double Z) { return O + FVector(X, -Y, Z) * CmPerM; };
		if (Index == 83) { OutName = TEXT("ski_terrasse"); OutView = FTransform(FRotator(6.0, -20.0, 0.0), ExitDoorCenter + FVector(0.0, -1100.0, 170.0)); }
		else if (Index == 84) { OutName = TEXT("ski_ueberblick"); OutView = FTransform(FRotator(-8.0, 44.0, 0.0), B(-60.0, 150.0, 90.0)); }
		else { OutName = TEXT("ski_wildspitzbahn"); OutView = FTransform(FRotator(11.0, 59.0, 0.0), B(60.0, -20.0, 8.0)); }
		return true;
	}
	case 78: case 79:
	{
		// Ausweiche: wie die Leitstandkamera (78) und von oben über der Kreuzungsstelle (79)
		FVector Loc;
		FRotator Rot;
		CameraView(4, 0, Loc, Rot);
		OutName = Index == 78 ? TEXT("ausweiche_kamera") : TEXT("ausweiche_oben");
		OutView = Index == 78 ? FTransform(Rot, Loc) : FTransform(FRotator(-55.0, TrackForward().Rotation().Yaw, 0.0),
			TrackPoint(0.5 * P.TrackLength - 6.0, 0.0, 6.5));
		return true;
	}
	case 76: case 77:
	{
		// Leitstand: Störprotokoll am Seitentisch (76), Streckenbild über der Monitorwand (77)
		const FVector F = TrackForward();
		const double Hx0 = TalHallEnd * F.X;
		const double Zr = TalHallEnd * F.Z + StepAboveRail + LeitstandFloor;
		OutName = Index == 76 ? TEXT("leitstand_stoerprotokoll") : TEXT("leitstand_streckenbild");
		const FVector Pos = GetActorLocation() + (Index == 76 ? HallRel(Hx0 + LeitstandX0 + 1.9, LeitstandY0 + 1.25, Zr + 1.30)
			: HallRel(Hx0 + LeitstandX0 + 3.3, 5.9, Zr + 1.75));
		OutView = FTransform(Index == 76 ? FRotator(-22.0, 90.0, 0.0) : FRotator(18.0, 0.0, 0.0), Pos);
		return true;
	}
	case 60: case 61:
	{
		// Leitstand: Raum (60) und Monitorwand (61)
		const FVector F = TrackForward();
		const double Hx0 = TalHallEnd * F.X;
		const double Zr = TalHallEnd * F.Z + StepAboveRail + LeitstandFloor;
		OutName = Index == 60 ? TEXT("leitstand") : TEXT("leitstand_monitore");
		const FVector Pos = GetActorLocation() + (Index == 60 ? HallRel(Hx0 + LeitstandX0 + 0.5, 7.4, Zr + 1.75)
			: HallRel(Hx0 + LeitstandX0 + 3.6, 5.9, Zr + 1.45));
		OutView = FTransform(Index == 60 ? FRotator(-14.0, 22.0, 0.0) : FRotator(4.0, 0.0, 0.0), Pos);
		OutAction = 0;
		return true;
	}
	case 59:
	{
		// Nahaufnahme Fahrgastanzeige (Abteil 4, Zug 1): Blick talwärts auf den Bildschirm an der Trennwand
		if (!TrainBodies.IsValidIndex(0))
		{
			return false;
		}
		const FTransform Tf = TrainBodies[0]->GetComponentTransform();
		const double Cl = P.TrainLength / P.Compartments;
		const double B0 = -TrainHalf + 3 * Cl;
		const FVector Target = Tf.TransformPosition(FVector((B0 + 0.35) * TrackForward().X, 0.0, (B0 + 0.35) * TrackForward().Z + 3.4) * CmPerM);
		const FVector Pos = Tf.TransformPosition(FVector((B0 + 1.6) * TrackForward().X, 0.15, ((B0 + 1.6) * TrackForward().Z + 3.1)) * CmPerM);
		OutName = TEXT("fahrgastanzeige");
		OutView = FTransform((Target - Pos).Rotation(), Pos);
		return true;
	}
	case 50: case 51:
	{
		if (!TrainBodies.IsValidIndex(0))
		{
			return false;
		}
		const FTransform Tf = TrainBodies[0]->GetComponentTransform();
		const double Cl = P.TrainLength / P.Compartments;
		const int32 K = Index == 50 ? 5 : 2;
		const double U = -TrainHalf + (K + 0.85) * Cl;
		const FVector Pos = Tf.TransformPosition(FVector(U * TrackForward().X * CmPerM, 60.0, (FloorOf(K, Cl, TrackForward().Z) + 1.65) * CmPerM));
		OutName = Index == 50 ? TEXT("zug_abteil_talwaerts") : TEXT("zug_abteil_quer");
		OutView = FTransform(FRotator(-14.0, Tf.Rotator().Yaw + (Index == 50 ? 180.0 : 230.0), 0.0), Pos);
		return true;
	}
	case 27: case 28: case 29: case 30:
	{
		if (!TrainBodies.IsValidIndex(0))
		{
			return false;
		}
		// Zug 1 steht im Tal, bergseitiger Kommandostand; Zugkoordinaten (X entlang Zug, Z ab Schienenlinie)
		const FTransform Tf = TrainBodies[0]->GetComponentTransform();
		const double Fx = TrackForward().X;
		const double Zc = CabFloor(true);
		auto Pt = [&](double U, double Y, double Z) { return Tf.TransformPosition(FVector(U * Fx * CmPerM, Y * CmPerM, (Zc + Z) * CmPerM)); };
		const double Yaw = Tf.Rotator().Yaw;
		if (Index == 27) { OutName = TEXT("fahrstand_stuhl"); OutView = FTransform(FRotator(-22.0, Yaw + 20.0, 0.0), Pt(TrainHalf - 2.05, 0.55, 1.75)); }
		if (Index == 28) { OutName = TEXT("fahrstand_sitz"); OutView = FTransform(FRotator(-22.0, Yaw + 155.0, 0.0), Pt(TrainHalf - 0.9, 0.55, 1.55)); }
		if (Index == 29) { OutName = TEXT("front_wischer"); OutView = FTransform(FRotator(-6.0, Yaw + 180.0, 0.0), Pt(TrainHalf + 3.2, 0.0, 2.6)); }
		if (Index == 30) { OutName = TEXT("front_schraeg"); OutView = FTransform(FRotator(-10.0, Yaw + 210.0, 0.0), Pt(TrainHalf + 4.0, -2.2, 3.0)); }
		return true;
	}
	default: break;
	}
	(void)L;
	return false;
}

bool AGERailwayActor::HandleCabDoorClick(const FHitResult& Hit)
{
	if (ServiceGate && Hit.GetComponent() == ServiceGate)
	{
		bServiceGateOpen = !bServiceGateOpen;
		if (TObjectPtr<USoundBase>* Snd = Sounds.Find(FName(bServiceGateOpen ? TEXT("CabDoorOpen") : TEXT("CabDoorClose"))))
		{
			PlayAt(Snd->Get(), ServiceGate, FVector(50.0, 0.0, 90.0), 0.7f);
		}
		return true;
	}
	const int32 I = CabDoorLeaves.IndexOfByKey(Hit.GetComponent());
	if (I == INDEX_NONE)
	{
		return false;
	}
	// Nur die Klinke (innen/außen, Türblatt-Koordinaten: x ab Scharnier, z ab Unterkante; Griff bei ~0,6 m / 1,02 m)
	const FVector Local = CabDoorLeaves[I]->GetComponentTransform().InverseTransformPosition(Hit.ImpactPoint);
	const double HandleX = (GERailway::CabDoorU1 - GERailway::CabDoorU0) * GERailway::CmPerM - 14.0;
	if (FMath::Abs(Local.X - HandleX) > 22.0 || FMath::Abs(Local.Z - 102.0) > 25.0)
	{
		UE_LOG(LogTemp, Log, TEXT("GECab: Fahrertür getroffen, aber nicht die Klinke (x %.0f z %.0f)"), Local.X, Local.Z);
		return false;
	}
	Sim->ToggleCabDoor(I / 2, I % 2);
	const gex::DoorState NewState = Sim->GetTrain(I / 2).CabDoor[I % 2];
	const bool bOpening = NewState == gex::DoorState::Oeffnet || NewState == gex::DoorState::Offen;
	if (TObjectPtr<USoundBase>* Snd = Sounds.Find(FName(bOpening ? TEXT("CabDoorOpen") : TEXT("CabDoorClose"))))
	{
		PlayAt(Snd->Get(), CabDoorLeaves[I], FVector(60.0, 0.0, 100.0), 0.9f);
	}
	UE_LOG(LogTemp, Log, TEXT("GECab: Klinke Fahrertür Zug %d Ende %d"), I / 2 + 1, I % 2);
	return true;
}

bool AGERailwayActor::HandleControlHit(const FHitResult& Hit)
{
	UPrimitiveComponent* Comp = Hit.GetComponent();
	const FName Id = FGECabControls::IdFromComponent(Comp);
	if (Id.IsNone())
	{
		return false;
	}
	// Pult, an dem das Bauteil hängt (Fahrstand oder Leitstand); sonst der besetzte Kommandostand
	int32 Cab = ControlsIndexOf(Comp);
	if (Cab < 0)
	{
		Cab = ActiveCabIndex();
	}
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
	else if (Name == TEXT("FG_WECHSEL")) S.StartExchange();
	else if (Name == TEXT("AUSSTIEG")) S.OpenExitSide();
	else if (Name == TEXT("EINSTIEG")) S.OpenEntrySide();
	else if (Name == TEXT("TUER_ZU")) S.DoorsClose();
	else if (Name == TEXT("RICHTUNG")) S.ToggleDirection();
	else if (Name == TEXT("DS_TUER")) S.Announce(gex::Announcement::Tueren);
	else if (Name == TEXT("DS_STOER")) S.Announce(gex::Announcement::Stoerung);
	else if (Name == TEXT("LAMPTEST")) LampTestTimer = 2.5f;
	else if (Name == TEXT("NOTHALT")) S.ToggleNotHalt();
	else if (Name == TEXT("KEY_MODE")) S.SetMode(static_cast<gex::Mode>((static_cast<int32>(S.GetMode()) + 1) % 4));
	else if (Name == TEXT("KNOB_CAM")) CameraSource = (CameraSource + 1) % GERailway::CabCameraSources;
	else if (Name == TEXT("SW_ANTRIEB")) S.ToggleSwitch(gex::CabSwitch::Antrieb);
	else if (Name == TEXT("SW_TUER")) S.ToggleSwitch(gex::CabSwitch::Tuerfreigabe);
	else if (Name == TEXT("SW_LICHT_FG")) S.ToggleSwitch(gex::CabSwitch::LichtFahrgast);
	else if (Name == TEXT("SW_LICHT_KAB")) S.ToggleSwitch(gex::CabSwitch::LichtKabine);
	else if (Name == TEXT("SW_SCHEINW")) S.ToggleSwitch(gex::CabSwitch::Scheinwerfer);
	else if (Name == TEXT("SW_HEIZUNG")) S.ToggleSwitch(gex::CabSwitch::Heizung);
	else if (Name == TEXT("SW_LAUTSPR")) S.ToggleSwitch(gex::CabSwitch::Lautsprecher);
	else if (Name == TEXT("SW_LADEN")) S.ToggleSwitch(gex::CabSwitch::Ladeschiene);
	else if (Name == TEXT("SW_LANGSAM")) S.ToggleSwitch(gex::CabSwitch::Langsamfahrt);
	else if (Name == TEXT("SW_TUNNEL")) S.ToggleSwitch(gex::CabSwitch::Tunnellicht);
	else if (Name == TEXT("SW_STATION")) S.ToggleSwitch(gex::CabSwitch::Stationslicht);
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
	// Langsamfahrschalter eine Stufe: Delta > 0 schneller (L2 -> L1 -> N), < 0 langsamer
	const int32 Pos = Sim->GetSwitch(gex::CabSwitch::Langsamfahrt);
	Sim->SetSwitch(gex::CabSwitch::Langsamfahrt, FMath::Clamp(Pos + (Delta > 0.0f ? -1 : 1), 0, 2));
}

void AGERailwayActor::SetCabTrain(int32 TrainIndex, int32 End)
{
	CabTrain = TrainIndex;
	CabEndOverride = End;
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

FTransform AGERailwayActor::GetWalkStart(int32 Station) const
{
	// Bahnsteig Talstation vor der Tür von Abteil 5 (Zug 1), Blick zum Zug
	const gex::Params& P = Sim->GetParams();
	if (Station == 3)
	{
		// Parkplatz Tal vor dem Eingang, Blick zum Gebäude (bergwärts)
		const double X0 = GERailway::TalHallU0 * TrackForward().X;
		const double Zb = GERailway::TalHallU0 * TrackForward().Z + GERailway::StepAboveRail;
		const FVector Pos = TrackPoint(0.0, 0.0, 0.0) + FVector(X0 - GERailway::TalEntrD - 9.0, -6.2, Zb - 0.15 + 0.95) * GERailway::CmPerM;
		return FTransform(FRotator(0.0, 0.0, 0.0), Pos);
	}
	if (Station == 5)
	{
		// Leitstand Talstation: in der Tür, Blick auf Pult und Monitorwand
		const FVector F = TrackForward();
		const double Zr = GERailway::TalHallEnd * F.Z + GERailway::StepAboveRail + GERailway::LeitstandFloor;
		const FVector Pos = GetActorLocation() + HallRel(GERailway::TalHallEnd * F.X + GERailway::LeitstandX0 + 1.4, 6.2, Zr + 0.95);
		return FTransform(FRotator(0.0, 10.0, 0.0), Pos);
	}
	if (Station == 4)
	{
		// Maschinenraum Berg (hinter der Kavernen-Stirnwand), Blick auf die Maschinengrube
		const double SinA = P.HeightDiff / P.TrackLength;
		const double CosA = FMath::Sqrt(1.0 - SinA * SinA);
		const FVector Pos = TrackPoint(P.TrackLength, 0.0, 0.0) +
			FVector((GERailway::MachineRoomU0 + 1.2) * CosA, -5.6, GERailway::ExitU * SinA + GERailway::StepAboveRail + 1.0) * GERailway::CmPerM;
		return FTransform(FRotator(0.0, 30.0, 0.0), Pos);
	}
	if (Station == 2)
	{
		// Ausgangsstollen der Bergstation vor den Glastüren, Blick zum Ausgang (Unreal -Y)
		const double SinA = P.HeightDiff / P.TrackLength;
		const double CosA = FMath::Sqrt(1.0 - SinA * SinA);
		const FVector Pos = TrackPoint(P.TrackLength, 0.0, 0.0) +
			FVector(GERailway::ExitU * CosA, -(GERailway::ExitY1 - 4.0), GERailway::ExitU * SinA + GERailway::StepAboveRail + 1.0) * GERailway::CmPerM;
		return FTransform(FRotator(0.0, -90.0, 0.0), Pos);
	}
	const double Us = Station == 0 ? 0.0 : P.TrackLength; // 0 = Tal, 1 = Berg
	const double U = Us + GERailway::DoorCenter(4, P.Compartments, P.TrainLength / P.Compartments);
	const FVector Pos = TrackPoint(U, -2.7, 0.0) + FVector(0.0, 0.0, (GERailway::StepAboveRail + 1.0) * GERailway::CmPerM);
	return FTransform(FRotator(0.0, 90.0, 0.0), Pos);
}
