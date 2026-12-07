#pragma once

#include "CoreMinimal.h"
#include "NF_PlayerActionType.generated.h"

UENUM(BlueprintType)
enum class ENF_PlayerActionType : uint8
{
	None UMETA(DisplayName = "None"),
	MeleeAttack UMETA(DisplayName = "MeleeAttack"),
	Fire UMETA(DisplayName = "Fire"),
	StopFire UMETA(DisplayName = "StopFire"),
	ZoomIn UMETA(DisplayName = "ZoomIn"),
	ZoomOut UMETA(DisplayName = "ZoomOut"),
	Reload UMETA(DisplayName = "Reload"),
	Interaction UMETA(DisplayName = "Interaction"),	
	Ping UMETA(DisplayName = "Ping"),	
	OpenOption UMETA(DisplayName = "OpenOption"),	
	ScoreboardOn UMETA(DisplayName = "ScoreboardOn"),	
	ScoreBoardOff UMETA(DisplayName = "ScoreBoardOff"),	
	UseItem UMETA(DisplayName = "UseItem"),
	SkillA UMETA(DisplayName = "SkillA"),
	SkillB UMETA(DisplayName = "SkillB"),
	SkillC UMETA(DisplayName = "SkillC"),
	TestMeshSwap_Pre UMETA(DisplayName = "TestMeshSwap_Pre"),
	TestMeshSwap_Next UMETA(DisplayName = "TestMeshSwap_Next"),
	ToggleSettingButton UMETA(DisplayName = "ToggleSettingButton")
	
	
};
