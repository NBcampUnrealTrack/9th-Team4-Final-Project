#pragma once

#include "CoreMinimal.h"

namespace NF_LocalMatchRules
{
	inline constexpr int32 PlayerCount = 4;

	/** Fallback destination when the lobby GameMode's MatchMap is empty or invalid. */
	inline constexpr const TCHAR* DefaultMatchMapPackage = TEXT("/Game/ProjectNF/Dev/Level/DevLevel");
	inline constexpr const TCHAR* DefaultMatchMapObjectPath = TEXT("/Game/ProjectNF/Dev/Level/ReleaseLevel/Release_0_1_0_Level.Release_0_1_0_Level");
	inline constexpr const TCHAR* DefaultMatchGameModeClassPath = TEXT("/Game/ProjectNF/Dev/Core/BP_NF_TestGameMode.BP_NF_TestGameMode_C");
}
