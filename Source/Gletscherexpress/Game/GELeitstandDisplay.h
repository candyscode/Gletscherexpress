// Anzeigen im Leitstand der Talstation (Zustand aus dem Steuerungskern, nur Darstellung):
//  - Streckenbild: breite Wandanzeige über der Monitorwand mit Strecke, Ausweiche, beiden Zügen (Lage, Tempo,
//    Fahrgäste, Türen), Stationen (offene Türseite, Aussteigende, Wartende), Betriebsart, Störungen, Anlagenlicht.
//  - Störprotokoll: Bildschirm am Seitentisch, anstehende Störungen und die letzten Einträge des Protokolls.
// Gezeichnet in ein Render-Target (FWidgetRenderer), wie die Fahrgastanzeigen.
#pragma once

#include "CoreMinimal.h"
#include "Widgets/SLeafWidget.h"

class AGERailwayActor;

enum class EGELeitstandView : uint8
{
	Streckenbild,
	Stoerprotokoll
};

class SGELeitstandDisplay : public SLeafWidget
{
public:
	SLATE_BEGIN_ARGS(SGELeitstandDisplay)
		: _View(EGELeitstandView::Streckenbild)
	{}
		SLATE_ARGUMENT(TWeakObjectPtr<AGERailwayActor>, Railway)
		SLATE_ARGUMENT(EGELeitstandView, View)
	SLATE_END_ARGS()

	void Construct(const FArguments& InArgs);

	virtual int32 OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle,
		bool bParentEnabled) const override;
	virtual FVector2D ComputeDesiredSize(float LayoutScaleMultiplier) const override;

	/** Basisgröße je Ansicht (Pixel des Render-Targets). */
	static FIntPoint BaseSize(EGELeitstandView View)
	{
		return View == EGELeitstandView::Streckenbild ? FIntPoint(2048, 340) : FIntPoint(1024, 614);
	}

private:
	TWeakObjectPtr<AGERailwayActor> Railway;
	EGELeitstandView View = EGELeitstandView::Streckenbild;
};
