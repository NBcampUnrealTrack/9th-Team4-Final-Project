#include "Core/Title/NF_TitleGameMode.h"

#include "Core/Title/NF_TitlePlayerController.h"

ANF_TitleGameMode::ANF_TitleGameMode()
{
	PlayerControllerClass = ANF_TitlePlayerController::StaticClass();
	DefaultPawnClass = nullptr;
	HUDClass = nullptr;
	bStartPlayersAsSpectators = false;
}
