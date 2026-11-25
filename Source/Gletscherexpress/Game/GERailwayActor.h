// Strecke, Stationen, Züge und Fahrstandskamera. Hält den Steuerungskern (SimCore) und stellt ihn dar.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "SimCore/FunicularSim.h"

#include "GERailwayActor.generated.h"

class UCameraComponent;
class UInstancedStaticMeshComponent;
class UMaterialInterface;
class USpotLightComponent;
class UStaticMesh;

UCLASS()
class GLETSCHEREXPRESS_API AGERailwayActor : public AActor
{
	GENERATED_BODY()

public:
	AGERailwayActor();

	virtual void BeginPlay() override;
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

	/** Weltpunkt auf der Strecke: X = Streckenposition [m], Lateral = seitlich [m], Height = senkrecht zur Gleisebene [m]. */
	FVector TrackPoint(double X, double Lateral, double Height) const;
	/** Halber Gleisabstand in der Ausweiche an Position X [m]. */
	double LoopOffset(double X) const;
	/** Seitliche Lage des Gleises von Zug TrainIndex an Position X [m]. */
	double TrainLateral(int32 TrainIndex, double X) const;

private:
	UInstancedStaticMeshComponent* CreateIsm(FName Name, bool bCylinder);
	void ApplyColor(UInstancedStaticMeshComponent* Ism, const FLinearColor& Color, float Roughness = 0.7f);
	void AddBeam(UInstancedStaticMeshComponent* Ism, double X0, double Lat0, double X1, double Lat1, double HeightCenter,
		double Width, double Thickness);
	void AddPointLight(const FVector& Location, float Lumen, float RadiusMeters, const FLinearColor& Color);
	void AddSign(const FVector& Location, const FRotator& Rotation, const FString& Text, float SizeCm, const FColor& Color);

	void BuildStatic();
	void BuildTrack();
	void BuildTunnel();
	void BuildStation(bool bTop);
	void BuildDynamicInstances();
	void UpdateDynamic();

	double CompartmentLength() const;
	FVector TrackUp() const;
	FVector TrackForward() const;

	TUniquePtr<gex::FunicularSim> Sim;
	int32 CabTrain = -1;
	float CabYaw = 0.0f;
	float CabPitch = 0.0f;
	int32 RopeSegments = 0;
	bool bBuilt = false;

	UPROPERTY()
	TObjectPtr<USceneComponent> SceneRoot;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY()
	TObjectPtr<UStaticMesh> CylinderMesh;

	UPROPERTY()
	TObjectPtr<UMaterialInterface> BaseMaterial;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TunnelIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> RailIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> SleeperIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> StationIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> PlatformIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> LampIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> PlatformDoorIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> BodyIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> WindowIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> ChassisIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> TrainDoorIsm;

	UPROPERTY()
	TObjectPtr<UInstancedStaticMeshComponent> RopeIsm;

	UPROPERTY()
	TObjectPtr<UCameraComponent> CabCamera;

	UPROPERTY()
	TArray<TObjectPtr<USpotLightComponent>> HeadLights;
};
