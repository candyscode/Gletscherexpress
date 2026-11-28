#include "Game/GEFreyPanel.h"

#include "Game/GERailwayActor.h"
#include "Rendering/DrawElements.h"
#include "SimCore/FunicularSim.h"
#include "Styling/CoreStyle.h"

namespace GEFrey
{
const FLinearColor ScreenBg(0.88f, 0.89f, 0.9f);
const FLinearColor PanelBg(0.95f, 0.95f, 0.96f);
const FLinearColor Dark(0.12f, 0.13f, 0.15f);
const FLinearColor Mid(0.42f, 0.44f, 0.47f);
const FLinearColor Blue(0.12f, 0.42f, 0.86f);
const FLinearColor Red(0.84f, 0.08f, 0.08f);
const FLinearColor Green(0.12f, 0.78f, 0.22f);
const FLinearColor Yellow(0.98f, 0.8f, 0.05f);
const FLinearColor Off(0.62f, 0.64f, 0.66f);

// Navigationsleiste: Startseite, Störungen, Fahrzeugeinrichtungen, Energie, Bremsen
constexpr int32 NavCount = 5;
constexpr float NavX = 22.0f;
constexpr float NavY = 140.0f;
constexpr float NavW = 136.0f;
constexpr float NavH = 98.0f;
constexpr float NavGap = 14.0f;

FBox2f DurchsageTueren(FVector2f(668.f, 400.f), FVector2f(870.f, 470.f));
FBox2f DurchsageStoerung(FVector2f(668.f, 495.f), FVector2f(870.f, 565.f));

FString Utf8(const char* Text)
{
	return FString(UTF8_TO_TCHAR(Text));
}

const FSlateBrush* FreyWhite()
{
	return FCoreStyle::Get().GetBrush("WhiteBrush");
}
} // namespace GEFrey

/** Zeichenhilfe in Basiskoordinaten 1280 x 800, unabhängig von der Widgetgröße. */
struct SGEFreyPanel::FPainter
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

	void Box(float X, float Y, float W, float H, const FSlateBrush* Brush, const FLinearColor& Color, int32 Dl = 0) const
	{
		FSlateDrawElement::MakeBox(Out, Layer + Dl, At(X, Y, W, H), Brush, ESlateDrawEffect::None, Color);
	}

	void Text(float X, float Y, const FString& S, int32 Size, const FLinearColor& Color, bool bBold = true, int32 Dl = 2) const
	{
		const FSlateFontInfo Font = FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size);
		FSlateDrawElement::MakeText(Out, Layer + Dl, At(X, Y, 600.0f, Size * 1.6f), S, Font, ESlateDrawEffect::None, Color);
	}

	void Lines(const TArray<FVector2f>& Points, const FLinearColor& Color, float Thickness = 2.0f, int32 Dl = 1) const
	{
		FSlateDrawElement::MakeLines(Out, Layer + Dl, At(0.0f, 0.0f, BaseWidth, BaseHeight), Points, ESlateDrawEffect::None,
			Color, true, Thickness * Scale);
	}

	void Circle(float Cx, float Cy, float R, const FLinearColor& Color, float Thickness = 2.0f, int32 Dl = 1) const
	{
		TArray<FVector2f> P;
		for (int32 I = 0; I <= 24; ++I)
		{
			const float A = 2.0f * UE_PI * I / 24.0f;
			P.Add(FVector2f(Cx + R * FMath::Cos(A), Cy + R * FMath::Sin(A)));
		}
		Lines(P, Color, Thickness, Dl);
	}
};

void SGEFreyPanel::Construct(const FArguments& InArgs)
{
	Railway = InArgs._Railway;
	bInteractive = InArgs._Interactive;
	Vehicle = InArgs._Vehicle;
}

FVector2D SGEFreyPanel::ComputeDesiredSize(float) const
{
	return FVector2D(BaseWidth, BaseHeight);
}

gex::FunicularSim* SGEFreyPanel::GetSim() const
{
	return Railway.IsValid() ? &Railway->GetSim() : nullptr;
}

FReply SGEFreyPanel::OnMouseButtonDown(const FGeometry& MyGeometry, const FPointerEvent& MouseEvent)
{
	if (!bInteractive || MouseEvent.GetEffectingButton() != EKeys::LeftMouseButton)
	{
		return FReply::Unhandled();
	}
	const FVector2f Size = FVector2f(MyGeometry.GetLocalSize());
	const float S = FMath::Min(Size.X / BaseWidth, Size.Y / BaseHeight);
	const FVector2f Origin = (Size - FVector2f(BaseWidth, BaseHeight) * S) * 0.5f;
	const FVector2f Local = FVector2f(MyGeometry.AbsoluteToLocal(MouseEvent.GetScreenSpacePosition()));
	ClickAt((Local - Origin) / S);
	return FReply::Handled();
}

void SGEFreyPanel::ClickAt(const FVector2f& P)
{
	for (int32 I = 0; I < GEFrey::NavCount; ++I)
	{
		const float Y = GEFrey::NavY + I * (GEFrey::NavH + GEFrey::NavGap);
		if (P.X >= GEFrey::NavX && P.X <= GEFrey::NavX + GEFrey::NavW && P.Y >= Y && P.Y <= Y + GEFrey::NavH)
		{
			Page = I;
			return;
		}
	}
	if (Page == 0)
	{
		if (gex::FunicularSim* Sim = GetSim())
		{
			if (GEFrey::DurchsageTueren.IsInside(P))
			{
				Sim->Announce(gex::Announcement::Tueren);
			}
			else if (GEFrey::DurchsageStoerung.IsInside(P))
			{
				Sim->Announce(gex::Announcement::Stoerung);
			}
		}
	}
}

int32 SGEFreyPanel::OnPaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
	FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const
{
	using namespace GEFrey;
	const FVector2f Size = FVector2f(AllottedGeometry.GetLocalSize());
	const float S = FMath::Min(Size.X / BaseWidth, Size.Y / BaseHeight);
	FPainter Pt{AllottedGeometry, OutDrawElements, LayerId, S, (Size - FVector2f(BaseWidth, BaseHeight) * S) * 0.5f};
	const FSlateBrush* White = FCoreStyle::Get().GetBrush("WhiteBrush");

	// Bildschirm
	Pt.Box(0, 0, BaseWidth, BaseHeight, White, ScreenBg);

	// FREY-Logo
	Pt.Box(NavX, 18, NavW, 106, &RoundBrush, Red, 1);
	Pt.Text(NavX + 12, 26, TEXT("FREY"), 38, FLinearColor::White);
	Pt.Text(NavX + 16, 80, TEXT("AUSTRIA"), 13, FLinearColor::White);
	Pt.Box(NavX + 6, 100, NavW - 12, 18, White, FLinearColor(0.98f, 0.98f, 0.98f), 2);
	Pt.Text(NavX + 10, 101, TEXT("SEILBAHN-STEUERUNGEN"), 9, Red, true, 3);

	PaintNavigation(Pt);

	const gex::FunicularSim* Sim = GetSim();
	if (Sim)
	{
		switch (Page)
		{
		case 1: PaintFaults(Pt, *Sim); break;
		case 2: PaintVehicle(Pt, *Sim); break;
		case 3: PaintEnergy(Pt, *Sim); break;
		case 4: PaintBrakes(Pt, *Sim); break;
		default: PaintMain(Pt, *Sim); break;
		}

		// Statuszeile
		FString Status = TEXT("Betrieb normal");
		FLinearColor StatusColor = Dark;
		for (const gex::FaultStatus& F : Sim->GetFaults().All())
		{
			if (F.IsPending())
			{
				Status = FString::Printf(TEXT("STÖRUNG F%d: %s"), F.Def.Code, *Utf8(F.Def.Text));
				StatusColor = Red;
				break;
			}
		}
		Pt.Box(190, 752, 1070, 36, &RoundBrush, FLinearColor(0.8f, 0.81f, 0.83f), 1);
		Pt.Text(204, 757, Status, 15, StatusColor);
	}
	return LayerId + 4;
}

void SGEFreyPanel::PaintNavigation(FPainter& Pt) const
{
	using namespace GEFrey;
	for (int32 I = 0; I < NavCount; ++I)
	{
		const float X = NavX;
		const float Y = NavY + I * (NavH + NavGap);
		const bool bActive = I == Page;
		Pt.Box(X, Y, NavW, NavH, &ButtonBrush, bActive ? FLinearColor(0.7f, 0.78f, 0.9f) : FLinearColor(0.82f, 0.83f, 0.85f), 1);
		const float Cx = X + NavW * 0.5f;
		const float Cy = Y + NavH * 0.5f;
		switch (I)
		{
		case 0: // Haus
			Pt.Lines({{Cx - 34, Cy - 2}, {Cx, Cy - 30}, {Cx + 34, Cy - 2}}, Dark, 5.0f, 2);
			Pt.Box(Cx - 24, Cy - 6, 48, 34, &RoundBrush, FLinearColor(0.97f, 0.97f, 0.97f), 2);
			Pt.Box(Cx - 7, Cy + 6, 14, 22, &RoundBrush, Mid, 3);
			break;
		case 1: // Checkliste
			Pt.Box(Cx - 32, Cy - 30, 64, 58, &RoundBrush, FLinearColor::White, 2);
			Pt.Box(Cx - 32, Cy - 30, 64, 12, &RoundBrush, Red, 3);
			for (int32 L = 0; L < 3; ++L)
			{
				Pt.Lines({{Cx - 24, Cy - 8 + L * 11.f}, {Cx + 10, Cy - 8 + L * 11.f}}, Mid, 2.0f, 3);
			}
			Pt.Lines({{Cx - 6, Cy + 14}, {Cx + 4, Cy + 26}, {Cx + 34, Cy - 6}}, Green, 6.0f, 4);
			break;
		case 2: // Licht/Klima
			Pt.Box(Cx - 36, Cy - 30, 36, 36, &LampBrush, Yellow, 2);
			Pt.Box(Cx - 26, Cy + 4, 16, 16, &RoundBrush, Mid, 2);
			Pt.Box(Cx + 16, Cy - 30, 10, 44, &RoundBrush, FLinearColor::White, 2);
			Pt.Box(Cx + 18, Cy - 12, 6, 26, FreyWhite(), Red, 3);
			Pt.Box(Cx + 12, Cy + 10, 18, 18, &LampBrush, Red, 3);
			break;
		case 3: // Energie
			Pt.Box(Cx - 30, Cy - 30, 60, 60, &LampBrush, Green, 2);
			Pt.Box(Cx - 16, Cy - 9, 32, 18, &RoundBrush, FLinearColor::White, 3);
			Pt.Box(Cx + 16, Cy - 4, 5, 8, FreyWhite(), FLinearColor::White, 3);
			Pt.Box(Cx - 13, Cy - 6, 18, 12, FreyWhite(), Green, 4);
			break;
		default: // Bremse
			Pt.Box(Cx - 30, Cy - 30, 60, 60, &LampBrush, FLinearColor(0.7f, 0.72f, 0.75f), 2);
			Pt.Box(Cx - 12, Cy - 12, 24, 24, &LampBrush, FLinearColor(0.45f, 0.46f, 0.5f), 3);
			Pt.Circle(Cx, Cy, 22, Mid, 2.0f, 4);
			break;
		}
	}
}

void SGEFreyPanel::PaintMain(FPainter& Pt, const gex::FunicularSim& Sim) const
{
	using namespace GEFrey;
	const gex::Params& P = Sim.GetParams();
	const FSlateBrush* W = FCoreStyle::Get().GetBrush("WhiteBrush");

	// --- Streckenbild: Tal links, Berg rechts, beide Fahrzeuge ---
	Pt.Box(190, 18, 1070, 150, &RoundBrush, PanelBg, 1);
	const float X0 = 330.0f;
	const float X1 = 1110.0f;
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const float Y = Train == 0 ? 62.0f : 128.0f;
		const double Pos = Sim.GetTrainPosition(Train);
		const float X = X0 + static_cast<float>(Pos / P.TrackLength) * (X1 - X0);
		Pt.Lines({{X0, Y}, {X1, Y}}, Mid, 2.0f);
		Pt.Text(204, Y - 16, FString::Printf(TEXT("%+.0f m"), Pos), 17, Dark);
		// Fahrzeugsymbol
		Pt.Box(X - 20, Y - 9, 40, 16, &RoundBrush, Dark, 2);
		for (int32 Wn = 0; Wn < 3; ++Wn)
		{
			Pt.Box(X - 15 + Wn * 11.f, Y - 6, 8, 6, W, FLinearColor(0.85f, 0.9f, 1.0f), 3);
		}
		Pt.Text(X - 12, Y + 6, FString::Printf(TEXT("%d"), Train + 1), 11, Dark);
	}
	Pt.Text(X0 - 12, 88, TEXT("TAL"), 14, Dark);
	Pt.Text(X1 - 30, 88, TEXT("BERG"), 14, Dark);
	const bool bTal = Sim.GetPosition() < P.StationTolerance;
	const bool bBerg = Sim.GetPosition() > P.TrackLength - P.StationTolerance;
	Pt.Box(X0 - 40, 92, 16, 16, &LampBrush, bTal ? Green : Off, 2);
	Pt.Box(X1 + 18, 92, 16, 16, &LampBrush, bBerg ? Green : Off, 2);

	// --- Fahrgeschwindigkeit ---
	Pt.Text(560, 178, TEXT("FAHRGESCHWINDIGKEIT"), 14, Dark);
	const float Bx = 200.0f;
	const float Bw = 900.0f;
	Pt.Box(Bx, 202, Bw, 52, W, FLinearColor::White, 1);
	const float Vfrac = FMath::Clamp(static_cast<float>(FMath::Abs(Sim.GetVelocity()) / 14.0), 0.0f, 1.0f);
	Pt.Box(Bx, 226, Bw * Vfrac, 28, W, Blue, 2);
	for (int32 V = 0; V <= 14; ++V)
	{
		const float X = Bx + Bw * V / 14.0f;
		Pt.Lines({{X, 214}, {X, 226}}, Dark, 1.5f, 3);
		Pt.Text(X + 3, 203, V == 0 ? FString(TEXT("0m/s")) : FString::Printf(TEXT("%d"), V), 11, Dark, false);
		if (V < 14)
		{
			Pt.Lines({{X + Bw / 28.0f, 220}, {X + Bw / 28.0f, 226}}, Mid, 1.0f, 3);
		}
	}
	const float Vset = Bx + Bw * FMath::Clamp(static_cast<float>(FMath::Abs(Sim.GetVelocitySetpoint()) / 14.0), 0.0f, 1.0f);
	Pt.Lines({{Vset, 222}, {Vset, 258}}, Red, 3.0f, 4);

	// --- Drehmoment ---
	Pt.Text(590, 266, TEXT("DREHMOMENT"), 14, Dark);
	Pt.Box(Bx, 290, Bw, 52, W, FLinearColor::White, 1);
	const float Mid0 = Bx + Bw * 0.5f;
	const float Tq = FMath::Clamp(static_cast<float>(Sim.GetDriveTorquePercent() / 400.0), -1.0f, 1.0f);
	const float Tx = Mid0 + Tq * Bw * 0.5f;
	Pt.Box(FMath::Min(Mid0, Tx), 314, FMath::Abs(Tx - Mid0), 28, W, Tq >= 0.0f ? Blue : FLinearColor(0.9f, 0.45f, 0.1f), 2);
	for (int32 T = -400; T <= 400; T += 100)
	{
		const float X = Mid0 + Bw * 0.5f * T / 400.0f;
		Pt.Lines({{X, 302}, {X, 314}}, Dark, 1.5f, 3);
		Pt.Text(X + 3, 291, T == -400 ? FString(TEXT("-400%")) : FString::Printf(TEXT("%d"), T), 11, Dark, false);
	}

	// --- Türen ---
	Pt.Box(200, 380, 450, 220, &FrameBrush, FLinearColor::White, 1);
	Pt.Text(236, 392, Sim.AllDoorsLocked() ? TEXT("TÜREN GESCHLOSSEN") : TEXT("TÜREN OFFEN"), 17,
		Sim.AllDoorsLocked() ? Dark : Red);
	Pt.Text(440, 432, TEXT("LINKS"), 13, Dark);
	Pt.Text(540, 432, TEXT("RECHTS"), 13, Dark);
	for (int32 Train = 0; Train < 2; ++Train)
	{
		// Seiten in Fahrtrichtung bergwärts: Ausstieg Tal links / Berg rechts, Einstieg Gegenseite
		const float Y = 460.0f + Train * 64.0f;
		const gex::TrainState& Ts = Sim.GetTrain(Train);
		const int32 St = Sim.StationOfTrain(Train);
		Pt.Text(222, Y + 2, FString::Printf(TEXT("FAHRZEUG %d"), Train + 1), 14, Dark);
		if (St >= 0)
		{
			Pt.Text(222, Y + 22, FString::Printf(TEXT("aus %d  /  ein %d"), Sim.GetToAlight(Train), Sim.GetBoarded(Train)), 11,
				Dark, false);
		}
		const bool bOpen = Ts.Door != gex::DoorState::Zu;
		const bool bLeft = Ts.Side == gex::DoorSide::Links;
		const FLinearColor OpenCol = Ts.Door == gex::DoorState::Offen ? Red : Yellow;
		Pt.Box(452, Y, 34, 34, &LampBrush, bOpen && bLeft ? OpenCol : Green, 2);
		Pt.Box(562, Y, 34, 34, &LampBrush, bOpen && !bLeft ? OpenCol : Green, 2);
	}

	// --- Durchsagen ---
	for (const FBox2f* B : {&DurchsageTueren, &DurchsageStoerung})
	{
		Pt.Box(B->Min.X, B->Min.Y, B->GetSize().X, B->GetSize().Y, &ButtonBrush, FLinearColor(0.5f, 0.52f, 0.55f), 1);
	}
	Pt.Text(712, 412, TEXT("DURCHSAGE"), 14, FLinearColor::White);
	Pt.Text(736, 436, TEXT("TÜREN"), 14, FLinearColor::White);
	Pt.Text(712, 507, TEXT("DURCHSAGE"), 14, FLinearColor::White);
	Pt.Text(724, 531, TEXT("STÖRUNG"), 14, FLinearColor::White);

	// --- Fangbremse (Schienenzangenbremse) ---
	Pt.Box(890, 380, 220, 220, &FrameBrush, FLinearColor::White, 1);
	Pt.Text(940, 392, TEXT("FANGBREMSE"), 15, Dark);
	const TCHAR* Labels[] = {TEXT("POS 26 S1"), TEXT("POS 27 S1"), TEXT("POS 27 S2")};
	for (int32 I = 0; I < 3; ++I)
	{
		const gex::TrainState& T = Sim.GetTrain(I == 0 ? 0 : 1);
		const bool bApplied = T.TrackBrake.Applied > 0.01 || Sim.IsTrackBrakeTripped();
		const float Y = 440.0f + I * 52.0f;
		Pt.Text(906, Y + 4, Labels[I], 14, Dark, false);
		Pt.Box(1050, Y, 30, 30, &LampBrush, bApplied ? Yellow : Green, 2);
	}

	// --- Seitenleiste ---
	const float Sx = 1132.0f;
	const int32 Secs = FMath::FloorToInt(Sim.GetTime());
	Pt.Text(Sx, 382, FString::Printf(TEXT("25.11.2026\n%02d:%02d:%02d"), 8 + Secs / 3600, (Secs / 60) % 60, Secs % 60), 12, Dark, false);
	Pt.Text(Sx, 430, FString::Printf(TEXT("GESCHWINDIGK.\n%.1f m/s"), FMath::Abs(Sim.GetVelocity())), 12, Dark, false);
	Pt.Text(Sx, 476, FString::Printf(TEXT("DREHMOMENT\n%+.0f %%"), Sim.GetDriveTorquePercent()), 12, Dark, false);
	Pt.Text(Sx, 522, FString::Printf(TEXT("LADESCHIENE\n%.0f V"), Sim.GetChargingRailVoltage()), 12, Dark, false);
	FString Batt = TEXT("BATTERIESPG.");
	for (int32 Sys = 0; Sys < 4; ++Sys)
	{
		Batt += FString::Printf(TEXT("\nSYS.%d %.1f V"), Sys + 1, Sim.GetBatteryVoltage(Vehicle, Sys));
	}
	Pt.Text(Sx, 568, Batt, 12, Dark, false);
	Pt.Text(1132, 690, TEXT("HALT"), 12, Dark);
	Pt.Box(1232, 688, 24, 24, &LampBrush, Sim.IsNotHaltPressed() ? Red : Green, 2);
	Pt.Text(1132, 722, TEXT("GEFAHR AUS"), 12, Dark);
	Pt.Box(1232, 720, 24, 24, &LampBrush, Sim.GetFaults().AnyPending() ? Red : Green, 2);

	// Fahrtrichtung / Zustand
	Pt.Text(200, 620, FString::Printf(TEXT("%s  -  %s  -  %s"), *Utf8(gex::ToText(Sim.GetMode())),
		*Utf8(gex::ToText(Sim.GetState())), *Utf8(gex::ToText(Sim.GetDirection()))), 16, Dark);
	Pt.Text(200, 650, FString::Printf(TEXT("Restweg %.0f m   Soll %.1f m/s"), FMath::Max(0.0, Sim.GetDistanceToGo()),
		FMath::Abs(Sim.GetVelocitySetpoint())), 14, Mid, false);
}

void SGEFreyPanel::PaintFaults(FPainter& Pt, const gex::FunicularSim& Sim) const
{
	using namespace GEFrey;
	Pt.Box(190, 18, 1070, 720, &RoundBrush, PanelBg, 1);
	Pt.Text(210, 30, TEXT("STÖRMELDUNGEN"), 20, Dark);
	float Y = 76.0f;
	for (const gex::FaultStatus& F : Sim.GetFaults().All())
	{
		if (!F.IsPending())
		{
			continue;
		}
		Pt.Box(212, Y + 4, 20, 20, &LampBrush, F.Active ? Red : Yellow, 2);
		Pt.Text(244, Y, FString::Printf(TEXT("F%d  %s  [%s]%s"), F.Def.Code, *Utf8(F.Def.Text), *Utf8(gex::ToText(F.Def.Effect)),
			F.Unacknowledged ? TEXT("  nicht quittiert") : TEXT("")), 14, Dark);
		Y += 34.0f;
	}
	if (Y < 80.0f)
	{
		Pt.Text(244, Y, TEXT("Keine Störung anstehend"), 14, Green);
		Y += 34.0f;
	}
	Pt.Text(210, Y + 20, TEXT("PROTOKOLL"), 16, Dark);
	Y += 54.0f;
	const std::deque<gex::LogEntry>& Log = Sim.GetFaults().Log();
	int32 Shown = 0;
	for (auto It = Log.rbegin(); It != Log.rend() && Shown < 16; ++It, ++Shown)
	{
		const int32 T = FMath::FloorToInt(It->Time);
		Pt.Text(214, Y, FString::Printf(TEXT("%02d:%02d:%02d  %s  %-5s  %s"), T / 3600, (T / 60) % 60, T % 60,
			It->Code > 0 ? *FString::Printf(TEXT("F%d"), It->Code) : TEXT("    "), *Utf8(It->Event.c_str()),
			*Utf8(It->Text.c_str())), 12, Dark, false);
		Y += 24.0f;
	}
}

void SGEFreyPanel::PaintVehicle(FPainter& Pt, const gex::FunicularSim& Sim) const
{
	using namespace GEFrey;
	Pt.Box(190, 18, 1070, 720, &RoundBrush, PanelBg, 1);
	Pt.Text(210, 30, FString::Printf(TEXT("FAHRZEUGEINRICHTUNGEN  -  FAHRZEUG %d"), Vehicle + 1), 20, Dark);
	const TCHAR* Items[] = {TEXT("Innenbeleuchtung"), TEXT("Stirnbeleuchtung"), TEXT("Heizung Abteile"), TEXT("Lüftung"),
		TEXT("Infotainment"), TEXT("Brandmeldeanlage"), TEXT("Gegensprechanlage"), TEXT("WLAN-Datenübertragung")};
	for (int32 I = 0; I < 8; ++I)
	{
		const float Y = 90.0f + I * 52.0f;
		Pt.Box(220, Y, 30, 30, &LampBrush, Green, 2);
		Pt.Text(270, Y + 4, Items[I], 16, Dark, false);
		Pt.Text(620, Y + 4, TEXT("EIN"), 16, Green);
	}
	Pt.Text(220, 530, FString::Printf(TEXT("Fahrgäste: %d / %d"), Sim.GetTrain(Vehicle).Passengers, Sim.GetParams().MaxPassengers),
		16, Dark);
	Pt.Text(220, 562, FString::Printf(TEXT("Türen: %s"), *Utf8(gex::ToText(Sim.GetTrain(Vehicle).Door))), 16, Dark);
}

void SGEFreyPanel::PaintEnergy(FPainter& Pt, const gex::FunicularSim& Sim) const
{
	using namespace GEFrey;
	const FSlateBrush* W = FCoreStyle::Get().GetBrush("WhiteBrush");
	Pt.Box(190, 18, 1070, 720, &RoundBrush, PanelBg, 1);
	Pt.Text(210, 30, TEXT("ENERGIE-MANAGEMENT"), 20, Dark);
	for (int32 Train = 0; Train < 2; ++Train)
	{
		const float X = 220.0f + Train * 520.0f;
		Pt.Text(X, 80, FString::Printf(TEXT("FAHRZEUG %d"), Train + 1), 17, Dark);
		Pt.Text(X, 112, Sim.IsBatteryCharging(Train) ? TEXT("Ladung aktiv") : TEXT("Entladung"), 14,
			Sim.IsBatteryCharging(Train) ? Green : FLinearColor(0.85f, 0.5f, 0.05f), false);
		for (int32 Sys = 0; Sys < 4; ++Sys)
		{
			const float Y = 160.0f + Sys * 80.0f;
			const double Soc = Sim.GetTrain(Train).BatterySoc[Sys];
			Pt.Text(X, Y, FString::Printf(TEXT("SYS.%d  %.1f V  %.0f %%"), Sys + 1, Sim.GetBatteryVoltage(Train, Sys), Soc * 100.0), 14,
				Dark, false);
			Pt.Box(X, Y + 28, 400, 26, W, FLinearColor::White, 1);
			Pt.Box(X, Y + 28, 400.0f * static_cast<float>(Soc), 26, W, Soc > 0.3 ? Green : Red, 2);
		}
	}
	Pt.Text(220, 500, FString::Printf(TEXT("Ladeschiene: %.1f V"), Sim.GetChargingRailVoltage()), 16, Dark);
	Pt.Text(220, 532, FString::Printf(TEXT("Generatoren: %s"), FMath::Abs(Sim.GetVelocity()) > 2.0 ? TEXT("in Betrieb") : TEXT("Stillstand")),
		16, Dark);
}

void SGEFreyPanel::PaintBrakes(FPainter& Pt, const gex::FunicularSim& Sim) const
{
	using namespace GEFrey;
	const FSlateBrush* W = FCoreStyle::Get().GetBrush("WhiteBrush");
	Pt.Box(190, 18, 1070, 720, &RoundBrush, PanelBg, 1);
	Pt.Text(210, 30, TEXT("BREMSEN"), 20, Dark);
	struct FRow
	{
		const TCHAR* Name;
		double Applied;
	};
	const FRow Rows[] = {
		{TEXT("Betriebsbremse Antrieb"), Sim.GetServiceBrake().Applied},
		{TEXT("Sicherheitsbremse Antrieb"), Sim.GetSafetyBrake().Applied},
		{TEXT("Fangbremse Fahrzeug 1"), Sim.GetTrain(0).TrackBrake.Applied},
		{TEXT("Fangbremse Fahrzeug 2"), Sim.GetTrain(1).TrackBrake.Applied},
	};
	for (int32 I = 0; I < 4; ++I)
	{
		const float Y = 100.0f + I * 90.0f;
		Pt.Text(220, Y, Rows[I].Name, 16, Dark);
		Pt.Box(220, Y + 32, 600, 28, W, FLinearColor::White, 1);
		Pt.Box(220, Y + 32, 600.0f * static_cast<float>(Rows[I].Applied), 28, W, Rows[I].Applied > 0.99 ? Yellow : Blue, 2);
		Pt.Text(840, Y + 34, Rows[I].Applied > 0.99 ? TEXT("eingefallen") : (Rows[I].Applied < 0.01 ? TEXT("gelöst") : TEXT("wirkt")), 15,
			Dark, false);
	}
	Pt.Text(220, 480, FString::Printf(TEXT("Sicherheitsbremse ausgelöst: %s"), Sim.IsSafetyBrakeTripped() ? TEXT("JA") : TEXT("nein")), 16,
		Sim.IsSafetyBrakeTripped() ? Red : Dark);
	Pt.Text(220, 512, FString::Printf(TEXT("Fangbremsen ausgelöst: %s"), Sim.IsTrackBrakeTripped() ? TEXT("JA") : TEXT("nein")), 16,
		Sim.IsTrackBrakeTripped() ? Red : Dark);
}
