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
	    !StagedItems.IsEmpty())
		return false;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		if (AppliedItems.Contains(Selection.ItemId))
		{
			// Keep handles to preserve running abilities and avoid resetting unchanged passives.
			continue;
		}
		UNF_BuildItemDefinitionDataAsset* Definition = nullptr;
		for (UNF_BuildItemDefinitionDataAsset* Candidate : Rules->Catalog)
		{
			if (IsValid(Candidate) && Candidate->ItemId == Selection.ItemId)
			{
				Definition = Candidate;
				break;
			}
		}
		FNF_BuildGrantHandles Handles;
		if (!GrantItem(Owner, AbilitySystem, Definition, Rules->ItemSources.FindRef(Selection.ItemId).Get(),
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
	for (const FNF_BuildSelection& Selection : Selections)
	{
		const FNF_BuildGrantHandles& Handles = AppliedItems.FindChecked(Selection.ItemId);
		if (Handles.ItemData.ItemType == ENF_ItemType::ActiveSkill)
		{
			if (FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecFromHandle(Handles.AbilityHandle))
			{
				// 플레이어 입력과 동일하게 액티브 슬롯 0/1을 InputID로 사용하며 기존 Spec은 유지한다.
				Spec->InputID = Selection.SlotIndex;
				AbilitySystem->MarkAbilitySpecDirty(*Spec);
			}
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
                                             UNF_BuildItemDefinitionDataAsset* Definition, UObject* ItemSource,
                                             const FNF_BuildItemData& Data, int32 SlotIndex,
                                             FNF_BuildGrantHandles& OutHandles)
{
	if (!IsValid(Definition))
	{
		return false;
	}

	OutHandles.Definition = Definition;
	OutHandles.ItemData = Data;

	const bool bIsSkill = Data.ItemType == ENF_ItemType::ActiveSkill || Data.ItemType == ENF_ItemType::PassiveSkill;

	const int32 InputId = Data.ItemType == ENF_ItemType::ActiveSkill ? SlotIndex : INDEX_NONE;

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
		    AbilitySystem->GiveAbility(FGameplayAbilitySpec(Data.AbilityClass, Data.AbilityLevel, InputId, Definition));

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
		UE_LOG(LogTemp, Error, TEXT("Missing BuildGEComponent for item %s"), *Definition->ItemId.ToString());
		return false;
	}

	OutHandles.EffectOwner = Effects;
	FString Error;
	if (!Effects->ApplyEquippedEffects(AbilitySystem, Data.EquippedEffects, Data.AbilityLevel, Definition,
	                                   OutHandles.EffectApplyId, Error))
	{
		UE_LOG(LogTemp, Error, TEXT("Build GE grant failed for %s: %s"), *Definition->ItemId.ToString(), *Error);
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
	if (Handles.EffectApplyId.IsValid() && Handles.EffectOwner.IsValid() &&
	    !Handles.EffectOwner->RemoveEquippedEffects(Handles.EffectApplyId))
	{
		PendingEffectRemovals.Add(Handles.EffectApplyId, Handles.EffectOwner);
		UE_LOG(LogTemp, Error, TEXT("Build GE removal pending: %s"), *Handles.EffectApplyId.ToString());
	}
}

void FNF_BuildAbilityGrantManager::RetryEffectRemovals()
{
	for (auto It = PendingEffectRemovals.CreateIterator(); It; ++It)
	{
		// A destroyed GE component performs its final cleanup in EndPlay.
		if (!It.Value().IsValid() || It.Value()->RemoveEquippedEffects(It.Key()))
		{
			It.RemoveCurrent();
		}
	}
}
