#include "Game/GEControlPanel.h"

#include "Game/GEPlayerController.h"
#include "Game/GERailwayActor.h"
#include "Rendering/DrawElements.h"
#include "SimCore/FunicularSim.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/Layout/SScrollBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GEPanel"

namespace GEPanel
{
const FLinearColor PanelBg(0.03f, 0.035f, 0.045f, 0.93f);
const FLinearColor SectionBg(0.08f, 0.09f, 0.11f, 1.0f);
const FLinearColor TitleColor(0.55f, 0.75f, 1.0f);
const FLinearColor TextColor(0.88f, 0.9f, 0.92f);
const FLinearColor DimText(0.55f, 0.57f, 0.6f);
const FLinearColor LampOff(0.18f, 0.18f, 0.2f);
const FLinearColor LampGreen(0.1f, 0.85f, 0.25f);
const FLinearColor LampRed(0.95f, 0.12f, 0.1f);
const FLinearColor LampYellow(1.0f, 0.75f, 0.05f);
const FLinearColor LampBlue(0.2f, 0.5f, 1.0f);
const FLinearColor ButtonGray(0.35f, 0.37f, 0.4f);

FText Utf8(const char* Text)
{
	return FText::FromString(FString(UTF8_TO_TCHAR(Text)));
}

FString TimeString(double Seconds)
{
	const int32 Total = FMath::Max(0, FMath::FloorToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d:%02d"), Total / 3600, (Total / 60) % 60, Total % 60);
}

FSlateFontInfo Font(int32 Size, bool bBold = false)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}

const FSlateBrush* White()
{
	return FCoreStyle::Get().GetBrush("WhiteBrush");
}

FLinearColor DoorColor(gex::DoorState State)
{
	switch (State)
	{
	case gex::DoorState::Zu: return LampGreen;
	case gex::DoorState::Offen: return LampRed;
	default: return LampYellow;
	}
}
} // namespace GEPanel

// ---------------------------------------------------------------------------
// Fahrkurve
// ---------------------------------------------------------------------------

void SGECurveWidget::Construct(const FArguments& InArgs)
{
	Railway = InArgs._Railway;
}

FVector2D SGECurveWidget::ComputeDesiredSize(float) const
{
	return FVector2D(520.0, 190.0);
}

int32 SGECurveWidget::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace GEPanel;
	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId, AllottedGeometry.ToPaintGeometry(), White(),
		ESlateDrawEffect::None, FLinearColor(0.01f, 0.015f, 0.02f, 1.0f));

	if (!Railway.IsValid())
	{
		return LayerId;
	}
	const gex::FunicularSim& Sim = Railway->GetSim();
	const gex::Params& P = Sim.GetParams();
	const float Left = 34.0f;
	const float Bottom = Size.Y - 18.0f;
	const float Top = 8.0f;
	const float Right = Size.X - 8.0f;
	const double VScale = P.VMax * 1.2;
	auto ToScreen = [&](double S, double V)
	{
		const float X = Left + static_cast<float>(S / P.TrackLength) * (Right - Left);
		const float Y = Bottom - static_cast<float>(FMath::Clamp(V / VScale, 0.0, 1.05)) * (Bottom - Top);
		return FVector2f(X, Y);
	};

	// Achsen und Raster
	const FSlateFontInfo SmallFont = Font(7);
	for (int32 V = 0; V <= 14; V += 2)
	{
		TArray<FVector2f> Grid = {ToScreen(0.0, V), ToScreen(P.TrackLength, V)};
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 1, AllottedGeometry.ToPaintGeometry(), Grid,
			ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, V == 0 ? 0.5f : 0.08f), true, 1.0f);
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
			AllottedGeometry.ToPaintGeometry(FVector2f(30.0f, 12.0f), FSlateLayoutTransform(ToScreen(0.0, V) - FVector2f(30.0f, 6.0f))),
			FString::Printf(TEXT("%d"), V), SmallFont, ESlateDrawEffect::None, DimText);
	}
	for (int32 M = 0; M <= static_cast<int32>(P.TrackLength); M += 500)
	{
		FSlateDrawElement::MakeText(OutDrawElements, LayerId + 1,
			AllottedGeometry.ToPaintGeometry(FVector2f(40.0f, 12.0f), FSlateLayoutTransform(ToScreen(M, 0.0) + FVector2f(-8.0f, 3.0f))),
			FString::Printf(TEXT("%d"), M), SmallFont, ESlateDrawEffect::None, DimText);
	}

	// Plan- und Überwachungskurve für die anstehende/laufende Fahrtrichtung
	const gex::Direction Dir = Sim.GetDirection();
	TArray<FVector2f> Plan;
	TArray<FVector2f> Supervision;
	const int32 Steps = 400;
	for (int32 I = 0; I <= Steps; ++I)
	{
		const double S = P.TrackLength * I / Steps;
		Plan.Add(ToScreen(S, Sim.GetPlanSpeedAt(S, Dir)));
		Supervision.Add(ToScreen(S, Sim.GetSupervisionSpeedAt(S, Dir)));
	}
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(), Supervision,
		ESlateDrawEffect::None, FLinearColor(0.9f, 0.2f, 0.15f, 0.9f), true, 1.5f);
	FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 2, AllottedGeometry.ToPaintGeometry(), Plan,
		ESlateDrawEffect::None, FLinearColor(0.2f, 0.85f, 0.3f, 0.9f), true, 1.5f);

	// Ist-Verlauf
	const std::vector<gex::CurveSample>& Samples = Sim.GetTripSamples();
	if (Samples.size() > 1)
	{
		TArray<FVector2f> Actual;
		Actual.Reserve(static_cast<int32>(Samples.size()) + 1);
		for (const gex::CurveSample& Sample : Samples)
		{
			Actual.Add(ToScreen(Sample.S, Sample.V));
		}
		Actual.Add(ToScreen(Sim.GetPosition(), FMath::Abs(Sim.GetVelocity())));
		FSlateDrawElement::MakeLines(OutDrawElements, LayerId + 3, AllottedGeometry.ToPaintGeometry(), Actual,
			ESlateDrawEffect::None, FLinearColor(1.0f, 1.0f, 1.0f, 1.0f), true, 2.0f);
	}

	// Aktueller Punkt
	const FVector2f Now = ToScreen(Sim.GetPosition(), FMath::Abs(Sim.GetVelocity()));
	FSlateDrawElement::MakeBox(OutDrawElements, LayerId + 4,
		AllottedGeometry.ToPaintGeometry(FVector2f(7.0f, 7.0f), FSlateLayoutTransform(Now - FVector2f(3.5f, 3.5f))), White(),
		ESlateDrawEffect::None, LampYellow);

	FSlateDrawElement::MakeText(OutDrawElements, LayerId + 4,
		AllottedGeometry.ToPaintGeometry(FVector2f(300.0f, 12.0f), FSlateLayoutTransform(FVector2f(Left + 6.0f, Top))),
		FString(TEXT("v [m/s] über Position Zug 1 [m]   grün: Plan   rot: Überwachung   weiß: Ist")), SmallFont,
		ESlateDrawEffect::None, DimText);

	return LayerId + 4;
}

// ---------------------------------------------------------------------------
// Steuerpult
// ---------------------------------------------------------------------------

gex::FunicularSim* SGEControlPanel::GetSim() const
{
	return Railway.IsValid() ? &Railway->GetSim() : nullptr;
}

TSharedRef<SWidget> SGEControlPanel::MakeSection(const FText& Title, const TSharedRef<SWidget>& Content) const
{
	using namespace GEPanel;
	return SNew(SBorder)
		.BorderImage(White())
		.BorderBackgroundColor(SectionBg)
		.Padding(FMargin(8.0f, 6.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 4.0f)
			[
				SNew(STextBlock).Text(Title).Font(Font(9, true)).ColorAndOpacity(TitleColor)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				Content
			]
		];
}

TSharedRef<SWidget> SGEControlPanel::MakeButton(const TAttribute<FText>& Label, TFunction<void()> OnClick,
	const TAttribute<FSlateColor>& Color) const
{
	using namespace GEPanel;
	return SNew(SButton)
		.IsFocusable(false)
		.ButtonColorAndOpacity(Color)
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		.ContentPadding(FMargin(4.0f, 5.0f))
		.OnClicked_Lambda([OnClick, Label]()
		{
			UE_LOG(LogTemp, Log, TEXT("GEPanel: Klick '%s'"), *Label.Get().ToString());
			OnClick();
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(Label).Font(Font(9, true)).ColorAndOpacity(FLinearColor::White).Justification(ETextJustify::Center)
		];
}

TSharedRef<SWidget> SGEControlPanel::MakeLamp(const TAttribute<FSlateColor>& Color) const
{
	return SNew(SBox)
		.WidthOverride(14.0f)
		.HeightOverride(14.0f)
		[
			SNew(SBorder).BorderImage(GEPanel::White()).BorderBackgroundColor(Color)
		];
}

TSharedRef<SWidget> SGEControlPanel::MakeLampRow(const TAttribute<FSlateColor>& Color, const TAttribute<FText>& Label) const
{
	using namespace GEPanel;
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 1.0f, 6.0f, 1.0f)
		[
			MakeLamp(Color)
		]
		+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
		[
			SNew(STextBlock).Text(Label).Font(Font(9)).ColorAndOpacity(TextColor)
		];
}

TSharedRef<SWidget> SGEControlPanel::MakeValueRow(const FText& Label, const TAttribute<FText>& Value) const
{
	using namespace GEPanel;
	return SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(0.5f)
		[
			SNew(STextBlock).Text(Label).Font(Font(9)).ColorAndOpacity(DimText)
		]
		+ SHorizontalBox::Slot().FillWidth(0.5f)
		[
			SNew(STextBlock).Text(Value).Font(Font(9, true)).ColorAndOpacity(TextColor)
		];
}

void SGEControlPanel::Construct(const FArguments& InArgs)
{
	Railway = InArgs._Railway;
	Controller = InArgs._Controller;

	TSharedRef<SVerticalBox> Content = SNew(SVerticalBox);
	auto Add = [&Content](const TSharedRef<SWidget>& Widget)
	{
		Content->AddSlot().AutoHeight().Padding(0.0f, 0.0f, 0.0f, 5.0f)[Widget];
	};
	Add(BuildHeader());
	Add(BuildModes());
	Add(BuildCommands());
	Add(BuildLever());
	Add(BuildDisplays());
	Add(MakeSection(LOCTEXT("Curve", "FAHRKURVE"), SNew(SGECurveWidget).Railway(Railway)));
	Add(BuildBrakesAndDoors());
	Add(BuildPermissions());
	Add(BuildFaults());
	Add(BuildIntercom());
	Add(BuildSwitches());
	Add(BuildTraining());
	Add(BuildLoad());
	Add(BuildLog());
	Add(BuildSimulation());

	ChildSlot
	[
		SNew(SBox)
		.WidthOverride(560.0f)
		[
			SNew(SBorder)
			.BorderImage(GEPanel::White())
			.BorderBackgroundColor(GEPanel::PanelBg)
			.Padding(6.0f)
			[
				SNew(SScrollBox)
				+ SScrollBox::Slot()
				[
					Content
				]
			]
		]
	];
}

TSharedRef<SWidget> SGEControlPanel::BuildHeader()
{
	using namespace GEPanel;
	return SNew(SBorder)
		.BorderImage(White())
		.BorderBackgroundColor(FLinearColor(0.55f, 0.04f, 0.04f, 1.0f))
		.Padding(FMargin(10.0f, 6.0f))
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Text(LOCTEXT("Title", "PITZTALER GLETSCHEREXPRESS  –  Steuerpult"))
				.Font(Font(12, true))
				.ColorAndOpacity(FLinearColor::White)
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Font(Font(10, true))
				.ColorAndOpacity(FLinearColor(1.0f, 0.92f, 0.8f))
				.Text_Lambda([this]()
				{
					const gex::FunicularSim* Sim = GetSim();
					if (!Sim)
					{
						return FText::GetEmpty();
					}
					FString Line = FString::Printf(TEXT("%s   |   %s   |   %s"),
						UTF8_TO_TCHAR(gex::ToText(Sim->GetState())),
						UTF8_TO_TCHAR(gex::ToText(Sim->GetDirection())),
						UTF8_TO_TCHAR(gex::ToText(Sim->GetMode())));
					if (Sim->GetMode() == gex::Mode::Automatik)
					{
						Line += FString::Printf(TEXT("   |   Automatik: %s"), UTF8_TO_TCHAR(gex::ToText(Sim->GetAutoPhase())));
						const gex::AutoPhase Phase = Sim->GetAutoPhase();
						if (Phase == gex::AutoPhase::Fahrgastwechsel || Phase == gex::AutoPhase::Abfahrtssignal)
						{
							Line += FString::Printf(TEXT(" %.0f s"), Sim->GetPhaseTimeLeft());
						}
					}
					return FText::FromString(Line);
				})
			]
			+ SVerticalBox::Slot().AutoHeight()
			[
				SNew(STextBlock)
				.Font(Font(18, true))
				.ColorAndOpacity(FLinearColor::White)
				.Text_Lambda([this]()
				{
					const gex::FunicularSim* Sim = GetSim();
					if (!Sim)
					{
						return FText::GetEmpty();
					}
					const double V = FMath::Abs(Sim->GetVelocity());
					return FText::FromString(FString::Printf(TEXT("%5.2f m/s   %5.1f km/h   Restweg %6.1f m"),
						V, V * 3.6, FMath::Max(0.0, Sim->GetDistanceToGo())));
				})
			]
		];
}

TSharedRef<SWidget> SGEControlPanel::BuildModes()
{
	using namespace GEPanel;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const gex::Mode Modes[] = {gex::Mode::Automatik, gex::Mode::Halbautomatik, gex::Mode::Hand, gex::Mode::Revision};
	for (const gex::Mode Mode : Modes)
	{
		Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
		[
			MakeButton(Utf8(gex::ToText(Mode)),
				[this, Mode]()
				{
					if (gex::FunicularSim* Sim = GetSim())
					{
						Sim->SetMode(Mode);
					}
				},
				TAttribute<FSlateColor>::CreateLambda([this, Mode]()
				{
					const gex::FunicularSim* Sim = GetSim();
					return FSlateColor(Sim && Sim->GetMode() == Mode ? LampBlue : ButtonGray);
				}))
		];
	}
	return MakeSection(LOCTEXT("Modes", "BETRIEBSART  (Wahl nur im Stillstand)"), Row);
}

TSharedRef<SWidget> SGEControlPanel::BuildCommands()
{
	using namespace GEPanel;
	auto SimCall = [this](TFunction<void(gex::FunicularSim&)> Fn)
	{
		return [this, Fn]()
		{
			if (gex::FunicularSim* Sim = GetSim())
			{
				Fn(*Sim);
			}
		};
	};
	auto Fixed = [](const FLinearColor& Color) { return TAttribute<FSlateColor>(FSlateColor(Color)); };

	TSharedRef<SHorizontalBox> Row1 = SNew(SHorizontalBox);
	Row1->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("Start", "START"), SimCall([](gex::FunicularSim& Sim) { Sim.PressStart(); }),
			TAttribute<FSlateColor>::CreateLambda([this]()
			{
				const gex::FunicularSim* Sim = GetSim();
				const bool bReady = Sim && Sim->GetState() == gex::OpState::Stillstand && Sim->StartPermitted();
				return FSlateColor(bReady ? FLinearColor(0.1f, 0.6f, 0.15f) : FLinearColor(0.08f, 0.3f, 0.1f));
			}))
	];
	Row1->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("Halt", "HALT"), SimCall([](gex::FunicularSim& Sim) { Sim.PressHalt(); }), Fixed(FLinearColor(0.75f, 0.55f, 0.05f)))
	];
	Row1->AddSlot().FillWidth(1.4f).Padding(2.0f)
	[
		MakeButton(TAttribute<FText>::CreateLambda([this]()
			{
				const gex::FunicularSim* Sim = GetSim();
				return Sim && Sim->IsNotHaltPressed() ? LOCTEXT("NotHaltOn", "NOT-HALT  (gedrückt)") : LOCTEXT("NotHalt", "NOT-HALT");
			}),
			SimCall([](gex::FunicularSim& Sim) { Sim.ToggleNotHalt(); }),
			TAttribute<FSlateColor>::CreateLambda([this]()
			{
				const gex::FunicularSim* Sim = GetSim();
				return FSlateColor(Sim && Sim->IsNotHaltPressed() ? FLinearColor(1.0f, 0.0f, 0.0f) : FLinearColor(0.6f, 0.02f, 0.02f));
			}))
	];
	Row1->AddSlot().FillWidth(1.2f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("Ack", "QUITTIEREN"), SimCall([](gex::FunicularSim& Sim) { Sim.Acknowledge(); }),
			TAttribute<FSlateColor>::CreateLambda([this]()
			{
				const gex::FunicularSim* Sim = GetSim();
				return FSlateColor(Sim && Sim->GetFaults().AnyPending() ? LampBlue : ButtonGray);
			}))
	];

	// Fahrgasttüren: Ausstieg (Tal links, Berg rechts) und Einstieg (Gegenseite) getrennt; FG-WECHSEL macht beides
	auto SideColor = [this](gex::Exchange Want)
	{
		return TAttribute<FSlateColor>::CreateLambda([this, Want]()
		{
			const gex::FunicularSim* Sim = GetSim();
			gex::DoorSide Side;
			return FSlateColor(Sim && Sim->GetOpenSide(Side) && Sim->GetExchange() == Want ? LampYellow : ButtonGray);
		});
	};
	TSharedRef<SHorizontalBox> Row2 = SNew(SHorizontalBox);
	Row2->AddSlot().FillWidth(1.2f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("Exchange", "FG-WECHSEL"), SimCall([](gex::FunicularSim& Sim) { Sim.StartExchange(); }),
			TAttribute<FSlateColor>::CreateLambda([this]()
			{
				const gex::FunicularSim* Sim = GetSim();
				return FSlateColor(Sim && (Sim->IsExchangeRunning() || Sim->GetAutoPhase() == gex::AutoPhase::Bereit) ? LampGreen : ButtonGray);
			}))
	];
	Row2->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("ExitOpen", "AUSSTIEG"), SimCall([](gex::FunicularSim& Sim) { Sim.OpenExitSide(); }),
			SideColor(gex::Exchange::Aussteigen))
	];
	Row2->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("EntryOpen", "EINSTIEG"), SimCall([](gex::FunicularSim& Sim) { Sim.OpenEntrySide(); }),
			SideColor(gex::Exchange::Einsteigen))
	];
	Row2->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("DoorsClose", "TÜREN ZU"), SimCall([](gex::FunicularSim& Sim) { Sim.DoorsClose(); }), Fixed(ButtonGray))
	];
	Row2->AddSlot().FillWidth(0.9f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("Dir", "RICHTUNG"), SimCall([](gex::FunicularSim& Sim) { Sim.ToggleDirection(); }), Fixed(ButtonGray))
	];
	// Zustand der Türen und des Fahrgastwechsels je Station
	TSharedRef<SWidget> DoorInfo = SNew(STextBlock)
		.Font(Font(9, false))
		.ColorAndOpacity(TextColor)
		.AutoWrapText(true)
		.Text_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			if (!Sim)
			{
				return FText::GetEmpty();
			}
			FString Out;
			for (int32 St = 0; St < 2; ++St)
			{
				int32 Train = -1;
				for (int32 T = 0; T < 2; ++T)
				{
					Train = Sim->StationOfTrain(T) == St ? T : Train;
				}
				const TCHAR* Name = St == 0 ? TEXT("Tal") : TEXT("Berg");
				if (Train < 0)
				{
					Out += FString::Printf(TEXT("%s: kein Zug   "), Name);
					continue;
				}
				const gex::TrainState& Ts = Sim->GetTrain(Train);
				const bool bExit = Ts.Side == gex::FunicularSim::ExitSide(St);
				FString Door = TEXT("Türen zu");
				if (Ts.Door != gex::DoorState::Zu)
				{
					Door = FString::Printf(TEXT("%s %s %s"), bExit ? TEXT("Ausstieg") : TEXT("Einstieg"),
						Ts.Side == gex::DoorSide::Links ? TEXT("links") : TEXT("rechts"),
						Ts.Door == gex::DoorState::Offen ? TEXT("offen") : (Ts.Door == gex::DoorState::Oeffnet ? TEXT("öffnet") : TEXT("schließt")));
				}
				Out += FString::Printf(TEXT("%s (Zug %d): %s, %d steigen aus, %d warten\n"), Name, Train + 1, *Door,
					Sim->GetToAlight(Train), Sim->GetWaitingPassengers(St));
			}
			return FText::FromString(Out.TrimEnd());
		});

	TSharedRef<SWidget> Hint = SNew(STextBlock)
		.Font(Font(9, true))
		.ColorAndOpacity(LampYellow)
		.AutoWrapText(true)
		.Text_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			// Hinweis ca. 8 s Echtzeit stehen lassen, auch im Zeitraffer
			const double Scale = Railway.IsValid() ? FMath::Max(1.0, static_cast<double>(Railway->TimeScale)) : 1.0;
			if (!Sim || Sim->GetHint().empty() || Sim->GetTime() - Sim->GetHintTime() > 8.0 * Scale)
			{
				return FText::GetEmpty();
			}
			return GEPanel::Utf8(Sim->GetHint().c_str());
		});

	return MakeSection(LOCTEXT("Commands", "BEFEHLE"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Row1]
		+ SVerticalBox::Slot().AutoHeight()[Row2]
		+ SVerticalBox::Slot().AutoHeight().Padding(4.0f, 2.0f)[DoorInfo]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f, 4.0f, 2.0f, 0.0f)[Hint]);
}

TSharedRef<SWidget> SGEControlPanel::BuildLever()
{
	using namespace GEPanel;
	// Langsamfahrschalter N / L1 / L2 (ersetzt den Fahrhebel)
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	for (int32 Pos = 0; Pos < 3; ++Pos)
	{
		static const TCHAR* Names[] = {TEXT("N"), TEXT("L1"), TEXT("L2")};
		Row->AddSlot().FillWidth(1.0f).Padding(2.0f, 0.0f)
		[
			MakeButton(FText::FromString(Names[Pos]), [this, Pos]()
			{
				if (gex::FunicularSim* Sim = GetSim())
				{
					Sim->SetSwitch(gex::CabSwitch::Langsamfahrt, Pos);
				}
			}, TAttribute<FSlateColor>::CreateLambda([this, Pos]()
			{
				const gex::FunicularSim* Sim = GetSim();
				return FSlateColor(Sim && Sim->GetSwitch(gex::CabSwitch::Langsamfahrt) == Pos ? LampBlue : ButtonGray);
			}))
		];
	}
	Row->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
	[
		SNew(SBox).WidthOverride(110.0f)
		[
			SNew(STextBlock)
			.Font(Font(9, true))
			.ColorAndOpacity(TextColor)
			.Text_Lambda([this]()
			{
				const gex::FunicularSim* Sim = GetSim();
				return Sim ? FText::FromString(FString::Printf(TEXT("max %4.1f m/s"), Sim->GetModeMaxSpeed())) : FText::GetEmpty();
			})
		]
	];
	return MakeSection(LOCTEXT("Lever", "LANGSAMFAHRSCHALTER  (W/S)"), Row);
}

TSharedRef<SWidget> SGEControlPanel::BuildDisplays()
{
	using namespace GEPanel;
	auto Value = [this](TFunction<FString(const gex::FunicularSim&)> Fn)
	{
		return TAttribute<FText>::CreateLambda([this, Fn]()
		{
			const gex::FunicularSim* Sim = GetSim();
			return Sim ? FText::FromString(Fn(*Sim)) : FText::GetEmpty();
		});
	};

	TSharedRef<SVerticalBox> Left = SNew(SVerticalBox);
	TSharedRef<SVerticalBox> Right = SNew(SVerticalBox);
	Left->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("PosT1", "Position Zug 1"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%7.1f m"), S.GetTrainPosition(0)); }))];
	Left->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("PosT2", "Position Zug 2"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%7.1f m"), S.GetTrainPosition(1)); }))];
	Left->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Enc", "Geber 1 / 2"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%.1f / %.1f m"), S.GetEncoder(0), S.GetEncoder(1)); }))];
	Left->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("VSet", "v Soll / Plan"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%.2f / %.2f m/s"), FMath::Abs(S.GetVelocitySetpoint()), S.GetPlanSpeedAt(S.GetPosition(), S.GetDirection())); }))];
	Left->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("VSup", "v Überwachung"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%.2f m/s"), S.GetSupervisionSpeedAt(S.GetPosition(), S.GetDirection())); }))];
	Left->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Acc", "Beschleunigung"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%+.2f m/s²"), S.GetAcceleration()); }))];

	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Force", "Antriebskraft"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%+.0f kN"), S.GetDriveForce() / 1000.0); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Energy", "Energie Netz / zurück"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%.1f / %.1f kWh"), S.GetDriveEnergyIn(), S.GetDriveEnergyOut()); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Tension", "Seilzug 1 / 2 · Haftung"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%.0f / %.0f · %.0f kN"), S.GetRopeTension(0) / 1000.0, S.GetRopeTension(1) / 1000.0, S.GetSheaveCapacity() / 1000.0); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Slip", "Seilschlupf"), Value([](const gex::FunicularSim& S)
		{ return FMath::Abs(S.GetSheaveSlip()) > 0.01 ? FString::Printf(TEXT("%+.2f m/s"), S.GetSheaveSlip()) : FString(TEXT("haftet")); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Power", "Leistung Netz"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%+.0f kW"), S.GetDrivePower() / 1000.0); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Grav", "Hangabtrieb (+berg)"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%+.0f kN"), S.GetGravityForce() / 1000.0); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Mass", "Masse Zug 1 / 2"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%.1f / %.1f t"), S.TrainMass(0) / 1000.0, S.TrainMass(1) / 1000.0); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Drive", "Antrieb"), Value([](const gex::FunicularSim& S)
		{ return FString(S.IsDriveTripped() ? TEXT("STÖRUNG") : (S.IsDriveOn() ? TEXT("ein") : TEXT("aus"))); }))];
	Right->AddSlot().AutoHeight()[MakeValueRow(LOCTEXT("Trip", "Fahrzeit"), Value([](const gex::FunicularSim& S)
		{ return FString::Printf(TEXT("%.0f s"), S.GetTripTime()); }))];

	return MakeSection(LOCTEXT("Displays", "ANZEIGEN"),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 8.0f, 0.0f)[Left]
		+ SHorizontalBox::Slot().FillWidth(1.0f)[Right]);
}

TSharedRef<SWidget> SGEControlPanel::BuildBrakesAndDoors()
{
	using namespace GEPanel;
	auto BrakeColor = [this](TFunction<double(const gex::FunicularSim&)> Applied, TFunction<bool(const gex::FunicularSim&)> Tripped)
	{
		return TAttribute<FSlateColor>::CreateLambda([this, Applied, Tripped]()
		{
			const gex::FunicularSim* Sim = GetSim();
			if (!Sim)
			{
				return FSlateColor(LampOff);
			}
			if (Tripped(*Sim))
			{
				return FSlateColor(LampRed);
			}
			const double A = Applied(*Sim);
			return FSlateColor(A >= 0.99 ? LampYellow : (A <= 0.01 ? LampGreen : LampBlue));
		});
	};
	auto BrakeText = [this](const FString& Name, TFunction<double(const gex::FunicularSim&)> Applied)
	{
		return TAttribute<FText>::CreateLambda([this, Name, Applied]()
		{
			const gex::FunicularSim* Sim = GetSim();
			const double A = Sim ? Applied(*Sim) : 0.0;
			const TCHAR* State = A >= 0.99 ? TEXT("eingefallen") : (A <= 0.01 ? TEXT("gelöst") : TEXT("wirkt"));
			return FText::FromString(FString::Printf(TEXT("%s: %s (%.0f %%)"), *Name, State, A * 100.0));
		});
	};

	TSharedRef<SVerticalBox> Brakes = SNew(SVerticalBox);
	Brakes->AddSlot().AutoHeight()[MakeLampRow(
		BrakeColor([](const gex::FunicularSim& S) { return S.GetServiceBrake().Applied; }, [](const gex::FunicularSim&) { return false; }),
		BrakeText(TEXT("Betriebsbremse"), [](const gex::FunicularSim& S) { return S.GetServiceBrake().Applied; }))];
	Brakes->AddSlot().AutoHeight()[MakeLampRow(
		BrakeColor([](const gex::FunicularSim& S) { return S.GetSafetyBrake().Applied; }, [](const gex::FunicularSim& S) { return S.IsSafetyBrakeTripped(); }),
		BrakeText(TEXT("Sicherheitsbremse"), [](const gex::FunicularSim& S) { return S.GetSafetyBrake().Applied; }))];
	for (int32 Train = 0; Train < 2; ++Train)
	{
		Brakes->AddSlot().AutoHeight()[MakeLampRow(
			BrakeColor([Train](const gex::FunicularSim& S) { return S.GetTrain(Train).TrackBrake.Applied; },
				[](const gex::FunicularSim& S) { return S.IsTrackBrakeTripped(); }),
			BrakeText(FString::Printf(TEXT("Schienenbremse Zug %d"), Train + 1),
				[Train](const gex::FunicularSim& S) { return S.GetTrain(Train).TrackBrake.Applied; }))];
	}

	TSharedRef<SVerticalBox> Doors = SNew(SVerticalBox);
	for (int32 Train = 0; Train < 2; ++Train)
	{
		Doors->AddSlot().AutoHeight()[MakeLampRow(
			TAttribute<FSlateColor>::CreateLambda([this, Train]()
			{
				const gex::FunicularSim* Sim = GetSim();
				if (!Sim)
				{
					return FSlateColor(LampOff);
				}
				if (Sim->GetTrain(Train).Door == gex::DoorState::Zu && !Sim->IsDoorLocked(Train))
				{
					return FSlateColor(LampRed);
				}
				return FSlateColor(DoorColor(Sim->GetTrain(Train).Door));
			}),
			TAttribute<FText>::CreateLambda([this, Train]()
			{
				const gex::FunicularSim* Sim = GetSim();
				if (!Sim)
				{
					return FText::GetEmpty();
				}
				const bool bLocked = Sim->IsDoorLocked(Train);
				return FText::FromString(FString::Printf(TEXT("Türen Zug %d: %s%s"), Train + 1,
					UTF8_TO_TCHAR(gex::ToText(Sim->GetTrain(Train).Door)), bLocked ? TEXT(", verriegelt") : TEXT("")));
			}))];
	}
	for (int32 Station = 0; Station < 2; ++Station)
	{
		Doors->AddSlot().AutoHeight()[MakeLampRow(
			TAttribute<FSlateColor>::CreateLambda([this, Station]()
			{
				const gex::FunicularSim* Sim = GetSim();
				return FSlateColor(Sim ? DoorColor(Sim->GetStation(Station).PlatformDoor) : LampOff);
			}),
			TAttribute<FText>::CreateLambda([this, Station]()
			{
				const gex::FunicularSim* Sim = GetSim();
				if (!Sim)
				{
					return FText::GetEmpty();
				}
				return FText::FromString(FString::Printf(TEXT("Bahnsteigtüren %s: %s"), Station == 0 ? TEXT("Tal") : TEXT("Berg"),
					UTF8_TO_TCHAR(gex::ToText(Sim->GetStation(Station).PlatformDoor))));
			}))];
	}

	return MakeSection(LOCTEXT("BrakesDoors", "BREMSEN  /  TÜREN"),
		SNew(SHorizontalBox)
		+ SHorizontalBox::Slot().FillWidth(1.0f).Padding(0.0f, 0.0f, 8.0f, 0.0f)[Brakes]
		+ SHorizontalBox::Slot().FillWidth(1.0f)[Doors]);
}

TSharedRef<SWidget> SGEControlPanel::BuildLoad()
{
	using namespace GEPanel;
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	for (int32 Train = 0; Train < 2; ++Train)
	{
		Box->AddSlot().AutoHeight().Padding(0.0f, 1.0f)
		[
			SNew(SHorizontalBox)
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center)
			[
				SNew(SBox).WidthOverride(70.0f)
				[
					SNew(STextBlock).Text(FText::FromString(FString::Printf(TEXT("Zug %d"), Train + 1))).Font(Font(9)).ColorAndOpacity(DimText)
				]
			]
			+ SHorizontalBox::Slot().FillWidth(1.0f).VAlign(VAlign_Center)
			[
				SNew(SSlider)
				.IsFocusable(false)
				.Value_Lambda([this, Train]()
				{
					const gex::FunicularSim* Sim = GetSim();
					return Sim ? Sim->GetTrain(Train).Passengers / static_cast<float>(Sim->GetParams().MaxPassengers) : 0.0f;
				})
				.OnValueChanged_Lambda([this, Train](float NewValue)
				{
					if (gex::FunicularSim* Sim = GetSim())
					{
						UE_LOG(LogTemp, Log, TEXT("GEPanel: Beladung Zug %d -> %.2f"), Train + 1, NewValue);
						Sim->SetPassengers(Train, FMath::RoundToInt(NewValue * Sim->GetParams().MaxPassengers));
					}
				})
			]
			+ SHorizontalBox::Slot().AutoWidth().VAlign(VAlign_Center).Padding(8.0f, 0.0f, 0.0f, 0.0f)
			[
				SNew(SBox).WidthOverride(110.0f)
				[
					SNew(STextBlock)
					.Font(Font(9, true))
					.ColorAndOpacity(TextColor)
					.Text_Lambda([this, Train]()
					{
						const gex::FunicularSim* Sim = GetSim();
						return Sim ? FText::FromString(FString::Printf(TEXT("%3d Personen"), Sim->GetTrain(Train).Passengers)) : FText::GetEmpty();
					})
				]
			]
		];
	}
	return MakeSection(LOCTEXT("Load", "BELADUNG  (nur im Stillstand, Automatik würfelt selbst)"), Box);
}

TSharedRef<SWidget> SGEControlPanel::BuildPermissions()
{
	using namespace GEPanel;
	TSharedRef<SHorizontalBox> Columns = SNew(SHorizontalBox);
	TSharedRef<SVerticalBox> Col[2] = {SNew(SVerticalBox), SNew(SVerticalBox)};
	const int32 Count = GetSim() ? static_cast<int32>(GetSim()->GetPermissions().size()) : 0;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		Col[Index < (Count + 1) / 2 ? 0 : 1]->AddSlot().AutoHeight()
		[
			MakeLampRow(
				TAttribute<FSlateColor>::CreateLambda([this, Index]()
				{
					const gex::FunicularSim* Sim = GetSim();
					if (!Sim)
					{
						return FSlateColor(LampOff);
					}
					const std::vector<gex::Permission> List = Sim->GetPermissions();
					return FSlateColor(Index < static_cast<int32>(List.size()) && List[Index].Ok ? LampGreen : LampRed);
				}),
				TAttribute<FText>::CreateLambda([this, Index]()
				{
					const gex::FunicularSim* Sim = GetSim();
					if (!Sim)
					{
						return FText::GetEmpty();
					}
					const std::vector<gex::Permission> List = Sim->GetPermissions();
					return Index < static_cast<int32>(List.size()) ? Utf8(List[Index].Name) : FText::GetEmpty();
				}))
		];
	}
	Columns->AddSlot().FillWidth(1.0f).Padding(0.0f, 0.0f, 8.0f, 0.0f)[Col[0]];
	Columns->AddSlot().FillWidth(1.0f)[Col[1]];
	return MakeSection(LOCTEXT("Permissions", "STARTFREIGABEN"), Columns);
}

TSharedRef<SWidget> SGEControlPanel::BuildFaults()
{
	using namespace GEPanel;
	return MakeSection(LOCTEXT("Faults", "STÖRMELDUNGEN"),
		SNew(STextBlock)
		.Font(Font(9, true))
		.AutoWrapText(true)
		.ColorAndOpacity_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			return FSlateColor(Sim && Sim->GetFaults().AnyPending() ? LampRed : LampGreen);
		})
		.Text_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			if (!Sim)
			{
				return FText::GetEmpty();
			}
			FString Lines;
			for (const gex::FaultStatus& Status : Sim->GetFaults().All())
			{
				if (!Status.IsPending())
				{
					continue;
				}
				Lines += FString::Printf(TEXT("F%d  %s  [%s]  %s%s\n"), Status.Def.Code, UTF8_TO_TCHAR(Status.Def.Text),
					UTF8_TO_TCHAR(gex::ToText(Status.Def.Effect)),
					Status.Active ? TEXT("steht an") : TEXT("gegangen"),
					Status.Unacknowledged ? TEXT(", nicht quittiert") : TEXT(""));
			}
			if (Lines.IsEmpty())
			{
				Lines = TEXT("Keine Störung");
			}
			return FText::FromString(Lines.TrimEnd());
		}));
}

TSharedRef<SWidget> SGEControlPanel::BuildIntercom()
{
	using namespace GEPanel;
	auto SimCall = [this](TFunction<void(gex::FunicularSim&)> Fn) -> TFunction<void()>
	{
		return [this, Fn]()
		{
			if (gex::FunicularSim* Sim = GetSim())
			{
				Fn(*Sim);
			}
		};
	};
	TSharedRef<SWidget> Status = SNew(STextBlock)
		.Font(Font(9, true))
		.ColorAndOpacity_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			if (!Sim)
			{
				return FSlateColor(LampGreen);
			}
			switch (Sim->GetIntercomState())
			{
			case gex::IntercomState::Eingehend: return FSlateColor(LampRed);
			case gex::IntercomState::Rufen: return FSlateColor(LampYellow);
			case gex::IntercomState::Verbunden: return FSlateColor(LampBlue);
			default: return FSlateColor(LampGreen);
			}
		})
		.Text_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			if (!Sim)
			{
				return FText::GetEmpty();
			}
			const gex::IntercomState St = Sim->GetIntercomState();
			FString Line = UTF8_TO_TCHAR(gex::ToText(St));
			if (Sim->GetIntercomPartner() == gex::IntercomPartner::Fahrgast)
			{
				Line += FString::Printf(TEXT(":  NOTRUF Zug %d, Abteil %d"), Sim->GetEmergencyTrain() + 1, Sim->GetEmergencyCompartment());
			}
			else if (St != gex::IntercomState::Ruhe)
			{
				Line += FString::Printf(TEXT(":  %s"), UTF8_TO_TCHAR(gex::ToText(Sim->GetIntercomPartner())));
			}
			return FText::FromString(Line);
		});
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("CallBerg", "RUF LEITSTAND"),
			SimCall([](gex::FunicularSim& Sim) { Sim.IntercomCall(gex::IntercomPartner::Leitstand); }),
			TAttribute<FSlateColor>(FSlateColor(ButtonGray)))
	];
	Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("CallTal", "RUF TALSTATION"),
			SimCall([](gex::FunicularSim& Sim) { Sim.IntercomCall(gex::IntercomPartner::Talstation); }),
			TAttribute<FSlateColor>(FSlateColor(ButtonGray)))
	];
	Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("Answer", "ANNEHMEN"), SimCall([](gex::FunicularSim& Sim) { Sim.IntercomAnswer(); }),
			TAttribute<FSlateColor>::CreateLambda([this]()
			{
				const gex::FunicularSim* Sim = GetSim();
				const bool bRing = Sim && Sim->GetIntercomState() == gex::IntercomState::Eingehend;
				return FSlateColor(bRing && FMath::Fmod(FPlatformTime::Seconds(), 0.8) < 0.4 ? FLinearColor(0.1f, 0.6f, 0.15f) : ButtonGray);
			}))
	];
	Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("HangUp", "BEENDEN"), SimCall([](gex::FunicularSim& Sim) { Sim.IntercomHangUp(); }),
			TAttribute<FSlateColor>(FSlateColor(ButtonGray)))
	];
	return MakeSection(LOCTEXT("Intercom", "GEGENSPRECHANLAGE"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f, 0.0f, 2.0f, 3.0f)[Status]
		+ SVerticalBox::Slot().AutoHeight()[Row]);
}

TSharedRef<SWidget> SGEControlPanel::BuildSwitches()
{
	using namespace GEPanel;
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	TSharedPtr<SHorizontalBox> Row;
	const int32 Count = static_cast<int32>(gex::CabSwitch::Count);
	for (int32 Index = 0; Index <= Count; ++Index)
	{
		if (Index % 3 == 0)
		{
			Row = SNew(SHorizontalBox);
			Box->AddSlot().AutoHeight()[Row.ToSharedRef()];
		}
		if (Index == Count)
		{
			// letzte Zelle: Bremsprobe
			Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
			[
				MakeButton(LOCTEXT("BrakeTest", "BREMSPROBE"),
					[this]()
					{
						if (gex::FunicularSim* Sim = GetSim())
						{
							Sim->StartBrakeTest();
						}
					},
					TAttribute<FSlateColor>::CreateLambda([this]()
					{
						const gex::FunicularSim* Sim = GetSim();
						return FSlateColor(Sim && Sim->IsBrakeTestRunning() ? LampYellow : ButtonGray);
					}))
			];
			continue;
		}
		const gex::CabSwitch Which = static_cast<gex::CabSwitch>(Index);
		Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
		[
			MakeButton(TAttribute<FText>::CreateLambda([this, Which]()
				{
					const gex::FunicularSim* Sim = GetSim();
					// Kurzformen, damit die Beschriftung in die Taste passt
					static const TCHAR* Short[] = {TEXT("Antrieb"), TEXT("Türfreigabe"), TEXT("Licht FG"), TEXT("Licht Kabine"),
						TEXT("Scheinwerfer"), TEXT("Heizung"), TEXT("Lautspr. FG"), TEXT("Ladeschiene")};
					FString Pos = Sim ? UTF8_TO_TCHAR(gex::SwitchPositionText(Which, Sim->GetSwitch(Which))) : TEXT("");
					Pos = Pos.Replace(TEXT("Abblendlicht"), TEXT("Abblend")).Replace(TEXT("Fernlicht"), TEXT("Fern"))
							  .Replace(TEXT("Automatik"), TEXT("Auto"));
					const int32 I = static_cast<int32>(Which);
					return FText::FromString(FString::Printf(TEXT("%s: %s"), I < UE_ARRAY_COUNT(Short) ? Short[I] : TEXT("?"), *Pos));
				}),
				[this, Which]()
				{
					if (gex::FunicularSim* Sim = GetSim())
					{
						Sim->ToggleSwitch(Which);
					}
				},
				TAttribute<FSlateColor>::CreateLambda([this, Which]()
				{
					const gex::FunicularSim* Sim = GetSim();
					return FSlateColor(Sim && Sim->GetSwitch(Which) > 0 ? FLinearColor(0.12f, 0.32f, 0.5f) : ButtonGray);
				}))
		];
	}
	return MakeSection(LOCTEXT("Switches", "SCHALTER  (Klick = umschalten)"), Box);
}

TSharedRef<SWidget> SGEControlPanel::BuildTraining()
{
	using namespace GEPanel;
	TSharedRef<SVerticalBox> Box = SNew(SVerticalBox);
	TSharedPtr<SHorizontalBox> Row;
	for (int32 Index = 0; Index < static_cast<int32>(gex::TrainingFault::Count); ++Index)
	{
		if (Index % 3 == 0)
		{
			Row = SNew(SHorizontalBox);
			Box->AddSlot().AutoHeight()[Row.ToSharedRef()];
		}
		const gex::TrainingFault Fault = static_cast<gex::TrainingFault>(Index);
		Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
		[
			MakeButton(Utf8(gex::ToText(Fault)),
				[this, Fault]()
				{
					if (gex::FunicularSim* Sim = GetSim())
					{
						Sim->SetTrainingFault(Fault, !Sim->IsTrainingFaultActive(Fault));
					}
				},
				TAttribute<FSlateColor>::CreateLambda([this, Fault]()
				{
					const gex::FunicularSim* Sim = GetSim();
					return FSlateColor(Sim && Sim->IsTrainingFaultActive(Fault) ? FLinearColor(0.85f, 0.25f, 0.05f) : ButtonGray);
				}))
		];
	}
	return MakeSection(LOCTEXT("Training", "ÜBUNGSFEHLER  (Klick = einspielen / beheben)"), Box);
}

TSharedRef<SWidget> SGEControlPanel::BuildLog()
{
	using namespace GEPanel;
	return MakeSection(LOCTEXT("Log", "STÖRPROTOKOLL  (neueste oben)"),
		SNew(STextBlock)
		.Font(Font(8))
		.ColorAndOpacity(TextColor)
		.Text_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			if (!Sim)
			{
				return FText::GetEmpty();
			}
			const std::deque<gex::LogEntry>& Log = Sim->GetFaults().Log();
			FString Lines;
			int32 Shown = 0;
			for (auto It = Log.rbegin(); It != Log.rend() && Shown < 16; ++It, ++Shown)
			{
				const FString Code = It->Code > 0 ? FString::Printf(TEXT("F%d"), It->Code) : FString(TEXT("    "));
				Lines += FString::Printf(TEXT("%s  %s  %-5s  %s\n"), *TimeString(It->Time), *Code,
					UTF8_TO_TCHAR(It->Event.c_str()), UTF8_TO_TCHAR(It->Text.c_str()));
			}
			return FText::FromString(Lines.TrimEnd());
		}));
}

TSharedRef<SWidget> SGEControlPanel::BuildSimulation()
{
	using namespace GEPanel;
	TSharedRef<SHorizontalBox> Row = SNew(SHorizontalBox);
	const float Scales[] = {1.0f, 5.0f, 20.0f};
	for (const float Scale : Scales)
	{
		Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
		[
			MakeButton(FText::FromString(FString::Printf(TEXT("Zeit x%.0f"), Scale)),
				[this, Scale]()
				{
					if (Railway.IsValid())
					{
						Railway->TimeScale = Scale;
					}
				},
				TAttribute<FSlateColor>::CreateLambda([this, Scale]()
				{
					return FSlateColor(Railway.IsValid() && FMath::IsNearlyEqual(Railway->TimeScale, Scale) ? LampBlue : ButtonGray);
				}))
		];
	}
	Row->AddSlot().FillWidth(1.6f).Padding(2.0f)
	[
		MakeButton(TAttribute<FText>::CreateLambda([this]()
			{
				return Controller.IsValid() ? Controller->GetCameraName() : FText::GetEmpty();
			}),
			[this]()
			{
				if (Controller.IsValid())
				{
					Controller->CycleCamera();
				}
			},
			TAttribute<FSlateColor>(FSlateColor(FLinearColor(0.2f, 0.3f, 0.45f))))
	];
	Row->AddSlot().FillWidth(1.0f).Padding(2.0f)
	[
		MakeButton(LOCTEXT("Reset", "Neustart"),
			[this]()
			{
				if (gex::FunicularSim* Sim = GetSim())
				{
					Sim->Reset();
				}
			},
			TAttribute<FSlateColor>(FSlateColor(FLinearColor(0.3f, 0.2f, 0.2f))))
	];
	TSharedRef<SWidget> Clock = SNew(STextBlock)
		.Font(Font(8))
		.ColorAndOpacity(DimText)
		.Text_Lambda([this]()
		{
			const gex::FunicularSim* Sim = GetSim();
			return Sim ? FText::FromString(FString::Printf(TEXT("Simulationszeit %s"), *TimeString(Sim->GetTime()))) : FText::GetEmpty();
		});
	return MakeSection(LOCTEXT("Sim", "SIMULATION"),
		SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight()[Row]
		+ SVerticalBox::Slot().AutoHeight().Padding(2.0f, 3.0f)[Clock]);
}

#undef LOCTEXT_NAMESPACE
