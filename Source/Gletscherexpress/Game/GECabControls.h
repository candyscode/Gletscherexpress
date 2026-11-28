// Bedienelemente eines Kommandostands (Taster, Leuchtmelder, Not-Halt, Schlüsselschalter, Fahrhebel).
// Jedes Element besteht aus eigenen Mesh-Komponenten am Pult, ist anklickbar (Tag "GE:<Id>") und leuchtet
// abhängig vom Zustand des Steuerungskerns.
#pragma once

#include "CoreMinimal.h"

class AActor;
class UMaterialInstanceDynamic;
class UMaterialInterface;
class UPrimitiveComponent;
class USceneComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextRenderComponent;

namespace gex
{
class FunicularSim;
}

enum class EGECabKind : uint8
{
	Push,
	Lamp,
	Mushroom,
	Key,
	Knob,
	Lever
};

struct FGECabAssets
{
	UStaticMesh* Cylinder = nullptr;
	UStaticMesh* Cube = nullptr;
	UStaticMesh* Sphere = nullptr;
	UMaterialInterface* Emissive = nullptr; // M_Solid-basierte Instanz (Color/EmissiveColor/EmissiveStrength)
	UMaterialInterface* Dark = nullptr;
	UMaterialInterface* Metal = nullptr;
	UMaterialInterface* Yellow = nullptr;
	// Bedienelement-Teile aus Blender (build_cab.py, SM_Ctl*)
	UStaticMesh* Bezel = nullptr;
	UStaticMesh* Lens = nullptr;
	UStaticMesh* Selector = nullptr;
	UStaticMesh* KeyBarrel = nullptr;
	UStaticMesh* Key = nullptr;
	UStaticMesh* MushroomHead = nullptr;
	UStaticMesh* MushroomCollar = nullptr;
	UStaticMesh* Legend = nullptr;
	UStaticMesh* LeverGate = nullptr;
	UStaticMesh* LeverKnob = nullptr;
};

struct FGECabControl
{
	FName Id;
	EGECabKind Kind = EGECabKind::Push;
	FLinearColor Color = FLinearColor::White;
	USceneComponent* Moving = nullptr;        // unskalierter Drehpunkt: Kappe / Knebel / Hebel
	UMaterialInstanceDynamic* Mid = nullptr;
	FVector RestLocation = FVector::ZeroVector;
	float PressTimer = 0.0f;
};

class FGECabControls
{
public:
	/** KeepAlive: GC-sichere Liste (UPROPERTY im Besitzer) – die Leucht-Materialien werden nur hier roh referenziert. */
	void Build(AActor* Owner, USceneComponent* Console, const FGECabAssets& Assets, int32 CameraSourceCount,
		TArray<TObjectPtr<UMaterialInstanceDynamic>>& KeepAlive, bool bLeitstand = false);
	void Update(const gex::FunicularSim& Sim, float DeltaSeconds, double RealTime, bool bLampTest, int32 CameraSource);
	void Press(FName Id);

	/** Bauart eines Elements (für das passende Klickgeräusch). */
	EGECabKind KindOf(FName Id) const;
	/** Id eines angeklickten Elements (aus dem Komponenten-Tag "GE:<Id>"), sonst NAME_None. */
	static FName IdFromComponent(const UPrimitiveComponent* Comp);

private:
	FGECabControl* Find(FName Id);

	TArray<FGECabControl> Controls;
	int32 CameraSources = 1;
	UTextRenderComponent* IntercomDisplay = nullptr; // Anzeige der Gegensprechstelle
};
