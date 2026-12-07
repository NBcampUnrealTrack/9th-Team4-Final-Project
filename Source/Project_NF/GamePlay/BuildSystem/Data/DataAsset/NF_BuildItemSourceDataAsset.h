#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "NF_BuildItemSourceDataAsset.generated.h"

/**
 * @Owner: 황준현 | 2026-11-25
 * 빌드 상점에 올라가는 원본 DA(무기·방어구·스킬)의 공통 부모.
 * 상점 ID와 표시 이름을 원본이 직접 소유하므로 별도의 래퍼 DA 없이 Rules의 Items에 바로 등록한다.
 */
UCLASS(Abstract, BlueprintType)
class PROJECT_NF_API UNF_BuildItemSourceDataAsset : public UDataAsset, public INF_BuildItemSource
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build", meta = (ShowOnlyInnerProperties))
	FNF_BuildItemIdentity BuildIdentity;

	virtual const FNF_BuildItemIdentity* GetBuildIdentity() const override { return &BuildIdentity; }
};
