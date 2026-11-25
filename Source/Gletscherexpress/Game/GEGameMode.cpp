#include "Game/GEGameMode.h"

#include "Game/GEWalker.h"
#include "Game/GEPlayerController.h"

AGEGameMode::AGEGameMode()
{
	DefaultPawnClass = AGEWalker::StaticClass();
	PlayerControllerClass = AGEPlayerController::StaticClass();
}
