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
	OpenOption UMETA(DisplayName = "Interaction"),	
	UseItem UMETA(DisplayName = "UseItem"),
	SkillA UMETA(DisplayName = "SkillA"),
	SkillB UMETA(DisplayName = "SkillB"),
	SkillC UMETA(DisplayName = "SkillC"),
	TestMeshSwap_Pre UMETA(DisplayName = "SkillB"),
	TestMeshSwap_Next UMETA(DisplayName = "SkillB"),
	ToggleSettingButton UMETA(DisplayName = "ToggleSettingButton")
	
	
};
