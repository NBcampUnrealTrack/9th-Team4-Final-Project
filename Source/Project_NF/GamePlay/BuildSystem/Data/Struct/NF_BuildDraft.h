#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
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
	ENF_ItemType PendingType = ENF_ItemType::ActiveSkill;
	FName PendingSkill = NAME_None;

	using FResolveItem = TFunctionRef<bool(FName, FNF_BuildItemData&)>;
	bool SelectItem(FName ItemId, const UNF_BuildRulesDataAsset* Rules, FResolveItem ResolveItemData, bool bChoosePassiveSlot = false);
	bool AssignSkill(int32 SlotIndex, const UNF_BuildRulesDataAsset* Rules, FResolveItem ResolveItemData);
	bool RevertSlot(ENF_ItemType ItemType, int32 SlotIndex, const TArray<FNF_BuildSelection>& CurrentBuild,
	                FResolveItem ResolveItemData);

	void Reset();
	// @Owner: 황준현 | 2026-11-23. Type 칸 0..SlotCount-1 중 비어 있는 첫 칸. 없으면 INDEX_NONE.
	// IgnoreItemId가 들어 있는 칸은 빈 칸으로 본다(같은 항목을 다시 고른 경우).
	int32 FindEmptySlot(ENF_ItemType Type, int32 SlotCount, FResolveItem ResolveItemData, FName IgnoreItemId = NAME_None) const;
	// @Owner: 황준현 | 2026-11-20. 상점을 열 때 확정 빌드를 그대로 편집 시작점으로 쓴다.
	// 기존 장착 항목도 이번 빌드의 코스트에 포함되도록 선택 항목으로 기록한다.
	void BeginFromBuild(const TArray<FNF_BuildSelection>& CurrentBuild);
	void Place(FName ItemId, int32 SlotIndex, TFunctionRef<bool(const FNF_BuildSelection&)> ShouldReplace);
	bool Remove(FName ItemId);
	bool Revert(FName ItemId);
};
