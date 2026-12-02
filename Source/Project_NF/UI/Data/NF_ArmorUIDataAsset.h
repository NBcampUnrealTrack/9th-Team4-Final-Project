#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "NF_ArmorUIDataAsset.generated.h"

class UTexture2D;

// HUD 방어구 슬롯 표시용 텍스처
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ArmorUIDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	// 해당 부위에 장착된 방어구가 없을 때 표시
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ArmorSlot")
	TObjectPtr<UTexture2D> EmptySlotTexture;

	// 부위별 장착 상태 텍스처. 등록되지 않은 부위는 빈 슬롯으로 표시한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "ArmorSlot")
	TMap<ENF_ArmorSlot, TObjectPtr<UTexture2D>> EquippedSlotTextures;
};
