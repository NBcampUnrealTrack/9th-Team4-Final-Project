#include "Core/Lobby/NF_LobbyCharacterPreview.h"

#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "Core/Settings/Customization/NF_CharacterPreset.h"
#include "Core/Settings/Customization/NF_CharacterPresetSettings.h"
#include "Engine/SkeletalMesh.h"
#include "GameFramework/Actor.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "Player/Data/DataAsset/NF_CustomVisualMeshDataAsset.h"

namespace
{
	const FName VisualComponentTag(TEXT("NF_LobbyPresetVisual"));

	USkeletalMeshComponent* FindDriver(AActor* Actor)
	{
		// 루트(또는 첫 번째)의, 우리가 만든 외형 컴포넌트가 아닌 메시 컴포넌트가 포즈 원본이 된다.
		if (USkeletalMeshComponent* Root = Cast<USkeletalMeshComponent>(Actor->GetRootComponent()))
		{
			return Root;
		}
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			if (Mesh->ComponentHasTag(VisualComponentTag) == false)
				return Mesh;
		}
		return nullptr;
	}

	USkeletalMeshComponent* FindOrCreateVisual(AActor* Actor, USkeletalMeshComponent* Driver)
	{
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
		for (USkeletalMeshComponent* Mesh : Meshes)
		{
			if (Mesh->ComponentHasTag(VisualComponentTag))
				return Mesh;
		}

		USkeletalMeshComponent* Visual = NewObject<USkeletalMeshComponent>(Actor, TEXT("LobbyPresetVisual"), RF_Transient);
		Visual->ComponentTags.Add(VisualComponentTag);
		Visual->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Visual->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		Visual->SetupAttachment(Driver);
		Visual->RegisterComponent();
		return Visual;
	}
}

bool FNF_LobbyCharacterPreview::ApplyPreset(AActor* LobbyCharacter, const int32 PresetIndex)
{
	if (IsValid(LobbyCharacter) == false)
		return false;

	const UNF_CustomVisualMeshDataAsset* VisualData = NF_CharacterPreset::FindVisualMeshData(PresetIndex);
	USkeletalMeshComponent* Driver = FindDriver(LobbyCharacter);
	if (IsValid(VisualData) == false || IsValid(VisualData->VisualSkeletalMesh) == false || IsValid(Driver) == false)
		return false;

	// 1. 포즈 원본: 숨김 마네킹이 대기 애니메이션을 반복한다(처음 한 번만 바꾼다).
	const UNF_CharacterPresetSettings* Settings = GetDefault<UNF_CharacterPresetSettings>();
	USkeletalMesh* DriverMesh = Settings->PreviewDriverMesh.LoadSynchronous();
	UAnimSequence* IdleAnimation = Settings->PreviewIdleAnimation.LoadSynchronous();
	if (IsValid(DriverMesh) && Driver->GetSkeletalMeshAsset() != DriverMesh)
	{
		Driver->SetSkeletalMeshAsset(DriverMesh);
		if (IsValid(IdleAnimation))
		{
			Driver->PlayAnimation(IdleAnimation, true);
		}
	}
	Driver->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	Driver->SetHiddenInGame(true, false);

	// 2. 외형: 프리셋 메시 + ABP(부모 포즈 리타깃). 플레이어의 ApplyCustomVisualMesh와 같은 값들을 쓴다.
	USkeletalMeshComponent* Visual = FindOrCreateVisual(LobbyCharacter, Driver);
	Visual->SetSkeletalMeshAsset(VisualData->VisualSkeletalMesh);
	Visual->SetAnimInstanceClass(VisualData->VisualAnimClass);
	Visual->SetPhysicsAsset(VisualData->VisualPhysicsAsset);
	Visual->SetRelativeScale3D(VisualData->VisualMeshScale);
	Visual->SetHiddenInGame(false);
	return true;
}
