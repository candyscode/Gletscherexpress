// Strecke, Stationen, Züge, Kommandostände und Ton. Hält den Steuerungskern (SimCore) und stellt ihn dar.
// Die Geometrie stammt aus Blender (Scripts/blender, importiert nach /Game/Art/Meshes); Module sind bereits
// geneigt modelliert und werden nur verschoben und um die Hochachse gedreht.
#pragma once

#include "CoreMinimal.h"
#include "Game/GECabControls.h"
#include "GameFramework/Actor.h"
#include "SimCore/FunicularSim.h"

#include "GERailwayActor.generated.h"

class FWidgetRenderer;

/** Fund des automatischen Prüflaufs (-GECheck). */
struct FGECheckFinding
{
	FString Kind;                 // Kategorie, z. B. "Schwebt", "Lichtraum"
	FString Text;                 // Beschreibung
	FVector Location = FVector::ZeroVector;
	float Severity = 0.0f;        // größer = schlimmer (Sortierung, Auswahl der Bilder)
};

/** Fahrende Gondeln/Sessel/Bügel eines Lifts (GESkiArea.cpp). */
struct FGESkiRun
{
	int32 Lift = 0;                       // Index in GESkiLiftData::Lifts
	TArray<double> Arc;                   // Bogenlänge je Schleifenpunkt [cm]
	double Length = 0.0;                  // geschlossene Schleife [cm]
	double UpLength = 0.0;                // Ende der Bergfahrt [cm]
	int32 Count = 1;                      // Fahrbetriebsmittel
	class UInstancedStaticMeshComponent* Body = nullptr;   // Kabine/Sessel/Federkasten (in SkiIsm gehalten)
	class UInstancedStaticMeshComponent* Line = nullptr;   // Zugleine (Schlepplift)
	class UInstancedStaticMeshComponent* End = nullptr;    // T-Bügel/Teller
};

class SGEFreyPanel;
class SGEInfoDisplay;
class UAudioComponent;
class UCameraComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPointLightComponent;
class UPostProcessComponent;
class USpotLightComponent;
class USceneCaptureComponent2D;
class UAnimSequence;
class SGELeitstandDisplay;
class USoundAttenuation;
class USoundBase;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;
struct FHitResult;

/** Eine Fahrgastfigur (Komponente gehört dem Actor; Zustand nur hier). */
enum class EGEFigureState : uint8
{
	InTrain,  // steht im Abteil (am Wagenkasten befestigt)
	Alight,   // steigt aus und verlässt den Bahnsteig
	Board,    // geht vom Wartebereich ins Abteil
	Waiting,  // wartet hinter den Bahnsteigsperren
	Arrive,   // kommt über den Bahnsteig zum Wartebereich
	Free      // unbenutzt (verborgen)
};

struct FGEFigure
{
	UStaticMeshComponent* Mesh = nullptr;
	EGEFigureState State = EGEFigureState::Free;
	int32 Train = -1;
	int32 Station = -1;
	int32 Slot = -1;
	TArray<FVector> Path;   // Weltpunkte (Füße)
	int32 Seg = 0;
	float Delay = 0.0f;
	float Phase = 0.0f;
	float Yaw = 0.0f;
};

/** Fahrgastfluss (City-Sample-Figuren, GEFlow.cpp): fahren mit, steigen aus, gehen zum Ausgang, warten, steigen ein. */
enum class EGEFlowState : uint8
{
	Riding,   // im Abteil (am Wagenkasten befestigt)
	Waiting,  // steht am Warteplatz einer Station
	Walking,  // unterwegs auf einem Weg (Ziel: Goal)
	Pooled,   // verborgen, wird als neuer Fahrgast wieder eingesetzt
	Leaving   // am Ende des Ausgangswegs angekommen: steht, bis die Kamera nicht mehr hinsieht, dann verborgen
};

enum class EGEFlowGoal : uint8
{
	None,
	Leave,    // aussteigen und die Station verlassen
	Board,    // einsteigen in Zug Train
	Wait      // zum Warteplatz
};

struct FGEFlowPerson
{
	USceneComponent* Root = nullptr;      // Führungsskelett (gehalten über CrowdComps)
	UAnimSequence* Idle = nullptr;        // gehalten über FlowAnims
	UAnimSequence* Walk = nullptr;
	EGEFlowState State = EGEFlowState::Pooled;
	EGEFlowGoal Goal = EGEFlowGoal::None;
	int32 Train = -1;
	int32 Station = -1;
	int32 Spot = -1;
	bool bNew = false;                    // beim aktuellen Halt eingestiegen: steigt hier nicht wieder aus
	FVector SlotLocal = FVector::ZeroVector;   // Platz im Abteil (Zugkoordinaten, cm)
	TArray<FVector> Path;                 // Weltpunkte (Füße)
	double Along = 0.0;                   // zurückgelegter Weg [cm]
	double DoorAlong = 0.0;               // Weg bis zur Zugtür [cm]
	float Speed = 125.0f;                 // cm/s
	float Yaw = 0.0f;                     // Blickrichtung (Grad)
	float Lane = 0.0f;                    // eigene Spur neben der Gehlinie [m]
	float Wait = 0.0f;                    // wartet hinter dem Vordermann [s]
	FVector Pos = FVector::ZeroVector;    // aktuelle Position (Füße)
	FVector Heading = FVector::ForwardVector;
};

UCLASS()
class GLETSCHEREXPRESS_API AGERailwayActor : public AActor
{
	GENERATED_BODY()

public:
	AGERailwayActor();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	gex::FunicularSim& GetSim() { return *Sim; }
	const gex::FunicularSim& GetSim() const { return *Sim; }

	/** Zeitraffer der Simulation (1 = Echtzeit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation")
	float TimeScale = 1.0f;

	// --- Kameras / Bedienung ---
	/** Fahrstandsansicht: 0 = Zug 1, 1 = Zug 2, -1 = aus. End: 0 = bergseitiger, 1 = talseitiger Kommandostand,
	 *  -1 = automatisch (Stand in Fahrtrichtung vorn). */
	void SetCabTrain(int32 TrainIndex, int32 End = -1);
	/** Taste E zu Fuß. Ergebnis: 0 = nichts, 1 = im Kommandostand -> Platz nehmen, 3 = vor offener Fahrertür -> einsteigen.
	 *  Die Fahrertür selbst wird nur über die Türklinke bedient (HandleCabDoorClick). */
	int32 InteractCab(const FVector& Position, int32& OutTrain, int32& OutEnd);
	/** Standplatz neben dem Fahrersitz vor der Türmitte; bFaceFront: Blick zum Pult, sonst zur Fahrertür. */
	FTransform GetCabStandPoint(int32 TrainIndex, int32 End, bool bFaceFront = false) const;
	int32 GetActiveCabEnd() const;
	int32 GetCabTrain() const { return CabTrain; }
	void AddCabLook(float DeltaYaw, float DeltaPitch);
	/** Vorbeugen zum Pult (0 = Sitz, 1 = über dem Pult). */
	void AddCabLean(float Delta) { CabLeanTarget = FMath::Clamp(CabLeanTarget + Delta, 0.0f, 1.0f); }
	void ToggleCabLean() { CabLeanTarget = CabLeanTarget > 0.5f ? 0.0f : 1.0f; }
	/** Augenhöhe im Sitzen verstellen [cm]. */
	void AddCabEyeHeight(float DeltaCm) { CabEyeOffset = FMath::Clamp(CabEyeOffset + DeltaCm, -20.0f, 30.0f); }
	FTransform GetDefaultViewpoint() const;
	/** Startpunkt zu Fuß: 0 = Bahnsteig Tal, 1 = Bahnsteig Berg, 2 = Ausgangsstollen Berg, 3 = Parkplatz Tal. */
	FTransform GetWalkStart(int32 Station = 0) const;
	/** Klick auf ein Bedienelement oder den FREY-Bildschirm im Fahrstand; true, wenn verarbeitet. */
	bool HandleControlHit(const FHitResult& Hit);
	/** Klick auf die Klinke einer Fahrertür (innen oder außen): öffnet bzw. schließt sie. true, wenn getroffen. */
	bool HandleCabDoorClick(const FHitResult& Hit);
	/** Bildschirmfoto-Rundgang (-GETour): Ansicht Nr. Index; Action 0 = freie Kamera, 1 = vorher Klinke der Fahrertür
	 *  (Zug 1, bergseitig) anklicken, 2 = Fahrstand Zug 1. false, wenn es keine weitere Ansicht gibt. */
	bool GetTourShot(int32 Index, FString& OutName, FTransform& OutView, int32& OutAction) const;
	/** Weltposition der Außenklinke einer Fahrertür. */
	FVector GetCabDoorHandle(int32 TrainIndex, int32 End) const;
	/** Langsamfahrschalter eine Stufe schneller (Delta > 0) oder langsamer (Tastatur W/S). */
	void AdjustLever(float Delta);
	/** Diagnose: Monitorbilder (Kamera, FREY) als PNG nach Saved/ schreiben. */
	void DebugExportMonitors();
	/** Diagnose: Tonausgabe des Spiels aufnehmen (Start/Stopp) -> Saved/Audio/aufnahme_N.wav. */
	void ToggleAudioRecording();
	bool IsRecordingAudio() const { return bRecordingAudio; }
	UPrimitiveComponent* GetTrainBody(int32 TrainIndex) const;
	/** Prüflauf (-GECheck, GECheck.cpp): alle Teile für Abfragen kollidierbar machen (einige Takte vor RunChecks). */
	void PrepareChecks();
	/** Prüflauf: schwebende Teile, Türflügel/Fahrgäste in Geometrie, Lichtraum der Züge über die ganze Strecke,
	 *  Ersatzmaterialien. Ergebnis nach Schwere sortiert. */
	void RunChecks(TArray<FGECheckFinding>& Out);
	/** Prüflauf: freie Kameraposition, die auf einen Fund blickt. */
	FTransform FindingView(const FVector& Location) const;

	// --- Streckengeometrie ---
	FVector TrackPoint(double X, double Lateral, double Height) const;
	double LoopOffset(double X) const;
	double TrainLateral(int32 TrainIndex, double X) const;
	double TrainYaw(int32 TrainIndex, double X) const;

private:
	UInstancedStaticMeshComponent* CreateIsm(FName Name, const TCHAR* MeshPath, bool bShadows = true, bool bCollision = true);
	UStaticMeshComponent* CreateMeshComponent(FName Name, const TCHAR* MeshPath, bool bCollision = true);
	UStaticMeshComponent* AddMeshComponent(USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Material,
		const FVector& Location, const FRotator& Rotation, const FVector& Scale, bool bCollision);
	UPointLightComponent* AddPointLight(USceneComponent* Parent, const FVector& Location, float Lumen, float RadiusMeters,
		const FLinearColor& Color, bool bShadows = false, float SourceRadius = 5.0f);
	void MakeHighBayLight(UPointLightComponent* Light, UInstancedStaticMeshComponent* Ism = nullptr);
	void AddSign(const FVector& Location, const FRotator& Rotation, const FString& Text, float SizeCm, const FColor& Color);
	void AddModule(UInstancedStaticMeshComponent* Ism, double X, double Lateral, double YawDeg, const FVector& Scale = FVector::OneVector,
		double ExtraZ = 0.0);

	void BuildStatic();
	void BuildTrackAndTunnel();
	void BuildStations();
	void BuildTrains();
	void BuildCabs();
	void BuildAtmosphere();
public:
	/** Lumen-Qualität im Post-Process der Anlage je Grafikstufe (0 Ultra, 1 Hoch, 2 Mittel; GEQuality.h). */
	void ApplyQualityPostProcess(int32 Level);
	/** Weltlage eines Bedienelements am Pult (Rundgang: Maus darüber legen für den Lernmodus). */
	bool GetControlLocation(int32 Console, FName Id, FVector& Out) const;
	/** Wetter draußen (Bergstation, Parkplatz): 0 sonnig, 1 bewölkt, 2 Schneefall mit Nebel. */
	void SetWeather(int32 Mode);
	int32 GetWeather() const { return Weather; }
private:
	void BuildSound();
	void UpdateDynamic(float DeltaSeconds);
	void UpdateMonitors(float DeltaSeconds);
	void UpdateSound();
	void UpdateLights();
	/** Tunnel- und Stationsbeleuchtung nach den Anlagenschaltern im Leitstand. */
	void UpdatePlantLights();
	/** Leitstand Talstation: Pult, Monitorwand mit Videoüberwachung, Licht (Raum aus build_world.py build_leitstand). */
	void BuildLeitstand(const FGECabAssets& Assets, UMaterialInterface* FreyMat, UMaterialInterface* CamMat);
	/** Blender-Koordinaten der Maschinenhalle (x, y, z ab Haltepunkt Tal) -> relativ zum Actor. */
	FVector HallRel(double Xb, double Yb, double Zb) const;
	/** Kamerabild: 0 Front (Zug), 1 Bahnsteig Tal, 2 Bergkaverne, 3 Fahrgastraum (Zug), 4 Ausweiche, 5 Maschinenraum Berg. */
	bool CameraView(int32 Source, int32 Train, FVector& OutLoc, FRotator& OutRot) const;
	/** Index des Pults (CabControls/Consoles), an dem das Bauteil hängt; -1 wenn keins. */
	int32 ControlsIndexOf(const USceneComponent* Comp) const;
	/** Betrachter (Kamera des Spielers) im Leitstand. */
	bool IsViewerInLeitstand() const;
	USceneCaptureComponent2D* MakeCapture(UTextureRenderTarget2D*& OutTarget, int32 Width, int32 Height);
	void UpdateCabDoors();
	// Tunnelausstattung und Fahrgäste
	void BuildTunnelDetails();
	void UpdatePassengers(float DeltaSeconds);
	FGEFigure& AllocFigure();
	void ReleaseFigure(FGEFigure& Fig);
	FVector StationPoint(int32 Station, double U, double Lat, double ZLocal, bool bTraceFloor) const;
	FVector TrainSlotLocal(int32 Slot) const;
	int32 VisibleFigures(int32 Passengers) const;
	void PlayAt(USoundBase* Sound, USceneComponent* AttachTo, const FVector& Location, float Volume = 1.0f);
	/** Pult, an dem die Gegensprechstelle gerade hörbar ist (aktiver Fahrstand, sonst Zug 1 vorn). */
	USceneComponent* IntercomConsole() const;

	FTransform TrainTransform(int32 TrainIndex) const;
	int32 CabIndex(int32 Train, bool bUphillEnd) const { return Train * 2 + (bUphillEnd ? 0 : 1); }
	int32 ActiveCabIndex() const;
	double CabFloor(bool bUphillEnd) const;
	FVector TrackUp() const;
	FVector TrackForward() const;
	bool IsLoopZone(double X) const;

	TUniquePtr<gex::FunicularSim> Sim;
	int32 CabTrain = -1;
	int32 CabEndOverride = -1;
	float CabYaw = 0.0f;
	float CabPitch = 0.0f;
	float CabLean = 0.0f;
	float CabLeanTarget = 0.0f;
	float CabEyeOffset = 0.0f;
	int32 LightStateKey = -1;
	int32 PlantLightKey = -1;
	int32 LeitstandNext = 0;
	float LeitstandTimer = 0.0f;
	TArray<FIntPoint> LeitstandSources;   // je Monitor (Kamera, Zug)
	TArray<FGEFigure> Figures;
	int32 SeenExchange[2] = {0, 0};
	float ArriveTimer[2] = {0.0f, 0.0f};
	FTransform StationFrame[2];
	bool bStationFrame[2] = {false, false};
	bool bPeopleInit = false;
	int32 RopeSegments = 0;
	int32 CameraSource = 0;
	float LampTestTimer = 0.0f;
	float MonitorTimer = 0.0f;
	float CaptureTimer = 0.0f;
	double RealTime = 0.0;
	bool bBuilt = false;
	bool bRecordingAudio = false;
	bool bDepartureSignalled = false;
	int32 RecordingCount = 0;
	TArray<FGECabControls> CabControls;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> CabControlMids;
	TSharedPtr<SGEFreyPanel> FreyScreenWidget;
	/** Fahrgastanzeigen je Zug (Slate -> Render-Target -> Bildebenen vor den Abteilbildschirmen). */
	TArray<TSharedPtr<SGEInfoDisplay>> InfoWidgets;
	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> InfoTargets;
	float InfoTimer = 0.0f;
	FWidgetRenderer* ScreenRenderer = nullptr;
	gex::DoorState LastStationDoor[2] = {gex::DoorState::Zu, gex::DoorState::Zu};

	UPROPERTY()
	TObjectPtr<USceneComponent> SceneRoot;

	// Grundformen und Materialien
	UPROPERTY()
	TObjectPtr<UStaticMesh> PlaneMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> SphereMesh;
	UPROPERTY()
	TObjectPtr<UStaticMesh> ConsoleMesh;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> RopeMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> ScreenMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> BezelMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> EmissiveMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> MetalMaterial;
	UPROPERTY()
	TObjectPtr<UMaterialInterface> YellowMaterial;

	// Strecke und Stationen
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TunnelBoredIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TunnelCorrIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TunnelLoopIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> LoopPortalIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TrackIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> StairIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> GatePedestalIsm;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> GateLedIsm;
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> GateLedMid;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> GateBoomIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> GatePicketIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FenceIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> GateLowerIsm;   // untere Stange der Sperren-Lamellen
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TrainDoorLeaves;   // (Zug*2 + Seite)*Abteile + Abteil, Seite 0 = rechts
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> RopeIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> EscapeSignIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> HmPlateIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> MarkerIsm;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> StationLightIsm;   // Lichtbänder Bahnsteighallen (Tal, Berg)
	UPROPERTY()
	TArray<TObjectPtr<UStaticMesh>> PersonMeshes;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TalHall;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MachineHall;      // zwischen Talstation und Tunnelportal (build_machine_hall)
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Platforms; // Bahnsteigtreppe mit Tür-Podesten je Station
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> ServiceGate;       // Tor im Zaun Bahnsteig -> Maschinenhalle (Klick)
	bool bServiceGateOpen = false;
	float ServiceGateOpen = 0.0f;
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> CabGateIsm;   // Zaunfelder vor den Fahrertüren je Station
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BergCavern;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BergExit;   // Ausgangsstollen mit Glastüren
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TrackEndTal;      // Prellbock, Seilgrube mit Spannscheibe
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TrackEndBerg;     // Prellbock, Umlenkscheibe
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> MachineRoomBerg;  // Maschinenraum mit Treibscheibe, Getrieben, Motoren

	// Züge und Kommandostände
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TrainBodies;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TrainGlass;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Consoles;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CabDoorLeaves;   // Fahrertür Bahnsteigseite je Kommandostand (CabIndex)
	UPROPERTY()
	TObjectPtr<UCameraComponent> CabCamera;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> InteriorLights;   // je Zug 4 Deckenleuchten
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> CabLights;        // je Kommandostand (Index = CabIndex)
	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> Headlights;        // je Kommandostand (Index = CabIndex)
	/** Leuchtflächen der Zugspitzen (Materialslots MI_HeadlampUp/Down), Index wie Headlights. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> HeadlampMids;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> FreyTarget;
	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> CameraTarget;
	UPROPERTY()
	TObjectPtr<USceneCaptureComponent2D> TrackCamera;
	/** Leitstand: Videoüberwachung, je Monitor eine Kamera mit eigenem Render-Target. */
	UPROPERTY()
	TArray<TObjectPtr<USceneCaptureComponent2D>> LeitstandCaptures;
	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> LeitstandTargets;
	/** Leitstand: Streckenbild (Wand) und Störprotokoll (Seitentisch), Slate -> Render-Target. */
	TArray<TSharedPtr<SGELeitstandDisplay>> LeitstandDisplays;
	UPROPERTY()
	TArray<TObjectPtr<UTextureRenderTarget2D>> LeitstandDisplayTargets;
	float LeitstandDisplayTimer = 0.0f;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> TunnelLights;
	UPROPERTY()
	TArray<TObjectPtr<UPointLightComponent>> StationLights;
	/** Leuchtflächen: Tunnelleuchten (Röhrenmodule) und Hallenstrahler der Bahnsteighallen. */
	UPROPERTY()
	TArray<TObjectPtr<UMaterialInstanceDynamic>> TunnelLampMids;
	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> StationLampMid;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> HallLightIsm;   // Hallenstrahler der Maschinenhalle (immer an)

	// Atmosphäre
	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;
	// Außen an der Bergstation: Gelände (Laserscan Tirol), Sonne, Himmel, Wolken, Schiebetür des Ausgangs
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TerrainNear;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TerrainFar;
	UPROPERTY()
	TObjectPtr<class UDirectionalLightComponent> Sun;
	UPROPERTY()
	TObjectPtr<class USkyAtmosphereComponent> SkyAtmosphere;
	UPROPERTY()
	TObjectPtr<class USkyLightComponent> SkyLight;
	UPROPERTY()
	TObjectPtr<class UVolumetricCloudComponent> Clouds;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ExitDoorLeaves;
	FVector ExitDoorCenter = FVector::ZeroVector;
	FVector ExitDoorClosed[2];
	float ExitDoorOpen = 0.0f;
	bool bExitDoorWanted = false;
	float OutsideBlend = -1.0f;
	// Talstation: Eingangsgebäude (innen/außen getrennt wegen Sonnen-Lichtkanal), Schiebetüren, Zutrittsschranken
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TalEntrance;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TalOutside;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TalShell;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TerrainTal;
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TerrainExit;   // feines Gelände am Ausgang der Bergstation (0,5 m)
	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> SkiLifts;      // Lifte des Skigebiets (Stützen, Seile, Stationen)
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> SkiIsm;
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> ForestSkinned;   // Megaplant-Fichten (Instanzen je Variante)
	TArray<FGESkiRun> SkiRuns;
	double SkiTime = 0.0;
	bool bSkiVisible = true;
	void BuildSkiArea();
	void BuildForest();
	// Fab-Ausstattung (GEProps.cpp)
	void BuildProps();
	void BuildPropSpots();
	void BuildTunnelCables();
	void BuildRocks();
	double RockFaceYaw = -90.0;    // Felsabbrüche: Stirnseite (Modell -Y) hangabwärts
	static constexpr int32 RockIceFirst = 11;    // ab diesem Modellindex (GERockData) Eisklippen
	static constexpr int32 RockSnowFirst = 15;   // ab diesem Modellindex (GERockData) Schneehaufen
	double IceFaceYaw = -90.0;     // Eisklippen: Stirnseite (Modell -Y) hangabwärts
	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> PropIsm;   // Kabelträger/Kabel im Tunnel (Fab)
	double CableHeight = 2.5;      // Kabeltrasse Gleisseite: Höhe über Schiene [m]
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> PropSkinned;   // Fichten an Aufstellpunkten (Parkplatz, Pflanzkübel)
	float BusPaint = 0.87f;        // Zeile im Lack-Farbverlauf der City-Sample-Fahrzeuge
	double SnowmobileYaw = -90.0;  // Motorschlitten: Modell blickt entlang seiner Y-Achse
	double BenchYaw = 0.0;         // Parkbank (Fab): Drehung, damit die Sitzfläche nach Blender +Y blickt
	double FuseBoxYaw = 180.0;      // Schaltkasten (Metro Maintenance): Tür nach Blender +Y
	UStaticMeshComponent* PlaceProp(const FString& Path, const FVector& World, double Yaw, double Scale, bool bCollision);
	void PlaceDecal(const FString& Name, const FVector& World, const FRotator& Rot, const FVector& SizeCm);
	UPROPERTY()
	TArray<TObjectPtr<class UDecalComponent>> PropDecals;
	double PropYawWall = 180.0;  // Drehung der Automaten zur rechten Hallenwand (Vorderseite der NY-Subway-Modelle)
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> ClockHands;   // je Bahnhofsuhr Stunde, Minute, Sekunde (GEClocks.cpp)
	TArray<FVector> ClockCenter;
	TArray<FVector> ClockNormal;
	void BuildStationClocks();
	void UpdateStationClocks();
	void UpdateSkiArea(float DeltaSeconds);
	struct FSlideDoor
	{
		TArray<TObjectPtr<UStaticMeshComponent>> Leaves;
		TArray<FVector> Closed;
		TArray<FVector> Slide;          // Verschiebung bei ganz offen [cm, Welt]
		FVector Center = FVector::ZeroVector;
		bool bByTrain = false;          // Bahnsteigtür: öffnet kurz vor Ankunft, sonst bei Annäherung
		bool bWanted = false;
		float Open = 0.0f;
	};
	TArray<FSlideDoor> TalDoors;
	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> GateFlaps;   // je Spur 2 Flügel
	TArray<FVector> GateLaneCenters;
	TArray<float> GateOpen;
	TArray<bool> GateWanted;
	double LastTalTrainPos = 1e9;
	void BuildTalEntrance();
	/** Fahrgäste (City Sample Crowds): Warteraum/Schlange Tal, Abteile beider Züge, Terrasse Berg. */
	void BuildCrowd();
	UPROPERTY()
	TArray<TObjectPtr<USceneComponent>> CrowdComps;
	// Fahrgastfluss (GEFlow.cpp)
	TArray<FGEFlowPerson> Flow;
	UPROPERTY()
	TArray<TObjectPtr<UAnimSequence>> FlowAnims;
	TArray<FVector> FlowSpots[2];          // Warteplätze je Station (Weltpunkte)
	TArray<FVector> FlowWalkers;           // aktuelle Positionen aller Gehenden (für Schiebetüren)
	/** Wurzeln aller Figuren mit Detailstufe (aktiv = Animation/Tick an), siehe UpdateCrowdLod. */
	TArray<USceneComponent*> CrowdRoots;
	TArray<bool> CrowdActive;
	float CrowdLodTimer = 0.0f;
	void UpdateCrowdLod(float DeltaSeconds);
	int32 Weather = 0;
	bool bWeatherDirty = true;
	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> SnowIsm;   // Schneeflocken um die Kamera (nur draußen bei Schneefall)
	TArray<FVector> SnowFlakes;                          // relativ zur Kamera, cm
	void UpdateSnow(float DeltaSeconds, const FVector& Cam);
	int32 FlowStop[2] = {-1, -1};          // Station, an der der Zug gerade hält (-1 = fährt)
	int32 FlowAlightBase[2] = {0, 0};      // Aussteigende beim Halt (Steuerungskern)
	int32 FlowRiderBase[2] = {0, 0};       // Figuren im Zug beim Halt
	int32 FlowWaitBase[2] = {0, 0};        // Wartende Figuren bei Einstiegsbeginn je Station
	int32 FlowSeenExchange[2] = {0, 0};
	float FlowReleaseTimer[2] = {0.0f, 0.0f};
	float FlowSpawnTimer[2] = {0.0f, 0.0f};
	int32 AddFlowPerson(USceneComponent* Root, UAnimSequence* Idle, UAnimSequence* Walk);
	void UpdateFlow(float DeltaSeconds);
	/** Fußbodenpunkt nahe (X, Y, ZGuess) in Stationskoordinaten [m] (Station 0: Haltepunkt Tal, 1: Haltepunkt Berg). */
	FVector FlowPoint(int32 Station, double X, double Y, double ZGuess) const;
	FVector FlowPointU(int32 Station, double U, double Y) const;
	void FlowTrainPath(int32 Train, int32 Station, const FVector& SlotLocal, bool bExitSide, bool bOut, double Lane,
		TArray<FVector>& Out, double& OutDoorAlong) const;
	void FlowLeaveRoute(int32 Station, double DoorU, double Lane, TArray<FVector>& Out) const;
	void FlowEntryRoute(int32 Station, const FVector& From, double DoorU, double Lane, TArray<FVector>& Out) const;
	void FlowArriveRoute(int32 Station, const FVector& Spot, double Lane, TArray<FVector>& Out) const;
	/** Höchster echter Boden (Bahnsteig, Querung, Gebäude) unter/über einem Punkt (±1,5/2,5 m); false wenn keiner. */
	bool FlowFloorAt(const FVector& Guess, double& OutZ) const;
	/** Abschnitte zwischen den Indizes From..To (Bahnsteig, Gebäude) alle 0,7 m auf den echten Boden legen. */
	void FlowRefine(TArray<FVector>& Path, int32 From, int32 To) const;
	FVector FlowNewSlot(int32 Train) const;
	void FlowStartWalk(FGEFlowPerson& Person, EGEFlowGoal Goal);
	void FlowStand(FGEFlowPerson& Person);
	void UpdateTalEntrance(float DeltaSeconds, const FVector& Cam);
	void UpdateOutside(float DeltaSeconds);
	UPROPERTY()
	TObjectPtr<UPostProcessComponent> PostProcess;

	// Ton
	UPROPERTY()
	TObjectPtr<USoundAttenuation> NearAttenuation;
	UPROPERTY()
	TObjectPtr<USoundAttenuation> FarAttenuation;
	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> RollingAudio;
	int32 RollerIdx[2] = {INT32_MIN, INT32_MIN};   // zuletzt überfahrene Seilrollenstation je Zug (10-m-Takt)
	bool bInLoopSound[2] = {false, false};         // Zug zwischen den Weichen der Ausweiche
	int32 PassSide = 0;                            // Vorzeichen Zug 1 - Zug 2 (Begegnung)
	UPROPERTY()
	TObjectPtr<UAudioComponent> DriveAudio;
	UPROPERTY()
	TArray<TObjectPtr<UAudioComponent>> AmbientAudio;
	UPROPERTY()
	TObjectPtr<UAudioComponent> IntercomRingAudio;
	UPROPERTY()
	TObjectPtr<UAudioComponent> IntercomAlarmAudio;
	UPROPERTY()
	TMap<FName, TObjectPtr<USoundBase>> Sounds;
};
