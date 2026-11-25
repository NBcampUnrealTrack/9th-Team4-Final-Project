#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "NF_TitleGameMode.generated.h"

/** 타이틀 맵 전용 GameMode. Pawn 없이 타이틀 PlayerController만 띄운다. */
UCLASS()
class PROJECT_NF_API ANF_TitleGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	ANF_TitleGameMode();
};
