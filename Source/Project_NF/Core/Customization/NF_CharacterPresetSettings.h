#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NF_CharacterPresetSettings.generated.h"

class UAnimSequence;
class USkeletalMesh;
class UNF_PlayerCosmeticDataAsset;

/**
 * Project Settings > Game > NF Character Preset.
 * 로비 캐릭터 커스터마이징이 쓰는 에셋. 기본값은 플레이어가 쓰는 에셋과 같다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "NF Character Preset"))
class PROJECT_NF_API UNF_CharacterPresetSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UNF_CharacterPresetSettings();

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	/** 프리셋 인덱스 → 외형 데이터를 찾는 Cosmetic DA. 플레이어의 NF_PlayerVisualMeshCustomizedComponent와 같은 에셋이어야 한다. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Preset")
	TSoftObjectPtr<UNF_PlayerCosmeticDataAsset> CosmeticDataAsset;

	/**
	 * 로비에서 포즈를 만드는 숨김 메시(플레이어의 메인 메시와 같은 UEFN 마네킹).
	 * 외형 메시의 ABP가 이 부모 메시의 포즈를 리타깃한다.
	 */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Lobby Preview")
	TSoftObjectPtr<USkeletalMesh> PreviewDriverMesh;

	/** 로비에서 숨김 메시가 반복 재생할 대기 애니메이션. */
	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Lobby Preview")
	TSoftObjectPtr<UAnimSequence> PreviewIdleAnimation;
};
