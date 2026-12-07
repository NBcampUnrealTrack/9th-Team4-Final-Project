#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "GameplayAbilitySpecHandle.h"
#include "NF_BuildAbilityGrantManager.generated.h"

class AActor;
class UAbilitySystemComponent;
class UNF_BuildGEComponent;

USTRUCT()
struct PROJECT_NF_API FNF_BuildGrantHandles
{
	GENERATED_BODY()

	UPROPERTY()
	FName ItemId;

	/** GA·GE의 SourceObject. 예전에는 래퍼 DA였으나 이제 원본 DA다. */
	UPROPERTY()
	TObjectPtr<UDataAsset> Source;

	UPROPERTY()
	FNF_BuildItemData ItemData;

	FGameplayAbilitySpecHandle AbilityHandle;
	FGuid EffectApplyId;
	TWeakObjectPtr<UNF_BuildGEComponent> EffectOwner;
};

// @Owner: 황준현 | 2026-11-13
// 빌드가 부여한 GAS만 추적한다. GE 실제 핸들은 기존 BuildGEComponent가 소유한다.
// Stage → 장비 적용 → Commit, 장비 실패 시 Rollback 순서는 BuildComponent가 결정한다.
USTRUCT()
struct PROJECT_NF_API FNF_BuildAbilityGrantManager
{
	GENERATED_BODY()

	bool Stage(AActor* Owner, UAbilitySystemComponent* AbilitySystem, const UNF_BuildRulesDataAsset* Rules,
	           const TArray<FNF_BuildSelection>& Selections, const TMap<FName, FNF_BuildItemData>& SelectedData);
	void Commit(UAbilitySystemComponent* AbilitySystem, const TArray<FNF_BuildSelection>& Selections);
	void Rollback(UAbilitySystemComponent* AbilitySystem);
	void Release(UAbilitySystemComponent* AbilitySystem);
	bool RetryPendingRemovals();
	bool HasPendingRemovals() const { return !PendingEffectRemovals.IsEmpty(); }
	bool HasAppliedItems() const { return !AppliedItems.IsEmpty(); }
	const FNF_BuildItemData& GetItemDataChecked(FName ItemId) const
	{
		return AppliedItems.FindChecked(ItemId).ItemData;
	}

private:
	friend class FNF_BuildEffectRecoveryTest;

	bool GrantItem(AActor* Owner, UAbilitySystemComponent* AbilitySystem, FName ItemId,
	               UDataAsset* ItemSource, const FNF_BuildItemData& Data, int32 SlotIndex,
	               FNF_BuildGrantHandles& OutHandles);
	void RevokeItem(UAbilitySystemComponent* AbilitySystem, const FNF_BuildGrantHandles& Handles);
	void RetryEffectRemovals();

	UPROPERTY(Transient)
	TMap<FName, FNF_BuildGrantHandles> AppliedItems;

	UPROPERTY(Transient)
	TMap<FName, FNF_BuildGrantHandles> StagedItems;

	TMap<FGuid, TWeakObjectPtr<UNF_BuildGEComponent>> PendingEffectRemovals;
};
