#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Weapons/NF_WeaponTypes.h"
#include "NF_TrinketTypes.generated.h"

class UNF_TrinketDataAsset;
class UNF_WeaponDataAsset;

// 로비 커스터마이징 화면에 나올 무기 하나.
USTRUCT(BlueprintType)
struct FNF_TrinketPreviewWeapon
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trinket")
	FText DisplayName;

	// 미리보기 메시와 장착 위치(WeaponMounts)를 찾는 데 쓴다. 무기 종류도 여기서 정해진다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trinket")
	TObjectPtr<UNF_WeaponDataAsset> WeaponData = nullptr;
};

// 무기 종류 하나에 장착할 악세사리. 외형 전용이며 무기 성능에는 영향을 주지 않는다.
USTRUCT(BlueprintType)
struct FNF_TrinketSelection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trinket")
	ENF_WeaponType WeaponType = ENF_WeaponType::None;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trinket")
	TObjectPtr<UNF_TrinketDataAsset> Trinket = nullptr;
};

// 무기 메시에서 악세사리가 매달릴 위치.
USTRUCT(BlueprintType)
struct FNF_TrinketMount
{
	GENERATED_BODY()

	// 무기 스태틱 메시의 소켓 이름. 소켓이 없으면 메시 원점을 기준으로 Offset만 적용된다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trinket")
	FName SocketName = TEXT("Trinket");

	// 소켓 기준 상대 Transform.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Trinket")
	FTransform Offset = FTransform::Identity;
};
