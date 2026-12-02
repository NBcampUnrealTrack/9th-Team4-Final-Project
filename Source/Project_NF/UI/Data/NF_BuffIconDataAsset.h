#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GameplayTagContainer.h"
#include "NF_BuffIconDataAsset.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BuffIconRow
{
	GENERATED_BODY()

	// NF_BuffStatusComponent가 전달하는 EffectTag. 상태 태그(State.*) 또는 패시브 식별자(UI.Status.*)
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Buff Icon")
	FGameplayTag StatusTag;

	// 한 상태에 아이콘 여러 개를 표시할 수 있다. 배열 순서대로 나란히 표시한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Buff Icon")
	TArray<TObjectPtr<UTexture2D>> Icons;

	// 작은 값이 왼쪽에 표시된다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Buff Icon")
	int32 SortOrder = 0;
};

// 버프창 아이콘 매핑. 행이 없거나 Icons가 비어 있는 상태는 버프창에 표시하지 않는다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_BuffIconDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	const FNF_BuffIconRow* FindRow(const FGameplayTag& StatusTag) const;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Buff Icon", meta = (TitleProperty = "StatusTag"))
	TArray<FNF_BuffIconRow> Rows;
};
