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
	float Z = 0.0f; // Höhe über der Tasterplatte (Gegensprechstelle steht 1,6 cm höher)
};

constexpr float IntercomZ = 1.6f;

const FLinearColor Green(0.1f, 1.0f, 0.25f);
const FLinearColor Yellow(1.0f, 0.75f, 0.05f);
const FLinearColor Blue(0.15f, 0.45f, 1.0f);
const FLinearColor White(1.0f, 0.95f, 0.85f);
const FLinearColor Red(1.0f, 0.08f, 0.05f);

// Anordnung nach dem Foto des Kommandostands: links Leuchttaster, Mitte HMI, rechts Schlüssel-/Drehschalter
const FDef Defs[] = {
	{TEXT("START"), 18, -58, EGECabKind::Push, Green, TEXT("START")},
	{TEXT("HALT"), 18, -50, EGECabKind::Push, Yellow, TEXT("HALT")},
	{TEXT("QUITT"), 18, -42, EGECabKind::Push, Blue, TEXT("QUITT")},
	{TEXT("TUER_AUF"), 18, -34, EGECabKind::Push, White, TEXT("TÜR AUF")},
	{TEXT("TUER_ZU"), 18, -26, EGECabKind::Push, White, TEXT("TÜR ZU")},
	{TEXT("RICHTUNG"), 26, -58, EGECabKind::Push, White, TEXT("RICHTG")},
	{TEXT("DS_TUER"), 26, -50, EGECabKind::Push, White, TEXT("DS TÜR")},
	{TEXT("DS_STOER"), 26, -42, EGECabKind::Push, White, TEXT("DS STÖR")},
	{TEXT("LAMPTEST"), 26, -34, EGECabKind::Push, White, TEXT("L-TEST")},
	{TEXT("HUPE"), 26, -26, EGECabKind::Push, Yellow, TEXT("SIGNAL")},
	{TEXT("L_AUTO"), 34, -58, EGECabKind::Lamp, Green, TEXT("AUTO")},
	{TEXT("L_HALB"), 34, -50, EGECabKind::Lamp, Green, TEXT("HALB")},
	{TEXT("L_HAND"), 34, -42, EGECabKind::Lamp, Green, TEXT("HAND")},
	{TEXT("L_REV"), 34, -34, EGECabKind::Lamp, Green, TEXT("REV")},
	{TEXT("L_STOER"), 34, -26, EGECabKind::Lamp, Red, TEXT("STÖRG")},
	{TEXT("KEY_MODE"), 22, 18, EGECabKind::Key, White, TEXT("BETRIEBSART")},
	{TEXT("KNOB_CAM"), 22, 32, EGECabKind::Knob, White, TEXT("KAMERA")},
	{TEXT("L_FAHRT"), 34, 18, EGECabKind::Lamp, Green, TEXT("FAHRT")},
	{TEXT("L_BREMSE"), 34, 32, EGECabKind::Lamp, Yellow, TEXT("BREMSE")},
	{TEXT("NOTHALT"), 28, 52, EGECabKind::Mushroom, Red, TEXT("NOT-HALT")},
	{TEXT("LEVER"), 26, -80, EGECabKind::Lever, White, TEXT("FAHRHEBEL")},
	// Gegensprechstelle rechts (Gehäuse X 12..42, Y 62..84 aus build_cab.py)
	{TEXT("SPR_BERG"), 17, 64.5f, EGECabKind::Push, White, TEXT("RUF BERG"), IntercomZ},
	{TEXT("SPR_TAL"), 17, 69.9f, EGECabKind::Push, White, TEXT("RUF TAL"), IntercomZ},
	{TEXT("SPR_AN"), 17, 75.3f, EGECabKind::Push, Green, TEXT("ANNEHMEN"), IntercomZ},
	{TEXT("SPR_ENDE"), 17, 80.7f, EGECabKind::Push, Red, TEXT("ENDE"), IntercomZ},
	{TEXT("L_NOTRUF"), 35.5f, 64.0f, EGECabKind::Lamp, Red, TEXT("NOTRUF"), IntercomZ},
};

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

void FGECabControls::Build(AActor* Owner, USceneComponent* Console, const FGECabAssets& A, int32 CameraSourceCount)
{
	using namespace GECab;
	CameraSources = FMath::Max(1, CameraSourceCount);
	for (const FDef& D : Defs)
	{
		FGECabControl C;
		C.Id = FName(D.Id);
		C.Kind = D.Kind;
		C.Color = D.Color;
		const FName Tag(*FString::Printf(TEXT("GE:%s"), D.Id));
		const FVector P(D.X, D.Y, PlateZ + D.Z);

		auto MakePivot = [Owner, Console](const FVector& Loc)
		{
			USceneComponent* Pv = NewObject<USceneComponent>(Owner);
			Pv->SetupAttachment(Console);
			Pv->SetMobility(EComponentMobility::Movable);
			Pv->RegisterComponent();
			Pv->SetRelativeLocation(Loc);
			return Pv;
		};
		C.Mid = UMaterialInstanceDynamic::Create(A.Emissive, Owner);
		switch (D.Kind)
		{
		case EGECabKind::Push:
		case EGECabKind::Lamp:
		{
			MakePart(Owner, Console, A.Cylinder, A.Dark, P + FVector(0, 0, 0.3f), FVector(3.4f, 3.4f, 0.6f), Tag, true);
			const float H = D.Kind == EGECabKind::Push ? 1.1f : 0.5f;
			C.RestLocation = P + FVector(0, 0, 0.6f + H * 0.5f);
			C.Moving = MakePivot(C.RestLocation);
			MakePart(Owner, C.Moving, A.Cylinder, C.Mid, FVector::ZeroVector, FVector(2.4f, 2.4f, H), Tag, true);
			break;
		}
		case EGECabKind::Mushroom:
		{
			MakePart(Owner, Console, A.Cylinder, A.Yellow, FVector(D.X, D.Y, 92.0f + 0.6f), FVector(6.4f, 6.4f, 1.2f), Tag, true);
			MakePart(Owner, Console, A.Cylinder, A.Dark, FVector(D.X, D.Y, 92.0f + 2.0f), FVector(2.2f, 2.2f, 1.6f), Tag, true);
			C.RestLocation = FVector(D.X, D.Y, 92.0f + 3.4f);
			C.Moving = MakePivot(C.RestLocation);
			MakePart(Owner, C.Moving, A.Sphere, C.Mid, FVector::ZeroVector, FVector(5.0f, 5.0f, 2.6f), Tag, true);
			break;
		}
		case EGECabKind::Key:
		case EGECabKind::Knob:
		{
			MakePart(Owner, Console, A.Cylinder, A.Metal, P + FVector(0, 0, 0.25f), FVector(4.2f, 4.2f, 0.5f), Tag, true);
			C.RestLocation = P + FVector(0, 0, 1.2f);
			C.Moving = MakePivot(C.RestLocation);
			MakePart(Owner, C.Moving, A.Cube, A.Dark, FVector::ZeroVector,
				D.Kind == EGECabKind::Key ? FVector(3.6f, 1.0f, 1.4f) : FVector(2.6f, 2.6f, 1.6f), Tag, true);
			MakePart(Owner, C.Moving, A.Cube, C.Mid, FVector(1.2f, 0.0f, 0.75f), FVector(0.9f, 0.3f, 0.12f), Tag, false);
			break;
		}
		case EGECabKind::Lever:
		{
			// Fahrschalter auf eigenem Sockel links neben der Tasterplatte
			MakePart(Owner, Console, A.Cube, A.Dark, FVector(D.X, D.Y, 92.0f + 2.0f), FVector(12.0f, 10.0f, 4.0f), Tag, true);
			C.RestLocation = FVector(D.X, D.Y, 92.0f + 4.5f);
			C.Moving = MakePivot(C.RestLocation);
			MakePart(Owner, C.Moving, A.Sphere, A.Metal, FVector::ZeroVector, FVector(2.4f, 2.4f, 2.4f), Tag, true);
			MakePart(Owner, C.Moving, A.Cylinder, A.Metal, FVector(0, 0, 6.5f), FVector(1.2f, 1.2f, 13.0f), Tag, true);
			MakePart(Owner, C.Moving, A.Sphere, C.Mid, FVector(0, 0, 13.5f), FVector(4.4f, 4.4f, 4.4f), Tag, true);
			break;
		}
		}

		// Beschriftung flach auf der Platte, lesbar vom Fahrersitz
		UTextRenderComponent* Label = NewObject<UTextRenderComponent>(Owner);
		Label->SetupAttachment(Console);
		Label->SetText(FText::FromString(D.Label));
		Label->SetWorldSize(D.Z > 0.0f ? 0.85f : 1.15f);
		Label->SetTextRenderColor(D.Z > 0.0f ? FColor(225, 228, 230) : FColor(20, 20, 22)); // hell auf dem dunklen Sprechstellengehäuse
		Label->SetHorizontalAlignment(EHTA_Center);
		Label->SetVerticalAlignment(EVRTA_TextCenter);
		Label->RegisterComponent();
		Label->SetRelativeLocationAndRotation(FVector(D.X - 3.4f, D.Y, PlateZ + D.Z + 0.05f), FRotator(90.0f, 180.0f, 0.0f));
		Controls.Add(C);
	}

	// Anzeige der Gegensprechstelle (Display X 24..28, Y 67..81)
	IntercomDisplay = NewObject<UTextRenderComponent>(Owner);
	IntercomDisplay->SetupAttachment(Console);
	IntercomDisplay->SetWorldSize(0.9f);
	IntercomDisplay->SetTextRenderColor(FColor(120, 255, 150));
	IntercomDisplay->SetHorizontalAlignment(EHTA_Center);
	IntercomDisplay->SetVerticalAlignment(EVRTA_TextCenter);
	IntercomDisplay->RegisterComponent();
	IntercomDisplay->SetRelativeLocationAndRotation(FVector(26.0f, 74.0f, PlateZ + IntercomZ + 0.35f), FRotator(90.0f, 180.0f, 0.0f));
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
		else if (Id == TEXT("TUER_AUF")) bLit = bAnyDoorOpen;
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
		else if (Id == TEXT("LEVER")) bLit = Sim.GetLever() > 0.01;
		else if (Id == TEXT("SPR_BERG")) bLit = TalkWith == gex::IntercomPartner::Leitstand && (Talk == gex::IntercomState::Verbunden || bBlink);
		else if (Id == TEXT("SPR_TAL")) bLit = TalkWith == gex::IntercomPartner::Talstation && (Talk == gex::IntercomState::Verbunden || bBlink);
		else if (Id == TEXT("SPR_AN")) bLit = (Talk == gex::IntercomState::Eingehend && bBlink) || Talk == gex::IntercomState::Verbunden;
		else if (Id == TEXT("SPR_ENDE")) bLit = Talk == gex::IntercomState::Rufen || Talk == gex::IntercomState::Verbunden;
		else if (Id == TEXT("L_NOTRUF")) bLit = Sim.IsPassengerEmergency() && (Talk != gex::IntercomState::Eingehend || bFastBlink);
		bLit = bLit || C.PressTimer > 0.0f || bLampTest;

		if (C.Mid)
		{
			const bool bIndicator = Id == TEXT("KEY_MODE") || Id == TEXT("KNOB_CAM");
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
			C.Moving->SetRelativeRotation(FRotator(0.0f, -45.0f + 30.0f * static_cast<int32>(Mode), 0.0f));
			break;
		case EGECabKind::Knob:
			C.Moving->SetRelativeRotation(FRotator(0.0f, -40.0f + 80.0f * CameraSource / FMath::Max(1, CameraSources - 1), 0.0f));
			break;
		case EGECabKind::Lever:
			C.Moving->SetRelativeRotation(FRotator(-30.0f * static_cast<float>(Sim.GetLever()), 0.0f, 0.0f));
			break;
		default:
			break;
		}
	}
}
