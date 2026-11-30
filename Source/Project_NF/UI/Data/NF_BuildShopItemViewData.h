#pragma once

#include "CoreMinimal.h"
#include "Data/Enum/NF_ItemTypes.h"
#include "GamePlay/Combat/Weapons/NF_WeaponTypes.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "GamePlay/Combat/Skill/NF_SkillTypes.h"
#include "NF_BuildShopItemViewData.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct FNF_BuildShopItemViewData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly)
	FName ItemId = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly)
	ENF_ItemType ItemType = ENF_ItemType::Weapon;

	UPROPERTY(BlueprintReadOnly)
	int32 ItemCost = 0;

	UPROPERTY(BlueprintReadOnly)
	ENF_WeaponType WeaponType = ENF_WeaponType::None;
	// 방어구 부위(머리, 상의, 하의). 장비 칸을 부위별로 나눠 보여줄 때 쓴다. 방어구가 아니면 None.
	UPROPERTY(BlueprintReadOnly)
	ENF_ArmorSlot ArmorSlot = ENF_ArmorSlot::None;

	// @Owner: 황준현 | 2026-11-30. 스킬 분류(원본 스킬 DA의 SkillCategory). 스킬 칸을 피해기/유틸기로 나눌 때 쓴다.
	// 스킬이 아니면 의미 없다(ItemType으로 구분).
	UPROPERTY(BlueprintReadOnly)
	ENF_SkillCategory SkillCategory = ENF_SkillCategory::Utility;

	// 이 아이템을 선택했을 때 들어갈 슬롯.
	// 액티브 스킬처럼 사용자가 칸을 고르는 경우에는 INDEX_NONE.
	// 장비는 0=머리, 1=몸, 2=발 중 하나.
	UPROPERTY(BlueprintReadOnly)
	int32 TargetSlotIndex = INDEX_NONE;

	// 해당 아이템을 현재 빌드에 넣었을 때의 예상 총 코스트.
	UPROPERTY(BlueprintReadOnly)
	int32 CostAfterSelection = 0;

	UPROPERTY(BlueprintReadOnly)
	bool bCanSelect = false;

	UPROPERTY(BlueprintReadOnly)
	FText CannotSelectReason;
    
	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<UTexture2D> Icon = nullptr;
    
	// 현재 편집 중인 빌드(Draft)에 들어 있는지. 상점 목록에서 어둡게 표시하는 기준.
	UPROPERTY(BlueprintReadOnly)
	bool bIsSelected = false;
	
	// 서버에서 확정된 빌드(CurrentBuild)에 장착돼 있는지.
	UPROPERTY(BlueprintReadOnly)
	bool bIsEquipped = false;
	
	UPROPERTY(BlueprintReadOnly)
	FText Description;
	
	UPROPERTY(BlueprintReadOnly)
	TArray<FText> StatLines;
	
	UPROPERTY(BlueprintReadOnly)
	bool bExceedsCostLimit = false;

};