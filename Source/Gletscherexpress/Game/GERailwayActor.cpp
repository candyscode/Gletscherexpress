#include "Game/GERailwayActor.h"

#include "Camera/CameraComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace GERailway
{
constexpr double CmPerM = 100.0;
constexpr double TunnelHalfWidth = 2.3;   // m, eingleisiger Querschnitt
constexpr double TunnelHeight = 5.5;      // m über Schienenoberkante
constexpr double StationHalfLength = 35.0; // m
constexpr double TrackGauge = 1.2;        // m (Annahme)
constexpr double FloorHeight = 0.9;       // m Fußboden über Schiene
constexpr double CompartmentHeight = 2.5; // m
constexpr double SegmentLength = 10.0;    // m
constexpr double LightSpacing = 60.0;     // m
constexpr double RopeHeight = 0.3;        // m

double SmoothStep(double T)
{
	const double C = FMath::Clamp(T, 0.0, 1.0);
	return C * C * (3.0 - 2.0 * C);
}

FTransform BoxTransform(const FVector& Center, const FRotator& Rotation, const FVector& SizeMeters)
{
	// Engine-Würfel /Engine/BasicShapes/Cube ist 100 cm groß, Pivot in der Mitte -> Skalierung = Größe in m
	return FTransform(Rotation, Center, SizeMeters);
}

const FVector HiddenScale(0.0001, 0.0001, 0.0001);
} // namespace GERailway

AGERailwayActor::AGERailwayActor()
{
	PrimaryActorTick.bCanEverTick = true;
	Sim = MakeUnique<gex::FunicularSim>();

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = SceneRoot;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MaterialFinder(
		TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	CubeMesh = CubeFinder.Object;
	CylinderMesh = CylinderFinder.Object;
	BaseMaterial = MaterialFinder.Object;

	TunnelIsm = CreateIsm(TEXT("Tunnel"), false);
	RailIsm = CreateIsm(TEXT("Rails"), false);
	SleeperIsm = CreateIsm(TEXT("Sleepers"), false);
	StationIsm = CreateIsm(TEXT("Stations"), false);
	PlatformIsm = CreateIsm(TEXT("Platforms"), false);
	LampIsm = CreateIsm(TEXT("Lamps"), false);
	PlatformDoorIsm = CreateIsm(TEXT("PlatformDoors"), false);
	BodyIsm = CreateIsm(TEXT("TrainBodies"), false);
	WindowIsm = CreateIsm(TEXT("TrainWindows"), false);
	ChassisIsm = CreateIsm(TEXT("TrainChassis"), false);
	TrainDoorIsm = CreateIsm(TEXT("TrainDoors"), false);
	RopeIsm = CreateIsm(TEXT("Rope"), true);

	CabCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("CabCamera"));
	CabCamera->SetupAttachment(SceneRoot);
	CabCamera->SetFieldOfView(80.0f);
	CabCamera->SetAutoActivate(true);
}

UInstancedStaticMeshComponent* AGERailwayActor::CreateIsm(FName Name, bool bCylinder)
{
	UInstancedStaticMeshComponent* Ism = CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);
	Ism->SetupAttachment(SceneRoot);
	Ism->SetStaticMesh(bCylinder ? CylinderMesh : CubeMesh);
	Ism->SetMobility(EComponentMobility::Movable);
	Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	return Ism;
}

void AGERailwayActor::ApplyColor(UInstancedStaticMeshComponent* Ism, const FLinearColor& Color, float Roughness)
{
	UMaterialInstanceDynamic* Mid = UMaterialInstanceDynamic::Create(BaseMaterial, this);
	Mid->SetVectorParameterValue(TEXT("Color"), Color);
	Mid->SetScalarParameterValue(TEXT("Roughness"), Roughness);
	Ism->SetMaterial(0, Mid);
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
	const double Center = 0.5 * P.TrackLength;
	const double HalfStraight = 0.5 * P.PassingLoopLength;
	const double Dx = FMath::Abs(X - Center);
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
	// Zug 1 nimmt in der Ausweiche das linke Gleis, Zug 2 das rechte (Abt'sche Weiche, ohne bewegliche Teile).
	return (TrainIndex == 0 ? -1.0 : 1.0) * LoopOffset(X);
}

double AGERailwayActor::CompartmentLength() const
{
	const gex::Params& P = Sim->GetParams();
	return P.TrainLength / P.Compartments;
}

void AGERailwayActor::AddBeam(UInstancedStaticMeshComponent* Ism, double X0, double Lat0, double X1, double Lat1,
	double HeightCenter, double Width, double Thickness)
{
	const FVector P0 = TrackPoint(X0, Lat0, HeightCenter);
	const FVector P1 = TrackPoint(X1, Lat1, HeightCenter);
	const FVector Dir = P1 - P0;
	const double Length = Dir.Size() / GERailway::CmPerM;
	Ism->AddInstance(GERailway::BoxTransform((P0 + P1) * 0.5, Dir.Rotation(), FVector(Length, Width, Thickness)), true);
}

void AGERailwayActor::AddPointLight(const FVector& Location, float Lumen, float RadiusMeters, const FLinearColor& Color)
{
	UPointLightComponent* Light = NewObject<UPointLightComponent>(this);
	Light->SetupAttachment(SceneRoot);
	Light->SetMobility(EComponentMobility::Movable);
	Light->IntensityUnits = ELightUnits::Lumens;
	Light->Intensity = Lumen;
	Light->AttenuationRadius = RadiusMeters * GERailway::CmPerM;
	Light->LightColor = Color.ToFColor(true);
	Light->CastShadows = false;
	Light->RegisterComponent();
	Light->SetWorldLocation(Location);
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
	BuildDynamicInstances();
	bBuilt = true;
	UpdateDynamic();
}

void AGERailwayActor::BuildStatic()
{
	ApplyColor(TunnelIsm, FLinearColor(0.32f, 0.31f, 0.29f), 0.9f);
	ApplyColor(RailIsm, FLinearColor(0.18f, 0.17f, 0.16f), 0.3f);
	ApplyColor(SleeperIsm, FLinearColor(0.45f, 0.44f, 0.42f), 0.9f);
	ApplyColor(StationIsm, FLinearColor(0.55f, 0.55f, 0.56f), 0.8f);
	ApplyColor(PlatformIsm, FLinearColor(0.38f, 0.38f, 0.40f), 0.8f);
	ApplyColor(LampIsm, FLinearColor(1.0f, 1.0f, 0.95f), 0.2f);
	ApplyColor(PlatformDoorIsm, FLinearColor(0.35f, 0.55f, 0.75f), 0.2f);
	ApplyColor(BodyIsm, FLinearColor(0.75f, 0.05f, 0.05f), 0.35f);
	ApplyColor(WindowIsm, FLinearColor(0.02f, 0.03f, 0.05f), 0.05f);
	ApplyColor(ChassisIsm, FLinearColor(0.08f, 0.08f, 0.08f), 0.6f);
	ApplyColor(TrainDoorIsm, FLinearColor(0.85f, 0.85f, 0.88f), 0.3f);
	ApplyColor(RopeIsm, FLinearColor(0.12f, 0.12f, 0.12f), 0.4f);

	BuildTrack();
	BuildTunnel();
	BuildStation(false);
	BuildStation(true);
}

void AGERailwayActor::BuildTrack()
{
	using namespace GERailway;
	const double L = Sim->GetParams().TrackLength;
	const double Start = -StationHalfLength + 2.0;
	const double End = L + StationHalfLength - 2.0;
	const double HalfGauge = 0.5 * TrackGauge;

	for (double X0 = Start; X0 < End; X0 += SegmentLength)
	{
		const double X1 = FMath::Min(End, X0 + SegmentLength);
		const bool bLoop = LoopOffset(X0) > 0.01 || LoopOffset(X1) > 0.01;
		const int32 Branches = bLoop ? 2 : 1;
		for (int32 Branch = 0; Branch < Branches; ++Branch)
		{
			const double Lat0 = bLoop ? TrainLateral(Branch, X0) : 0.0;
			const double Lat1 = bLoop ? TrainLateral(Branch, X1) : 0.0;
			AddBeam(RailIsm, X0, Lat0 - HalfGauge, X1, Lat1 - HalfGauge, 0.175, 0.08, 0.15);
			AddBeam(RailIsm, X0, Lat0 + HalfGauge, X1, Lat1 + HalfGauge, 0.175, 0.08, 0.15);
		}
	}

	// Schwellen im Meterabstand
	for (double X = Start; X < End; X += 1.0)
	{
		const bool bLoop = LoopOffset(X) > 0.01;
		const int32 Branches = bLoop ? 2 : 1;
		for (int32 Branch = 0; Branch < Branches; ++Branch)
		{
			const double Lat = bLoop ? TrainLateral(Branch, X) : 0.0;
			const FVector Center = TrackPoint(X, Lat, 0.05);
			SleeperIsm->AddInstance(BoxTransform(Center, TrackForward().Rotation(), FVector(0.25, 1.8, 0.1)), true);
		}
	}
}

void AGERailwayActor::BuildTunnel()
{
	using namespace GERailway;
	const double L = Sim->GetParams().TrackLength;
	const double Start = StationHalfLength;
	const double End = L - StationHalfLength;
	const double WallThickness = 0.6;

	for (double X0 = Start; X0 < End; X0 += SegmentLength)
	{
		const double X1 = FMath::Min(End, X0 + SegmentLength);
		const double Half0 = TunnelHalfWidth + LoopOffset(X0);
		const double Half1 = TunnelHalfWidth + LoopOffset(X1);
		const double Overlap = 0.15;
		// Sohle, Wände, Decke
		AddBeam(TunnelIsm, X0 - Overlap, 0.0, X1 + Overlap, 0.0, -0.15, 2.0 * FMath::Max(Half0, Half1) + 2.0 * WallThickness, 0.3);
		AddBeam(TunnelIsm, X0 - Overlap, -Half0 - 0.5 * WallThickness, X1 + Overlap, -Half1 - 0.5 * WallThickness,
			0.5 * TunnelHeight, WallThickness, TunnelHeight + 0.6);
		AddBeam(TunnelIsm, X0 - Overlap, Half0 + 0.5 * WallThickness, X1 + Overlap, Half1 + 0.5 * WallThickness,
			0.5 * TunnelHeight, WallThickness, TunnelHeight + 0.6);
		AddBeam(TunnelIsm, X0 - Overlap, 0.0, X1 + Overlap, 0.0, TunnelHeight + 0.5 * WallThickness,
			2.0 * FMath::Max(Half0, Half1) + 2.0 * WallThickness, WallThickness);
	}

	// Tunnelbeleuchtung (abwechselnd links/rechts an der Wand)
	int32 Index = 0;
	for (double X = Start + 20.0; X < End; X += LightSpacing, ++Index)
	{
		const double Side = (Index % 2 == 0) ? -1.0 : 1.0;
		const double Lat = Side * (TunnelHalfWidth + LoopOffset(X) - 0.15);
		const FVector LampPos = TrackPoint(X, Lat, TunnelHeight - 0.6);
		LampIsm->AddInstance(BoxTransform(LampPos, TrackForward().Rotation(), FVector(1.2, 0.12, 0.08)), true);
		AddPointLight(LampPos - FVector(0.0, Side * 30.0, 0.0), 2500.0f, 40.0f, FLinearColor(1.0f, 0.93f, 0.8f));
	}

	// Streckenkilometer-Tafeln
	for (int32 Meter = 500; Meter < static_cast<int32>(L); Meter += 500)
	{
		const double Lat = -(TunnelHalfWidth + LoopOffset(Meter) - 0.05);
		const FVector Pos = TrackPoint(Meter, Lat, 2.4);
		AddSign(Pos, FRotator(0.0, 90.0, 0.0), FString::Printf(TEXT("%d m"), Meter), 60.0f, FColor(255, 220, 60));
	}
	const double LoopCenter = 0.5 * L;
	AddSign(TrackPoint(LoopCenter - 0.5 * Sim->GetParams().PassingLoopLength - 70.0, 0.0, TunnelHeight - 0.9),
		FRotator(0.0, 180.0, 0.0), TEXT("AUSWEICHE"), 70.0f, FColor(255, 255, 255));
	AddSign(TrackPoint(LoopCenter + 0.5 * Sim->GetParams().PassingLoopLength + 70.0, 0.0, TunnelHeight - 0.9),
		FRotator(0.0, 0.0, 0.0), TEXT("AUSWEICHE"), 70.0f, FColor(255, 255, 255));
}

void AGERailwayActor::BuildStation(bool bTop)
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double StationX = bTop ? P.TrackLength : 0.0;
	const double X0 = StationX - StationHalfLength;
	const double X1 = StationX + StationHalfLength;
	const double LeftWall = -4.0;
	const double RightWall = 9.5;
	const double HallHeight = 8.0;
	const double Width = RightWall - LeftWall;
	const double MidLat = 0.5 * (LeftWall + RightWall);

	// Halle: Sohle, Seitenwände, Decke (geneigt wie die Strecke)
	AddBeam(StationIsm, X0, MidLat, X1, MidLat, -0.15, Width + 1.0, 0.3);
	AddBeam(StationIsm, X0, LeftWall - 0.3, X1, LeftWall - 0.3, 0.5 * HallHeight, 0.6, HallHeight + 1.0);
	AddBeam(StationIsm, X0, RightWall + 0.3, X1, RightWall + 0.3, 0.5 * HallHeight, 0.6, HallHeight + 1.0);
	AddBeam(StationIsm, X0, MidLat, X1, MidLat, HallHeight + 0.3, Width + 1.2, 0.6);

	// Stirnwand am Streckenende, Portal zum Tunnel mit Öffnung
	const double EndX = bTop ? X1 : X0;
	const double PortalX = bTop ? X0 : X1;
	StationIsm->AddInstance(BoxTransform(TrackPoint(EndX, MidLat, 0.5 * HallHeight), TrackForward().Rotation(),
		FVector(0.6, Width + 1.2, HallHeight + 1.0)), true);
	const double OpenHalf = TunnelHalfWidth;
	const double LeftPart = -OpenHalf - LeftWall;
	const double RightPart = RightWall - OpenHalf;
	StationIsm->AddInstance(BoxTransform(TrackPoint(PortalX, LeftWall + 0.5 * LeftPart, 0.5 * HallHeight), TrackForward().Rotation(),
		FVector(0.6, LeftPart, HallHeight + 1.0)), true);
	StationIsm->AddInstance(BoxTransform(TrackPoint(PortalX, OpenHalf + 0.5 * RightPart, 0.5 * HallHeight), TrackForward().Rotation(),
		FVector(0.6, RightPart, HallHeight + 1.0)), true);
	StationIsm->AddInstance(BoxTransform(TrackPoint(PortalX, 0.0, 0.5 * (TunnelHeight + HallHeight)), TrackForward().Rotation(),
		FVector(0.6, 2.0 * OpenHalf, HallHeight - TunnelHeight)), true);

	// Prellbock
	const double BufferX = bTop ? StationX + P.BufferDistance + 0.5 * P.TrainLength + 0.6 : StationX - P.BufferDistance - 0.5 * P.TrainLength - 0.6;
	StationIsm->AddInstance(BoxTransform(TrackPoint(BufferX, 0.0, 0.6), TrackForward().Rotation(), FVector(0.8, 2.2, 1.0)), true);

	// Gestufter Bahnsteig rechts, je Abteil eine waagrechte Stufe; Bahnsteigtüren werden dynamisch gesetzt
	const double Cl = CompartmentLength();
	for (int32 K = -1; K <= P.Compartments; ++K)
	{
		const double Xk = StationX + (K - 0.5 * (P.Compartments - 1)) * Cl;
		const FVector Base = TrackPoint(Xk, 0.0, 0.0);
		const double FloorZ = Base.Z + FloorHeight * CmPerM;
		const double PlatformInner = 1.3;
		const double PlatformOuter = RightWall;
		const FVector Center(Base.X, GetActorLocation().Y + 0.5 * (PlatformInner + PlatformOuter) * CmPerM, FloorZ - 2.0 * CmPerM);
		PlatformIsm->AddInstance(BoxTransform(Center, FRotator::ZeroRotator, FVector(Cl + 0.02, PlatformOuter - PlatformInner, 4.0)), true);
	}

	// Beleuchtung der Halle
	for (int32 I = 0; I < 6; ++I)
	{
		const double Xl = X0 + 6.0 + I * (2.0 * StationHalfLength - 12.0) / 5.0;
		const FVector Pos = TrackPoint(Xl, 3.0, HallHeight - 0.5);
		LampIsm->AddInstance(BoxTransform(Pos, TrackForward().Rotation(), FVector(3.0, 0.3, 0.1)), true);
		AddPointLight(Pos - FVector(0.0, 0.0, 40.0), 9000.0f, 30.0f, FLinearColor(1.0f, 0.97f, 0.92f));
	}

	// Stationstafeln an der Stirnwand (lesbar für den einfahrenden Fahrstand)
	const FString Name = bTop ? TEXT("BERGSTATION  2.840 m\nPitztaler Gletscher") : TEXT("TALSTATION  1.740 m\nMittelberg");
	const double SignX = bTop ? EndX - 0.35 : EndX + 0.35;
	AddSign(TrackPoint(SignX, 0.0, HallHeight - 3.0), FRotator(0.0, bTop ? 180.0 : 0.0, 0.0), Name, 90.0f, FColor(255, 255, 255));
	// Zweite Tafel über dem Bahnsteig
	AddSign(TrackPoint(StationX, RightWall - 0.35, 4.5), FRotator(0.0, -90.0, 0.0),
		bTop ? TEXT("Gletscherexpress  -  Bergstation") : TEXT("Gletscherexpress  -  Talstation"), 70.0f, FColor(255, 230, 120));
}

void AGERailwayActor::BuildDynamicInstances()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const FTransform Hidden(FRotator::ZeroRotator, GetActorLocation(), HiddenScale);

	for (int32 I = 0; I < 2 * P.Compartments; ++I)
	{
		BodyIsm->AddInstance(Hidden, true);
		WindowIsm->AddInstance(Hidden, true);
		TrainDoorIsm->AddInstance(Hidden, true);
		PlatformDoorIsm->AddInstance(Hidden, true);
	}
	ChassisIsm->AddInstance(Hidden, true);
	ChassisIsm->AddInstance(Hidden, true);

	RopeSegments = FMath::CeilToInt((P.TrackLength + 2.0 * StationHalfLength) / SegmentLength);
	for (int32 I = 0; I < 2 * RopeSegments; ++I)
	{
		RopeIsm->AddInstance(Hidden, true);
	}

	for (int32 I = 0; I < 4; ++I)
	{
		USpotLightComponent* Spot = NewObject<USpotLightComponent>(this);
		Spot->SetupAttachment(SceneRoot);
		Spot->SetMobility(EComponentMobility::Movable);
		Spot->IntensityUnits = ELightUnits::Lumens;
		Spot->Intensity = 6000.0f;
		Spot->AttenuationRadius = 15000.0f;
		Spot->InnerConeAngle = 10.0f;
		Spot->OuterConeAngle = 28.0f;
		Spot->CastShadows = false;
		Spot->LightColor = FColor(255, 245, 225);
		Spot->RegisterComponent();
		HeadLights.Add(Spot);
	}
}

// ---------------------------------------------------------------------------
// Laufzeit
// ---------------------------------------------------------------------------

void AGERailwayActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Sim->Advance(static_cast<double>(DeltaSeconds) * FMath::Max(0.0f, TimeScale));
	if (bBuilt)
	{
		UpdateDynamic();
	}
}

void AGERailwayActor::UpdateDynamic()
{
	using namespace GERailway;
	const gex::Params& P = Sim->GetParams();
	const double Cl = CompartmentLength();
	const int32 N = P.Compartments;
	const double SinA = P.HeightDiff / P.TrackLength;
	const double SlopeDeg = FMath::RadiansToDegrees(FMath::Asin(SinA));
	const bool bUphillTrip = Sim->GetDirection() == gex::Direction::Berg;

	TArray<FTransform> Bodies;
	TArray<FTransform> Windows;
	TArray<FTransform> Doors;
	TArray<FTransform> Chassis;
	TArray<FTransform> PlatformDoors;
	Bodies.Reserve(2 * N);
	Windows.Reserve(2 * N);
	Doors.Reserve(2 * N);
	PlatformDoors.Reserve(2 * N);

	for (int32 Train = 0; Train < 2; ++Train)
	{
		const double Xc = Sim->GetTrainPosition(Train);
		const gex::TrainState& State = Sim->GetTrain(Train);
		for (int32 K = 0; K < N; ++K)
		{
			const double Xk = Xc + (K - 0.5 * (N - 1)) * Cl;
			const double Lat = TrainLateral(Train, Xk);
			const FVector Base = TrackPoint(Xk, Lat, 0.0);
			const FVector Ahead = TrackPoint(Xk + 0.5, TrainLateral(Train, Xk + 0.5), 0.0);
			const FVector Behind = TrackPoint(Xk - 0.5, TrainLateral(Train, Xk - 0.5), 0.0);
			FVector Horizontal = Ahead - Behind;
			Horizontal.Z = 0.0;
			const FRotator Yaw = Horizontal.Rotation();
			const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
			const FVector Fwd = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
			const double FloorZ = Base.Z + FloorHeight * CmPerM;
			const FVector Center(Base.X, Base.Y, FloorZ + 0.5 * CompartmentHeight * CmPerM);

			Bodies.Add(BoxTransform(Center, Yaw, FVector(Cl - 0.12, P.TrainWidth, CompartmentHeight)));
			Windows.Add(BoxTransform(Center + FVector(0.0, 0.0, 0.35 * CmPerM), Yaw, FVector(Cl - 0.5, P.TrainWidth + 0.04, 0.95)));
			const double Slide = State.DoorProgress * 0.95;
			const FVector DoorPos = Center + Right * (0.5 * P.TrainWidth + 0.03) * CmPerM + Fwd * Slide * CmPerM -
									FVector(0.0, 0.0, 0.25 * CmPerM);
			Doors.Add(BoxTransform(DoorPos, Yaw, FVector(0.9, 0.06, 1.95)));
		}
		// Fahrgestell (geneigt)
		const double LatC = TrainLateral(Train, Xc);
		const FVector ChassisCenter = TrackPoint(Xc, LatC, 0.55);
		FVector Dir = TrackPoint(Xc + 1.0, TrainLateral(Train, Xc + 1.0), 0.55) - TrackPoint(Xc - 1.0, TrainLateral(Train, Xc - 1.0), 0.55);
		Chassis.Add(BoxTransform(ChassisCenter, Dir.Rotation(), FVector(P.TrainLength, P.TrainWidth - 0.3, 0.7)));

		// Scheinwerfer an beiden Zugenden
		for (int32 End = 0; End < 2; ++End)
		{
			const double Sign = End == 0 ? 1.0 : -1.0;
			const double Xe = Xc + Sign * (0.5 * P.TrainLength + 0.1);
			USpotLightComponent* Spot = HeadLights[Train * 2 + End];
			const FRotator Look = (Sign * TrackForward()).Rotation();
			Spot->SetWorldLocationAndRotation(TrackPoint(Xe, TrainLateral(Train, Xe), 1.6), Look);
		}
	}

	// Bahnsteigtüren: Station Tal (Index 0) und Berg (Index 1)
	for (int32 Station = 0; Station < 2; ++Station)
	{
		const double StationX = Station == 0 ? 0.0 : P.TrackLength;
		const double Slide = Sim->GetStation(Station).DoorProgress * 0.95;
		for (int32 K = 0; K < N; ++K)
		{
			const double Xk = StationX + (K - 0.5 * (N - 1)) * Cl;
			const FVector Base = TrackPoint(Xk, 0.0, 0.0);
			const double FloorZ = Base.Z + FloorHeight * CmPerM;
			const FVector Pos(Base.X + Slide * CmPerM, GetActorLocation().Y + 1.4 * CmPerM, FloorZ + 1.0 * CmPerM);
			PlatformDoors.Add(BoxTransform(Pos, FRotator::ZeroRotator, FVector(1.0, 0.05, 2.0)));
		}
	}

	BodyIsm->BatchUpdateInstancesTransforms(0, Bodies, true, true, true);
	WindowIsm->BatchUpdateInstancesTransforms(0, Windows, true, true, true);
	TrainDoorIsm->BatchUpdateInstancesTransforms(0, Doors, true, true, true);
	ChassisIsm->BatchUpdateInstancesTransforms(0, Chassis, true, true, true);
	PlatformDoorIsm->BatchUpdateInstancesTransforms(0, PlatformDoors, true, true, true);

	// Seile: vom oberen Zugende bis zur Umlenkscheibe in der Bergstation
	TArray<FTransform> Rope;
	Rope.Reserve(2 * RopeSegments);
	const double RopeEnd = P.TrackLength + StationHalfLength - 3.0;
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const double RopeStart = Sim->GetTrainPosition(Train) + 0.5 * P.TrainLength;
		const double Shift = Train == 0 ? -0.06 : 0.06;
		for (int32 J = 0; J < RopeSegments; ++J)
		{
			const double SegA = -StationHalfLength + J * SegmentLength;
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
			// Zylinder: 100 cm Durchmesser, 100 cm hoch entlang Z
			Rope.Add(FTransform(Rot, 0.5 * (Pa + Pb), FVector(0.05, 0.05, D.Size() / CmPerM)));
		}
	}
	RopeIsm->BatchUpdateInstancesTransforms(0, Rope, true, true, true);

	// Fahrstandskamera
	if (CabTrain >= 0)
	{
		const bool bTrainGoesUp = (CabTrain == 0) == bUphillTrip;
		const double Sign = bTrainGoesUp ? 1.0 : -1.0;
		const double Xc = Sim->GetTrainPosition(CabTrain);
		const double Xcab = Xc + Sign * (0.5 * P.TrainLength - 0.5 * Cl);
		const FVector Base = TrackPoint(Xcab, TrainLateral(CabTrain, Xcab), 0.0);
		const double Xeye = Xcab + Sign * (0.5 * Cl - 0.4);
		FVector Eye = TrackPoint(Xeye, TrainLateral(CabTrain, Xeye), 0.0);
		Eye.Z = Base.Z + (FloorHeight + 1.7) * CmPerM; // Abteilboden ist waagrecht
		const double BaseYaw = bTrainGoesUp ? 0.0 : 180.0;
		const double BasePitch = Sign * SlopeDeg * 0.8;
		CabCamera->SetWorldLocationAndRotation(Eye, FRotator(BasePitch + CabPitch, BaseYaw + CabYaw, 0.0));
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
	const FVector Pos = TrackPoint(-28.0, 6.0, 4.0);
	const FVector Target = TrackPoint(20.0, 0.0, 1.5);
	return FTransform((Target - Pos).Rotation(), Pos);
}
