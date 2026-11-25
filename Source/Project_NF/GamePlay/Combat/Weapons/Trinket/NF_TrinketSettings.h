#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "NF_TrinketSettings.generated.h"

class UNF_TrinketConfigDataAsset;

/**
 * Project Settings > Game > NF Trinket.
 * 로비 커스터마이징 화면과 게임 내 악세사리 컴포넌트가 함께 쓰는 Config를 지정한다.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "NF Trinket"))
class PROJECT_NF_API UNF_TrinketSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	UPROPERTY(Config, EditAnywhere, BlueprintReadOnly, Category = "Trinket")
	TSoftObjectPtr<UNF_TrinketConfigDataAsset> TrinketConfig;

	/** 지정된 Config를 동기 로드해 반환한다. 비어 있거나 로드에 실패하면 nullptr. */
	static UNF_TrinketConfigDataAsset* LoadTrinketConfig();
};
