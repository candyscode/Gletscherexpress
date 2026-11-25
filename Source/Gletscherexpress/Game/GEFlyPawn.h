// Freie Kamera. Bewegung übernimmt der GEPlayerController.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"

#include "GEFlyPawn.generated.h"

class UCameraComponent;

UCLASS()
class GLETSCHEREXPRESS_API AGEFlyPawn : public APawn
{
	GENERATED_BODY()

public:
	AGEFlyPawn();

	UPROPERTY(VisibleAnywhere, Category = "Kamera")
	TObjectPtr<UCameraComponent> Camera;
};
