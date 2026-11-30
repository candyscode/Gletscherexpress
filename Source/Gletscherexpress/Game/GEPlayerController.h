// Bedienung: Steuerpult (Slate), zu Fuß gehen, freie Kamera, Fahrstand mit anklickbaren Bedienelementen.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "GEPlayerController.generated.h"

class AGEFlyPawn;
class AGERailwayActor;
class AGEWalker;
class SWidget;

UCLASS()
class GLETSCHEREXPRESS_API AGEPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AGEPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void PlayerTick(float DeltaTime) override;

	/** Zu Fuß -> Freie Kamera -> Fahrstand Zug 1 -> Fahrstand Zug 2 -> Zu Fuß */
	void CycleCamera();
	FText GetCameraName() const;
	FText GetHelpText() const;
	AGERailwayActor* GetRailway() const { return Railway.Get(); }

private:
	enum class EViewMode : uint8
	{
		Walk,
		Fly,
		Cab1,
		Cab2
	};

	AGERailwayActor* FindOrSpawnRailway();
	void TogglePanel();
	void ToggleFreyPanel();
	void SetViewMode(EViewMode NewMode);
	void EnterCab(int32 Train, int32 End = -1);
	void ExitCab();
	void TickWalk(float DeltaTime, float LookDx, float LookDy, bool bLook);
	void TickFly(float DeltaTime, float LookDx, float LookDy, bool bLook);
	void TickCab(float DeltaTime, float LookDx, float LookDy, bool bLook);
	/** Bildschirmfoto-Rundgang (Startoption -GETour): fährt feste Ansichten ab, speichert Saved/Screenshots/…/Tour_*.png
	 *  und beendet das Spiel. Zum Prüfen der Grafik ohne Fernsteuerung. */
	void TickTour(float DeltaTime);
	/** Messlauf (-GEBench): feste Ansichten je Qualitätsstufe in 1080p und 4K-Last, Bericht Saved/Bench/Bench.md. */
	void TickBench(float DeltaTime);
	int32 BenchStep = -1;
	float BenchTimer = 0.0f;
	TArray<float> BenchFrame;
	TArray<float> BenchGpu;
	TArray<float> BenchGame;
	TArray<float> BenchRender;
	FString BenchReport;
	int32 QualityLevel = 1;   // GEQuality::DefaultLevel (Hoch)
	/** Automatischer Prüflauf (Startoption -GECheck): Prüfungen in AGERailwayActor::RunChecks, Bericht nach
	 *  Saved/Check/Bericht.md, je Fund (die schwersten zuerst, höchstens -GECheckShots=N) ein Bild Check_NNN. */
	void TickCheck(float DeltaTime);
	void WriteCheckReport() const;

	TWeakObjectPtr<AGERailwayActor> Railway;
	TWeakObjectPtr<AGEWalker> Walker;
	TWeakObjectPtr<AGEFlyPawn> FlyPawn;
	EViewMode ViewMode = EViewMode::Walk;
	float FlySpeed = 1500.0f; // cm/s
	bool bPanelVisible = true;
	bool bFreyVisible = false;
	bool bPlacedWalker = false;
	bool bTour = false;
	int32 TourIndex = -1;
	float TourTimer = 0.0f;
	bool bTourShotTaken = false;
	int32 CheckPhase = -1;
	int32 CheckIndex = 0;
	float CheckTimer = 0.0f;
	bool bCheckShotTaken = false;
	// Mitfahren: Zugkörper, auf dem die Figur steht, und dessen Lage im letzten Bild
	TWeakObjectPtr<UPrimitiveComponent> RideBase;
	FTransform RideBaseLast;
	FString FloorName;
	TSharedPtr<SWidget> RootWidget;
	TSharedPtr<SWidget> PanelWidget;
	TSharedPtr<SWidget> FreyOverlay;
	/** Hauptmenü (Esc), beim Start sichtbar (nicht bei Rundgang, Prüflauf, Messlauf). */
	TSharedPtr<SWidget> MenuWidget;
	bool bMenuVisible = false;
	float MasterVolume = 1.0f;
	void SetMenuVisible(bool bVisible);
	void HandleMenuAction(uint8 Action);
	void WalkTo(int32 Station);
	void StartScenario(int32 Id);
	/** Lernmodus (Taste H): Erklärung des Bedienelements unter der Maus (GEHelpTexts.h). */
	bool bLearnMode = true;
	FText HoverHelp;
	void UpdateHoverHelp();
	FText GetScenarioText() const;
};
