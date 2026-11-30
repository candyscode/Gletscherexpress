#include "Game/GEMainMenu.h"

#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

#define LOCTEXT_NAMESPACE "GEMainMenu"

namespace
{
const FLinearColor CardBg(0.035f, 0.045f, 0.06f, 0.94f);
const FLinearColor Accent(1.0f, 0.55f, 0.18f);
const FLinearColor TextCol(0.9f, 0.93f, 0.97f);
const FLinearColor Dim(0.58f, 0.64f, 0.72f);
const FLinearColor ButtonCol(0.16f, 0.19f, 0.24f);
const FLinearColor ButtonActive(0.85f, 0.42f, 0.10f);

FSlateFontInfo Font(int32 Size, bool bBold = false)
{
	return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
}
}

TSharedRef<SWidget> SGEMainMenu::MakeButton(const FText& Label, EGEMenuAction Action, TFunction<bool()> IsActive, float Width)
{
	TSharedRef<SWidget> Button = SNew(SButton)
		.ButtonColorAndOpacity_Lambda([IsActive]() { return FSlateColor(IsActive && IsActive() ? ButtonActive : ButtonCol); })
		.ContentPadding(FMargin(14.0f, 9.0f))
		.HAlign(HAlign_Center)
		.OnClicked_Lambda([this, Action]()
		{
			if (OnAction)
			{
				OnAction(Action);
			}
			return FReply::Handled();
		})
		[
			SNew(STextBlock).Text(Label).Font(Font(13, true)).ColorAndOpacity(FLinearColor::White)
		];
	if (Width > 0.0f)
	{
		return SNew(SBox).WidthOverride(Width)[Button];
	}
	return Button;
}

TSharedRef<SWidget> SGEMainMenu::MakeSection(const FText& Title, TSharedRef<SWidget> Content)
{
	return SNew(SVerticalBox)
		+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 14.0f, 0.0f, 6.0f)
		[
			SNew(STextBlock).Text(Title).Font(Font(11, true)).ColorAndOpacity(Accent)
		]
		+ SVerticalBox::Slot().AutoHeight()[Content];
}

void SGEMainMenu::Construct(const FArguments& InArgs)
{
	OnAction = InArgs._OnAction;
	GetQuality = InArgs._GetQuality;
	GetMode = InArgs._GetMode;
	GetWeather = InArgs._GetWeather;
	GetVolume = InArgs._GetVolume;
	SetVolume = InArgs._SetVolume;

	auto Row = [](std::initializer_list<TSharedRef<SWidget>> Items)
	{
		TSharedRef<SHorizontalBox> Box = SNew(SHorizontalBox);
		for (const TSharedRef<SWidget>& W : Items)
		{
			Box->AddSlot().AutoWidth().VAlign(VAlign_Center).Padding(0.0f, 0.0f, 8.0f, 0.0f)[W];
		}
		return Box;
	};
	auto Quality = [this](int32 Q) { return [this, Q]() { return GetQuality && GetQuality() == Q; }; };
	auto ModeIs = [this](int32 M) { return [this, M]() { return GetMode && GetMode() == M; }; };
	auto WeatherIs = [this](int32 W) { return [this, W]() { return GetWeather && GetWeather() == W; }; };

	const FText Keys = FText::FromString(TEXT(
		"Zu Fuß:  W A S D gehen · Maus (rechte Taste) umsehen · Leertaste springen · E einsteigen / Platz nehmen\n"
		"Linksklick: Taster im Pult, Klinke der Fahrertür, Tor zur Maschinenhalle\n"
		"1 Bahnsteig Tal · 2 Bahnsteig Berg · 3 Ausgangsstollen · 4 Parkplatz Tal · 5 Maschinenraum · 6 Leitstand\n"
		"Im Fahrstand:  W / S Langsamfahrschalter · V oder Mausrad vorbeugen · Bild auf/ab Sitzhöhe · E aufstehen\n"
		"Tab Steuerpult · F FREY-Touchpanel · C Kamera wechseln · H Lernmodus · F7 Grafikstufe · F10 Tonaufnahme\n"
		"Türen: FG-WECHSEL = ganzer Fahrgastwechsel · AUSSTIEG / EINSTIEG je Seite · TÜREN ZU, dann START"));

	ChildSlot
	[
		SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
		.BorderBackgroundColor(FLinearColor(0.0f, 0.0f, 0.0f, 0.45f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SBorder)
			.BorderImage(FCoreStyle::Get().GetBrush("WhiteBrush"))
			.BorderBackgroundColor(CardBg)
			.Padding(FMargin(34.0f, 26.0f))
			[
				SNew(SBox).WidthOverride(860.0f)
				[
					SNew(SVerticalBox)
					+ SVerticalBox::Slot().AutoHeight()
					[
						SNew(STextBlock).Text(LOCTEXT("Title", "GLETSCHEREXPRESS")).Font(Font(32, true)).ColorAndOpacity(TextCol)
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 2.0f, 0.0f, 4.0f)
					[
						SNew(STextBlock)
						.Text(LOCTEXT("Sub", "Standseilbahn-Simulator Pitztaler Gletscher  ·  Mittelberg 1.740 m – Gletscher 2.840 m  ·  3,8 km im Tunnel"))
						.Font(Font(12)).ColorAndOpacity(Dim)
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(LOCTEXT("Start", "STARTEN"), Row({
							MakeButton(LOCTEXT("Cab", "Im Fahrstand"), EGEMenuAction::StartCab),
							MakeButton(LOCTEXT("Tal", "Bahnsteig Tal"), EGEMenuAction::WalkTal),
							MakeButton(LOCTEXT("Berg", "Bergstation"), EGEMenuAction::WalkBerg),
							MakeButton(LOCTEXT("Ls", "Leitstand"), EGEMenuAction::WalkLeitstand),
							MakeButton(LOCTEXT("Fly", "Freie Kamera"), EGEMenuAction::FreeCamera)}))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(LOCTEXT("Scen", "ÜBUNGEN (mit Aufgaben und Bewertung, Start im Fahrstand)"), Row({
							MakeButton(LOCTEXT("S1", "Normalbetrieb"), EGEMenuAction::ScenNormal),
							MakeButton(LOCTEXT("S2", "Störung im Tunnel"), EGEMenuAction::ScenTunnel),
							MakeButton(LOCTEXT("S3", "Fahrgastnotruf"), EGEMenuAction::ScenNotruf),
							MakeButton(LOCTEXT("S4", "Seilstörung"), EGEMenuAction::ScenSeil),
							MakeButton(LOCTEXT("S0", "Übung beenden"), EGEMenuAction::ScenStop)}))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(LOCTEXT("Mode", "BETRIEBSART (nur im Stillstand)"), Row({
							MakeButton(LOCTEXT("Auto", "Automatik"), EGEMenuAction::ModeAutomatik, ModeIs(0)),
							MakeButton(LOCTEXT("Halb", "Halbautomatik"), EGEMenuAction::ModeHalbautomatik, ModeIs(1)),
							MakeButton(LOCTEXT("Hand", "Hand"), EGEMenuAction::ModeHand, ModeIs(2))}))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(LOCTEXT("Gfx", "GRAFIK"), Row({
							MakeButton(LOCTEXT("Q0", "Ultra"), EGEMenuAction::Quality0, Quality(0)),
							MakeButton(LOCTEXT("Q1", "Hoch"), EGEMenuAction::Quality1, Quality(1)),
							MakeButton(LOCTEXT("Q2", "Mittel"), EGEMenuAction::Quality2, Quality(2)),
							SNew(STextBlock).Text(LOCTEXT("GfxHint", "Ultra: Raytracing-Schatten, für Standbilder · Hoch: Standard · Mittel: für 4K"))
								.Font(Font(11)).ColorAndOpacity(Dim)}))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(LOCTEXT("Wx", "WETTER (draußen an der Bergstation und am Parkplatz)"), Row({
							MakeButton(LOCTEXT("W0", "Sonnig"), EGEMenuAction::Weather0, WeatherIs(0)),
							MakeButton(LOCTEXT("W1", "Bewölkt"), EGEMenuAction::Weather1, WeatherIs(1)),
							MakeButton(LOCTEXT("W2", "Schneefall"), EGEMenuAction::Weather2, WeatherIs(2))}))
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(LOCTEXT("Vol", "LAUTSTÄRKE"),
							SNew(SBox).WidthOverride(420.0f)
							[
								SNew(SSlider)
								.MinValue(0.0f)
								.MaxValue(1.5f)
								.Value_Lambda([this]() { return GetVolume ? GetVolume() : 1.0f; })
								.OnValueChanged_Lambda([this](float V) { if (SetVolume) { SetVolume(V); } })
							])
					]
					+ SVerticalBox::Slot().AutoHeight()
					[
						MakeSection(LOCTEXT("Keys", "TASTEN"),
							SNew(STextBlock).Text(Keys).Font(Font(11)).ColorAndOpacity(TextCol).AutoWrapText(true))
					]
					+ SVerticalBox::Slot().AutoHeight().Padding(0.0f, 22.0f, 0.0f, 0.0f)
					[
						Row({MakeButton(LOCTEXT("Resume", "Weiter  (Esc)"), EGEMenuAction::Resume),
							MakeButton(LOCTEXT("Quit", "Beenden"), EGEMenuAction::Quit)})
					]
				]
			]
		]
	];
}

#undef LOCTEXT_NAMESPACE
