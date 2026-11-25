// Bedienung: Steuerpult (Slate), freie Kamera und Fahrstandsansicht.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"

#include "GEPlayerController.generated.h"

class AGERailwayActor;
class SWidget;

UCLASS()
class GLETSCHEREXPRESS_API AGEPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AGEPlayerController();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void PlayerTick(float DeltaTime) override;

	/** Frei -> Fahrstand Zug 1 -> Fahrstand Zug 2 -> Frei */
	void CycleCamera();
	FText GetCameraName() const;
	AGERailwayActor* GetRailway() const { return Railway.Get(); }

private:
	AGERailwayActor* FindOrSpawnRailway();
	void TogglePanel();
	void ToggleFreyPanel();

	TWeakObjectPtr<AGERailwayActor> Railway;
	int32 CameraMode = 0;
	float FlySpeed = 1500.0f; // cm/s
	bool bPanelVisible = true;
	bool bAppliedDefaultView = false;
	TSharedPtr<SWidget> RootWidget;
	TSharedPtr<SWidget> PanelWidget;
	TSharedPtr<SWidget> FreyOverlay;
	bool bFreyVisible = false;
};
