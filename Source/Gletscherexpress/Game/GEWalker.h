// Spielfigur zu Fuß: geht Treppen, steigt in den Zug ein und fährt auf dem Wagenboden mit.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"

#include "GEWalker.generated.h"

class UCameraComponent;

UCLASS()
class GLETSCHEREXPRESS_API AGEWalker : public ACharacter
{
	GENERATED_BODY()

public:
	AGEWalker();

	void SetRunning(bool bRun);

	UPROPERTY(VisibleAnywhere, Category = "Kamera")
	TObjectPtr<UCameraComponent> Camera;
};
