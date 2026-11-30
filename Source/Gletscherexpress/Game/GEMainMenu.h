// Hauptmenü (Esc): Startpunkte (Fahrstand, Bahnsteige, Leitstand, freie Kamera), Betriebsart, Grafikstufe,
// Lautstärke und Tastenübersicht. Reine Darstellung, die Aktionen führt der PlayerController aus.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/DeclarativeSyntaxSupport.h"
#include "Widgets/SCompoundWidget.h"

enum class EGEMenuAction : uint8
{
	Resume,
	StartCab,
	WalkTal,
	WalkBerg,
	WalkLeitstand,
	FreeCamera,
	ModeAutomatik,
	ModeHalbautomatik,
	ModeHand,
	Quality0,
	Quality1,
	Quality2,
	ScenNormal,
	ScenTunnel,
	ScenNotruf,
	ScenSeil,
	ScenStop,
	Weather0,
	Weather1,
	Weather2,
	Quit
};

class SGEMainMenu : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGEMainMenu) {}
		SLATE_ARGUMENT(TFunction<void(EGEMenuAction)>, OnAction)
		SLATE_ARGUMENT(TFunction<int32()>, GetQuality)   // 0 Ultra, 1 Hoch, 2 Mittel
		SLATE_ARGUMENT(TFunction<int32()>, GetMode)      // gex::Mode als Zahl
		SLATE_ARGUMENT(TFunction<int32()>, GetWeather)   // 0 sonnig, 1 bewölkt, 2 Schneefall
		SLATE_ARGUMENT(TFunction<float()>, GetVolume)
		SLATE_ARGUMENT(TFunction<void(float)>, SetVolume)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	TFunction<void(EGEMenuAction)> OnAction;
	TFunction<int32()> GetQuality;
	TFunction<int32()> GetMode;
	TFunction<int32()> GetWeather;
	TFunction<float()> GetVolume;
	TFunction<void(float)> SetVolume;

	TSharedRef<SWidget> MakeButton(const FText& Label, EGEMenuAction Action, TFunction<bool()> IsActive = nullptr,
		float Width = 0.0f);
	TSharedRef<SWidget> MakeSection(const FText& Title, TSharedRef<SWidget> Content);
};
