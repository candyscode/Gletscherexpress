#include "Game/GEPlayerController.h"

#include "Camera/CameraComponent.h"
#include "CollisionQueryParams.h"
#include "DrawDebugHelpers.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/HitResult.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/GEControlPanel.h"
#include "Game/GEFlyPawn.h"
#include "Game/GEFreyPanel.h"
#include "Game/GEMainMenu.h"
#include "Game/GEHelpTexts.h"
#include "AudioDevice.h"
#include "Game/GERailwayActor.h"
#include "Game/GEQuality.h"
#include "Game/GEWalker.h"
#include "DynamicRHI.h"
#include "RenderTimer.h"
#include "RHI.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputCoreTypes.h"
#include "HAL/PlatformFileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/Parse.h"
#include "UnrealClient.h"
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

void AGEPlayerController::BeginPlay()
{
	Super::BeginPlay();
	if (!IsLocalController())
	{
		return;
	}
	FindOrSpawnRailway();
	QualityLevel = GEQuality::DefaultLevel;
	FParse::Value(FCommandLine::Get(), TEXT("GEQuality="), QualityLevel);
	{
		GEQuality::Apply(QualityLevel);
		if (Railway.IsValid())
		{
			Railway->ApplyQualityPostProcess(QualityLevel);
		}
	}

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
					.Text_Lambda([WeakThis]() { return WeakThis.IsValid() ? WeakThis->GetHelpText() : FText::GetEmpty(); })
				]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Left)
			.VAlign(VAlign_Top)
			.Padding(FMargin(12.0f, 70.0f, 0.0f, 0.0f))
			[
				// Übung: Aufgaben, Zeiten, Bewertung
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.03f, 0.04f, 0.06f, 0.78f))
				.Padding(10.0f)
				.Visibility_Lambda([WeakThis]()
				{
					return WeakThis.IsValid() && !WeakThis->GetScenarioText().IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
				})
				[
					SNew(STextBlock)
					.Font(FCoreStyle::GetDefaultFontStyle("Regular", 11))
					.ColorAndOpacity(FLinearColor(1.0f, 0.86f, 0.55f))
					.Text_Lambda([WeakThis]() { return WeakThis.IsValid() ? WeakThis->GetScenarioText() : FText::GetEmpty(); })
				]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Bottom)
			.Padding(FMargin(0.0f, 0.0f, 560.0f, 40.0f))
			[
				// Lernmodus: Erklärung des Bedienelements unter der Maus
				SNew(SBorder)
				.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
				.BorderBackgroundColor(FLinearColor(0.03f, 0.04f, 0.06f, 0.85f))
				.Padding(FMargin(14.0f, 10.0f))
				.Visibility_Lambda([WeakThis]()
				{
					return WeakThis.IsValid() && !WeakThis->HoverHelp.IsEmpty() ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
				})
				[
					SNew(SBox).MaxDesiredWidth(640.0f)
					[
						SNew(STextBlock)
						.AutoWrapText(true)
						.Font(FCoreStyle::GetDefaultFontStyle("Regular", 12))
						.ColorAndOpacity(FLinearColor(0.92f, 0.95f, 1.0f))
						.Text_Lambda([WeakThis]() { return WeakThis.IsValid() ? WeakThis->HoverHelp : FText::GetEmpty(); })
					]
				]
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Fill)
			.VAlign(VAlign_Fill)
			[
				SAssignNew(MenuWidget, SGEMainMenu)
				.OnAction([WeakThis](EGEMenuAction A) { if (WeakThis.IsValid()) { WeakThis->HandleMenuAction(static_cast<uint8>(A)); } })
				.GetQuality([WeakThis]() { return WeakThis.IsValid() ? WeakThis->QualityLevel : 1; })
				.GetMode([WeakThis]()
				{
					return WeakThis.IsValid() && WeakThis->Railway.IsValid() ? static_cast<int32>(WeakThis->Railway->GetSim().GetMode()) : 1;
				})
				.GetVolume([WeakThis]() { return WeakThis.IsValid() ? WeakThis->MasterVolume : 1.0f; })
				.GetWeather([WeakThis]() { return WeakThis.IsValid() && WeakThis->Railway.IsValid() ? WeakThis->Railway->GetWeather() : 0; })
				.SetVolume([WeakThis](float V)
				{
					if (WeakThis.IsValid())
					{
						WeakThis->MasterVolume = V;
						if (FAudioDeviceHandle Dev = WeakThis->GetWorld()->GetAudioDevice())
						{
							Dev->SetTransientPrimaryVolume(V);
						}
					}
				})
			]
			+ SOverlay::Slot()
			.HAlign(HAlign_Center)
			.VAlign(VAlign_Center)
			.Padding(FMargin(0.0f, 0.0f, 560.0f, 0.0f))
			[
				// Fadenkreuz zu Fuß
				SNew(STextBlock)
				.Text(FText::FromString(TEXT("+")))
				.Font(FCoreStyle::GetDefaultFontStyle("Regular", 14))
				.ColorAndOpacity(FLinearColor(1.0f, 1.0f, 1.0f, 0.6f))
				.Visibility_Lambda([WeakThis]()
				{
					return WeakThis.IsValid() && WeakThis->ViewMode == EViewMode::Walk ? EVisibility::HitTestInvisible : EVisibility::Collapsed;
				})
			];
		GEngine->GameViewport->AddViewportWidgetContent(RootWidget.ToSharedRef(), 10);
		// Hauptmenü beim Start zeigen, außer bei den automatischen Läufen
		const TCHAR* Cmd = FCommandLine::Get();
		SetMenuVisible(!FParse::Param(Cmd, TEXT("GETour")) && !FParse::Param(Cmd, TEXT("GECheck")) && !FParse::Param(Cmd, TEXT("GEBench")) &&
			!FParse::Param(Cmd, TEXT("GENoMenu")));
	}
}

void AGEPlayerController::SetMenuVisible(bool bVisible)
{
	bMenuVisible = bVisible;
	if (MenuWidget.IsValid())
	{
		MenuWidget->SetVisibility(bVisible ? EVisibility::Visible : EVisibility::Collapsed);
	}
	// Steuerpult und FREY-Großansicht zeichnen sich über alles: solange das Menü offen ist, ausblenden
	if (PanelWidget.IsValid())
	{
		PanelWidget->SetVisibility(!bVisible && bPanelVisible ? EVisibility::Visible : EVisibility::Collapsed);
	}
	if (FreyOverlay.IsValid())
	{
		FreyOverlay->SetVisibility(!bVisible && bFreyVisible ? EVisibility::Visible : EVisibility::Collapsed);
	}
}

void AGEPlayerController::WalkTo(int32 Station)
{
	if (ViewMode != EViewMode::Walk)
	{
		SetViewMode(EViewMode::Walk);
	}
	if (Railway.IsValid() && Walker.IsValid())
	{
		const FTransform Start = Railway->GetWalkStart(Station);
		Walker->TeleportTo(Start.GetLocation(), Start.Rotator(), false, true);
		SetControlRotation(Start.Rotator());
	}
}

void AGEPlayerController::UpdateHoverHelp()
{
	HoverHelp = FText::GetEmpty();
	if (!bLearnMode || bMenuVisible || !Railway.IsValid())
	{
		return;
	}
	FVector Origin;
	FVector Dir;
	if (!DeprojectMousePositionToWorld(Origin, Dir))
	{
		return;
	}
	FCollisionQueryParams Params(TEXT("GEHover"), true);
	if (APawn* MyPawn = GetPawn())
	{
		Params.AddIgnoredActor(MyPawn);
	}
	if (Walker.IsValid())
	{
		Params.AddIgnoredActor(Walker.Get());
	}
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin + Dir * 300.0f, ECC_Visibility, Params))
	{
		return;
	}
	if (const GEHelp::FEntry* E = GEHelp::Find(FGECabControls::IdFromComponent(Hit.GetComponent())))
	{
		HoverHelp = FText::FromString(FString::Printf(TEXT("%s\n%s"), E->Title, E->Text));
	}
}

void AGEPlayerController::StartScenario(int32 Id)
{
	if (!Railway.IsValid())
	{
		return;
	}
	gex::FunicularSim& Sim = Railway->GetSim();
	if (Sim.StartScenario(static_cast<gex::ScenarioId>(Id)))
	{
		SetMenuVisible(false);
		// in den führenden Fahrstand von Zug 1 (Zug 1 fährt in Fahrtrichtung, Ende 0 = bergseitig)
		EnterCab(0, Sim.GetDirection() == gex::Direction::Berg ? 0 : 1);
	}
}

FText AGEPlayerController::GetScenarioText() const
{
	if (!Railway.IsValid())
	{
		return FText::GetEmpty();
	}
	const gex::ScenarioStatus& Sc = Railway->GetSim().GetScenario();
	if (!Sc.Running && !Sc.Finished)
	{
		return FText::GetEmpty();
	}
	FString Out = FString::Printf(TEXT("ÜBUNG: %s%s\n"), UTF8_TO_TCHAR(gex::ToText(Sc.Id)), Sc.Finished ? TEXT("  –  beendet") : TEXT(""));
	bool bNextMarked = false;
	for (int32 I = 0; I < static_cast<int32>(Sc.Tasks.size()); ++I)
	{
		const bool bDone = Sc.Done[I];
		const bool bNext = !bDone && !bNextMarked && Sc.Running;
		bNextMarked = bNextMarked || bNext;
		Out += FString::Printf(TEXT("%s %s\n"), bDone ? TEXT("[x]") : (bNext ? TEXT("[>]") : TEXT("[ ]")), UTF8_TO_TCHAR(Sc.Tasks[I].c_str()));
	}
	for (const std::string& N : Sc.Notes)
	{
		Out += FString::Printf(TEXT("  · %s\n"), UTF8_TO_TCHAR(N.c_str()));
	}
	if (Sc.Running)
	{
		Out += FString::Printf(TEXT("Punkte bisher: %d"), Sc.Score);
	}
	return FText::FromString(Out.TrimEnd());
}

void AGEPlayerController::HandleMenuAction(uint8 Action)
{
	const EGEMenuAction A = static_cast<EGEMenuAction>(Action);
	auto SetQuality = [this](int32 Level)
	{
		QualityLevel = Level;
		GEQuality::Apply(Level);
		if (Railway.IsValid())
		{
			Railway->ApplyQualityPostProcess(Level);
		}
	};
	auto SetMode = [this](gex::Mode M)
	{
		if (Railway.IsValid())
		{
			Railway->GetSim().SetMode(M);
		}
	};
	switch (A)
	{
	case EGEMenuAction::Resume: SetMenuVisible(false); break;
	case EGEMenuAction::StartCab: SetMenuVisible(false); EnterCab(0, 0); break;
	case EGEMenuAction::WalkTal: SetMenuVisible(false); WalkTo(0); break;
	case EGEMenuAction::WalkBerg: SetMenuVisible(false); WalkTo(1); break;
	case EGEMenuAction::WalkLeitstand: SetMenuVisible(false); WalkTo(5); break;
	case EGEMenuAction::FreeCamera: SetMenuVisible(false); SetViewMode(EViewMode::Fly); break;
	case EGEMenuAction::ModeAutomatik: SetMode(gex::Mode::Automatik); break;
	case EGEMenuAction::ModeHalbautomatik: SetMode(gex::Mode::Halbautomatik); break;
	case EGEMenuAction::ModeHand: SetMode(gex::Mode::Hand); break;
	case EGEMenuAction::Quality0: SetQuality(0); break;
	case EGEMenuAction::Quality1: SetQuality(1); break;
	case EGEMenuAction::Quality2: SetQuality(2); break;
	case EGEMenuAction::ScenNormal: StartScenario(static_cast<int32>(gex::ScenarioId::Normalbetrieb)); break;
	case EGEMenuAction::ScenTunnel: StartScenario(static_cast<int32>(gex::ScenarioId::StoerungTunnel)); break;
	case EGEMenuAction::ScenNotruf: StartScenario(static_cast<int32>(gex::ScenarioId::Fahrgastnotruf)); break;
	case EGEMenuAction::ScenSeil: StartScenario(static_cast<int32>(gex::ScenarioId::Seilstoerung)); break;
	case EGEMenuAction::ScenStop:
		if (Railway.IsValid())
		{
			Railway->GetSim().StopScenario();
		}
		break;
	case EGEMenuAction::Weather0:
	case EGEMenuAction::Weather1:
	case EGEMenuAction::Weather2:
		if (Railway.IsValid())
		{
			Railway->SetWeather(static_cast<int32>(A) - static_cast<int32>(EGEMenuAction::Weather0));
		}
		break;
	case EGEMenuAction::Quit: ConsoleCommand(TEXT("quit")); break;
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

void AGEPlayerController::SetViewMode(EViewMode NewMode)
{
	AGERailwayActor* Rail = Railway.Get();
	AGEWalker* W = Walker.Get();
	ViewMode = NewMode;
	switch (NewMode)
	{
	case EViewMode::Walk:
		if (Rail)
		{
			Rail->SetCabTrain(-1);
		}
		if (W && GetPawn() != W)
		{
			Possess(W);
		}
		SetViewTargetWithBlend(W ? static_cast<AActor*>(W) : GetPawn(), 0.0f);
		break;
	case EViewMode::Fly:
	{
		if (Rail)
		{
			Rail->SetCabTrain(-1);
		}
		const FVector Eye = W ? W->Camera->GetComponentLocation() : GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
		const FRotator Rot = GetControlRotation();
		if (!FlyPawn.IsValid())
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			FlyPawn = GetWorld()->SpawnActor<AGEFlyPawn>(Eye, Rot, Params);
		}
		if (FlyPawn.IsValid())
		{
			FlyPawn->SetActorLocation(Eye);
			Possess(FlyPawn.Get());
			SetControlRotation(Rot);
			SetViewTargetWithBlend(FlyPawn.Get(), 0.0f);
		}
		break;
	}
	case EViewMode::Cab1:
	case EViewMode::Cab2:
		if (Rail)
		{
			Rail->SetCabTrain(NewMode == EViewMode::Cab1 ? 0 : 1);
			SetViewTargetWithBlend(Rail, 0.0f);
		}
		break;
	}
}

void AGEPlayerController::CycleCamera()
{
	switch (ViewMode)
	{
	case EViewMode::Walk: SetViewMode(EViewMode::Fly); break;
	case EViewMode::Fly: SetViewMode(EViewMode::Cab1); break;
	case EViewMode::Cab1: SetViewMode(EViewMode::Cab2); break;
	default: SetViewMode(EViewMode::Walk); break;
	}
}

void AGEPlayerController::EnterCab(int32 Train, int32 End)
{
	SetViewMode(Train == 0 ? EViewMode::Cab1 : EViewMode::Cab2);
	if (Railway.IsValid() && End >= 0)
	{
		Railway->SetCabTrain(Train, End);   // in genau diesem Kommandostand sitzen
	}
}

void AGEPlayerController::ExitCab()
{
	AGERailwayActor* Rail = Railway.Get();
	AGEWalker* W = Walker.Get();
	if (Rail && W)
	{
		// Aufstehen: neben dem Fahrersitz im selben Kommandostand, Blick zur Fahrertür
		const int32 Train = ViewMode == EViewMode::Cab1 ? 0 : 1;
		const int32 End = FMath::Max(0, Rail->GetActiveCabEnd());
		const FTransform Stand = Rail->GetCabStandPoint(Train, End);
		if (!W->TeleportTo(Stand.GetLocation(), Stand.Rotator()))
		{
			W->TeleportTo(Stand.GetLocation(), Stand.Rotator(), false, true);
		}
		SetControlRotation(Stand.Rotator());
	}
	SetViewMode(EViewMode::Walk);
}

FText AGEPlayerController::GetCameraName() const
{
	switch (ViewMode)
	{
	case EViewMode::Fly: return NSLOCTEXT("GE", "CamFree", "Freie Kamera");
	case EViewMode::Cab1: return NSLOCTEXT("GE", "CamCab1", "Fahrstand Zug 1");
	case EViewMode::Cab2: return NSLOCTEXT("GE", "CamCab2", "Fahrstand Zug 2");
	default: return NSLOCTEXT("GE", "CamWalk", "Zu Fuß");
	}
}

FText AGEPlayerController::GetHelpText() const
{
	const FText Cam = GetCameraName();
	switch (ViewMode)
	{
	case EViewMode::Walk:
		return FText::Format(NSLOCTEXT("GE", "HelpWalk",
			"Ansicht: {0}   [C] wechseln   [Tab] Pult   [F] FREY-Panel   Untergrund: {1}\n"
			"WASD gehen   Umschalt rennen   Leertaste springen   Maus rechts/Pfeile umsehen   Klick auf Türklinke: Fahrertür auf/zu   [E] einsteigen bzw. im Fahrstand Platz nehmen   [1]-[4] Bahnsteig Tal/Bahnsteig Berg/Ausgang Berg/Parkplatz Tal"),
			Cam, FText::FromString(FloorName));
	case EViewMode::Fly:
		return FText::Format(NSLOCTEXT("GE", "HelpFly",
			"Ansicht: {0}   [C] wechseln   [Tab] Pult   [F] FREY-Panel\n"
			"WASD/QE fliegen   Umschalt schnell   Mausrad Tempo   Maus rechts/Pfeile umsehen"), Cam);
	default:
		return FText::Format(NSLOCTEXT("GE", "HelpCab",
			"Ansicht: {0}   [C] wechseln   [E] aufstehen   [Tab] Pult   [F] FREY-Panel\n"
			"Linksklick: Taster, Schalter und Touchpanel bedienen   W/S Langsamfahrschalter N-L1-L2   Mausrad/V vorbeugen   Bild auf/ab Sitzhöhe   Maus rechts/Pfeile umsehen"), Cam);
	}
}

void AGEPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);

	// Spielfigur nach dem Spawn auf den Bahnsteig stellen und nach dem Zug ticken lassen (fährt auf dem Wagenboden mit)
	if (!bPlacedWalker && Railway.IsValid())
	{
		if (AGEWalker* W = Cast<AGEWalker>(GetPawn()))
		{
			bPlacedWalker = true;
			Walker = W;
			const FTransform Start = Railway->GetWalkStart();
			W->TeleportTo(Start.GetLocation(), Start.Rotator());
			SetControlRotation(Start.Rotator());
			W->AddTickPrerequisiteActor(Railway.Get());
			W->GetCharacterMovement()->PrimaryComponentTick.AddPrerequisite(Railway.Get(), Railway->PrimaryActorTick);
		}
	}

	if (CheckPhase >= 0 || (CheckPhase < 0 && FParse::Param(FCommandLine::Get(), TEXT("GECheck"))))
	{
		CheckPhase = FMath::Max(CheckPhase, 0);
		TickCheck(DeltaTime);
	}
	if (bTour || (TourIndex < 0 && FParse::Param(FCommandLine::Get(), TEXT("GETour"))))
	{
		bTour = true;
		TickTour(DeltaTime);
	}
	if (BenchStep >= 0 || FParse::Param(FCommandLine::Get(), TEXT("GEBench")))
	{
		TickBench(DeltaTime);
	}
	if (WasInputKeyJustPressed(EKeys::Escape))
	{
		SetMenuVisible(!bMenuVisible);
	}
	if (WasInputKeyJustPressed(EKeys::H))
	{
		bLearnMode = !bLearnMode;
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, 2.5f, FColor::White, bLearnMode ? TEXT("Lernmodus an (H)") : TEXT("Lernmodus aus (H)"));
		}
	}
	UpdateHoverHelp();
	// F7: Grafikstufe Ultra -> Hoch -> Mittel
	if (WasInputKeyJustPressed(EKeys::F7))
	{
		QualityLevel = (QualityLevel + 1) % GEQuality::NumLevels;
		GEQuality::Apply(QualityLevel);
		if (Railway.IsValid())
		{
			Railway->ApplyQualityPostProcess(QualityLevel);
		}
		if (GEngine)
		{
			GEngine->AddOnScreenDebugMessage(INDEX_NONE, 3.0f, FColor::White,
				FString::Printf(TEXT("Grafik: %s (%.0f %% Auflösung)"), GEQuality::Name(QualityLevel), GEQuality::ScreenPercentage(QualityLevel)));
		}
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
	if (WasInputKeyJustPressed(EKeys::F9) && Railway.IsValid())
	{
		Railway->DebugExportMonitors();
	}
	if (WasInputKeyJustPressed(EKeys::F10) && Railway.IsValid())
	{
		Railway->ToggleAudioRecording();
	}

	float MouseDx = 0.0f;
	float MouseDy = 0.0f;
	GetInputMouseDelta(MouseDx, MouseDy);
	bool bLook = IsInputKeyDown(EKeys::RightMouseButton);
	const float KeyTurn = 70.0f * DeltaTime;
	if (IsInputKeyDown(EKeys::Left)) { MouseDx -= KeyTurn; bLook = true; }
	if (IsInputKeyDown(EKeys::Right)) { MouseDx += KeyTurn; bLook = true; }
	if (IsInputKeyDown(EKeys::Up)) { MouseDy += KeyTurn; bLook = true; }
	if (IsInputKeyDown(EKeys::Down)) { MouseDy -= KeyTurn; bLook = true; }

	switch (ViewMode)
	{
	case EViewMode::Walk: TickWalk(DeltaTime, MouseDx, MouseDy, bLook); break;
	case EViewMode::Fly: TickFly(DeltaTime, MouseDx, MouseDy, bLook); break;
	default: TickCab(DeltaTime, MouseDx, MouseDy, bLook); break;
	}
}

void AGEPlayerController::TickWalk(float DeltaTime, float LookDx, float LookDy, bool bLook)
{
	// Schnellreise: 1 = Bahnsteig Tal, 2 = Bahnsteig Berg, 3 = Ausgangsstollen der Bergstation
	static const FKey Keys[] = {EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six};   // 5 = Maschinenraum Berg, 6 = Leitstand
	for (int32 Station = 0; Station < 6; ++Station)
	{
		const FKey Key = Keys[Station];
		if (WasInputKeyJustPressed(Key) && Railway.IsValid() && Walker.IsValid())
		{
			const FTransform Start = Railway->GetWalkStart(Station);
			Walker->TeleportTo(Start.GetLocation(), Start.Rotator(), false, true);
			SetControlRotation(Start.Rotator());
		}
	}
	if (bLook)
	{
		FRotator Rot = GetControlRotation();
		Rot.Yaw += LookDx;
		Rot.Pitch = FMath::ClampAngle(Rot.Pitch + LookDy, -85.0f, 85.0f);
		SetControlRotation(Rot);
	}
	AGEWalker* W = Walker.Get();
	if (!W)
	{
		return;
	}
	// Mitfahren auf dem Wagenboden: Figur folgt der Bewegung des Zugkörpers, auf dem sie steht
	UCharacterMovementComponent* Move = W->GetCharacterMovement();
	UPrimitiveComponent* Floor = Move->CurrentFloor.bBlockingHit ? Move->CurrentFloor.HitResult.GetComponent() : nullptr;
	UPrimitiveComponent* TrainBody = nullptr;
	if (Floor && Railway.IsValid())
	{
		for (int32 T = 0; T < 2; ++T)
		{
			UPrimitiveComponent* Body = Railway->GetTrainBody(T);
			if (Body && (Floor == Body || Floor->IsAttachedTo(Body)))
			{
				TrainBody = Body;
			}
		}
	}
	FloorName = Floor ? Floor->GetName() : FString(TEXT("-"));
	{
		static double LastLog = 0.0;
		const double Now = GetWorld()->GetTimeSeconds();
		if (Now - LastLog > 0.5)
		{
			LastLog = Now;
			const UPrimitiveComponent* BaseComp = W->GetMovementBase();
			UE_LOG(LogTemp, Log, TEXT("GEWalk: Boden=%s Basis=%s Pos=%s Mode=%d"), *FloorName,
				BaseComp ? *BaseComp->GetName() : TEXT("-"), *W->GetActorLocation().ToString(),
				static_cast<int32>(Move->MovementMode));
		}
	}
	if (TrainBody)
	{
		const FTransform Now = TrainBody->GetComponentTransform();
		if (RideBase.Get() == TrainBody && W->GetMovementBase() != TrainBody)
		{
			const FVector Local = RideBaseLast.InverseTransformPosition(W->GetActorLocation());
			const FVector NewPos = Now.TransformPosition(Local);
			W->SetActorLocation(NewPos, false, nullptr, ETeleportType::TeleportPhysics);
		}
		RideBase = TrainBody;
		RideBaseLast = Now;
	}
	else
	{
		RideBase.Reset();
	}
	const FRotator Yaw(0.0f, GetControlRotation().Yaw, 0.0f);
	const FVector Forward = Yaw.Vector();
	const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	if (IsInputKeyDown(EKeys::W)) { W->AddMovementInput(Forward, 1.0f); }
	if (IsInputKeyDown(EKeys::S)) { W->AddMovementInput(Forward, -1.0f); }
	if (IsInputKeyDown(EKeys::D)) { W->AddMovementInput(Right, 1.0f); }
	if (IsInputKeyDown(EKeys::A)) { W->AddMovementInput(Right, -1.0f); }
	W->SetRunning(IsInputKeyDown(EKeys::LeftShift) || IsInputKeyDown(EKeys::RightShift));
	if (WasInputKeyJustPressed(EKeys::SpaceBar))
	{
		W->Jump();
	}
	// Klick auf die Klinke der Fahrertür (Mauszeiger, von außen und innen)
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton) && Railway.IsValid())
	{
		FVector Origin;
		FVector Dir;
		if (DeprojectMousePositionToWorld(Origin, Dir))
		{
			FCollisionQueryParams Params(TEXT("GEDoorClick"), true);
			Params.AddIgnoredActor(W);
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin + Dir * 250.0f, ECC_Visibility, Params))
			{
				// Bedienelemente (Leitstandpult zu Fuß bedienbar), sonst Klinke der Fahrertür
				if (!Railway->HandleControlHit(Hit))
				{
					Railway->HandleCabDoorClick(Hit);
				}
			}
		}
	}
	int32 Train = -1;
	int32 CabEnd = -1;
	if (WasInputKeyJustPressed(EKeys::E) && Railway.IsValid())
	{
		const int32 Action = Railway->InteractCab(W->GetActorLocation(), Train, CabEnd);
		if (Action == 1)
		{
			EnterCab(Train, CabEnd);
		}
		else if (Action == 3)
		{
			// durch die offene Fahrertür in den Kommandostand steigen
			const FTransform In = Railway->GetCabStandPoint(Train, CabEnd, true);
			W->TeleportTo(In.GetLocation(), In.Rotator(), false, true);
			SetControlRotation(In.Rotator());
		}
	}
	(void)DeltaTime;
}

void AGEPlayerController::TickTour(float DeltaTime)
{
	AGERailwayActor* Rail = Railway.Get();
	if (!Rail || !bPlacedWalker)
	{
		return;
	}
	TourTimer += DeltaTime;
	if (TourIndex < 0)
	{
		if (TourTimer < 6.0f)               // Level, Lumen und Streaming erst einschwingen lassen
		{
			return;
		}
		TourIndex = 0;
		FParse::Value(FCommandLine::Get(), TEXT("GETourFrom="), TourIndex);   // Rundgang ab Ansicht N
		TourTimer = 0.0f;
		bTourShotTaken = false;
		if (FParse::Param(FCommandLine::Get(), TEXT("GETourAudio")))
		{
			Rail->ToggleAudioRecording();     // Ton des Rundgangs aufnehmen (Saved/Audio/aufnahme_N.wav)
		}
	}
	FString Name;
	FTransform View;
	int32 Action = 0;
	int32 TourTo = 1000;
	FParse::Value(FCommandLine::Get(), TEXT("GETourTo="), TourTo);
	if (TourIndex > TourTo || !Rail->GetTourShot(TourIndex, Name, View, Action))
	{
		if (TourTimer > 2.0f)
		{
			UE_LOG(LogTemp, Log, TEXT("GETour: fertig"));
			static bool bAudioStopped = false;
			if (FParse::Param(FCommandLine::Get(), TEXT("GETourAudio")) && !bAudioStopped)
			{
				bAudioStopped = true;
				Rail->ToggleAudioRecording();
				return;                       // Aufnahme schreiben lassen, dann beenden
			}
			if (TourTimer < 4.0f)
			{
				return;
			}
			ConsoleCommand(TEXT("quit"));
		}
		return;
	}
	if (TourTimer <= DeltaTime + 1e-3f)
	{
		// Ansicht einstellen
		if (Action == 2)
		{
			EnterCab(0, 0);
		}
		else
		{
			if (ViewMode != EViewMode::Fly)
			{
				SetViewMode(EViewMode::Fly);
			}
			if (APawn* P = GetPawn())
			{
				P->SetActorLocation(View.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
			}
			SetControlRotation(View.Rotator());
		}
		SetMenuVisible(Action == 6);   // 6: Hauptmenü zeigen (Bild mit Oberfläche)
		if (Action == 8 || Action == 9)
		{
			EnterCab(0, 0);
		}
		if (Action == 9)
		{
			// echte Fahrt im Zeitraffer x2,5 (Einzelgeräusche bleiben an), Bild bei der Begegnung in der Ausweiche
			Rail->GetSim().PressStart();
			Rail->TimeScale = 2.5f;
		}
		if (Action == 7)
		{
			StartScenario(static_cast<int32>(gex::ScenarioId::Normalbetrieb));
		}
		if (Action == 3)
		{
			Rail->GetSim().StartExchange();   // Fahrgastwechsel für die folgenden Ansichten
		}
		if (Action == 1)
		{
			FCollisionQueryParams Params(TEXT("GETourClick"), true);
			if (GetPawn())
			{
				Params.AddIgnoredActor(GetPawn());
			}
			if (Walker.IsValid())
			{
				Params.AddIgnoredActor(Walker.Get());
			}
			const FVector Target = Rail->GetCabDoorHandle(0, 0);
			const FVector From = View.GetLocation();
			FHitResult Hit;
			const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, From, From + (Target - From) * 1.3, ECC_Visibility, Params);
			const bool bDone = bHit && Rail->HandleCabDoorClick(Hit);
			UE_LOG(LogTemp, Log, TEXT("GETour: Klinke angeklickt: Treffer %s, bedient %d"),
				bHit && Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("-"), bDone ? 1 : 0);
		}
	}
	if (Action == 8 && TourTimer > 1.0f)
	{
		// Maus auf den QUITT-Taster des besetzten Pults legen (Lernmodus zeigt die Erklärung)
		FVector P;
		FVector2D Screen;
		if (Rail->GetControlLocation(0, FName(TEXT("QUITT")), P) && ProjectWorldLocationToScreen(P, Screen))
		{
			SetMouseLocation(FMath::RoundToInt(Screen.X), FMath::RoundToInt(Screen.Y));
		}
	}
	// Fahrt (Aktion 9): warten, bis Zug 1 die Mitte der Ausweiche erreicht
	const bool bRideWait = Action == 9 && Rail->GetSim().GetTrainPosition(0) < 0.5 * Rail->GetSim().GetParams().TrackLength - 6.0
		&& TourTimer < 240.0f;
	if (!bTourShotTaken && TourTimer > 3.5f && !bRideWait)
	{
		const FString File = FString::Printf(TEXT("Tour_%02d_%s"), TourIndex, *Name);
		int32 ShotAction = 0;
		FString ShotName;
		FTransform ShotView;
		Rail->GetTourShot(TourIndex, ShotName, ShotView, ShotAction);
		FScreenshotRequest::RequestScreenshot(File, ShotAction >= 6, false);
		UE_LOG(LogTemp, Log, TEXT("GETour: Bild %s"), *File);
		bTourShotTaken = true;
	}
	if (TourTimer > 4.2f && bTourShotTaken)
	{
		++TourIndex;
		TourTimer = 0.0f;
		bTourShotTaken = false;
	}
}

namespace
{
	TArray<FGECheckFinding> GCheckFindings;

	// Messlauf: Ansichten (Rundgang-Nummern) und Durchgänge (Stufe, Auflösungsfaktor 1 = 1080p, 2 = 4K-Last)
	const int32 GBenchViews[] = {0, 3, 6, 10, 22, 26, 34, 61};
	struct FBenchPass { int32 Level; float Scale; const TCHAR* Label; const TCHAR* Extra; };
	const FBenchPass GBenchPasses[] = {
		{0, 1.0f, TEXT("Ultra 1080p"), nullptr}, {1, 1.0f, TEXT("Hoch 1080p (67 %)"), nullptr},
		{1, 2.0f, TEXT("Hoch 4K (67 %)"), nullptr}, {2, 2.0f, TEXT("Mittel 4K (50 %)"), nullptr}};

	float Avg(const TArray<float>& V)
	{
		float S = 0.0f;
		for (const float X : V) { S += X; }
		return V.Num() ? S / V.Num() : 0.0f;
	}
	float P95(TArray<float> V)
	{
		if (V.Num() == 0) { return 0.0f; }
		V.Sort();
		return V[FMath::Min(V.Num() - 1, FMath::FloorToInt(V.Num() * 0.95f))];
	}
}

void AGEPlayerController::TickBench(float DeltaTime)
{
	AGERailwayActor* Rail = Railway.Get();
	if (!Rail || !bPlacedWalker)
	{
		return;
	}
	const int32 NumViews = UE_ARRAY_COUNT(GBenchViews);
	const int32 NumSteps = NumViews * UE_ARRAY_COUNT(GBenchPasses);
	if (BenchStep < 0)
	{
		BenchTimer += DeltaTime;
		if (BenchTimer < 8.0f)                    // Laden, Shader, Lumen einschwingen
		{
			return;
		}
		ConsoleCommand(TEXT("r.VSync 0"));
		ConsoleCommand(TEXT("t.MaxFPS 0"));
		Rail->GetSim().PressStart();              // Züge fahren (Seile, Fahrgäste, Monitore wie im Betrieb)
		BenchReport = FString::Printf(TEXT("# Messlauf %s\n\nGPU: %s, Fenster %dx%d. 4K = r.ScreenPercentage x2 (gleiche Pixelzahl wie 3840x2160).\n\n")
			TEXT("| Durchgang | Ansicht | Bild ms (Mittel / 95 %%) | FPS | GPU ms | Spiel ms | Render ms |\n|---|---|---|---|---|---|---|\n"),
			*FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M")), *GRHIAdapterName,
			GEngine && GEngine->GameViewport ? static_cast<int32>(GEngine->GameViewport->Viewport->GetSizeXY().X) : 0,
			GEngine && GEngine->GameViewport ? static_cast<int32>(GEngine->GameViewport->Viewport->GetSizeXY().Y) : 0);
		BenchStep = 0;
		BenchTimer = 0.0f;
	}
	if (BenchStep >= NumSteps)
	{
		return;
	}
	const FBenchPass& Pass = GBenchPasses[BenchStep / NumViews];
	const int32 View = GBenchViews[BenchStep % NumViews];
	if (BenchTimer <= 0.0f)
	{
		GEQuality::Apply(Pass.Level, Pass.Scale);
		Rail->ApplyQualityPostProcess(Pass.Level);
		if (Pass.Extra)
		{
			TArray<FString> Cmds;
			FString(Pass.Extra).ParseIntoArray(Cmds, TEXT("|"));
			for (const FString& C : Cmds)
			{
				ConsoleCommand(C.TrimStartAndEnd());
			}
		}
		FString Name;
		FTransform T;
		int32 Action = 0;
		Rail->GetTourShot(View, Name, T, Action);
		if (Action == 2)
		{
			EnterCab(0, 0);
		}
		else
		{
			if (ViewMode != EViewMode::Fly)
			{
				SetViewMode(EViewMode::Fly);
			}
			if (APawn* P = GetPawn())
			{
				P->SetActorLocation(T.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
			}
			SetControlRotation(T.Rotator());
		}
		BenchFrame.Reset();
		BenchGpu.Reset();
		BenchGame.Reset();
		BenchRender.Reset();
	}
	BenchTimer += DeltaTime;
	// -GEBenchProfile: GPU-Profil (ProfileGPU ins Log) der Talstation in Ultra 1080p, dann Ende
	// -GEBenchProfile=N: GPU-Profil (ProfileGPU ins Log) bei Messschritt N, danach Ende
	static int32 ProfiledStep = -1;
	int32 ProfileStep = -1;
	if (FParse::Value(FCommandLine::Get(), TEXT("GEBenchProfile="), ProfileStep))
	{
		if (BenchStep == ProfileStep && BenchTimer > 3.0f && ProfiledStep != BenchStep)
		{
			ProfiledStep = BenchStep;
			ConsoleCommand(TEXT("profilegpu"));
		}
		if (BenchStep > ProfileStep)
		{
			ConsoleCommand(TEXT("quit"));
			return;
		}
	}
	if (BenchTimer > 2.5f)                         // einschwingen, dann 4 s messen
	{
		BenchFrame.Add(DeltaTime * 1000.0f);
		BenchGpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles(0)));
		BenchGame.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
		BenchRender.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
	}
	if (BenchTimer > 6.5f)
	{
		FString Name;
		FTransform T;
		int32 Action = 0;
		Rail->GetTourShot(View, Name, T, Action);
		const float Fa = Avg(BenchFrame);
		BenchReport += FString::Printf(TEXT("| %s | %s | %.1f / %.1f | %.0f | %.1f | %.1f | %.1f |\n"), Pass.Label, *Name, Fa, P95(BenchFrame),
			Fa > 0.0f ? 1000.0f / Fa : 0.0f, Avg(BenchGpu), Avg(BenchGame), Avg(BenchRender));
		UE_LOG(LogTemp, Log, TEXT("GEBench: %s %s %.1f ms"), Pass.Label, *Name, Fa);
		++BenchStep;
		BenchTimer = 0.0f;
		if (BenchStep >= NumSteps)
		{
			const FString Dir = FPaths::ProjectSavedDir() / TEXT("Bench");
			FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir);
			FFileHelper::SaveStringToFile(BenchReport, *(Dir / TEXT("Bench.md")), FFileHelper::EEncodingOptions::ForceUTF8);
			UE_LOG(LogTemp, Log, TEXT("GEBench: fertig"));
			ConsoleCommand(TEXT("quit"));
		}
	}
}

void AGEPlayerController::TickCheck(float DeltaTime)
{
	AGERailwayActor* Rail = Railway.Get();
	if (!Rail || !bPlacedWalker)
	{
		return;
	}
	CheckTimer += DeltaTime;
	if (CheckPhase == 0)
	{
		if (CheckTimer < 6.0f)              // Welt aufbauen lassen
		{
			return;
		}
		Rail->PrepareChecks();
		CheckPhase = 1;
		CheckTimer = 0.0f;
		return;
	}
	if (CheckPhase == 1)
	{
		if (CheckTimer < 1.5f)              // geänderte Kollision in der Physikszene ankommen lassen
		{
			return;
		}
		GCheckFindings.Reset();
		Rail->RunChecks(GCheckFindings);
		WriteCheckReport();
		SetViewMode(EViewMode::Fly);
		CheckPhase = 2;
		CheckIndex = 0;
		CheckTimer = 0.0f;
		bCheckShotTaken = false;
		return;
	}
	int32 MaxShots = 40;
	FParse::Value(FCommandLine::Get(), TEXT("GECheckShots="), MaxShots);
	if (CheckIndex >= FMath::Min(GCheckFindings.Num(), MaxShots))
	{
		if (CheckTimer > 1.0f)
		{
			UE_LOG(LogTemp, Log, TEXT("GECheck: fertig"));
			ConsoleCommand(TEXT("quit"));
		}
		return;
	}
	const FGECheckFinding& Fd = GCheckFindings[CheckIndex];
	if (CheckTimer <= DeltaTime + 1e-3f)
	{
		const FTransform View = Rail->FindingView(Fd.Location);
		if (APawn* Pw = GetPawn())
		{
			Pw->SetActorLocation(View.GetLocation(), false, nullptr, ETeleportType::TeleportPhysics);
		}
		SetControlRotation(View.Rotator());
	}
	// Markierung: Pfeil von oben bis knapp an den Fund (verdeckt ihn nicht)
	DrawDebugDirectionalArrow(GetWorld(), Fd.Location + FVector(0, 0, 90.0), Fd.Location + FVector(0, 0, 12.0), 25.0f,
		FColor::Red, false, -1.0f, SDPG_Foreground, 2.0f);
	DrawDebugCircle(GetWorld(), Fd.Location, 30.0f, 24, FColor::Red, false, -1.0f, SDPG_Foreground, 1.0f, FVector(1, 0, 0), FVector(0, 1, 0), false);
	if (!bCheckShotTaken && CheckTimer > 3.0f)
	{
		FScreenshotRequest::RequestScreenshot(FString::Printf(TEXT("Check_%03d"), CheckIndex + 1), false, false);
		bCheckShotTaken = true;
	}
	if (CheckTimer > 3.6f)
	{
		++CheckIndex;
		CheckTimer = 0.0f;
		bCheckShotTaken = false;
	}
}

void AGEPlayerController::WriteCheckReport() const
{
	TMap<FString, int32> Counts;
	for (const FGECheckFinding& Fd : GCheckFindings)
	{
		Counts.FindOrAdd(Fd.Kind)++;
	}
	FString Md = FString::Printf(TEXT("# Prüflauf %s\n\n%d Funde.\n\n"), *FDateTime::Now().ToString(TEXT("%Y-%m-%d %H:%M")),
		GCheckFindings.Num());
	for (const TPair<FString, int32>& C : Counts)
	{
		Md += FString::Printf(TEXT("- %s: %d\n"), *C.Key, C.Value);
	}
	Md += TEXT("\n| Nr | Bild | Art | Befund | Ort (Welt, cm) |\n|---|---|---|---|---|\n");
	for (int32 I = 0; I < GCheckFindings.Num(); ++I)
	{
		const FGECheckFinding& Fd = GCheckFindings[I];
		Md += FString::Printf(TEXT("| %d | Check_%03d | %s | %s | %.0f, %.0f, %.0f |\n"), I + 1, I + 1, *Fd.Kind, *Fd.Text,
			Fd.Location.X, Fd.Location.Y, Fd.Location.Z);
	}
	const FString Dir = FPaths::ProjectSavedDir() / TEXT("Check");
	FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir);
	FFileHelper::SaveStringToFile(Md, *(Dir / TEXT("Bericht.md")), FFileHelper::EEncodingOptions::ForceUTF8);
	UE_LOG(LogTemp, Log, TEXT("GECheck: Bericht %s/Bericht.md (%d Funde)"), *Dir, GCheckFindings.Num());
}

void AGEPlayerController::TickFly(float DeltaTime, float LookDx, float LookDy, bool bLook)
{
	if (WasInputKeyJustPressed(EKeys::MouseScrollUp))
	{
		FlySpeed = FMath::Min(FlySpeed * 1.25f, 20000.0f);
	}
	if (WasInputKeyJustPressed(EKeys::MouseScrollDown))
	{
		FlySpeed = FMath::Max(FlySpeed / 1.25f, 100.0f);
	}
	if (bLook)
	{
		FRotator Rot = GetControlRotation();
		Rot.Yaw += LookDx;
		Rot.Pitch = FMath::ClampAngle(Rot.Pitch + LookDy, -89.0f, 89.0f);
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

void AGEPlayerController::TickCab(float DeltaTime, float LookDx, float LookDy, bool bLook)
{
	AGERailwayActor* Rail = Railway.Get();
	if (!Rail)
	{
		return;
	}
	if (bLook)
	{
		Rail->AddCabLook(LookDx, LookDy);
	}
	// Langsamfahrschalter per Tastatur
	if (WasInputKeyJustPressed(EKeys::W)) { Rail->AdjustLever(1.0f); }    // Langsamfahrschalter schneller
	if (WasInputKeyJustPressed(EKeys::S)) { Rail->AdjustLever(-1.0f); }   // langsamer
	// Vorbeugen zum Pult: Mausrad stufenweise, V umschalten
	if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) { Rail->AddCabLean(0.34f); }
	if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) { Rail->AddCabLean(-0.34f); }
	if (WasInputKeyJustPressed(EKeys::V)) { Rail->ToggleCabLean(); }
	// Sitzhöhe: Bild auf/ab (gedrückt halten)
	if (IsInputKeyDown(EKeys::PageUp)) { Rail->AddCabEyeHeight(25.0f * DeltaTime); }
	if (IsInputKeyDown(EKeys::PageDown)) { Rail->AddCabEyeHeight(-25.0f * DeltaTime); }
	if (WasInputKeyJustPressed(EKeys::E))
	{
		ExitCab();
		return;
	}
	// Klick auf Bedienelemente im 3D-Fahrstand
	if (WasInputKeyJustPressed(EKeys::LeftMouseButton))
	{
		FVector Origin;
		FVector Dir;
		const bool bDeprojected = DeprojectMousePositionToWorld(Origin, Dir);
		UE_LOG(LogTemp, Log, TEXT("GECab: Klick (Mausposition %s)"), bDeprojected ? TEXT("ok") : TEXT("nicht ermittelbar"));
		if (bDeprojected)
		{
			FCollisionQueryParams Params(TEXT("GECabClick"), true);
			if (APawn* MyPawn = GetPawn())
			{
				Params.AddIgnoredActor(MyPawn);
			}
			if (Walker.IsValid())
			{
				Params.AddIgnoredActor(Walker.Get());
			}
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin + Dir * 300.0f, ECC_Visibility, Params))
			{
				const bool bHandled = Rail->HandleControlHit(Hit) || Rail->HandleCabDoorClick(Hit);
				UE_LOG(LogTemp, Log, TEXT("GECab: Treffer %s (%s) Abstand %.0f cm"), Hit.GetComponent() ? *Hit.GetComponent()->GetName() : TEXT("-"),
					bHandled ? TEXT("bedient") : TEXT("kein Bedienelement"), Hit.Distance);
			}
			else
			{
				UE_LOG(LogTemp, Log, TEXT("GECab: kein Treffer"));
			}
		}
	}
}
