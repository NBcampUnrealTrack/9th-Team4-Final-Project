#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h"
#include "NF_BuildDraft.generated.h"

// @Owner: 황준현 | 2026-11-13. 로컬 편집 상태와 슬롯 편집 정책. RPC/UMG에 의존하지 않는다.
// 현재 상점 방문에서 편집 중인 로컬 선택.
USTRUCT()
struct PROJECT_NF_API FNF_BuildDraft
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TArray<FNF_BuildSelection> Selections;

	TSet<FName> PickedItemIds;
	FName PendingActiveSkill = NAME_None;

	using FResolveItem = TFunctionRef<bool(FName, FNF_BuildItemData&)>;
	bool SelectItem(FName ItemId, const UNF_BuildRulesDataAsset* Rules, FResolveItem ResolveItemData);
	bool AssignActiveSkill(int32 SlotIndex, const UNF_BuildRulesDataAsset* Rules, FResolveItem ResolveItemData);
	bool RevertSlot(ENF_ItemType ItemType, int32 SlotIndex, const TArray<FNF_BuildSelection>& CurrentBuild,
	                FResolveItem ResolveItemData);

	void Reset();
	void Place(FName ItemId, int32 SlotIndex, TFunctionRef<bool(const FNF_BuildSelection&)> ShouldReplace);
	bool Remove(FName ItemId);
	bool Revert(FName ItemId);
};
