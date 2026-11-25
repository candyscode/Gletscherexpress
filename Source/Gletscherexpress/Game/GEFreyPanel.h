// Nachbau des FREY-Touchpanels im Kommandostand (Bedienstelle im Fahrzeug).
// Wird einmal als Bildschirm im Fahrstand (Render-Target) und einmal als bedienbare Großansicht gezeichnet.
#pragma once

#include "CoreMinimal.h"
#include "Brushes/SlateRoundedBoxBrush.h"
#include "Widgets/SLeafWidget.h"

class AGERailwayActor;

namespace gex
{
class FunicularSim;
}

class SGEFreyPanel : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGEFreyPanel)
		: _Interactive(false)
		, _Vehicle(0)
	{}
		SLATE_ARGUMENT(TWeakObjectPtr<AGERailwayActor>, Railway)
		SLATE_ARGUMENT(bool, Interactive)
		SLATE_ARGUMENT(int32, Vehicle)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;
	virtual FReply OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent) override;

	/** Tippen auf das Panel in Basiskoordinaten (1280 x 800), z. B. vom 3D-Bildschirm im Fahrstand. */
	void ClickAt(const FVector2f& BasePos);

	static constexpr float BaseWidth = 1280.0f;
	static constexpr float BaseHeight = 800.0f;

private:
	struct FPainter;

	gex::FunicularSim* GetSim() const;
	void PaintMain(FPainter& Pt, const gex::FunicularSim& Sim) const;
	void PaintFaults(FPainter& Pt, const gex::FunicularSim& Sim) const;
	void PaintVehicle(FPainter& Pt, const gex::FunicularSim& Sim) const;
	void PaintEnergy(FPainter& Pt, const gex::FunicularSim& Sim) const;
	void PaintBrakes(FPainter& Pt, const gex::FunicularSim& Sim) const;
	void PaintNavigation(FPainter& Pt) const;

	TWeakObjectPtr<AGERailwayActor> Railway;
	bool bInteractive = false;
	int32 Vehicle = 0;
	int32 Page = 0;

	FSlateRoundedBoxBrush RoundBrush{FLinearColor::White, 10.0f};
	FSlateRoundedBoxBrush ButtonBrush{FLinearColor::White, 12.0f, FLinearColor(0.35f, 0.36f, 0.38f), 2.0f};
	FSlateRoundedBoxBrush LampBrush{FLinearColor::White, 15.0f, FLinearColor(0.2f, 0.2f, 0.2f), 2.0f};
	FSlateRoundedBoxBrush FrameBrush{FLinearColor::Transparent, 6.0f, FLinearColor(0.55f, 0.56f, 0.58f), 2.0f};
};
