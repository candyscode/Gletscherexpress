#include "Game/GELeitstandDisplay.h"

#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Game/GERailwayActor.h"
#include "Rendering/DrawElements.h"
#include "SimCore/FunicularSim.h"
#include "Styling/CoreStyle.h"

namespace
{
const FLinearColor Bg(0.035f, 0.045f, 0.06f);
const FLinearColor Panel(0.08f, 0.10f, 0.13f);
const FLinearColor Line(0.30f, 0.36f, 0.44f);
const FLinearColor Text(0.88f, 0.92f, 0.96f);
const FLinearColor Dim(0.55f, 0.62f, 0.70f);
const FLinearColor Green(0.20f, 0.85f, 0.35f);
const FLinearColor Yellow(1.0f, 0.78f, 0.10f);
const FLinearColor Red(1.0f, 0.25f, 0.18f);
const FLinearColor Train1(0.25f, 0.62f, 1.0f);
const FLinearColor Train2(1.0f, 0.58f, 0.18f);

FString U8(const char* S)
{
	return FString(UTF8_TO_TCHAR(S));
}

FString Clock(double Seconds)
{
	const int32 T = FMath::Max(0, FMath::FloorToInt(Seconds));
	return FString::Printf(TEXT("%02d:%02d:%02d"), T / 3600, (T / 60) % 60, T % 60);
}

struct FPaint
{
	const FGeometry& Geo;
	FSlateWindowElementList& Out;
	int32 Layer;
	float Scale;

	FPaintGeometry At(float X, float Y, float W, float H) const
	{
		return Geo.ToPaintGeometry(FVector2f(W, H), FSlateLayoutTransform(Scale, FVector2f(X, Y) * Scale));
	}
	void Rect(float X, float Y, float W, float H, const FLinearColor& C, int32 Dl = 1) const
	{
		FSlateDrawElement::MakeBox(Out, Layer + Dl, At(X, Y, W, H), FCoreStyle::Get().GetBrush("WhiteBrush"),
			ESlateDrawEffect::None, C);
	}
	void Lines(const TArray<FVector2f>& Pts, const FLinearColor& C, float Thick, int32 Dl = 2) const
	{
		FSlateDrawElement::MakeLines(Out, Layer + Dl, Geo.ToPaintGeometry(FVector2f(1.0f, 1.0f), FSlateLayoutTransform(Scale)),
			Pts, ESlateDrawEffect::None, C, true, Thick * Scale);
	}
	/** Align 0 = links, 1 = Mitte, 2 = rechts. */
	void Text(float X, float Y, const FString& S, int32 Size, const FLinearColor& C, bool bBold = false, int32 Align = 0) const
	{
		const FSlateFontInfo F = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		const float W = FSlateApplication::IsInitialized()
			? static_cast<float>(FSlateApplication::Get().GetRenderer()->GetFontMeasureService()->Measure(S, F).X)
			: S.Len() * Size * 0.55f;
		const float X0 = Align == 1 ? X - 0.5f * W : (Align == 2 ? X - W : X);
		FSlateDrawElement::MakeText(Out, Layer + 5, At(X0, Y, W + 8.0f, Size * 1.6f), S, F, ESlateDrawEffect::None, C);
	}
};

FString DoorText(const gex::FunicularSim& S, int32 Train, int32 Station)
{
	const gex::TrainState& Ts = S.GetTrain(Train);
	if (Ts.Door == gex::DoorState::Zu)
	{
		return TEXT("Türen zu");
	}
	const bool bExit = Ts.Side == gex::FunicularSim::ExitSide(FMath::Max(0, Station));
	return FString::Printf(TEXT("%s %s %s"), bExit ? TEXT("Ausstieg") : TEXT("Einstieg"),
		Ts.Side == gex::DoorSide::Links ? TEXT("links") : TEXT("rechts"),
		Ts.Door == gex::DoorState::Offen ? TEXT("offen") : (Ts.Door == gex::DoorState::Oeffnet ? TEXT("öffnet") : TEXT("schließt")));
}

void PaintTrack(const FPaint& P, const gex::FunicularSim& S)
{
	const gex::Params& Prm = S.GetParams();
	const FIntPoint Size = SGELeitstandDisplay::BaseSize(EGELeitstandView::Streckenbild);
	P.Rect(0, 0, Size.X, Size.Y, Bg, 0);

	// Kopfzeile: Betriebsart, Zustand, Ablauf, Störungen, Uhr
	const int32 Pending = [&S]()
	{
		int32 N = 0;
		for (const gex::FaultStatus& F : S.GetFaults().All())
		{
			N += F.IsPending() ? 1 : 0;
		}
		return N;
	}();
	P.Text(24, 14, TEXT("STRECKENBILD  GLETSCHEREXPRESS"), 22, Text, true);
	P.Text(560, 16, FString::Printf(TEXT("Betriebsart %s   ·   %s   ·   %s"), *U8(gex::ToText(S.GetMode())),
		*U8(gex::ToText(S.GetState())), *U8(gex::ToText(S.GetAutoPhase()))), 18, Dim);
	P.Rect(1600, 12, 220, 36, Pending > 0 ? Red : Panel, 1);
	P.Text(1710, 16, Pending > 0 ? FString::Printf(TEXT("%d STÖRUNG%s"), Pending, Pending > 1 ? TEXT("EN") : TEXT("")) : TEXT("KEINE STÖRUNG"),
		18, Pending > 0 ? FLinearColor::White : Green, true, 1);
	P.Text(2020, 16, Clock(S.GetTimeOfDay()), 20, Text, true, 2);

	// Strecke: Tal links, Berg rechts, Ausweiche in der Mitte, Hektometer
	const float X0 = 230.0f;
	const float X1 = 1818.0f;
	const float Yt = 176.0f;
	const double L = Prm.TrackLength;
	auto Sx = [&](double Pos) { return X0 + static_cast<float>(Pos / L) * (X1 - X0); };
	const double Lo = 0.5 * L - 0.5 * Prm.PassingLoopLength - Prm.PassingLoopTransition;
	const double Li = 0.5 * L - 0.5 * Prm.PassingLoopLength;
	const double Ri = 0.5 * L + 0.5 * Prm.PassingLoopLength;
	const double Ro = 0.5 * L + 0.5 * Prm.PassingLoopLength + Prm.PassingLoopTransition;
	const float Dy = 22.0f;
	P.Lines({{X0, Yt}, {Sx(Lo), Yt}}, Line, 5.0f);
	P.Lines({{Sx(Ro), Yt}, {X1, Yt}}, Line, 5.0f);
	for (const float Sg : {-1.0f, 1.0f})
	{
		P.Lines({{Sx(Lo), Yt}, {Sx(Li), Yt + Sg * Dy}, {Sx(Ri), Yt + Sg * Dy}, {Sx(Ro), Yt}}, Line, 5.0f);
	}
	for (int32 M = 0; M <= static_cast<int32>(L); M += 500)
	{
		P.Lines({{Sx(M), Yt + 34.0f}, {Sx(M), Yt + 44.0f}}, Dim, 2.0f);
		P.Text(Sx(M), Yt + 46.0f, FString::Printf(TEXT("%d m"), M), 13, Dim, false, 1);
	}
	P.Text(Sx(0.5 * L), Yt - 62.0f, TEXT("AUSWEICHE"), 14, Dim, true, 1);

	// Stationen
	for (int32 St = 0; St < 2; ++St)
	{
		const float Bx = St == 0 ? 16.0f : 1832.0f;
		P.Rect(Bx, 70, 200, 250, Panel, 1);
		P.Text(Bx + 100, 78, St == 0 ? TEXT("TALSTATION") : TEXT("BERGSTATION"), 17, Text, true, 1);
		P.Text(Bx + 100, 102, St == 0 ? TEXT("1.740 m") : TEXT("2.840 m"), 14, Dim, false, 1);
		int32 Here = -1;
		for (int32 T = 0; T < 2; ++T)
		{
			Here = S.StationOfTrain(T) == St ? T : Here;
		}
		const gex::StationState& Ss = S.GetStation(St);
		const bool bOpen = Ss.PlatformDoor != gex::DoorState::Zu;
		P.Rect(Bx + 14, 134, 172, 30, bOpen ? Yellow : Panel, 2);
		P.Text(Bx + 100, 139, bOpen ? FString::Printf(TEXT("Sperren %s offen"), Ss.Side == gex::DoorSide::Links ? TEXT("links") : TEXT("rechts"))
			: TEXT("Sperren zu"), 14, bOpen ? FLinearColor::Black : Dim, true, 1);
		P.Text(Bx + 14, 176, Here >= 0 ? FString::Printf(TEXT("Zug %d hält"), Here + 1) : TEXT("kein Zug"), 15, Here >= 0 ? Text : Dim, true);
		if (Here >= 0)
		{
			P.Text(Bx + 14, 202, DoorText(S, Here, St), 14, Text);
			P.Text(Bx + 14, 228, FString::Printf(TEXT("steigen aus: %d"), S.GetToAlight(Here)), 14, Dim);
		}
		P.Text(Bx + 14, 254, FString::Printf(TEXT("warten: %d"), S.GetWaitingPassengers(St)), 14, Dim);
		P.Text(Bx + 14, 280, FString::Printf(TEXT("Ausstieg %s"), gex::FunicularSim::ExitSide(St) == gex::DoorSide::Links ? TEXT("links") : TEXT("rechts")),
			12, Dim);
	}

	// Züge: Lage auf der Strecke (in der Ausweiche je auf ihrem Gleis), Tempo, Fahrgäste
	for (int32 T = 0; T < 2; ++T)
	{
		const double Pos = S.GetTrainPosition(T);
		const float X = Sx(Pos);
		float Y = Yt;
		if (Pos > Lo && Pos < Ro)
		{
			const double In = Pos < Li ? (Pos - Lo) / (Li - Lo) : (Pos > Ri ? (Ro - Pos) / (Ro - Ri) : 1.0);
			Y += (T == 0 ? -1.0f : 1.0f) * Dy * static_cast<float>(FMath::Clamp(In, 0.0, 1.0));
		}
		const FLinearColor C = T == 0 ? Train1 : Train2;
		const float Wt = FMath::Max(14.0f, static_cast<float>(Prm.TrainLength / L) * (X1 - X0));
		P.Rect(X - 0.5f * Wt, Y - 13.0f, Wt, 26.0f, C, 3);
		P.Text(X, Y - 11.0f, FString::FromInt(T + 1), 15, FLinearColor::Black, true, 1);
		const float Ly = T == 0 ? Yt - 118.0f : Yt + 74.0f;
		const double V = FMath::Abs(S.GetVelocity());
		const bool bUp = (T == 0) == (S.GetVelocity() > 0.0);
		// Beschriftung nicht über die Stationskästen schieben (Züge stehen dort am Streckenende)
		const float Lx = FMath::Clamp(X, X0 + 190.0f, X1 - 190.0f);
		P.Lines({{X, T == 0 ? Y - 14.0f : Y + 14.0f}, {X, T == 0 ? Ly + 46.0f : Ly - 2.0f}, {Lx, T == 0 ? Ly + 46.0f : Ly - 2.0f}}, C, 1.5f);
		P.Text(Lx, Ly, FString::Printf(TEXT("Zug %d  %s  %.1f m/s"), T + 1, V < 0.05 ? TEXT("■") : (bUp ? TEXT("▲ bergwärts") : TEXT("▼ talwärts")), V),
			15, C, true, 1);
		P.Text(Lx, Ly + 22.0f, FString::Printf(TEXT("%d Fahrgäste · %s · %.0f m ü. A."), S.GetTrain(T).Passengers,
			*DoorText(S, T, S.StationOfTrain(T)), S.GetTrainAltitude(T)), 13, Dim, false, 1);
	}

	// Fußzeile: Anlagenlicht, Antrieb, letzter Hinweis
	const bool bTun = S.GetSwitch(gex::CabSwitch::Tunnellicht) != 0;
	const bool bSta = S.GetSwitch(gex::CabSwitch::Stationslicht) != 0;
	P.Text(250, 300, FString::Printf(TEXT("Tunnellicht %s   ·   Stationslicht %s   ·   Antrieb %.0f %%   ·   Restfahrzeit %s   ·   Andrang Tal %.0f %% / Berg %.0f %%   ·   Energie %.0f kWh bezogen / %.0f kWh rückgespeist"),
		bTun ? TEXT("EIN") : TEXT("AUS"), bSta ? TEXT("EIN") : TEXT("AUS"), S.GetDriveTorquePercent(),
		S.GetTimeToArrival() > 0.0 ? *FString::Printf(TEXT("%.0f s"), S.GetTimeToArrival()) : TEXT("–"),
		100.0 * S.GetDemand(0), 100.0 * S.GetDemand(1), S.GetDriveEnergyIn(), S.GetDriveEnergyOut()), 14, Dim);
	if (!S.GetHint().empty() && S.GetTime() - S.GetHintTime() < 20.0)
	{
		P.Text(1800, 300, U8(S.GetHint().c_str()), 14, Yellow, false, 2);
	}
}

void PaintLog(const FPaint& P, const gex::FunicularSim& S)
{
	const FIntPoint Size = SGELeitstandDisplay::BaseSize(EGELeitstandView::Stoerprotokoll);
	P.Rect(0, 0, Size.X, Size.Y, Bg, 0);
	P.Text(20, 14, TEXT("STÖRPROTOKOLL"), 24, Text, true);
	P.Text(1004, 18, Clock(S.GetTimeOfDay()), 18, Dim, false, 2);
	// anstehende Störungen
	float Y = 62.0f;
	P.Rect(14, Y, 996, 30, Panel, 1);
	P.Text(24, Y + 4, TEXT("ANSTEHEND"), 15, Dim, true);
	Y += 36.0f;
	int32 Rows = 0;
	for (const gex::FaultStatus& F : S.GetFaults().All())
	{
		if (!F.IsPending() || Rows >= 5)
		{
			continue;
		}
		const FLinearColor C = F.Active ? Red : Yellow;
		P.Rect(14, Y, 8, 26, C, 2);
		P.Text(30, Y + 2, FString::Printf(TEXT("F%03d  %s"), F.Def.Code, *U8(F.Def.Text)), 16, Text);
		P.Text(1004, Y + 2, FString::Printf(TEXT("%s  seit %s"), F.Active ? TEXT("STEHT AN") : TEXT("NICHT QUITTIERT"),
			*Clock(S.GetParams().DayStartHour * 3600.0 + F.Since)), 14, C, true, 2);
		Y += 32.0f;
		++Rows;
	}
	if (Rows == 0)
	{
		P.Text(30, Y + 2, TEXT("keine Störung"), 16, Green, true);
		Y += 32.0f;
	}
	// Verlauf (neueste oben)
	Y += 12.0f;
	P.Rect(14, Y, 996, 30, Panel, 1);
	P.Text(24, Y + 4, TEXT("VERLAUF"), 15, Dim, true);
	Y += 36.0f;
	const std::deque<gex::LogEntry>& Log = S.GetFaults().Log();
	for (auto It = Log.rbegin(); It != Log.rend() && Y < Size.Y - 50.0f; ++It)
	{
		const bool bFault = It->Code != 0;
		const FLinearColor C = It->Event == "KOMMT" ? Red : (It->Event == "QUITT" ? Yellow : (It->Event == "GEHT" ? Green : Dim));
		P.Text(24, Y, Clock(S.GetParams().DayStartHour * 3600.0 + It->Time), 14, Dim);
		P.Text(130, Y, U8(It->Event.c_str()), 14, C, true);
		P.Text(220, Y, bFault ? FString::Printf(TEXT("F%03d  %s"), It->Code, *U8(It->Text.c_str())) : U8(It->Text.c_str()), 14,
			bFault ? Text : Dim);
		Y += 24.0f;
	}
	P.Text(20, Size.Y - 34.0f, TEXT("Quittieren: Taste QUITT am Leitstandpult (Fernquittierung)"), 14, Dim);
}
}

void SGELeitstandDisplay::Construct(const FArguments& InArgs)
{
	Railway = InArgs._Railway;
	View = InArgs._View;
}

FVector2D SGELeitstandDisplay::ComputeDesiredSize(float) const
{
	const FIntPoint S = BaseSize(View);
	return FVector2D(S.X, S.Y);
}

int32 SGELeitstandDisplay::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	const AGERailwayActor* Rail = Railway.Get();
	if (!Rail)
	{
		return LayerId;
	}
	const FIntPoint S = BaseSize(View);
	const float Scale = FMath::Min(AllottedGeometry.GetLocalSize().X / S.X, AllottedGeometry.GetLocalSize().Y / S.Y);
	const FPaint P{AllottedGeometry, OutDrawElements, LayerId, Scale};
	if (View == EGELeitstandView::Streckenbild)
	{
		PaintTrack(P, Rail->GetSim());
	}
	else
	{
		PaintLog(P, Rail->GetSim());
	}
	return LayerId + 6;
}
