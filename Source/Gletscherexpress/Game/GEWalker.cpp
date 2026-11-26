#include "Game/GEWalker.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

AGEWalker::AGEWalker()
{
	// Kapsel: 1,80 m groß, Augenhöhe 1,65 m über dem Boden
	GetCapsuleComponent()->InitCapsuleSize(25.0f, 87.0f);   // schlank genug für die Fahrertür (73 cm)
	BaseEyeHeight = 70.0f;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.0f, 0.0f, 70.0f));
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(85.0f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->MaxWalkSpeed = 150.0f;
	Move->MaxStepHeight = 45.0f;          // Bahnsteigstufen 17 cm, Zugeinstieg bis 25 cm
	Move->SetWalkableFloorAngle(50.0f);
	Move->JumpZVelocity = 320.0f;
	Move->AirControl = 0.3f;
	Move->BrakingDecelerationWalking = 1200.0f;
	Move->bCanWalkOffLedgesWhenCrouching = true;
	Move->bImpartBaseVelocityX = true;
	Move->bImpartBaseVelocityY = true;
	Move->bImpartBaseVelocityZ = true;
	Move->bOrientRotationToMovement = false;
}

void AGEWalker::SetRunning(bool bRun)
{
	GetCharacterMovement()->MaxWalkSpeed = bRun ? 380.0f : 150.0f;
}
