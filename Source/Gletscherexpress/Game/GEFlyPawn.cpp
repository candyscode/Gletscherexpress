#include "Game/GEFlyPawn.h"

#include "Camera/CameraComponent.h"

AGEFlyPawn::AGEFlyPawn()
{
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->bUsePawnControlRotation = true;
	Camera->SetFieldOfView(80.0f);

	SetActorEnableCollision(false);
}
