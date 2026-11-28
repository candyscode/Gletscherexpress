// Fahrgastanzeige in den Abteilen (Bildschirm unter der Decke): Willkommen, Höhe während der Fahrt, nächster Halt,
// Abschied ("Schönen Skitag!" / "Gute Heimreise!"), Betriebshalt. Zustand kommt aus dem Steuerungskern
// (FunicularSim::GetInfoScreen), hier nur die Darstellung. Gezeichnet in ein Render-Target je Zug (1280 x 720).
#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SLeafWidget.h"

class AGERailwayActor;

class SGEInfoDisplay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGEInfoDisplay)
		: _Train(0)
	{}
		SLATE_ARGUMENT(TWeakObjectPtr<AGERailwayActor>, Railway)
		SLATE_ARGUMENT(int32, Train)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

	static constexpr float BaseWidth = 1280.0f;
	static constexpr float BaseHeight = 720.0f;

private:
	TWeakObjectPtr<AGERailwayActor> Railway;
	int32 Train = 0;
	FSlateRoundedBoxBrush CardBrush{FLinearColor::White, 22.0f};
	FSlateRoundedBoxBrush PillBrush{FLinearColor::White, 9.0f};
};
