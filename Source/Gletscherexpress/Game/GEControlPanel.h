// Steuerpult als Slate-Oberfläche (rein in C++, keine Binär-Assets).
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SCompoundWidget.h"
#include "Widgets/SLeafWidget.h"

class AGEPlayerController;
class AGERailwayActor;

namespace gex
{
class FunicularSim;
}

/** Fahrkurvenanzeige: Plan- und Überwachungskurve über der Position, dazu der Ist-Verlauf der aktuellen Fahrt. */
class SGECurveWidget : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGECurveWidget) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AGERailwayActor>, Railway)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

private:
	TWeakObjectPtr<AGERailwayActor> Railway;
};

class SGEControlPanel : public SCompoundWidget
{
public:
	SLATE_BEGIN_ARGS(SGEControlPanel) {}
		SLATE_ARGUMENT(TWeakObjectPtr<AGERailwayActor>, Railway)
		SLATE_ARGUMENT(TWeakObjectPtr<AGEPlayerController>, Controller)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

private:
	gex::FunicularSim* GetSim() const;

	TSharedRef<SWidget> MakeSection(const FText& Title, const TSharedRef<SWidget>& Content) const;
	TSharedRef<SWidget> MakeButton(const TAttribute<FText>& Label, TFunction<void()> OnClick, const TAttribute<FSlateColor>& Color) const;
	TSharedRef<SWidget> MakeLamp(const TAttribute<FSlateColor>& Color) const;
	TSharedRef<SWidget> MakeValueRow(const FText& Label, const TAttribute<FText>& Value) const;
	TSharedRef<SWidget> MakeLampRow(const TAttribute<FSlateColor>& Color, const TAttribute<FText>& Label) const;

	TSharedRef<SWidget> BuildHeader();
	TSharedRef<SWidget> BuildModes();
	TSharedRef<SWidget> BuildCommands();
	TSharedRef<SWidget> BuildLever();
	TSharedRef<SWidget> BuildDisplays();
	TSharedRef<SWidget> BuildBrakesAndDoors();
	TSharedRef<SWidget> BuildLoad();
	TSharedRef<SWidget> BuildPermissions();
	TSharedRef<SWidget> BuildFaults();
	TSharedRef<SWidget> BuildTraining();
	TSharedRef<SWidget> BuildIntercom();
	TSharedRef<SWidget> BuildSwitches();
	TSharedRef<SWidget> BuildLog();
	TSharedRef<SWidget> BuildSimulation();

	TWeakObjectPtr<AGERailwayActor> Railway;
	TWeakObjectPtr<AGEPlayerController> Controller;
};
