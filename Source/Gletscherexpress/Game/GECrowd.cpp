#include "Game/GECrowd.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ReferenceSkeleton.h"

namespace
{
	const TCHAR* Root = TEXT("/Game/CitySampleCrowd/Character/");

	struct FHead
	{
		bool bFemale;
		const TCHAR* Face;
		TArray<const TCHAR*> Cards;   // Haar/Bart/Schnurrbart (Karten, LOD0)
	};

	// Aus der Inhaltsübersicht (Editor-Python) übernommen
	const TArray<FHead>& Heads()
	{
		static const TArray<FHead> List = {
			{false, TEXT("Male/m_001/Face/m_001_nrw_FaceMesh"), {TEXT("Male/m_001/Hair/Hair/Hair_S_AfroFade_CardsMesh_Group0_LOD0")}},
			{false, TEXT("Male/m_002/Face/m_002_nrw_FaceMesh"), {TEXT("Male/m_002/Hair/Hair/Beard_S_Full_CardsMesh_Group0_LOD0"),
				TEXT("Male/m_002/Hair/Hair/Mustache_L_Messy_CardsMesh_Group0_LOD0"),
				TEXT("Male/m_002/Hair/Hair/Hair_S_CurlyFade_Cards/Hair_S_CurlyFade_CardsMesh_Group0_LOD0")}},
			{false, TEXT("Male/m_003/Face/m_003_nrw_FaceMesh"), {TEXT("Male/m_003/Hair/Hair/Goatee_S_ChinStrap_CardsMesh_Group0_LOD0"),
				TEXT("Male/m_003/Hair/Hair/Hair_M_SideSweptFringe_CardsMesh_Group0_LOD0"),
				TEXT("Male/m_003/Hair/Hair/Mustache_L_Wavy_CardsMesh_Group0_LOD0")}},
			{false, TEXT("Male/m_004/Face/m_004_nrw_FaceMesh"), {TEXT("Male/m_002/Hair/Hair/Hair_S_CurlyFade_Cards/Hair_S_CurlyFade_CardsMesh_Group0_LOD0")}},   // PulledBack/Coil: Karten ohne Material
			{false, TEXT("Male/m_005/Face/m_005_nrw_FaceMesh"), {}},
			{false, TEXT("Male/m_006/Face/m_006_nrw_FaceMesh"), {TEXT("Male/m_006/Hair/Hair/Hair_S_HairLoss_Modified/Hair_S_HairLoss_CardsMesh_Group0_LOD0")}},
			{true, TEXT("Female/f_001/Face/f_001_nrw_FaceMesh"), {TEXT("Female/f_002/Hair/Hair/Hair_S_Pixie_CardsMesh_Group0_LOD0")}},
			{true, TEXT("Female/f_002/Face/f_002_nrw_FaceMesh"), {TEXT("Female/f_002/Hair/Hair/Hair_S_Pixie_CardsMesh_Group0_LOD0")}},
			{true, TEXT("Female/f_003/Face/f_003_nrw_FaceMesh"), {TEXT("Female/f_003/Hair/Hair/Hair_S_LowPonytail_CardsMesh_Group0_LOD0")}},
			{true, TEXT("Female/f_004/Face/f_004_nrw_FaceMesh"), {TEXT("Female/f_004/Hair/Hair/Hair_S_Updo_CardsMesh_Group0_LOD0")}},
			{true, TEXT("Female/f_005/Face/f_005_nrw_FaceMesh"), {TEXT("Female/f_005/Hair/Hair/Hair_M_BobCurly_CardsMesh_Group0_LOD0")}},
			{true, TEXT("Female/f_006/Face/f_006_nrw_FaceMesh"), {}},
		};
		return List;
	}

	template <typename T>
	T* Load(const FString& Rel)
	{
		const FString Name = FPaths::GetBaseFilename(Rel);
		return LoadObject<T>(nullptr, *FString::Printf(TEXT("%s%s.%s"), Root, *Rel, *Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Komponentenraum-Transform eines Knochens in der Referenzpose. */
	FTransform RefBoneComponentSpace(const USkeletalMesh* Mesh, FName Bone)
	{
		if (!Mesh)
		{
			return FTransform::Identity;
		}
		const FReferenceSkeleton& Ref = Mesh->GetRefSkeleton();
		int32 Index = Ref.FindBoneIndex(Bone);
		FTransform Result = FTransform::Identity;
		while (Index != INDEX_NONE)
		{
			Result = Result * Ref.GetRefBonePose()[Index];
			Index = Ref.GetParentIndex(Index);
		}
		return Result;
	}

	// Freizeitkleidung in Bergfarben (Oberteil): Anorak-Rot, Petrol, Marine, Senf, Tanne, Grau, Schwarz, Orange
	// Kleidungsfarben (linear): eher gedeckt, wie Outdoor-Kleidung
	const FLinearColor Palette[] = {
		FLinearColor(0.30f, 0.03f, 0.03f), FLinearColor(0.02f, 0.16f, 0.18f), FLinearColor(0.03f, 0.05f, 0.14f),
		FLinearColor(0.30f, 0.19f, 0.03f), FLinearColor(0.04f, 0.12f, 0.06f), FLinearColor(0.16f, 0.16f, 0.17f),
		FLinearColor(0.025f, 0.025f, 0.03f), FLinearColor(0.38f, 0.10f, 0.015f), FLinearColor(0.07f, 0.05f, 0.035f)};
}

bool GECrowd::bForceBackpack = false;

bool GECrowd::IsAvailable()
{
	return Load<USkeletalMesh>(TEXT("Male/NormalWeight/Meshes/m_tal_nrw_base")) != nullptr;
}

USceneComponent* GECrowd::SpawnPerson(AActor* Owner, USceneComponent* Parent, const FTransform& Relative, FRandomStream& Rng,
	TArray<TObjectPtr<USceneComponent>>& OutComponents, UAnimSequence** OutIdle, UAnimSequence** OutWalk)
{
	const TArray<FHead>& List = Heads();
	const int32 HeadIdx = Rng.RandRange(0, List.Num() - 1);
	const FHead& Head = List[HeadIdx];
	const bool bF = Head.bFemale;
	// Statur: normal häufiger als schlank/kräftig
	const int32 W = Rng.FRand() < 0.6f ? 0 : (Rng.FRand() < 0.5f ? 1 : 2);
	const TCHAR* WeightDir[] = {TEXT("NormalWeight"), TEXT("OverWeight"), TEXT("UnderWeight")};
	const TCHAR* WeightTag[] = {TEXT("nrw"), TEXT("ovw"), TEXT("unw")};
	const FString Sex = bF ? TEXT("Female") : TEXT("Male");
	const FString Pre = FString::Printf(TEXT("%s/%s/Meshes/%s_tal_%s_"), *Sex, WeightDir[W], bF ? TEXT("f") : TEXT("m"), WeightTag[W]);

	USkeletalMesh* BaseMesh = Load<USkeletalMesh>(Pre + TEXT("base"));
	if (!BaseMesh || !Owner)
	{
		return nullptr;
	}
	auto Track = [&OutComponents](USceneComponent* C) { OutComponents.Add(C); return C; };

	// Führung: unsichtbares Basisskelett mit Idle-Animation (zufälliger Startpunkt)
	USkeletalMeshComponent* Base = NewObject<USkeletalMeshComponent>(Owner);
	Base->SetupAttachment(Parent);
	Base->SetSkeletalMesh(BaseMesh);
	Base->SetRelativeTransform(Relative);
	Base->SetHiddenInGame(true);
	Base->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Base->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Base->SetCastShadow(false);
	Base->RegisterComponent();
	Track(Base);
	const TCHAR* SetTag = bF ? (W == 0 ? TEXT("FTN") : (W == 1 ? TEXT("FTO") : TEXT("FTU")))
		: (W == 0 ? TEXT("MTN") : (W == 1 ? TEXT("MTO") : TEXT("MTU")));
	const bool bPhone = Rng.FRand() < 0.2f;
	FString AnimName;
	if (bF)
	{
		const TCHAR* Vars[] = {TEXT("N_Idle_Base"), TEXT("N_Idle_VarA"), TEXT("N_Idle_VarB"), TEXT("N_Idle_VarC"), TEXT("N_Idle_VarD")};
		AnimName = bPhone ? TEXT("CellPhoneIdle_1") : Vars[Rng.RandRange(0, 4)];
	}
	else
	{
		const TCHAR* Vars[] = {TEXT("N_Idle"), TEXT("N_Idle_B"), TEXT("N_Idle_C"), TEXT("N_Idle_D"), TEXT("N_Idle_E")};
		AnimName = bPhone ? TEXT("Phone_LookAt_A") : Vars[Rng.RandRange(0, 4)];
	}
	if (UAnimSequence* Anim = Load<UAnimSequence>(FString::Printf(TEXT("Anims/Loco/%s_Set/%s_%s"), SetTag, SetTag, *AnimName)))
	{
		Base->PlayAnimation(Anim, true);
		Base->SetPosition(Rng.FRandRange(0.0f, Anim->GetPlayLength()), false);
		Base->SetPlayRate(Rng.FRandRange(0.9f, 1.08f));
		if (OutIdle)
		{
			*OutIdle = Anim;
		}
	}
	if (OutWalk)
	{
		// Gehen auf der Stelle: Wurzelknochen festhalten, die Figur bewegt der Fahrgastfluss (GEFlow.cpp)
		const FString WalkName = bF ? FString::Printf(TEXT("Anims/Loco/%s_Set/%s_N_Walk_F"), SetTag, SetTag)
			: FString::Printf(TEXT("Anims/Loco/%s_Set/%s_N_Walk_F_VarB"), SetTag, SetTag);
		UAnimSequence* Walk = Load<UAnimSequence>(WalkName);
		if (!Walk)
		{
			Walk = Load<UAnimSequence>(TEXT("Anims/Loco/MTN_N_Walk_InPlace"));
		}
		if (Walk)
		{
			Walk->bForceRootLock = true;
		}
		*OutWalk = Walk;
	}

	auto Follow = [&](USkeletalMesh* Mesh) -> USkeletalMeshComponent*
	{
		if (!Mesh)
		{
			return nullptr;
		}
		USkeletalMeshComponent* C = NewObject<USkeletalMeshComponent>(Owner);
		C->SetupAttachment(Base);
		C->SetSkeletalMesh(Mesh);
		C->SetLeaderPoseComponent(Base);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->bCastDynamicShadow = true;
		C->RegisterComponent();
		Track(C);
		return C;
	};

	// Kleidung: Freizeit/Wandern statt Büro
	const TArray<const TCHAR*> Tops = bF
		? TArray<const TCHAR*>{TEXT("scoopneck"), TEXT("scoopneck_croppedJacket"), TEXT("buttonDown"), TEXT("turtleneck"), TEXT("turtleneck_blazer")}
		: TArray<const TCHAR*>{TEXT("crewneck"), TEXT("turtleneck"), TEXT("crewneck_blazer"), TEXT("buttonOpen"), TEXT("buttonDown")};
	const TArray<const TCHAR*> Bottoms = bF ? TArray<const TCHAR*>{TEXT("jeans"), TEXT("slacks"), TEXT("jeans")}
		: TArray<const TCHAR*>{TEXT("jeans"), TEXT("jeansLong"), TEXT("slacks")};
	const TArray<const TCHAR*> Shoes = {TEXT("loafers"), TEXT("oxfords")};
	Follow(Load<USkeletalMesh>(Pre + TEXT("body")));
	const int32 TopIdx = Rng.RandRange(0, Tops.Num() - 1);
	USkeletalMeshComponent* Top = Follow(Load<USkeletalMesh>(Pre + Tops[TopIdx]));
	const int32 BottomIdx = Rng.RandRange(0, Bottoms.Num() - 1);
	USkeletalMeshComponent* Bottom = Follow(Load<USkeletalMesh>(Pre + Bottoms[BottomIdx]));
	Follow(Load<USkeletalMesh>(Pre + Shoes[Rng.RandRange(0, Shoes.Num() - 1)]));

	// Kleidungsmuster im City-Sample-Material: Textur-Array je Musterfamilie (statischer Schalter Casual/Shirt/Suit).
	// Ohne das Crowd-System der City Sample steht überall Muster 0 mit schwarzer Musterfarbe -> dunkle Flecken (auch auf
	// Hosen). Im Rundgang (-GECrowdTest) ermittelt: Muster 6 ist bei Casual leer (einfarbig), bei Shirt Nadelstreifen,
	// bei Suit Karo -> für alle Teile Muster 6 (Kanal A und B).
	auto Plain = [](UMaterialInstanceDynamic* Mid)
	{
		for (const TCHAR* Ch : {TEXT("A"), TEXT("B")})
		{
			FLinearColor Main;
			if (Mid->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(FString(Ch) + TEXT("_CrowdColor_main"))), Main))
			{
				// Musterfarbe als dunklere Tönung (Hemd: Nadelstreifen, Sakko: Karo). Variationsfarben (*_var) NICHT setzen:
				// ihr Standard (Alpha 0) schaltet die Makro-Variation ab, jede eigene Farbe erzeugt wieder Flecken.
				FLinearColor Pat = Main * 0.6f;
				Pat.A = Main.A;
				Mid->SetVectorParameterValue(FName(FString(Ch) + TEXT("_CrowdColor_pattern")), Pat);
				Mid->SetScalarParameterValue(FName(FString(Ch) + TEXT("_Pattern_Select")), 6.0f);
			}
		}
	};
	auto HasCrowdColor = [](UMaterialInterface* Mat)
	{
		FLinearColor Dummy;
		return Mat && Mat->GetVectorParameterValue(FHashedMaterialParameterInfo(FName(TEXT("A_CrowdColor_main"))), Dummy);
	};
	if (Top)
	{
		const FLinearColor Col = Palette[Rng.RandRange(0, UE_ARRAY_COUNT(Palette) - 1)];
		for (int32 I = 0; I < Top->GetNumMaterials(); ++I)
		{
			UMaterialInterface* Mat = Top->GetMaterial(I);
			if (!HasCrowdColor(Mat))
			{
				continue;
			}
			const FString Name = Mat->GetName();
			const bool bCasual = Name.Contains(TEXT("crewneck")) || Name.Contains(TEXT("turtleneck")) || Name.Contains(TEXT("scoopneck"));
			if (UMaterialInstanceDynamic* Mid = Top->CreateAndSetMaterialInstanceDynamic(I))
			{
				// Pullover/Hemd in Palettenfarbe; Sakko/Jacke (zweites Material) bleibt in gedeckter Originalfarbe
				if (bCasual || Top->GetNumMaterials() == 1)
				{
					Mid->SetVectorParameterValue(TEXT("A_CrowdColor_main"), Col);
				}
				Plain(Mid);
			}
		}
	}
	// Kleidung wirft keinen Schatten: ihre Schattengeometrie folgt der Leader-Pose nicht sauber und verschattet die
	// Kleidung selbst (dunkle Flecken auf Brust/Ärmeln, im Prüfaufbau -GECrowdTest eindeutig). Den Schatten der Figur
	// wirft der Körper-Mesh darunter.
	for (USkeletalMeshComponent* C : {Top, Bottom})
	{
		if (C)
		{
			C->SetCastShadow(false);
		}
	}
	if (Bottom)
	{
		for (int32 I = 0; I < Bottom->GetNumMaterials(); ++I)
		{
			if (HasCrowdColor(Bottom->GetMaterial(I)))
			{
				if (UMaterialInstanceDynamic* Mid = Bottom->CreateAndSetMaterialInstanceDynamic(I))
				{
					Plain(Mid);
				}
			}
		}
	}

	// Gesicht (MetaHuman) und Haar-/Bartkarten am Kopfknochen
	if (USkeletalMeshComponent* Face = Follow(Load<USkeletalMesh>(Head.Face)))
	{
		const FTransform HeadRef = RefBoneComponentSpace(Face->GetSkeletalMeshAsset(), TEXT("head"));
		for (const TCHAR* Card : Head.Cards)
		{
			if (UStaticMesh* CardMesh = Load<UStaticMesh>(Card))
			{
				UStaticMeshComponent* H = NewObject<UStaticMeshComponent>(Owner);
				H->SetStaticMesh(CardMesh);
				H->SetupAttachment(Face, TEXT("head"));
				H->SetRelativeTransform(HeadRef.Inverse());
				H->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				H->RegisterComponent();
				Track(H);
			}
		}
	}

	// Wanderrucksack bei etwa der Hälfte
	if (Rng.FRand() < 0.5f || GECrowd::bForceBackpack)
	{
		const TCHAR* PackW[] = {TEXT("nrw"), TEXT("ovw"), bF ? TEXT("unw") : TEXT("uvw")};
		const FString Pack = FString::Printf(TEXT("Accessories/%s_%s_backpack%s"), bF ? TEXT("f") : TEXT("m"), PackW[W],
			Rng.FRand() < 0.5f ? TEXT("A") : TEXT("B"));
		if (UStaticMesh* PackMesh = Load<UStaticMesh>(Pack))
		{
			// Rucksack-Mesh (Vertex-Auswertung): Träger blickt im Mesh nach -Y, Riemenschlaufe y -31..-10 = Oberkörper,
			// Rucksack y -10..+12, Riemen-Oberkante z 54 = Schulter. Figuren blicken nach +Y -> 180° drehen, Oberkörper
			// auf y 0 schieben (-20 cm), Schulter auf ~148 cm (Frau ~140 cm). Über spine_03 mit der Animation geführt.
			const FTransform SpineRef = RefBoneComponentSpace(BaseMesh, TEXT("spine_03"));
			const FTransform InComp(FRotator(0.0, 180.0, 0.0), FVector(0.0, -20.0, bF ? 89.0 : 94.0));
			UStaticMeshComponent* P = NewObject<UStaticMeshComponent>(Owner);
			P->SetStaticMesh(PackMesh);
			P->SetupAttachment(Base, TEXT("spine_03"));
			P->SetRelativeTransform(InComp * SpineRef.Inverse());
			P->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			P->RegisterComponent();
			Track(P);
		}
	}
	return Base;
}

void GECrowd::SetActive(USceneComponent* Person, bool bActive)
{
	USkeletalMeshComponent* Base = Cast<USkeletalMeshComponent>(Person);
	if (!Base)
	{
		return;
	}
	Base->bPauseAnims = !bActive;
	Base->SetComponentTickEnabled(bActive);
	TArray<USceneComponent*> Parts;
	Base->GetChildrenComponents(true, Parts);
	for (USceneComponent* C : Parts)
	{
		if (USkinnedMeshComponent* S = Cast<USkinnedMeshComponent>(C))
		{
			S->SetComponentTickEnabled(bActive);
		}
	}
}

void GECrowd::SetAnimation(USceneComponent* Person, UAnimSequence* Anim, float PlayRate)
{
	USkeletalMeshComponent* Base = Cast<USkeletalMeshComponent>(Person);
	if (!Base || !Anim)
	{
		return;
	}
	Base->PlayAnimation(Anim, true);
	Base->SetPosition(FMath::FRandRange(0.0f, Anim->GetPlayLength()), false);
	Base->SetPlayRate(PlayRate);
}
