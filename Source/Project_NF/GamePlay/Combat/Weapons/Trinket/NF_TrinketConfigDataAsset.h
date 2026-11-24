#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketTypes.h"
#include "NF_TrinketConfigDataAsset.generated.h"

class UNF_TrinketDataAsset;
class UNF_WeaponDataAsset;

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_TrinketConfigDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	// 장착 가능한 악세사리 목록. 서버는 여기에 없는 악세사리 요청을 무시한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trinket")
	TArray<TObjectPtr<UNF_TrinketDataAsset>> Trinkets;

	// 무기 데이터별 장착 위치. 없으면 DefaultMount를 사용한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trinket")
	TMap<TObjectPtr<UNF_WeaponDataAsset>, FNF_TrinketMount> WeaponMounts;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trinket")
	FNF_TrinketMount DefaultMount;

	// 로비 선택 UI가 생기기 전까지 로컬 플레이어가 서버로 보내는 선택값.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Trinket|Debug")
	TArray<FNF_TrinketSelection> DefaultSelections;

	bool IsRegisteredTrinket(const UNF_TrinketDataAsset* Trinket) const;
	const FNF_TrinketMount& FindMount(const UNF_WeaponDataAsset* WeaponData) const;
};
