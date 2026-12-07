#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_BossUIDataAsset.generated.h"

class ANF_BossBase;
class UTexture2D;

// 보스 HUD 표시용 데이터. 보스 클래스별 아이콘을 지정한다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_BossUIDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	// 보스 BP 클래스별 아이콘. 자식 클래스는 가장 가까운 부모 항목을 사용한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Boss|Icon")
	TMap<TSoftClassPtr<ANF_BossBase>, TObjectPtr<UTexture2D>> BossIcons;

	UTexture2D* FindBossIcon(const UClass* BossClass) const;
};
