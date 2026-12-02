#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h"
#include "UI/Data/NF_BuildShopItemViewData.h"
#include "UI/Data/NF_BuildShopSlotViewData.h"
#include "NF_BuildShopViewData.generated.h"

USTRUCT(BlueprintType)
struct FNF_BuildShopViewData
{
	GENERATED_BODY()

	// 화면 구성: 스킬 3칸, 무기 1칸, 장비 3칸.
	UPROPERTY(BlueprintReadOnly)
	TArray<FNF_BuildShopSlotViewData> SkillSlots;

	UPROPERTY(BlueprintReadOnly)
	TArray<FNF_BuildShopSlotViewData> WeaponSlots;

	UPROPERTY(BlueprintReadOnly)
	TArray<FNF_BuildShopSlotViewData> EquipmentSlots;

	UPROPERTY(BlueprintReadOnly)
	TArray<FNF_BuildShopItemViewData> CatalogItems;

	UPROPERTY(BlueprintReadOnly)
	TArray<FNF_BuildShopSlotViewData> LoadoutSlots;
    
	// 현재 선택된 빌드의 검증 결과.
	UPROPERTY(BlueprintReadOnly)
	FNF_BuildValidation DraftValidation;

	UPROPERTY(BlueprintReadOnly)
	bool bIsShopOpen = false;

	UPROPERTY(BlueprintReadOnly)
	bool bIsAwaitingBuildResult = false;

	UPROPERTY(BlueprintReadOnly)
	bool bIsChoosingActiveSkillSlot = false;
    
	UPROPERTY(BlueprintReadOnly)
	int32 DisplayCost = 0;
    
	UPROPERTY(BlueprintReadOnly)
	bool bIsCostExceeded = false;
	
	bool bIsChoosingPassiveSkillSlot = false;
};