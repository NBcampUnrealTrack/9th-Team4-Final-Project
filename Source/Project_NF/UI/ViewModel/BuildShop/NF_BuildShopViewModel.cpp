// NF_BuildShopViewModel.cpp

#include "NF_BuildShopViewModel.h"

#include "GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h"
#include "GamePlay/BuildSystem/Player/NF_BuildComponent.h"
#include "GamePlay/BuildSystem/GamePlay/BuildShop/NF_BuildShopZone.h"
#include "Engine/Texture2D.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "UI/Data/NF_BuildShopViewData.h"

namespace
{
	void ReadSourceDisplay(
		const UObject* Source,TObjectPtr<UTexture2D>& OutIcon,FText& OutDescription,TArray<FText>& OutStatLines)
	{
		OutIcon = nullptr;
		OutDescription = FText::GetEmpty();
		OutStatLines.Reset();

		if (!IsValid(Source))return;

		const INF_BuildItemSource* ItemSource =Cast<INF_BuildItemSource>(Source);

		if (!ItemSource) return;

		OutIcon = ItemSource->GetBuildItemIcon();
		OutDescription = ItemSource->GetBuildItemDescription();
		ItemSource->GetBuildItemStatLines(OutStatLines);
	}
}

void UNF_BuildShopViewModel::UpdateShop(const FNF_BuildShopViewData& NewData)
{
	UE_MVVM_SET_PROPERTY_VALUE(bIsAwaitingBuildResult, NewData.bIsAwaitingBuildResult);
	UE_MVVM_SET_PROPERTY_VALUE(bIsChoosingActiveSkillSlot, NewData.bIsChoosingActiveSkillSlot);
	SkillSlots = NewData.SkillSlots;
	WeaponSlots = NewData.WeaponSlots;
	EquipmentSlots = NewData.EquipmentSlots;
	CatalogItems = NewData.CatalogItems;
	LoadoutSlots = NewData.LoadoutSlots;
	
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(SkillSlots);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(WeaponSlots);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(EquipmentSlots);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(CatalogItems);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(LoadoutSlots);
	
	UE_MVVM_SET_PROPERTY_VALUE(CurrentCost, NewData.DraftValidation.TotalCost);
	UE_MVVM_SET_PROPERTY_VALUE(MaxCost, NewData.DraftValidation.CostLimit);
	UE_MVVM_SET_PROPERTY_VALUE(ValidationMessage, NewData.DraftValidation.Message);
	UE_MVVM_SET_PROPERTY_VALUE(CurrentCost, NewData.DisplayCost);
	UE_MVVM_SET_PROPERTY_VALUE(CostExceededMessage,GetCostMessage(NewData.bIsCostExceeded));
	UE_MVVM_SET_PROPERTY_VALUE(bIsCostExceeded, NewData.bIsCostExceeded);
	
	bool bNewCanApplyBuild = false;

	if (NewData.bIsShopOpen &&
		!NewData.bIsAwaitingBuildResult &&
		!NewData.bIsChoosingActiveSkillSlot &&
		!NewData.bIsChoosingPassiveSkillSlot &&
		!NewData.bIsCostExceeded && 
		NewData.DraftValidation.Result == ENF_BuildResult::Success)
	{
		bNewCanApplyBuild = true;
	}

	UE_MVVM_SET_PROPERTY_VALUE(bCanApplyBuild, bNewCanApplyBuild);
	
	UE_MVVM_SET_PROPERTY_VALUE(bIsShopOpen, NewData.bIsShopOpen);
}

FText UNF_BuildShopViewModel::GetCostMessage(bool IsExceeded)
{
	if (IsExceeded == true)
	{
		return FText::FromString(TEXT("코스트를 초과했습니다"));
	}
	
	return FText::GetEmpty();
	
}

void UNF_BuildShopViewModel::SetBuildSource(UNF_BuildComponent* InBuild)
{
	if (Build.Get() == InBuild && !Build.IsStale()) return;

	UnbindBuild();
	ClearApplyResult();
	Build = InBuild;

	if (UNF_BuildComponent* Source = Build.Get())
	{
		Source->OnDraftChanged.AddUniqueDynamic(this, &ThisClass::RefreshFromModel);
		Source->OnBuildChanged.AddUniqueDynamic(this, &ThisClass::RefreshFromModel);
		Source->OnBuildShopStateChanged.AddUniqueDynamic(this, &ThisClass::HandleShopStateChanged);
		Source->OnBuildRequestCompleted.AddUniqueDynamic(this, &ThisClass::HandleBuildResult);
		Source->OnDraftSelectionRejected.AddUniqueDynamic(this, &ThisClass::HandleSelectionRejected);
	}

	RefreshFromModel();
	OnBuildSourceChanged.Broadcast(InBuild);
}

void UNF_BuildShopViewModel::UnbindBuild()
{
	if (UNF_BuildComponent* Source = Build.Get())
	{
		Source->OnDraftChanged.RemoveDynamic(this, &ThisClass::RefreshFromModel);
		Source->OnBuildChanged.RemoveDynamic(this, &ThisClass::RefreshFromModel);
		Source->OnBuildShopStateChanged.RemoveDynamic(this, &ThisClass::HandleShopStateChanged);
		Source->OnBuildRequestCompleted.RemoveDynamic(this, &ThisClass::HandleBuildResult);
		Source->OnDraftSelectionRejected.RemoveDynamic(this, &ThisClass::HandleSelectionRejected);
	}
	Build.Reset();
}

void UNF_BuildShopViewModel::OnDeinitializeViewModel()
{
	SetBuildSource(nullptr);
	Super::OnDeinitializeViewModel();
}

void UNF_BuildShopViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();
	BindContextPawn();
}

void UNF_BuildShopViewModel::OnViewModelContextChanged()
{
	Super::OnViewModelContextChanged();
	BindContextPawn();
}

void UNF_BuildShopViewModel::ClearApplyResult()
{
	UE_MVVM_SET_PROPERTY_VALUE(ApplyResultMessage, FText::GetEmpty());
}

void UNF_BuildShopViewModel::BindContextPawn()
{
	APawn* Pawn = GetViewModelContext().Pawn.Get();
	UNF_BuildComponent* BuildComponent = nullptr;

	if (Pawn)
	{
		BuildComponent = Pawn->FindComponentByClass<UNF_BuildComponent>();
	}

	SetBuildSource(BuildComponent);
}

void UNF_BuildShopViewModel::HandleShopStateChanged(ENF_BuildShopUIState State)
{
	ClearApplyResult();
	RefreshFromModel();
}

void UNF_BuildShopViewModel::HandleBuildResult(const FNF_BuildValidation& Validation)
{
	if (!Build.IsValid())
	{
		return;
	}
	UE_MVVM_SET_PROPERTY_VALUE(ApplyResultMessage, Validation.Message);
	
	if (Validation.Result == ENF_BuildResult::Success)
	{
		OnBuildApplied.Broadcast();
	}
}

void UNF_BuildShopViewModel::HandleSelectionRejected(const FNF_BuildValidation& Reason)
{
	UE_MVVM_SET_PROPERTY_VALUE(RejectedCost, Reason.TotalCost);
	UE_MVVM_SET_PROPERTY_VALUE(RejectedMessage, Reason.Message);
	UE_MVVM_SET_PROPERTY_VALUE(CostWarningSerial, CostWarningSerial + 1);
	UE_MVVM_SET_PROPERTY_VALUE(RejectedDetail, Reason.Result == ENF_BuildResult::SlotFull
		? FText::FromString(TEXT("장착 현황에서 기존 패시브 스킬을 눌러 해제한 뒤 다시 선택하세요"))
		: FText::GetEmpty());
}

void UNF_BuildShopViewModel::RequestClose()
{
	if (UNF_BuildComponent* Source = Build.Get())
	{
		Source->CloseBuildSession();
	}
}

void UNF_BuildShopViewModel::SelectCatalogItem(FName ItemId)
{
	if (UNF_BuildComponent* Source = Build.Get())
	{
		ClearApplyResult();

		// 이미 선택 표시된 항목(또는 칸 선택 대기 중인 스킬)을 다시 누르면 선택을 취소한다.
		const bool bInDraft = Source->GetDraftBuild().ContainsByPredicate([ItemId](const FNF_BuildSelection& Selection)
		{
			return Selection.ItemId == ItemId;
		});

		if ((Source->GetPickedItemIds().Contains(ItemId) && bInDraft) || Source->GetPendingSkill() == ItemId)
		{
			Source->RevertDraftItem(ItemId);
			return;
		}

		Source->SelectDraftItem(ItemId);
	}
}

void UNF_BuildShopViewModel::AssignSelectedActiveSkill(int32 SlotIndex)
{
	if (UNF_BuildComponent* Source = Build.Get())
	{
		ClearApplyResult();
		Source->AssignSelectedActiveSkill(SlotIndex);
	}
}

bool UNF_BuildShopViewModel::CancelPendingSkillSlot()
{
	UNF_BuildComponent* Source = Build.Get();
	if (!Source) return false;
	
	const FName Pending = Source->GetPendingSkill();
	if (Pending.IsNone()) return false;
	
	return Source->RevertDraftItem(Pending);

}

void UNF_BuildShopViewModel::RemoveItem(FName ItemId)
{
	if (UNF_BuildComponent* Source = Build.Get())
	{
		ClearApplyResult();
		Source->RemoveDraftItem(ItemId);
	}
}

void UNF_BuildShopViewModel::ApplyBuild()
{
	RefreshFromModel();
	if (UNF_BuildComponent* Source = Build.Get())
	{
		if (bCanApplyBuild)
		{
			ClearApplyResult();
			Source->ApplyDraftBuild();
		}
	}
}

void UNF_BuildShopViewModel::ClickLoadoutSlot(int32 LoadoutIndex)
{
	UNF_BuildComponent* Source = Build.Get();
	if (!Source || !LoadoutSlots.IsValidIndex(LoadoutIndex)) return;

	const FNF_BuildShopSlotViewData& SlotData = LoadoutSlots[LoadoutIndex];
	if (!SlotData.bCanInteract) return;

	ClearApplyResult();
	if (SlotData.bCanChooseSlot)
	{
		Source->AssignSelectedSkill(SlotData.ItemType, SlotData.SlotIndex);
	}
	else if (SlotData.Change != ENF_BuildSlotChange::Unchanged)
	{
		Source->RevertDraftSlot(SlotData.ItemType, SlotData.SlotIndex);
	}
	else if (!SlotData.ItemId.IsNone())
	{
		Source->RemoveDraftItem(SlotData.ItemId);
	}
}

void UNF_BuildShopViewModel::RefreshFromModel()
{
	UNF_BuildComponent* Source = Build.Get();
	FNF_BuildShopViewData Data;
	
	if (!Source)
	{
		ClearApplyResult();
		UpdateShop(Data);
		return;
	}
	
	Data.bIsShopOpen = IsValid(Source->GetCurrentShop());
	Data.bIsAwaitingBuildResult = Source->IsAwaitingBuildResult();
	Data.bIsChoosingActiveSkillSlot = !Source->GetPendingActiveSkill().IsNone();
	Data.bIsChoosingPassiveSkillSlot =!Source->GetPendingSkill().IsNone() && !Data.bIsChoosingActiveSkillSlot;
	
	const bool bCanEdit = Data.bIsShopOpen && !Data.bIsAwaitingBuildResult;
	const FNF_BuildShopPreview Preview = Source->GetShopPreview();

	Data.DisplayCost = Preview.DisplayCost;
	Data.DraftValidation = Preview.Validation;

	const ENF_BuildResult DraftResult = Preview.Validation.Result;
	Data.bIsCostExceeded = Data.bIsShopOpen &&
		(DraftResult == ENF_BuildResult::CostLimitExceeded ||
		 (DraftResult != ENF_BuildResult::InvalidRules && Preview.DisplayCost > Preview.Validation.CostLimit));
	
	// 이번 상점 방문에서 고른 항목.
	const TSet<FName> PickedItemIds(Source->GetPickedItemIds());
	TSet<FName> EquippedItemIds;

	for (const FNF_BuildSelection& Selection : Source->GetCurrentBuild())
	{
		EquippedItemIds.Add(Selection.ItemId);
	}

	auto AddSlot = [&Preview, &Data, bCanEdit, Source](TArray<FNF_BuildShopSlotViewData>& Container,
	                                           ENF_ItemType ItemType, int32 SlotIndex, const TCHAR* SlotName)
	{
		FNF_BuildShopSlotViewData SlotData;
		SlotData.ItemType = ItemType;
		SlotData.SlotIndex = SlotIndex;
		SlotData.SlotName = FText::FromString(SlotName);
		SlotData.bIsUnlocked = Source->GetSkillSlotAccess().Allows(ItemType, SlotIndex);

		const bool bChoosingThisType =
			(ItemType == ENF_ItemType::ActiveSkill && Data.bIsChoosingActiveSkillSlot) ||
			(ItemType == ENF_ItemType::PassiveSkill && Data.bIsChoosingPassiveSkillSlot);

		SlotData.bCanChooseSlot = bCanEdit && SlotData.bIsUnlocked && bChoosingThisType;
		
		const FNF_BuildPreviewItem* SlotRow =
			Preview.Draft.FindByPredicate([ItemType, SlotIndex](const FNF_BuildPreviewItem& Row)
		{
			return Row.IsValidItem()
				&& Row.Data.ItemType == ItemType
				&& Row.SlotIndex == SlotIndex
				&& FNF_BuildItemSlots::CanUseSlot(Row.Data, SlotIndex);
		});
		if (SlotRow)
		{
			SlotData.ItemId = SlotRow->ItemId;
			SlotData.ItemName =FNF_BuildItemInfo::GetDisplayName(SlotRow->Source);
			SlotData.ItemCost = SlotRow->Data.Cost;
			ReadSourceDisplay(SlotRow->Source,SlotData.Icon,SlotData.Description,SlotData.StatLines);
		}
		
		// ① 확정 빌드에서 이 칸에 있던 아이템
		if (const UDataAsset* Equipped =Source->GetSlotItem(ItemType, SlotIndex, false))
		{
			SlotData.EquippedItemId =FNF_BuildItemInfo::GetItemId(Equipped);
			SlotData.EquippedItemName =FNF_BuildItemInfo::GetDisplayName(Equipped);
		}

		// ② 편집 중 vs 확정 비교
		const bool bHasDraft = !SlotData.ItemId.IsNone();
		const bool bHasEquipped = !SlotData.EquippedItemId.IsNone();
		if (bHasDraft && !bHasEquipped)
		{
			SlotData.Change = ENF_BuildSlotChange::Equip;
		}
		else if (!bHasDraft && bHasEquipped)
		{
			SlotData.Change = ENF_BuildSlotChange::Unequip;
			// 해제 예정 칸은 기존 장착 아이템의 아이콘을 흐리게 보여준다.
			ReadSourceDisplay(
				Source->GetItemSource(SlotData.EquippedItemId), SlotData.Icon, SlotData.Description, SlotData.StatLines);
		}
		else if (bHasDraft && SlotData.ItemId != SlotData.EquippedItemId)
		{
			SlotData.Change = ENF_BuildSlotChange::Replace;
		}

		// ③ 클릭 동작. 칸 선택 대기 중인 액티브 스킬이 있으면 그 칸에 배치하는 것이 우선이다.
		if (bCanEdit && SlotData.bIsUnlocked)
		{
			if (SlotData.bCanChooseSlot)
			{
				SlotData.bCanInteract = true;
				SlotData.ActionHint = FText::FromString(TEXT("클릭: 이 칸에 배치"));
			}
			else if (SlotData.Change != ENF_BuildSlotChange::Unchanged)
			{
				SlotData.bCanInteract = true;
				SlotData.ActionHint = FText::FromString(SlotData.Change == ENF_BuildSlotChange::Equip
					? TEXT("클릭: 선택 취소") : TEXT("클릭: 기존 장비로 되돌리기"));
			}
			else if (bHasDraft && ItemType != ENF_ItemType::Weapon)
			{
				// 주무기는 반드시 하나 있어야 하므로 칸에서 바로 해제하지 않는다.
				SlotData.bCanInteract = true;
				SlotData.ActionHint = FText::FromString(TEXT("클릭: 해제"));
			}
		}
		
		Container.Add(SlotData);
		Data.LoadoutSlots.Add(SlotData);
	};

	AddSlot(Data.WeaponSlots, ENF_ItemType::Weapon, 0, TEXT("주무기"));
	AddSlot(Data.EquipmentSlots, ENF_ItemType::Armor, 0, TEXT("머리"));
	AddSlot(Data.EquipmentSlots, ENF_ItemType::Armor, 1, TEXT("상의"));
	AddSlot(Data.EquipmentSlots, ENF_ItemType::Armor, 2, TEXT("하의"));
	AddSlot(Data.SkillSlots, ENF_ItemType::ActiveSkill, 0, TEXT("액티브 1"));
	AddSlot(Data.SkillSlots, ENF_ItemType::ActiveSkill, 1, TEXT("액티브 2"));
	AddSlot(Data.SkillSlots, ENF_ItemType::PassiveSkill, 0, TEXT("패시브"));
	AddSlot(Data.SkillSlots, ENF_ItemType::ActiveSkill, 2, TEXT("액티브 3"));
	AddSlot(Data.SkillSlots, ENF_ItemType::PassiveSkill, 1, TEXT("패시브 2"));
	
	TSet<FName> DraftItemIds;
	for (const FNF_BuildPreviewItem& Row : Preview.Draft)
	{
		if (Row.IsValidItem())
		{
			DraftItemIds.Add(Row.ItemId);
		}
	}

	const ENF_ItemType Categories[] = {
		ENF_ItemType::ActiveSkill, ENF_ItemType::PassiveSkill, ENF_ItemType::Armor, ENF_ItemType::Weapon
	};
	for (ENF_ItemType Category : Categories)
	{
		for (const FNF_BuildPreviewItem& Row : Preview.Catalog)
		{
			if (!Row.IsValidItem() || Row.Data.ItemType != Category)continue;

			FNF_BuildShopItemViewData ItemData;
			ItemData.ItemId = Row.ItemId;
			ItemData.ItemType = Row.Data.ItemType;
			ItemData.ItemCost = Row.Data.Cost;

			ItemData.WeaponType = Row.Data.WeaponData ? Row.Data.WeaponData->WeaponType : ENF_WeaponType::None;
			ItemData.ArmorSlot = Row.Data.ItemType == ENF_ItemType::Armor ? Row.Data.ArmorSlot : ENF_ArmorSlot::None;
			
			if (const UNF_SkillDataAsset* Skill = Cast<UNF_SkillDataAsset>(Row.Source))
			{
				ItemData.SkillCategory = Skill->SkillCategory;
			}

			// 스킬은 원본 NF_SkillDataAsset의 아이콘을 사용한다. 그 외 원본은 아이콘 없음.
			ReadSourceDisplay(Row.Source, ItemData.Icon, ItemData.Description, ItemData.StatLines);

			ItemData.DisplayName = FNF_BuildItemInfo::GetDisplayName(Row.Source);
			ItemData.bIsEquipped = EquippedItemIds.Contains(ItemData.ItemId);
			ItemData.bIsSelected = DraftItemIds.Contains(ItemData.ItemId) && PickedItemIds.Contains(ItemData.ItemId);
			
			ItemData.bCanSelect = bCanEdit;
			if (!bCanEdit)
			{
				ItemData.CannotSelectReason = FText::FromString(TEXT("현재 빌드를 편집할 수 없습니다."));
			}
			
			ItemData.bExceedsCostLimit = bCanEdit && Row.bExceedsCostLimit;
			if (ItemData.bExceedsCostLimit)
			{
				ItemData.CannotSelectReason = FText::FromString(TEXT("코스트가 부족합니다."));
			}
			
			ItemData.TargetSlotIndex = Row.SlotIndex;
			ItemData.CostAfterSelection = Row.CostAfterSelection;
			Data.CatalogItems.Add(ItemData);
		}
	}
	UpdateShop(Data);
}
