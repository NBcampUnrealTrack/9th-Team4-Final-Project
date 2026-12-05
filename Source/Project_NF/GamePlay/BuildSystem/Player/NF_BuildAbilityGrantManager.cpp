#include "GamePlay/BuildSystem/Player/NF_BuildAbilityGrantManager.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/Actor.h"
#include "GamePlay/BuildSystem/Data/NF_BuildRulesDataAsset.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h"
#include "GAS/Manager/NF_BuildGEComponent.h"

bool FNF_BuildAbilityGrantManager::Stage(AActor* Owner, UAbilitySystemComponent* AbilitySystem,
                                         const UNF_BuildRulesDataAsset* Rules,
                                         const TArray<FNF_BuildSelection>& Selections,
                                         const TMap<FName, FNF_BuildItemData>& SelectedData)
{
	if (!IsValid(Owner) || !Owner->HasAuthority() || !IsValid(AbilitySystem) || !IsValid(Rules) ||
	    !StagedItems.IsEmpty() || !RetryPendingRemovals())
		return false;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		if (AppliedItems.Contains(Selection.ItemId))
		{
			// Keep handles to preserve running abilities and avoid resetting unchanged passives.
			continue;
		}
		FNF_BuildGrantHandles Handles;
		if (!GrantItem(Owner, AbilitySystem, Selection.ItemId, Rules->FindItemSource(Selection.ItemId),
		               SelectedData.FindChecked(Selection.ItemId), Selection.SlotIndex, Handles))
		{
			RevokeItem(AbilitySystem, Handles);
			Rollback(AbilitySystem);
			return false;
		}
		StagedItems.Add(Selection.ItemId, MoveTemp(Handles));
	}

	return true;
}

void FNF_BuildAbilityGrantManager::Commit(UAbilitySystemComponent* AbilitySystem,
                                          const TArray<FNF_BuildSelection>& Selections)
{
	TSet<FName> SelectedIds;
	for (const FNF_BuildSelection& Selection : Selections)
		SelectedIds.Add(Selection.ItemId);
	for (auto Iterator = AppliedItems.CreateIterator(); Iterator; ++Iterator)
	{
		if (!SelectedIds.Contains(Iterator.Key()))
		{
			RevokeItem(AbilitySystem, Iterator.Value());
			Iterator.RemoveCurrent();
		}
	}
	for (TPair<FName, FNF_BuildGrantHandles>& Staged : StagedItems)
	{
		AppliedItems.Add(Staged.Key, MoveTemp(Staged.Value));
	}
	// @Owner: 황준현 | 2026-12-02. 플레이어 입력과 동일하게 액티브 슬롯 번호를 InputID로 쓰며 기존 Spec은 유지한다.
	// 키 입력은 InputID가 같은 첫 Spec을 실행하므로 같은 InputID가 둘이 되면 안 된다.
	// 남아 있는 액티브 스킬은 모두 INDEX_NONE을 기본값으로 두고 선택된 슬롯 번호로 덮어쓴 뒤,
	// 값이 바뀐 Spec만 한 번에 복제 대상으로 표시한다.
	TMap<FGameplayAbilitySpecHandle, int32> DesiredInputIds;
	for (const TPair<FName, FNF_BuildGrantHandles>& Applied : AppliedItems)
	{
		if (Applied.Value.ItemData.ItemType == ENF_ItemType::ActiveSkill && Applied.Value.AbilityHandle.IsValid())
		{
			DesiredInputIds.Add(Applied.Value.AbilityHandle, INDEX_NONE);
		}
	}
	for (const FNF_BuildSelection& Selection : Selections)
	{
		const FNF_BuildGrantHandles& Handles = AppliedItems.FindChecked(Selection.ItemId);
		if (Handles.ItemData.ItemType == ENF_ItemType::ActiveSkill && Handles.AbilityHandle.IsValid())
		{
			DesiredInputIds.Add(Handles.AbilityHandle, Selection.SlotIndex);
		}
	}
	for (const TPair<FGameplayAbilitySpecHandle, int32>& Desired : DesiredInputIds)
	{
		FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(Desired.Key);
		if (Spec && Spec->InputID != Desired.Value)
		{
			Spec->InputID = Desired.Value;
			// @Owner: 황준현 | 2026-12-06. UE 5.7은 기본 호출에서 ServerOnly Spec의 변경 복제를 생략한다.
			// 입력 슬롯은 클라이언트에서도 사용하므로 WasAddOrRemove=true로 해당 생략 조건을 우회한다.
			AbilitySystem->MarkAbilitySpecDirty(*Spec, true);
		}
	}

	StagedItems.Reset();
}

void FNF_BuildAbilityGrantManager::Rollback(UAbilitySystemComponent* AbilitySystem)
{
	for (const TPair<FName, FNF_BuildGrantHandles>& Item : StagedItems)
	{
		RevokeItem(AbilitySystem, Item.Value);
	}
	StagedItems.Reset();
}

void FNF_BuildAbilityGrantManager::Release(UAbilitySystemComponent* AbilitySystem)
{
	Rollback(AbilitySystem);
	for (const TPair<FName, FNF_BuildGrantHandles>& Item : AppliedItems)
	{
		RevokeItem(AbilitySystem, Item.Value);
	}
	AppliedItems.Reset();
	RetryEffectRemovals();
}

bool FNF_BuildAbilityGrantManager::RetryPendingRemovals()
{
	RetryEffectRemovals();
	return PendingEffectRemovals.IsEmpty();
}

bool FNF_BuildAbilityGrantManager::GrantItem(AActor* Owner, UAbilitySystemComponent* AbilitySystem,
                                             FName ItemId, UDataAsset* ItemSource,
                                             const FNF_BuildItemData& Data, int32 SlotIndex,
                                             FNF_BuildGrantHandles& OutHandles)
{
	if (ItemId.IsNone() || !IsValid(ItemSource))
	{
		return false;
	}

	OutHandles.ItemId = ItemId;
	OutHandles.Source = ItemSource;
	OutHandles.ItemData = Data;

	const bool bIsSkill = Data.ItemType == ENF_ItemType::ActiveSkill || Data.ItemType == ENF_ItemType::PassiveSkill;

	// @Owner: 황준현 | 2026-12-02. 액티브 스킬의 InputID는 Commit에서 한꺼번에 정한다(SlotIndex는 거기서 쓴다).
	// 여기서 슬롯 번호를 주면 기존 스킬이 아직 같은 번호를 쥔 채로 InputID가 겹치고,
	// 클라이언트가 그 상태를 받으면 키 입력이 이전 빌드의 스킬을 실행한다.
	const int32 InputId = INDEX_NONE;

	if (bIsSkill)
	{
		UNF_SkillDataAsset* SkillData = Cast<UNF_SkillDataAsset>(ItemSource);

		if (!IsValid(SkillData))
		{
			return false;
		}

		OutHandles.AbilityHandle = SkillData->GrantTo(AbilitySystem, InputId);

		if (!OutHandles.AbilityHandle.IsValid())
		{
			return false;
		}
	}
	else if (Data.AbilityClass)
	{
		OutHandles.AbilityHandle =
		    AbilitySystem->GiveAbility(FGameplayAbilitySpec(Data.AbilityClass, Data.AbilityLevel, InputId, ItemSource));

		if (!OutHandles.AbilityHandle.IsValid())
		{
			return false;
		}
	}

	if (Data.EquippedEffects.IsEmpty())
	{
		return true;
	}

	UNF_BuildGEComponent* Effects = Owner->FindComponentByClass<UNF_BuildGEComponent>();
	if (!IsValid(Effects))
	{
		UE_LOG(LogTemp, Error, TEXT("Missing BuildGEComponent for item %s"), *ItemId.ToString());
		return false;
	}

	OutHandles.EffectOwner = Effects;
	FString Error;
	if (!Effects->ApplyEquippedEffects(AbilitySystem, Data.EquippedEffects, Data.AbilityLevel, ItemSource,
	                                   OutHandles.EffectApplyId, Error))
	{
		UE_LOG(LogTemp, Error, TEXT("Build GE grant failed for %s: %s"), *ItemId.ToString(), *Error);
		return false;
	}
	return true;
}

void FNF_BuildAbilityGrantManager::RevokeItem(UAbilitySystemComponent* AbilitySystem,
                                              const FNF_BuildGrantHandles& Handles)
{
	if (IsValid(AbilitySystem) && Handles.AbilityHandle.IsValid())
	{
		AbilitySystem->CancelAbilityHandle(Handles.AbilityHandle);
		AbilitySystem->ClearAbility(Handles.AbilityHandle);
	}
	// @Owner: 황준현 | 2026-11-30. 컴포넌트 소멸은 ASC의 GE 회수를 보장하지 않는다.
	// 회수 성공을 확인하지 못한 기록은 남겨 재장착 시 새 효과 부여를 차단한다.
	if (Handles.EffectApplyId.IsValid() &&
	    (!Handles.EffectOwner.IsValid() || !Handles.EffectOwner->RemoveEquippedEffects(Handles.EffectApplyId)))
	{
		PendingEffectRemovals.Add(Handles.EffectApplyId, Handles.EffectOwner);
		UE_LOG(LogTemp, Error, TEXT("Build GE removal pending: %s"), *Handles.EffectApplyId.ToString());
	}
}

void FNF_BuildAbilityGrantManager::RetryEffectRemovals()
{
	for (auto It = PendingEffectRemovals.CreateIterator(); It; ++It)
	{
		// 담당 컴포넌트가 없으면 회수 결과를 확인할 수 없으므로 성공으로 간주하지 않는다.
		if (It.Value().IsValid() && It.Value()->RemoveEquippedEffects(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}
