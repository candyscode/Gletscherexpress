#include "Game/GEInfoDisplay.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/GERailwayActor.h"
#include "Rendering/DrawElements.h"
#include "SimCore/FunicularSim.h"
#include "Styling/CoreStyle.h"

namespace
{
const FLinearColor White(1.0f, 1.0f, 1.0f);
const FLinearColor Soft(0.82f, 0.88f, 0.95f);
const FLinearColor Accent(1.0f, 0.55f, 0.18f);         // warmes Orange wie die Lichtbänder im Zug
const FLinearColor Alarm(1.0f, 0.22f, 0.16f);

/** Zeichenhilfe in Basiskoordinaten (1280 x 720). */
struct FPaint
{
	const FGeometry& Geo;
	FSlateWindowElementList& Out;
	int32 Layer;
	float Scale;
	FVector2f Origin;

	FPaintGeometry At(float X, float Y, float W, float H) const
	{
		return Geo.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(Scale, Origin + FVector2f(X, Y) * Scale));
	}
	void Rect(float X, float Y, float W, float H, const FLinearColor& C, int32 Dl = 0,
		const FSlateBrush* Brush = FCoreStyle::Get().GetBrush("WhiteBrush")) const
	{
		FSlateDrawElement::MakeBox(Out, Layer + Dl, At(X, Y, W, H), Brush, ESlateDrawEffect::None, C);
	}
	static FSlateFontInfo Font(int32 Size, bool bBold)
	{
		return FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
	}
	static float Width(const FString& S, const FSlateFontInfo& F)
	{
		return FSlateApplication::IsInitialized()
			? static_cast<float>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F).X)
			: S.Len() * F.Size * 0.55f;
	}
	/** Text; Align 0 = links ab X, 1 = zentriert um X, 2 = rechtsbündig bis X. */
	void Text(float X, float Y, const FString& S, int32 Size, const FLinearColor& C, bool bBold = true, int32 Align = 0,
		int32 Dl = 6) const
	{
		const FSlateFontInfo F = Font(Size, bBold);
		const float W = Width(S, F);
		const float X0 = Align == 1 ? X - 0.5f * W : (Align == 2 ? X - W : X);
		// leichter Schatten für Lesbarkeit auf dem Bergbild
		FSlateDrawElement::MakeText(Out, Layer + Dl - 1, At(X0 + 2.0f, Y + 2.0f, W + 8.0f, Size * 1.6f), S, F,
			ESlateDrawEffect::None, FLinearColor(0.0f, 0.0f, 0.0f, 0.45f * C.A));
		FSlateDrawElement::MakeText(Out, Layer + Dl, At(X0, Y, W + 8.0f, Size * 1.6f), S, F, ESlateDrawEffect::None, C);
	}
};

FString Thousands(int32 V)
{
	return V >= 1000 ? FString::Printf(TEXT("%d.%03d"), V / 1000, V % 1000) : FString::FromInt(V);
}

FString StationName(int32 Station)
{
	return Station == 1 ? TEXT("Pitztaler Gletscher") : TEXT("Mittelberg");
}

/** Bergsilhouette (Kammlinie) aus überlagerten Sinuswellen, deterministisch je Ebene. */
float Ridge(float X, int32 Layer)
{
	const float L = static_cast<float>(Layer);
	return 0.45f * FMath::Sin(X * (0.0042f + 0.0011f * L) + 1.3f * L) + 0.30f * FMath::Sin(X * (0.011f + 0.002f * L) + 0.7f)
		+ 0.18f * FMath::Sin(X * (0.027f + 0.004f * L) + 2.1f * L) + 0.07f * FMath::Sin(X * 0.071f + L);
}

void PaintBackground(const FPaint& P)
{
	const float W = SGEInfoDisplay::BaseWidth;
	const float H = SGEInfoDisplay::BaseHeight;
	// Himmel: Verlauf tiefblau -> hell am Horizont
	const int32 Bands = 48;
	for (int32 I = 0; I < Bands; ++I)
	{
		const float T = static_cast<float>(I) / (Bands - 1);
		const FLinearColor C = FLinearColor::LerpUsingHSV(FLinearColor(0.02f, 0.10f, 0.32f), FLinearColor(0.55f, 0.74f, 0.92f), T);
		P.Rect(0.0f, H * 0.62f * T, W, H * 0.62f / Bands + 1.0f, C, 0);
	}
	P.Rect(0.0f, H * 0.62f, W, H * 0.38f, FLinearColor(0.55f, 0.74f, 0.92f), 0);
	// drei Bergketten: hinten bläulich mit Schnee, vorn verschneit mit Felsschatten
	struct FLayerDef { float Base; float Amp; FLinearColor Rock; FLinearColor Snow; float SnowLine; };
	const FLayerDef Defs[] = {
		{H * 0.50f, 110.0f, FLinearColor(0.42f, 0.52f, 0.66f), FLinearColor(0.86f, 0.91f, 0.97f), 0.55f},
		{H * 0.62f, 95.0f, FLinearColor(0.30f, 0.36f, 0.45f), FLinearColor(0.93f, 0.95f, 0.98f), 0.45f},
		{H * 0.78f, 70.0f, FLinearColor(0.80f, 0.85f, 0.90f), FLinearColor(0.97f, 0.98f, 1.0f), 1.0f},
	};
	const float Step = 4.0f;
	for (int32 L = 0; L < 3; ++L)
	{
		const FLayerDef& D = Defs[L];
		for (float X = 0.0f; X < W; X += Step)
		{
			const float Top = D.Base - D.Amp * Ridge(X + 300.0f * L, L);
			const float Hgt = H - Top;
			const float SnowH = Hgt * (L == 2 ? 1.0f : 0.22f + 0.1f * FMath::Sin(X * 0.03f + L));
			P.Rect(X, Top, Step + 0.5f, Hgt, D.Rock, 1 + L);
			P.Rect(X, Top, Step + 0.5f, FMath::Min(SnowH, Hgt), D.Snow, 1 + L);
			// Schattenseite (Hangneigung nach rechts fallend)
			const float Slope = Ridge(X + Step + 300.0f * L, L) - Ridge(X + 300.0f * L, L);
			if (Slope < 0.0f && L < 2)
			{
				P.Rect(X, Top, Step + 0.5f, FMath::Min(SnowH, Hgt), FLinearColor(0.0f, 0.05f, 0.15f, 0.18f), 1 + L);
			}
		}
	}
}
}

void SGEInfoDisplay::Construct(const FArguments& InArgs)
{
	Railway = InArgs._Railway;
	Train = InArgs._Train;
}

FVector2D SGEInfoDisplay::ComputeDesiredSize(float) const
{
	return FVector2D(BaseWidth, BaseHeight);
}

int32 SGEInfoDisplay::OnPaint(const FPaintArgs&, const FGeometry& Geo, const FSlateRect&, FSlateWindowElementList& Out,
	int32 LayerId, const FWidgetStyle&, bool) const
{
	const FVector2f Size = Geo.GetLocalSize();
	const float Scale = FMath::Min(Size.X / BaseWidth, Size.Y / BaseHeight);
	const FPaint P{Geo, Out, LayerId, Scale, FVector2f((Size.X - BaseWidth * Scale) * 0.5f, (Size.Y - BaseHeight * Scale) * 0.5f)};
	PaintBackground(P);
	const AGERailwayActor* Rail = Railway.Get();
	if (!Rail)
	{
		return LayerId + 10;
	}
	const gex::FunicularSim& Sim = const_cast<AGERailwayActor*>(Rail)->GetSim();
	const gex::Params& Pr = Sim.GetParams();
	const gex::InfoScreen State = Sim.GetInfoScreen(Train);
	const int32 Dest = Sim.GetTrainDestination(Train);
	const bool bUp = Dest == 1;
	const int32 DestAlt = FMath::RoundToInt(Pr.AltitudeTal + (bUp ? Pr.HeightDiff : 0.0));
	// Ausstiegsseite am Ziel, in Fahrtrichtung gesehen (Türseiten sind bergwärts definiert)
	const bool bExitLeftUphill = gex::FunicularSim::ExitSide(Dest) == gex::DoorSide::Links;
	const bool bExitLeft = bUp ? bExitLeftUphill : !bExitLeftUphill;
	const FString ExitText = bExitLeft ? TEXT("◀  Ausstieg links") : TEXT("Ausstieg rechts  ▶");
	const bool bEntryLeftUphill = gex::FunicularSim::EntrySide(1 - Dest) == gex::DoorSide::Links;
	const bool bEntryLeft = bUp ? bEntryLeftUphill : !bEntryLeftUphill;

	// Kopfzeile: Logo, Uhrzeit, Datum
	const float W = BaseWidth;
	P.Rect(0.0f, 0.0f, W, 78.0f, FLinearColor(0.01f, 0.015f, 0.03f, 0.72f), 4);
	P.Rect(0.0f, 78.0f, W, 4.0f, Accent, 4);
	P.Text(40.0f, 14.0f, TEXT("GLETSCHEREXPRESS"), 30, White, true, 0);
	P.Text(42.0f, 52.0f, TEXT("Pitztaler Gletscherbahn"), 13, Soft, false, 0);
	const FDateTime Now = FDateTime::Now();
	static const TCHAR* Days[] = {TEXT("Mo"), TEXT("Di"), TEXT("Mi"), TEXT("Do"), TEXT("Fr"), TEXT("Sa"), TEXT("So")};
	// Uhrzeit des Simulationstags (läuft mit dem Zeitraffer, Fahrgastandrang hängt daran), Datum vom Rechner
	const int32 Tod = static_cast<int32>(Sim.GetTimeOfDay()) % 86400;
	P.Text(W - 40.0f, 10.0f, FString::Printf(TEXT("%02d:%02d"), Tod / 3600, (Tod / 60) % 60), 34, White, true, 2);
	P.Text(W - 40.0f, 54.0f, FString::Printf(TEXT("%s, %02d.%02d.%04d"), Days[static_cast<int32>(Now.GetDayOfWeek())],
		Now.GetDay(), Now.GetMonth(), Now.GetYear()), 12, Soft, false, 2);

	// Karte
	const float Cx0 = 110.0f, Cy0 = 128.0f, Cw = W - 220.0f, Ch = 440.0f;
	const float Mid = W * 0.5f;
	FLinearColor CardCol(0.01f, 0.02f, 0.045f, 0.80f);
	if (State == gex::InfoScreen::Notruf)
	{
		CardCol = FLinearColor(0.25f, 0.01f, 0.01f, 0.78f);
	}
	P.Rect(Cx0, Cy0, Cw, Ch, CardCol, 5, &CardBrush);

	auto DestLine = [&]()
	{
		return FString::Printf(TEXT("%s  ·  %s m"), *StationName(Dest), *Thousands(DestAlt));
	};

	switch (State)
	{
	case gex::InfoScreen::Willkommen:
	{
		P.Text(Mid, Cy0 + 54.0f, TEXT("Herzlich Willkommen!"), 60, White, true, 1);
		P.Text(Mid, Cy0 + 150.0f, TEXT("im Gletscherexpress"), 30, Soft, false, 1);
		P.Rect(Mid - 160.0f, Cy0 + 214.0f, 320.0f, 3.0f, Accent, 6);
		P.Text(Mid, Cy0 + 240.0f, bUp ? TEXT("Fahrt zum Pitztaler Gletscher") : TEXT("Fahrt nach Mittelberg"), 34, White, true, 1);
		P.Text(Mid, Cy0 + 300.0f, FString::Printf(TEXT("%s m  ·  Fahrzeit ca. %d Minuten"), *Thousands(DestAlt),
			FMath::Max(1, FMath::RoundToInt(Pr.TrackLength / Pr.VService / 60.0 + 1.0))), 22, Soft, false, 1);
		const bool bAtStation = Sim.StationOfTrain(Train) >= 0;
		if (bAtStation)
		{
			P.Text(Mid, Cy0 + 360.0f, bEntryLeft ? TEXT("Einstieg links  ·  Bitte zügig einsteigen")
				: TEXT("Einstieg rechts  ·  Bitte zügig einsteigen"), 20, Accent, true, 1);
		}
		break;
	}
	case gex::InfoScreen::Fahrt:
	{
		const int32 Alt = FMath::RoundToInt(Sim.GetTrainAltitude(Train));
		P.Text(Cx0 + 60.0f, Cy0 + 40.0f, TEXT("Aktuelle Höhe"), 22, Soft, false, 0);
		P.Text(Cx0 + 56.0f, Cy0 + 74.0f, FString::Printf(TEXT("%s m"), *Thousands(Alt)), 96, White, true, 0);
		P.Text(Cx0 + 62.0f, Cy0 + 214.0f, TEXT("über dem Meer"), 18, Soft, false, 0);
		const float Rx = Cx0 + Cw - 60.0f;
		P.Text(Rx, Cy0 + 44.0f, FString::Printf(TEXT("%d km/h"), FMath::RoundToInt(FMath::Abs(Sim.GetVelocity()) * 3.6)),
			40, White, true, 2);
		P.Text(Rx, Cy0 + 98.0f, TEXT("Geschwindigkeit"), 16, Soft, false, 2);
		const int32 Rest = FMath::RoundToInt(Sim.GetTimeToArrival());
		P.Text(Rx, Cy0 + 140.0f, FString::Printf(TEXT("%d:%02d min"), Rest / 60, Rest % 60), 40, White, true, 2);
		P.Text(Rx, Cy0 + 194.0f, FString::Printf(TEXT("bis %s"), *StationName(Dest)), 16, Soft, false, 2);
		// Streckenband Tal -> Berg mit Zugsymbol
		const float Bx0 = Cx0 + 90.0f, Bx1 = Cx0 + Cw - 90.0f, By = Cy0 + 330.0f;
		P.Rect(Bx0, By - 3.0f, Bx1 - Bx0, 6.0f, FLinearColor(1.0f, 1.0f, 1.0f, 0.35f), 6, &PillBrush);
		const float Frac = static_cast<float>(FMath::Clamp(Sim.GetTrainPosition(Train) / Pr.TrackLength, 0.0, 1.0));
		const float Tx = FMath::Lerp(Bx0, Bx1, Frac);
		const float Done0 = bUp ? Bx0 : Tx, Done1 = bUp ? Tx : Bx1;
		P.Rect(Done0, By - 3.0f, Done1 - Done0, 6.0f, Accent, 7, &PillBrush);
		for (const float Sx : {Bx0, Bx1})
		{
			P.Rect(Sx - 9.0f, By - 9.0f, 18.0f, 18.0f, White, 8, &PillBrush);
		}
		P.Rect(Tx - 22.0f, By - 13.0f, 44.0f, 26.0f, Accent, 9, &PillBrush);
		P.Rect(Tx - 15.0f, By - 7.0f, 30.0f, 8.0f, FLinearColor(1.0f, 1.0f, 1.0f, 0.85f), 10);
		P.Text(Bx0, By + 22.0f, TEXT("Mittelberg"), 18, White, true, 1);
		P.Text(Bx0, By + 50.0f, FString::Printf(TEXT("%s m"), *Thousands(FMath::RoundToInt(Pr.AltitudeTal))), 14, Soft, false, 1);
		P.Text(Bx1, By + 22.0f, TEXT("Pitztaler Gletscher"), 18, White, true, 1);
		P.Text(Bx1, By + 50.0f, FString::Printf(TEXT("%s m"), *Thousands(FMath::RoundToInt(Pr.AltitudeTal + Pr.HeightDiff))), 14,
			Soft, false, 1);
		break;
	}
	case gex::InfoScreen::Ankunft:
		P.Text(Mid, Cy0 + 60.0f, TEXT("Nächster Halt"), 30, Soft, false, 1);
		P.Text(Mid, Cy0 + 120.0f, StationName(Dest), 66, White, true, 1);
		P.Text(Mid, Cy0 + 216.0f, FString::Printf(TEXT("%s m"), *Thousands(DestAlt)), 26, Soft, false, 1);
		P.Rect(Mid - 160.0f, Cy0 + 280.0f, 320.0f, 3.0f, Accent, 6);
		P.Text(Mid, Cy0 + 310.0f, ExitText, 36, Accent, true, 1);
		break;
	case gex::InfoScreen::Aussteigen:
		{
			const int32 Here = Sim.StationOfTrain(Train);
			const bool bBerg = Here == 1;
			const bool bLeftHere = (gex::FunicularSim::ExitSide(Here) == gex::DoorSide::Links) == bBerg;
			if (bBerg)
			{
				P.Text(Mid, Cy0 + 50.0f, TEXT("Willkommen am Pitztaler Gletscher"), 44, White, true, 1);
				P.Text(Mid, Cy0 + 130.0f, TEXT("2.840 m"), 26, Soft, false, 1);
				P.Text(Mid, Cy0 + 196.0f, TEXT("Wir wünschen einen schönen Skitag!"), 46, Accent, true, 1);
			}
			else
			{
				P.Text(Mid, Cy0 + 50.0f, TEXT("Mittelberg"), 56, White, true, 1);
				P.Text(Mid, Cy0 + 130.0f, TEXT("1.740 m  ·  Talstation"), 26, Soft, false, 1);
				P.Text(Mid, Cy0 + 196.0f, TEXT("Gute Heimreise!"), 56, Accent, true, 1);
			}
			P.Text(Mid, Cy0 + 320.0f, bLeftHere ? TEXT("◀  Ausstieg links") : TEXT("Ausstieg rechts  ▶"), 30, White, true, 1);
			P.Text(Mid, Cy0 + 372.0f, TEXT("Bitte nichts im Zug vergessen"), 18, Soft, false, 1);
		}
		break;
	case gex::InfoScreen::Betriebshalt:
		P.Text(Mid, Cy0 + 70.0f, TEXT("Kurzer Betriebshalt"), 56, White, true, 1);
		P.Text(Mid, Cy0 + 170.0f, TEXT("Die Fahrt wird in Kürze fortgesetzt."), 30, Soft, false, 1);
		P.Text(Mid, Cy0 + 240.0f, TEXT("Bitte bewahren Sie Ruhe und bleiben Sie im Fahrzeug."), 22, Soft, false, 1);
		P.Text(Mid, Cy0 + 320.0f, FString::Printf(TEXT("Höhe %s m"), *Thousands(FMath::RoundToInt(Sim.GetTrainAltitude(Train)))),
			22, Accent, true, 1);
		break;
	case gex::InfoScreen::Notruf:
		P.Text(Mid, Cy0 + 80.0f, TEXT("Notruf aktiv"), 64, Alarm, true, 1);
		P.Text(Mid, Cy0 + 190.0f, TEXT("Sie sind mit dem Leitstand verbunden."), 30, White, false, 1);
		P.Text(Mid, Cy0 + 260.0f, TEXT("Bitte bleiben Sie ruhig und folgen Sie den Anweisungen."), 22, Soft, false, 1);
		break;
	case gex::InfoScreen::Sonderfahrt:
		P.Text(Mid, Cy0 + 110.0f, TEXT("Sonderfahrt"), 64, White, true, 1);
		P.Text(Mid, Cy0 + 220.0f, TEXT("Kein Fahrgastbetrieb"), 30, Soft, false, 1);
		break;
	}

	// Fußzeile mit Hinweisen
	const float Fy = BaseHeight - 64.0f;
	P.Rect(0.0f, Fy, W, 64.0f, FLinearColor(0.01f, 0.015f, 0.03f, 0.72f), 4);
	const FString Hint = State == gex::InfoScreen::Fahrt || State == gex::InfoScreen::Willkommen
		? TEXT("Bitte festhalten  ·  Ski und Stöcke senkrecht halten  ·  Notruf an jeder Tür")
		: TEXT("Pitztaler Gletscher  ·  Tirols höchstes Skigebiet  ·  Gletscherexpress 3.786 m");
	P.Text(Mid, Fy + 18.0f, Hint, 18, Soft, false, 1);
	return LayerId + 20;
}
