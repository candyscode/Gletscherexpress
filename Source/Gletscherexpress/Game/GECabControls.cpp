#include "Game/GECabControls.h"

#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "SimCore/FunicularSim.h"

namespace GECab
{
constexpr float PlateZ = 92.4f; // Oberkante Alu-Tasterplatte über Kabinenboden [cm]

struct FDef
{
	const TCHAR* Id;
	float X;
	float Y;
	EGECabKind Kind;
	FLinearColor Color;
	const TCHAR* Label;
	float Z = 0.0f;       // Höhe der Montagefläche über der Tasterplatte (Gegensprechstelle)
	float Scale = 1.0f;   // Baugröße (Gegensprechstelle kleiner)
	float LegendDX = -2.7f; // Lage des Beschriftungsschilds relativ zum Element [cm]
	float LegendDY = 0.0f;
	bool bLeitstandOnly = false;  // nur am Pult im Leitstand der Talstation (Anlagenschalter)
};

constexpr float IntercomZ = 1.55f; // knapp über allen Teilen der Gegensprechstelle (build_cab.py), kein Z-Fighting
constexpr float IntercomS = 0.75f;
constexpr float DeskZ = 92.0f;     // Pultoberfläche [cm]

const FLinearColor Green(0.1f, 1.0f, 0.25f);
const FLinearColor Yellow(1.0f, 0.75f, 0.05f);
const FLinearColor Blue(0.15f, 0.45f, 1.0f);
const FLinearColor White(1.0f, 0.95f, 0.85f);
const FLinearColor Red(1.0f, 0.08f, 0.05f);

// Anordnung nach dem Foto des Kommandostands: links Leuchttaster, Mitte HMI (FREY-Panel), rechts Schlüssel-/Wahlschalter
const FDef Defs[] = {
	// Reihe 1: Fahrt
	{TEXT("START"), 16, -58, EGECabKind::Push, Green, TEXT("START")},
	{TEXT("HALT"), 16, -50, EGECabKind::Push, Yellow, TEXT("HALT")},
	{TEXT("QUITT"), 16, -42, EGECabKind::Push, Blue, TEXT("QUITT")},
	{TEXT("RICHTUNG"), 16, -34, EGECabKind::Push, White, TEXT("RICHTUNG")},
	{TEXT("HUPE"), 16, -26, EGECabKind::Push, Yellow, TEXT("SIGNAL")},
	// Reihe 2: Fahrgasttüren (Ausstieg Tal links / Berg rechts, Einstieg Gegenseite; Seitenwechsel schließt erst)
	{TEXT("FG_WECHSEL"), 23, -58, EGECabKind::Push, Green, TEXT("FG-WECHSEL")},
	{TEXT("AUSSTIEG"), 23, -50, EGECabKind::Push, White, TEXT("AUSSTIEG")},
	{TEXT("EINSTIEG"), 23, -42, EGECabKind::Push, White, TEXT("EINSTIEG")},
	{TEXT("TUER_ZU"), 23, -34, EGECabKind::Push, White, TEXT("TÜREN ZU")},
	{TEXT("DS_TUER"), 23, -26, EGECabKind::Push, White, TEXT("DS TÜR")},
	// Reihe 3: Durchsagen, Lampentest, offene Türseite (in Fahrtrichtung bergwärts)
	{TEXT("DS_STOER"), 30, -58, EGECabKind::Push, White, TEXT("DS STÖR")},
	{TEXT("LAMPTEST"), 30, -50, EGECabKind::Push, White, TEXT("L-TEST")},
	{TEXT("L_TUER_L"), 30, -42, EGECabKind::Lamp, Yellow, TEXT("OFFEN LI")},
	{TEXT("L_TUER_R"), 30, -34, EGECabKind::Lamp, Yellow, TEXT("OFFEN RE")},
	// Reihe 4: Betriebsart, Störung
	{TEXT("L_AUTO"), 37, -58, EGECabKind::Lamp, Green, TEXT("AUTO")},
	{TEXT("L_HALB"), 37, -50, EGECabKind::Lamp, Green, TEXT("HALB")},
	{TEXT("L_HAND"), 37, -42, EGECabKind::Lamp, Green, TEXT("HAND")},
	{TEXT("L_REV"), 37, -34, EGECabKind::Lamp, Green, TEXT("REV")},
	{TEXT("L_STOER"), 37, -26, EGECabKind::Lamp, Red, TEXT("STÖRUNG")},
	// Rechte Schaltergruppe (wie im Foto 3 Reihen x 5): Schlüssel-/Wahlschalter, Bremsprobe, Leuchtmelder
	{TEXT("KEY_MODE"), 17, 18.0f, EGECabKind::Key, White, TEXT("BETRIEBSART")},
	{TEXT("SW_ANTRIEB"), 17, 24.2f, EGECabKind::Knob, White, TEXT("ANTRIEB")},
	{TEXT("SW_TUER"), 17, 30.4f, EGECabKind::Knob, White, TEXT("TÜRFREIGABE")},
	{TEXT("BREMSPROBE"), 17, 36.6f, EGECabKind::Push, White, TEXT("BREMSPROBE")},
	{TEXT("KNOB_CAM"), 17, 42.8f, EGECabKind::Knob, White, TEXT("KAMERA")},
	{TEXT("SW_LICHT_FG"), 25, 18.0f, EGECabKind::Knob, White, TEXT("LICHT FG")},
	{TEXT("SW_LICHT_KAB"), 25, 24.2f, EGECabKind::Knob, White, TEXT("LICHT KAB")},
	{TEXT("SW_SCHEINW"), 25, 30.4f, EGECabKind::Knob, White, TEXT("SCHEINWERFER")},
	{TEXT("SW_HEIZUNG"), 25, 36.6f, EGECabKind::Knob, White, TEXT("HEIZUNG")},
	{TEXT("SW_LAUTSPR"), 25, 42.8f, EGECabKind::Knob, White, TEXT("LAUTSPR FG")},
	{TEXT("L_FAHRT"), 33, 18.0f, EGECabKind::Lamp, Green, TEXT("FAHRT")},
	{TEXT("L_BREMSE"), 33, 24.2f, EGECabKind::Lamp, Yellow, TEXT("BREMSE")},
	{TEXT("L_ANTRIEB"), 33, 30.4f, EGECabKind::Lamp, Green, TEXT("ANTRIEB")},
	{TEXT("L_TUERFREI"), 33, 36.6f, EGECabKind::Lamp, Green, TEXT("TÜREN FREI")},
	{TEXT("SW_LADEN"), 33, 42.8f, EGECabKind::Knob, White, TEXT("LADESCHIENE")},
	{TEXT("NOTHALT"), 28, 57.5f, EGECabKind::Mushroom, Red, TEXT("NOT-HALT")},
	// Langsamfahrschalter (Doppelmayr-Art): N normal, L1 langsam, L2 sehr langsam - ersetzt den Fahrhebel
	{TEXT("SW_LANGSAM"), 17, 49.0f, EGECabKind::Knob, White, TEXT("N  L1  L2")},
	{TEXT("SW_TUNNEL"), 25, 49.0f, EGECabKind::Knob, White, TEXT("TUNNELLICHT"), 0.0f, 1.0f, -2.7f, 0.0f, true},
	{TEXT("SW_STATION"), 33, 49.0f, EGECabKind::Knob, White, TEXT("STATIONSLICHT"), 0.0f, 1.0f, -2.7f, 0.0f, true},
	// Gegensprechstelle (Gehäuse X 10..38, Y 61,5..76,5 aus build_cab.py): Funktionstasten zwischen Tastenfeld und Display
	{TEXT("SPR_BERG"), 20.6f, 63.6f, EGECabKind::Push, White, TEXT("RUF BERG"), IntercomZ, IntercomS, 1.9f},
	{TEXT("SPR_TAL"), 20.6f, 67.2f, EGECabKind::Push, White, TEXT("RUF TAL"), IntercomZ, IntercomS, 1.9f},
	{TEXT("SPR_AN"), 20.6f, 70.8f, EGECabKind::Push, Green, TEXT("ANNEHMEN"), IntercomZ, IntercomS, 1.9f},
	{TEXT("SPR_ENDE"), 20.6f, 74.4f, EGECabKind::Push, Red, TEXT("ENDE"), IntercomZ, IntercomS, 1.9f},
	{TEXT("L_NOTRUF"), 28.9f, 65.0f, EGECabKind::Lamp, Red, TEXT("NOTRUF"), IntercomZ, IntercomS, 0.0f, 4.6f},
};

/** Schalter im Steuerungskern zu einer Bedienelement-Id, sonst -1. */
int32 SwitchFromId(const FString& Id)
{
	if (Id == TEXT("SW_ANTRIEB")) return static_cast<int32>(gex::CabSwitch::Antrieb);
	if (Id == TEXT("SW_TUER")) return static_cast<int32>(gex::CabSwitch::Tuerfreigabe);
	if (Id == TEXT("SW_LICHT_FG")) return static_cast<int32>(gex::CabSwitch::LichtFahrgast);
	if (Id == TEXT("SW_LICHT_KAB")) return static_cast<int32>(gex::CabSwitch::LichtKabine);
	if (Id == TEXT("SW_SCHEINW")) return static_cast<int32>(gex::CabSwitch::Scheinwerfer);
	if (Id == TEXT("SW_HEIZUNG")) return static_cast<int32>(gex::CabSwitch::Heizung);
	if (Id == TEXT("SW_LAUTSPR")) return static_cast<int32>(gex::CabSwitch::Lautsprecher);
	if (Id == TEXT("SW_LADEN")) return static_cast<int32>(gex::CabSwitch::Ladeschiene);
	if (Id == TEXT("SW_LANGSAM")) return static_cast<int32>(gex::CabSwitch::Langsamfahrt);
	if (Id == TEXT("SW_TUNNEL")) return static_cast<int32>(gex::CabSwitch::Tunnellicht);
	if (Id == TEXT("SW_STATION")) return static_cast<int32>(gex::CabSwitch::Stationslicht);
	return -1;
}

UStaticMeshComponent* MakePart(AActor* Owner, USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Mat,
	const FVector& Loc, const FVector& ScaleCm, FName Tag, bool bClickable)
{
	UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(Owner);
	C->SetupAttachment(Parent);
	C->SetStaticMesh(Mesh);
	C->SetMobility(EComponentMobility::Movable);
	C->SetMaterial(0, Mat);
	C->SetCastShadow(false);
	if (bClickable)
	{
		C->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		C->SetCollisionResponseToAllChannels(ECR_Ignore);
		C->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		C->ComponentTags.Add(Tag);
	}
	else
	{
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	C->RegisterComponent();
	C->SetRelativeLocation(Loc);
	// Grundformen sind 100 cm groß -> Maßstab = Größe in cm / 100
	C->SetRelativeScale3D(ScaleCm / 100.0f);
	return C;
}
} // namespace GECab

FName FGECabControls::IdFromComponent(const UPrimitiveComponent* Comp)
{
	if (!Comp)
	{
		return NAME_None;
	}
	for (const FName& Tag : Comp->ComponentTags)
	{
		const FString S = Tag.ToString();
		if (S.StartsWith(TEXT("GE:")))
		{
			return FName(*S.Mid(3));
		}
	}
	return NAME_None;
}

FGECabControl* FGECabControls::Find(FName Id)
{
	return Controls.FindByPredicate([Id](const FGECabControl& C) { return C.Id == Id; });
}

void FGECabControls::Build(AActor* Owner, USceneComponent* Console, const FGECabAssets& A, int32 CameraSourceCount,
	TArray<TObjectPtr<UMaterialInstanceDynamic>>& KeepAlive, bool bLeitstand)
{
	using namespace GECab;
	CameraSources = FMath::Max(1, CameraSourceCount);

	// Modellteile aus Blender (Maße in m -> Unreal cm); Material nullptr = Material aus dem Modell
	auto Part = [Owner](USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Mat, const FVector& Loc,
		const FVector& Scale, FName Tag, bool bClickable, const FRotator& Rot = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* M = MakePart(Owner, Parent, Mesh, Mat, Loc, Scale * 100.0f, Tag, bClickable);
		M->SetRelativeRotation(Rot);
		return M;
	};
	auto MakePivot = [Owner, Console](const FVector& Loc)
	{
		USceneComponent* Pv = NewObject<USceneComponent>(Owner);
		Pv->SetupAttachment(Console);
		Pv->SetMobility(EComponentMobility::Movable);
		Pv->RegisterComponent();
		Pv->SetRelativeLocation(Loc);
		return Pv;
	};
	auto Text = [Owner, Console](const FString& Str, const FVector& Loc, float Size, const FColor& Color)
	{
		UTextRenderComponent* T = NewObject<UTextRenderComponent>(Owner);
		T->SetupAttachment(Console);
		T->SetText(FText::FromString(Str));
		T->SetWorldSize(Size);
		T->SetTextRenderColor(Color);
		T->SetHorizontalAlignment(EHTA_Center);
		T->SetVerticalAlignment(EVRTA_TextCenter);
		T->SetCastShadow(false);
		T->RegisterComponent();
		T->SetRelativeLocationAndRotation(Loc, FRotator(90.0f, 180.0f, 0.0f)); // flach, lesbar vom Fahrersitz
		return T;
	};

	for (const FDef& D : Defs)
	{
		if (D.bLeitstandOnly && !bLeitstand)
		{
			continue;
		}
		FGECabControl C;
		C.Id = FName(D.Id);
		C.Kind = D.Kind;
		C.Color = D.Color;
		const FName Tag(*FString::Printf(TEXT("GE:%s"), D.Id));
		const float S = D.Scale;
		const FVector P(D.X, D.Y, PlateZ + D.Z);
		C.Mid = UMaterialInstanceDynamic::Create(A.Emissive, Owner);
		KeepAlive.Add(C.Mid); // sonst räumt die Speicherbereinigung ungenutzte MIDs ab -> Absturz in Update()
		bool bLegend = true;
		switch (D.Kind)
		{
		case EGECabKind::Push:
		case EGECabKind::Lamp:
		{
			// Chrom-Frontring, darin die Leuchtkappe (Taster ragt weiter heraus als der Leuchtmelder)
			Part(Console, A.Bezel, nullptr, P, FVector(S), Tag, true);
			C.RestLocation = P + FVector(0, 0, 0.16f * S);
			C.Moving = MakePivot(C.RestLocation);
			const float H = D.Kind == EGECabKind::Push ? 1.0f : 0.72f;
			Part(C.Moving, A.Lens, C.Mid, FVector::ZeroVector, FVector(S, S, S * H), Tag, true);
			break;
		}
		case EGECabKind::Mushroom:
		{
			// Gelbes Hinweisschild, Schutzkragen, roter Pilzkopf; steht direkt auf dem Pult
			const FVector Base(D.X, D.Y, DeskZ);
			Part(Console, A.MushroomCollar, nullptr, Base, FVector(1.0f), Tag, true);
			C.RestLocation = Base + FVector(0, 0, 0.16f);
			C.Moving = MakePivot(C.RestLocation);
			Part(C.Moving, A.MushroomHead, C.Mid, FVector::ZeroVector, FVector(1.0f), Tag, true);
			Text(D.Label, FVector(D.X - 2.55f, D.Y, DeskZ + 0.17f), 0.55f, FColor(15, 15, 15));
			bLegend = false;
			break;
		}
		case EGECabKind::Key:
		{
			Part(Console, A.KeyBarrel, nullptr, P, FVector(1.0f), Tag, true);
			C.RestLocation = P;
			C.Moving = MakePivot(C.RestLocation);
			Part(C.Moving, A.Key, nullptr, FVector::ZeroVector, FVector(1.0f), Tag, true);
			break;
		}
		case EGECabKind::Knob:
		{
			Part(Console, A.Bezel, nullptr, P, FVector(1.12f, 1.12f, 0.4f), Tag, true);
			C.RestLocation = P + FVector(0, 0, 0.12f);
			C.Moving = MakePivot(C.RestLocation);
			Part(C.Moving, A.Selector, nullptr, FVector::ZeroVector, FVector(1.0f), Tag, true);
			// weiße Zeigerlinie auf der Griffleiste
			MakePart(Owner, C.Moving, A.Cube, C.Mid, FVector(0.6f, 0.0f, 2.17f), FVector(1.6f, 0.22f, 0.04f), Tag, false);
			break;
		}
		case EGECabKind::Lever:
		{
			// Fahrschalter auf eigenem Gehäuse links neben der Tasterplatte; Hebel schwenkt in der Kulisse
			const FVector Base(D.X, D.Y, DeskZ);
			Part(Console, A.LeverGate, nullptr, Base, FVector(1.0f), Tag, true);
			C.RestLocation = Base + FVector(0, 0, 3.2f);
			C.Moving = MakePivot(C.RestLocation);
			MakePart(Owner, C.Moving, A.Cylinder, A.Metal, FVector(0, 0, 5.5f), FVector(1.1f, 1.1f, 11.0f), Tag, true);
			Part(C.Moving, A.LeverKnob, nullptr, FVector(0, 0, 12.0f), FVector(1.0f), Tag, true);
			Text(D.Label, FVector(D.X - 7.6f, D.Y, DeskZ + 0.05f), 0.75f, FColor(220, 222, 225));
			bLegend = false;
			break;
		}
		}

		if (bLegend)
		{
			// Weißes Beschriftungsschild, Breite nach Textlänge
			const float TextSize = 0.58f * S;
			const float Width = FMath::Max(3.4f * S, FCString::Strlen(D.Label) * TextSize * 0.62f + 0.8f * S);
			const FVector L(D.X + D.LegendDX, D.Y + D.LegendDY, PlateZ + D.Z);
			Part(Console, A.Legend, nullptr, L, FVector(S, Width / 3.4f, 1.0f), NAME_None, false);
			Text(D.Label, L + FVector(0, 0, 0.115f), TextSize, FColor(15, 15, 15));
		}
		Controls.Add(C);
	}

	// Anzeige der Gegensprechstelle (Display X 23,7..27,3, Y 64,2..73,8)
	IntercomDisplay = Text(TEXT("BEREIT"), FVector(25.5f, 69.0f, PlateZ + IntercomZ + 0.17f), 0.8f, FColor(120, 255, 150));
}

EGECabKind FGECabControls::KindOf(FName Id) const
{
	const FGECabControl* C = Controls.FindByPredicate([Id](const FGECabControl& X) { return X.Id == Id; });
	return C ? C->Kind : EGECabKind::Push;
}

void FGECabControls::Press(FName Id)
{
	if (FGECabControl* C = Find(Id))
	{
		C->PressTimer = 0.2f;
	}
}

void FGECabControls::Update(const gex::FunicularSim& Sim, float DeltaSeconds, double RealTime, bool bLampTest, int32 CameraSource)
{
	const bool bBlink = FMath::Fmod(RealTime, 0.8) < 0.4;
	const gex::OpState State = Sim.GetState();
	const bool bMoving = State != gex::OpState::Stillstand && State != gex::OpState::Stoerhalt;
	const bool bAnyDoorOpen = Sim.GetTrain(0).Door != gex::DoorState::Zu || Sim.GetTrain(1).Door != gex::DoorState::Zu;
	const gex::Mode Mode = Sim.GetMode();
	const gex::IntercomState Talk = Sim.GetIntercomState();
	const gex::IntercomPartner TalkWith = Sim.GetIntercomPartner();
	const bool bFastBlink = FMath::Fmod(RealTime, 0.4) < 0.2;
	if (IntercomDisplay)
	{
		FString Text = TEXT("BEREIT");
		if (Talk == gex::IntercomState::Eingehend)
		{
			Text = FString::Printf(TEXT("NOTRUF\nZ%d ABT %d"), Sim.GetEmergencyTrain() + 1, Sim.GetEmergencyCompartment());
		}
		else if (Talk != gex::IntercomState::Ruhe)
		{
			const TCHAR* Who = TalkWith == gex::IntercomPartner::Leitstand ? TEXT("LEITSTAND")
				: (TalkWith == gex::IntercomPartner::Talstation ? TEXT("TALSTATION") : TEXT("FAHRGAST"));
			Text = FString::Printf(TEXT("%s\n%s"), Talk == gex::IntercomState::Rufen ? TEXT("RUFE") : TEXT("SPRECHEN"), Who);
		}
		IntercomDisplay->SetText(FText::FromString(Text));
	}

	for (FGECabControl& C : Controls)
	{
		C.PressTimer = FMath::Max(0.0f, C.PressTimer - DeltaSeconds);
		bool bLit = false;
		const FString Id = C.Id.ToString();
		if (Id == TEXT("START")) bLit = (State == gex::OpState::Stillstand && Sim.StartPermitted()) ||
			(Sim.GetAutoPhase() == gex::AutoPhase::Abfahrtssignal && bBlink);
		else if (Id == TEXT("HALT")) bLit = State == gex::OpState::Anhalten;
		else if (Id == TEXT("QUITT")) bLit = Sim.GetFaults().AnyPending() && bBlink;
		else if (Id == TEXT("FG_WECHSEL")) bLit = Sim.IsExchangeRunning() ? bBlink : Sim.GetAutoPhase() == gex::AutoPhase::Bereit;
		else if (Id == TEXT("AUSSTIEG") || Id == TEXT("EINSTIEG"))
		{
			// leuchtet, wenn diese Seite offen ist; blinkt beim Öffnen/Schließen
			const gex::Exchange Want = Id == TEXT("AUSSTIEG") ? gex::Exchange::Aussteigen : gex::Exchange::Einsteigen;
			const gex::DoorState D = Sim.GetTrain(0).Door;
			bLit = bAnyDoorOpen && Sim.GetExchange() == Want && (D == gex::DoorState::Offen || bBlink);
		}
		else if (Id == TEXT("L_TUER_L") || Id == TEXT("L_TUER_R"))
		{
			gex::DoorSide Side;
			bLit = Sim.GetOpenSide(Side) && (Side == gex::DoorSide::Links) == (Id == TEXT("L_TUER_L"));
		}
		else if (Id == TEXT("TUER_ZU")) bLit = Sim.AllDoorsLocked();
		else if (Id == TEXT("RICHTUNG")) bLit = Mode == gex::Mode::Hand || Mode == gex::Mode::Revision;
		else if (Id == TEXT("L_AUTO")) bLit = Mode == gex::Mode::Automatik;
		else if (Id == TEXT("L_HALB")) bLit = Mode == gex::Mode::Halbautomatik;
		else if (Id == TEXT("L_HAND")) bLit = Mode == gex::Mode::Hand;
		else if (Id == TEXT("L_REV")) bLit = Mode == gex::Mode::Revision;
		else if (Id == TEXT("L_STOER")) bLit = Sim.GetFaults().AnyPending();
		else if (Id == TEXT("L_FAHRT")) bLit = bMoving;
		else if (Id == TEXT("L_BREMSE")) bLit = Sim.GetServiceBrake().Applied > 0.5 || Sim.IsSafetyBrakeTripped();
		else if (Id == TEXT("NOTHALT")) bLit = true;
		else if (Id == TEXT("KEY_MODE") || Id == TEXT("KNOB_CAM")) bLit = true;
		else if (Id == TEXT("SPR_BERG")) bLit = TalkWith == gex::IntercomPartner::Leitstand && (Talk == gex::IntercomState::Verbunden || bBlink);
		else if (Id == TEXT("SPR_TAL")) bLit = TalkWith == gex::IntercomPartner::Talstation && (Talk == gex::IntercomState::Verbunden || bBlink);
		else if (Id == TEXT("SPR_AN")) bLit = (Talk == gex::IntercomState::Eingehend && bBlink) || Talk == gex::IntercomState::Verbunden;
		else if (Id == TEXT("SPR_ENDE")) bLit = Talk == gex::IntercomState::Rufen || Talk == gex::IntercomState::Verbunden;
		else if (Id == TEXT("L_ANTRIEB")) bLit = Sim.GetSwitch(gex::CabSwitch::Antrieb) == 1 && !Sim.IsDriveTripped();
		else if (Id == TEXT("L_TUERFREI")) bLit = Sim.GetSwitch(gex::CabSwitch::Tuerfreigabe) == 1;
		else if (Id == TEXT("BREMSPROBE")) bLit = Sim.IsBrakeTestRunning() && bBlink;
		else if (Id == TEXT("L_NOTRUF")) bLit = Sim.IsPassengerEmergency() && (Talk != gex::IntercomState::Eingehend || bFastBlink);
		bLit = bLit || C.PressTimer > 0.0f || bLampTest;

		if (C.Mid)
		{
			const bool bIndicator = C.Kind == EGECabKind::Knob || C.Kind == EGECabKind::Key;
			C.Mid->SetVectorParameterValue(TEXT("Color"), C.Color * (bLit ? 1.0f : 0.25f));
			C.Mid->SetVectorParameterValue(TEXT("EmissiveColor"), C.Color);
			C.Mid->SetScalarParameterValue(TEXT("EmissiveStrength"), bIndicator ? 3.0f : (bLit ? 14.0f : 0.05f));
		}
		if (!C.Moving)
		{
			continue;
		}
		switch (C.Kind)
		{
		case EGECabKind::Push:
			C.Moving->SetRelativeLocation(C.RestLocation - FVector(0, 0, C.PressTimer > 0.0f ? 0.35f : 0.0f));
			break;
		case EGECabKind::Mushroom:
			C.Moving->SetRelativeLocation(C.RestLocation - FVector(0, 0, Sim.IsNotHaltPressed() ? 1.0f : 0.0f));
			break;
		case EGECabKind::Key:
		case EGECabKind::Knob:
		{
			// Stellung: Betriebsart (4), Kamera (n) oder Schalter im Kern (2/3 Stellungen), je um 90° verteilt
			float Angle = 0.0f;
			const int32 Sw = GECab::SwitchFromId(Id);
			if (Id == TEXT("KEY_MODE"))
			{
				Angle = -45.0f + 30.0f * static_cast<int32>(Mode);
			}
			else if (Id == TEXT("KNOB_CAM"))
			{
				Angle = -40.0f + 80.0f * CameraSource / FMath::Max(1, CameraSources - 1);
			}
			else if (Sw >= 0)
			{
				const gex::CabSwitch Which = static_cast<gex::CabSwitch>(Sw);
				const int32 N = gex::SwitchPositions(Which);
				Angle = -45.0f + 90.0f * Sim.GetSwitch(Which) / FMath::Max(1, N - 1);
			}
			C.Moving->SetRelativeRotation(FRotator(0.0f, Angle, 0.0f));
			break;
		}
		default:
			break;
		}
	}
}
