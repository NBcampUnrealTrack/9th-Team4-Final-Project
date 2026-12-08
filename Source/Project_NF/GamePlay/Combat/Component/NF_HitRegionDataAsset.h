#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "NF_HitRegionDataAsset.generated.h"

// 대상별 피격 메시, 본 매핑과 피해 배율. 런타임 상태는 저장하지 않는다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_HitRegionDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UNF_HitRegionDataAsset();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Region")
	FName HitMeshComponentName = TEXT("VisualMesh");

	// Physics Asset에서 실제 반환되는 본 이름을 정확히 등록한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Region")
	TMap<FName, FGameplayTag> BoneToRegion;

	// 플레이어 방어구와 연동할 때 기존 Hit.Region.Head/Body/Leg를 사용한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Region")
	TMap<FGameplayTag, float> RegionDamageMultipliers;

	float GetDamageMultiplier(FGameplayTag RegionTag) const;
};
