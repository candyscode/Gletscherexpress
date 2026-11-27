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
	// Mitfahren: Zugkörper, auf dem die Figur steht, und dessen Lage im letzten Bild
	TWeakObjectPtr<UPrimitiveComponent> RideBase;
	FTransform RideBaseLast;
	FString FloorName;
	TSharedPtr<SWidget> RootWidget;
	TSharedPtr<SWidget> PanelWidget;
	TSharedPtr<SWidget> FreyOverlay;
};
