// Strecke, Stationen, Züge und Fahrstandskamera. Hält den Steuerungskern (SimCore) und stellt ihn dar.
// Die Geometrie stammt aus Blender (Scripts/blender, importiert nach /Game/Art/Meshes); Module sind bereits
// geneigt modelliert und werden nur verschoben und um die Hochachse gedreht.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimCore/FunicularSim.h"

#include "GERailwayActor.generated.h"

class UCameraComponent;
class UExponentialHeightFogComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class UPostProcessComponent;
class USpotLightComponent;
class UStaticMesh;
class UStaticMeshComponent;
class UTextureRenderTarget2D;
class UMaterialInstanceDynamic;
class FWidgetRenderer;
class SWidget;

UCLASS()
class GLETSCHEREXPRESS_API AGERailwayActor : public AActor
{
	GENERATED_BODY()

public:
	AGERailwayActor();

	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void Tick(float DeltaSeconds) override;

	gex::FunicularSim& GetSim() { return *Sim; }
	const gex::FunicularSim& GetSim() const { return *Sim; }

	/** Zeitraffer der Simulation (1 = Echtzeit). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Simulation")
	float TimeScale = 1.0f;

	/** Fahrstandsansicht: 0 = Zug 1, 1 = Zug 2, -1 = aus. */
	void SetCabTrain(int32 TrainIndex);
	int32 GetCabTrain() const { return CabTrain; }
	void AddCabLook(float DeltaYaw, float DeltaPitch);
	FTransform GetDefaultViewpoint() const;

	/** Weltpunkt auf der Strecke: X = Streckenposition [m], Lateral = seitlich [m] (Unreal-Y), Height = senkrecht zur Gleisebene [m]. */
	FVector TrackPoint(double X, double Lateral, double Height) const;
	/** Halber Gleisabstand in der Ausweiche an Position X [m]. */
	double LoopOffset(double X) const;
	/** Seitliche Lage des Gleises von Zug TrainIndex an Position X [m]. */
	double TrainLateral(int32 TrainIndex, double X) const;
	/** Gierwinkel [Grad] eines Gleises an Position X (aus der seitlichen Verschiebung). */
	double TrainYaw(int32 TrainIndex, double X) const;

private:
	UInstancedStaticMeshComponent* CreateIsm(FName Name, const TCHAR* MeshPath, bool bShadows = true);
	UStaticMeshComponent* CreateMeshComponent(FName Name, const TCHAR* MeshPath);
	void AddPointLight(USceneComponent* Parent, const FVector& Location, float Lumen, float RadiusMeters,
		const FLinearColor& Color, bool bShadows = false, float SourceRadius = 5.0f);
	void AddSign(const FVector& Location, const FRotator& Rotation, const FString& Text, float SizeCm, const FColor& Color);
	void AddModule(UInstancedStaticMeshComponent* Ism, double X, double Lateral, double YawDeg, const FVector& Scale = FVector::OneVector,
		double ExtraZ = 0.0);

	void BuildStatic();
	void BuildTrackAndTunnel();
	void BuildStations();
	void BuildTrains();
	void BuildAtmosphere();
	void BuildCabScreens();
	void RenderCabScreens(float DeltaSeconds);
	void UpdateDynamic();

	FTransform TrainTransform(int32 TrainIndex) const;
	FVector TrackUp() const;
	FVector TrackForward() const;
	bool IsLoopZone(double X) const;

	TUniquePtr<gex::FunicularSim> Sim;
	int32 CabTrain = -1;
	float CabYaw = 0.0f;
	float CabPitch = 0.0f;
	int32 RopeSegments = 0;
	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> RopeMaterial;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TunnelBoredIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TunnelCorrIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TunnelLoopIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> LoopPortalIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TrackIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> StairIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> FlightIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> GatePostIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> GateArmIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TrainDoorIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> RopeIsm;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> TalHall;

	UPROPERTY()
	TObjectPtr<UStaticMeshComponent> BergCavern;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TrainBodies;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> TrainGlass;

	UPROPERTY()
	TObjectPtr<UCameraComponent> CabCamera;

	UPROPERTY()
	TObjectPtr<UExponentialHeightFogComponent> Fog;

	UPROPERTY()
	TObjectPtr<UPostProcessComponent> PostProcess;

	// FREY-Touchpanel in den Kommandoständen (Slate-Widget -> Render-Target -> Bildschirm-Material)
	UPROPERTY()
	TObjectPtr<UStaticMesh> PlaneMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> ScreenMaterial;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BezelMaterial;

	UPROPERTY()
	TObjectPtr<UTextureRenderTarget2D> ScreenTarget;

	UPROPERTY()
	TObjectPtr<UMaterialInstanceDynamic> ScreenMid;

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> CabScreens;

	TSharedPtr<SWidget> FreyScreenWidget;
	FWidgetRenderer* ScreenRenderer = nullptr;
	float ScreenTimer = 0.0f;
};
