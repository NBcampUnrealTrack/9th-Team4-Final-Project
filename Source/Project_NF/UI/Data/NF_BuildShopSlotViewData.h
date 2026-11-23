#pragma once

#include "CoreMinimal.h"
#include "Data/Enum/NF_ItemTypes.h"
#include "UI/Data/NF_BuildSlotChange.h"
#include "NF_BuildShopSlotViewData.generated.h"

class UTexture2D;

USTRUCT(BlueprintType)
struct FNF_BuildShopSlotViewData
{
	GENERATED_BODY()

	// 스킬: ActiveSkill/PassiveSkill 무기: Weapon 장비: Armor
	UPROPERTY(BlueprintReadOnly)
	ENF_ItemType ItemType = ENF_ItemType::Weapon;
    
	// Armor 0=머리, 1=몸, 2=발.
	UPROPERTY(BlueprintReadOnly)
	int32 SlotIndex = 0;

	UPROPERTY(BlueprintReadOnly)
	FText SlotName;

	UPROPERTY(BlueprintReadOnly)
	FName ItemId = NAME_None;

	UPROPERTY(BlueprintReadOnly)
	FText ItemName;

	UPROPERTY(BlueprintReadOnly)
	int32 ItemCost = 0;

	UPROPERTY(BlueprintReadOnly)
	bool bCanChooseSlot = false;

	// @Owner: 황준현 | 2026-11-23. 스킬 칸이 해금됐는지. 장비 칸은 항상 true.
	UPROPERTY(BlueprintReadOnly)
	bool bIsUnlocked = true;
    
	// 스킬만 원본 아이콘이 있다. 없으면 nullptr.
	UPROPERTY(BlueprintReadOnly)
	TObjectPtr<UTexture2D> Icon = nullptr;
    
	// 서버에서 확정된 빌드에서 이 칸에 장착된 아이템.
	UPROPERTY(BlueprintReadOnly)
	FName EquippedItemId = NAME_None;
    
	UPROPERTY(BlueprintReadOnly)
	FText EquippedItemName;
    
	UPROPERTY(BlueprintReadOnly)
	ENF_BuildSlotChange Change = ENF_BuildSlotChange::Unchanged;
    
	// 장착 현황 칸을 클릭했을 때 할 수 있는 동작이 있는지와 그 안내 문구.
	UPROPERTY(BlueprintReadOnly)
	bool bCanInteract = false;
    
	UPROPERTY(BlueprintReadOnly)
	FText ActionHint;
	
	UPROPERTY(BlueprintReadOnly)
	FText Description;
	
	UPROPERTY(BlueprintReadOnly)
	TArray<FText> StatLines;
};