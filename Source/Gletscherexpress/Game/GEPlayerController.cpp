#include "Game/GEPlayerController.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/GEControlPanel.h"
#include "Game/GEFreyPanel.h"
#include "Game/GERailwayActor.h"
#include "InputCoreTypes.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

AGEPlayerController::AGEPlayerController()
{
	bShowMouseCursor = true;
	bEnableClickEvents = false;
	PrimaryActorTick.bCanEverTick = true;
}

AGERailwayActor* AGEPlayerController::FindOrSpawnRailway()
{
	if (Railway.IsValid())
	{
		return Railway.Get();
	}
	UWorld* World = GetWorld();
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<AGERailwayActor> It(World); It; ++It)
	{
		Railway = *It;
		return Railway.Get();
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Railway = World->SpawnActor<AGERailwayActor>(FVector::ZeroVector, FRotator::ZeroRotator, Params);
	return Railway.Get();
}

void AGEPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (AGERailwayActor* Rail = FindOrSpawnRailway())
	{
		const FTransform View = Rail->GetDefaultViewpoint();
		InPawn->SetActorLocation(View.GetLocation());
		SetControlRotation(View.Rotator());
	}
}

void AGEPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	FindOrSpawnRailway();

	FInputModeGameAndUI Mode;
	Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
	// Nicht ausblenden: sonst schnappt sich der Viewport jeden zweiten Klick auf das Pult
	Mode.SetHideCursorDuringCapture(false);
	SetInputMode(Mode);

	if (GEngine && GEngine->GameViewport)
	{
		const FSlateFontInfo HelpFont = FCoreStyle::GetDefaultFontStyle("Regular", 10);
		TWeakObjectPtr<AGEPlayerController> WeakThis(this);

		PanelWidget = SNew(SGEControlPanel).Railway(Railway).Controller(WeakThis);
		FreyOverlay = SNew(SBox)
			.Visibility(EVisibility::Collapsed)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.02f, 1.0f))
				.Padding(10.0f)
				[
					SNew(SGEFreyPanel).Railway(Railway).Interactive(true)
				]
			];

		RootWidget =
			SNew(SOverlay)
			+ SOverlay::Slot()
			.HAlign(HAlign_Right)
			.VAlign(VAlign_Fill)
			[
				PanelWidget.ToSharedRef()
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			.Padding(FMargin(16.0f, 64.0f, 576.0f, 16.0f))
			[
				FreyOverlay.ToSharedRef()
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			.Padding(12.0f)
			[
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.55f))
				.Padding(8.0f)
				[
					SNew(STextBlock)
					.Font(HelpFont)
					.ColorAndOpacity(FLinearColor(0.9f, 0.9f, 0.9f))
					.Text_Lambda([WeakThis]()
					{
						FText Cam = WeakThis.IsValid() ? WeakThis->GetCameraName() : FText::GetEmpty();
						return FText::Format(NSLOCTEXT("GE", "Help",
							"Ansicht: {0}   [C] wechseln   [Tab] Pult ein/aus   [F] FREY-Panel\n"
							"Rechte Maustaste oder Pfeiltasten: umsehen   WASD/QE: fliegen   Umschalt: schnell   Mausrad: Tempo"), Cam);
					})
				]
			];
		GEngine->GameViewport->AddViewportWidgetContent(RootWidget.ToSharedRef(), 10);
	}
}

void AGEPlayerController::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (RootWidget.IsValid() && GEngine && GEngine->GameViewport)
	{
		GEngine->GameViewport->RemoveViewportWidgetContent(RootWidget.ToSharedRef());
	}
	RootWidget.Reset();
	PanelWidget.Reset();
	FreyOverlay.Reset();
	Super::EndPlay(EndPlayReason);
}

void AGEPlayerController::TogglePanel()
{
	bPanelVisible = !bPanelVisible;
	if (PanelWidget.IsValid())
	{
		PanelWidget->SetVisibility(bPanelVisible ? EVisibility::Visible : EVisibility::Collapsed);
	}
}

void AGEPlayerController::ToggleFreyPanel()
{
	bFreyVisible = !bFreyVisible;
	if (FreyOverlay.IsValid())
	{
		FreyOverlay->SetVisibility(bFreyVisible ? EVisibility::Visible : EVisibility::Collapsed);
	}
}

void AGEPlayerController::CycleCamera()
{
	AGERailwayActor* Rail = Railway.Get();
	CameraMode = (CameraMode + 1) % 3;
	if (CameraMode == 0 || !Rail)
	{
		CameraMode = 0;
		if (Rail)
		{
			Rail->SetCabTrain(-1);
		}
		SetViewTargetWithBlend(GetPawn(), 0.0f);
		return;
	}
	Rail->SetCabTrain(CameraMode - 1);
	SetViewTargetWithBlend(Rail, 0.0f);
}

FText AGEPlayerController::GetCameraName() const
{
	switch (CameraMode)
	{
	case 1:
		return NSLOCTEXT("GE", "CamCab1", "Fahrstand Zug 1");
	case 2:
		return NSLOCTEXT("GE", "CamCab2", "Fahrstand Zug 2");
	default:
		return NSLOCTEXT("GE", "CamFree", "Freie Kamera");
	}
}

void AGEPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	// Startansicht erst nach dem Spawn setzen (GameMode überschreibt die Drehung beim Neustart des Spielers)
	if (!bAppliedDefaultView && GetPawn() && Railway.IsValid())
	{
		bAppliedDefaultView = true;
		const FTransform View = Railway->GetDefaultViewpoint();
		GetPawn()->SetActorLocation(View.GetLocation());
		SetControlRotation(View.Rotator());
	}

	if (WasInputKeyJustPressed(EKeys::C))
	{
		CycleCamera();
	}
	if (WasInputKeyJustPressed(EKeys::Tab))
	{
		TogglePanel();
	}
	if (WasInputKeyJustPressed(EKeys::F))
	{
		ToggleFreyPanel();
	}
	if (WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		FlySpeed = FMath::Min(FlySpeed * 1.25f, 20000.0f);
	}
	if (WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		FlySpeed = FMath::Max(FlySpeed / 1.25f, 100.0f);
	}

	float MouseDx = 0.0f;
	float MouseDy = 0.0f;
	GetInputMouseDelta(MouseDx, MouseDy);
	bool bLook = IsInputKeyDown(EKeys::RightMouseButton);
	const float Sensitivity = 1.0f;
	// Pfeiltasten: umsehen ohne Maus
	const float KeyTurn = 70.0f * DeltaTime;
	if (IsInputKeyDown(EKeys::Left)) { MouseDx -= KeyTurn; bLook = true; }
	if (IsInputKeyDown(EKeys::Right)) { MouseDx += KeyTurn; bLook = true; }
	if (IsInputKeyDown(EKeys::Up)) { MouseDy += KeyTurn; bLook = true; }
	if (IsInputKeyDown(EKeys::Down)) { MouseDy -= KeyTurn; bLook = true; }

	if (CameraMode != 0)
	{
		if (bLook && Railway.IsValid())
		{
			Railway->AddCabLook(MouseDx * Sensitivity, MouseDy * Sensitivity);
		}
		return;
	}

	if (bLook)
	{
		FRotator Rot = GetControlRotation();
		Rot.Yaw += MouseDx * Sensitivity;
		Rot.Pitch = FMath::ClampAngle(Rot.Pitch + MouseDy * Sensitivity, -89.0f, 89.0f);
		SetControlRotation(Rot);
	}

	APawn* MyPawn = GetPawn();
	if (!MyPawn)
	{
		return;
	}
	const FRotator Rot = GetControlRotation();
	const FVector Forward = Rot.Vector();
	const FVector Right = FRotationMatrix(Rot).GetUnitAxis(EAxis::Y);
	FVector Move = FVector::ZeroVector;
	if (IsInputKeyDown(EKeys::W)) { Move += Forward; }
	if (IsInputKeyDown(EKeys::S)) { Move -= Forward; }
	if (IsInputKeyDown(EKeys::D)) { Move += Right; }
	if (IsInputKeyDown(EKeys::A)) { Move -= Right; }
	if (IsInputKeyDown(EKeys::E)) { Move += FVector::UpVector; }
	if (IsInputKeyDown(EKeys::Q)) { Move -= FVector::UpVector; }
	if (!Move.IsNearlyZero())
	{
		const bool bFast = IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift);
		MyPawn->AddActorWorldOffset(Move.GetSafeNormal() * FlySpeed * (bFast ? 6.0f : 1.0f) * DeltaTime);
	}
}
