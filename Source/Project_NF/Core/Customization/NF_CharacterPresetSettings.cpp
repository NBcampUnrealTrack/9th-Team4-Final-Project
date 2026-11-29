#include "Core/Customization/NF_CharacterPresetSettings.h"

#include "Animation/AnimSequence.h"
#include "Engine/SkeletalMesh.h"
#include "Player/Data/NF_PlayerCosmeticDataAsset.h"

UNF_CharacterPresetSettings::UNF_CharacterPresetSettings()
{
	CosmeticDataAsset = TSoftObjectPtr<UNF_PlayerCosmeticDataAsset>(FSoftObjectPath(
		TEXT("/Game/ProjectNF/Dev/Player/DataAsset/DA_NF_PlayerCosmeticDataAsset.DA_NF_PlayerCosmeticDataAsset")));
	PreviewDriverMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(
		TEXT("/Game/ProjectNF/Dev/Player/MotionMatching/Mesh/Meshes/SKM_UEFN_Mannequin.SKM_UEFN_Mannequin")));
	PreviewIdleAnimation = TSoftObjectPtr<UAnimSequence>(FSoftObjectPath(
		TEXT("/Game/ProjectNF/Dev/Player/MotionMatching/Animation/Sequences/Idle/M_Neutral_Stand_Idle_Loop.M_Neutral_Stand_Idle_Loop")));
}
