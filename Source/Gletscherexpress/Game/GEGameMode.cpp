#include "Game/GEGameMode.h"

#include "Game/GEFlyPawn.h"
#include "Game/GEPlayerController.h"

AGEGameMode::AGEGameMode()
{
	DefaultPawnClass = AGEFlyPawn::StaticClass();
	PlayerControllerClass = AGEPlayerController::StaticClass();
}
