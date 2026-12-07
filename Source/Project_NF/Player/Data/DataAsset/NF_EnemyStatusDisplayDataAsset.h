#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "NF_EnemyStatusDisplayDataAsset.generated.h"

class UNF_EnemyStatusWidget;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_EnemyStatusDisplayDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	// 마지막 피격 이후 피격체력바 보여줄 시간
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,Category = "Display", meta = (ClampMin = "0.0", Units = "s"))
	float RevealDuration = 10.0f;

	// 피격체력바 보여줄 피격 Pawn 사이 거리
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,Category = "Display", meta = (ClampMin = "0.0", Units = "cm"))
	float MaxDisplayDistance = 30000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	bool bHideWhenDead = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Display")
	bool bHideWhenDowned = true;

	// false일때 데이터에셋의 설정을 적용
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Layout")
	bool bDrawAtDesiredSize = false;

	// 
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Layout",
		meta = (EditCondition = "!bDrawAtDesiredSize", ClampMin = "1.0", UIMin = "1.0"))
	FVector2D WidgetSize = FVector2D(140.0f, 18.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Layout")
	TSubclassOf<UNF_EnemyStatusWidget> WidgetClass;
};
