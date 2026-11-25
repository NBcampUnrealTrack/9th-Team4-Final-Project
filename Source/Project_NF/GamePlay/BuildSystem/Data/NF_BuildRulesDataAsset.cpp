#include "GamePlay/BuildSystem/Data/NF_BuildRulesDataAsset.h"
#include "GamePlay/BuildSystem/Core/NF_BuildSystemSubsystem.h"
#include "GamePlay/BuildSystem/Data/NF_BuildItemSourceDataAsset.h"
#if WITH_EDITOR
#include "AssetRegistry/AssetData.h"
#include "AssetRegistry/IAssetRegistry.h"
#include "Misc/DataValidation.h"
#include "UObject/ObjectSaveContext.h"
#endif
#include "GamePlay/Combat/Armor/NF_ArmorDataAsset.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"

namespace
{
	/** 원본에서 빌드 정보를 읽는다. 반환자가 다른 티어를 지정하지 못하도록 실제 원본으로 고정한다. */
	bool ResolveSource(UDataAsset* Source, FNF_BuildItemData& OutData)
	{
		OutData = FNF_BuildItemData();
		if (!IsValid(Source) || !Source->GetClass()->ImplementsInterface(UNF_BuildItemSource::StaticClass()))
		{
			return false;
		}
		FNF_BuildItemData Resolved;
		if (!INF_BuildItemSource::Execute_GetBuildItemData(Source, Resolved) || Resolved.Cost < 0 ||
			static_cast<uint8>(Resolved.ItemType) > static_cast<uint8>(ENF_ItemType::PassiveSkill))
		{
			return false;
		}
		Resolved.WeaponData = Cast<UNF_WeaponDataAsset>(Source);
		Resolved.ArmorData = Cast<UNF_ArmorDataAsset>(Source);
		OutData = MoveTemp(Resolved);
		return true;
	}
}

UDataAsset* UNF_BuildRulesDataAsset::FindItemSource(FName ItemId) const
{
	if (ItemId.IsNone())
	{
		return nullptr;
	}
	for (UDataAsset* Source : Items)
	{
		if (IsValid(Source) && FNF_BuildItemInfo::GetItemId(Source) == ItemId)
		{
			return Source;
		}
	}
	return nullptr;
}

TArray<FNF_BuildCatalogItem> UNF_BuildRulesDataAsset::ReadCatalog() const
{
	TArray<FNF_BuildCatalogItem> Result;
	Result.Reserve(Items.Num());
	for (UDataAsset* Source : Items)
	{
		FNF_BuildCatalogItem& Item = Result.AddDefaulted_GetRef();
		if (IsValid(Source))
		{
			Item.ItemId = FNF_BuildItemInfo::GetItemId(Source);
			Item.Source = Source;
			ResolveSource(Source, Item.Data);
		}
	}
	return Result;
}

bool UNF_BuildRulesDataAsset::ResolveItemData(FName ItemId, FNF_BuildItemData& OutData) const
{
	return ResolveSource(FindItemSource(ItemId), OutData);
}

bool UNF_BuildRulesDataAsset::HasFixedSlotCounts() const
{
	return WeaponSlots == FixedWeaponSlots && ArmorSlots == FixedArmorSlots &&
		ActiveSkillSlots == FixedActiveSkillSlots && PassiveSkillSlots == FixedPassiveSkillSlots;
}

void UNF_BuildRulesDataAsset::PostLoad()
{
	Super::PostLoad();
	// 편집 가능하던 시기에 다른 값으로 저장된 에셋도 고정 슬롯 구성으로 읽는다.
	if (!HasFixedSlotCounts())
	{
		UE_LOG(LogTemp, Warning,
		       TEXT("빌드 Rules %s의 저장된 슬롯 수(무기 %d, 방어구 %d, 액티브 %d, 패시브 %d)를 고정값으로 되돌립니다. 에셋을 다시 저장하세요."),
		       *GetPathName(), WeaponSlots, ArmorSlots, ActiveSkillSlots, PassiveSkillSlots);
		WeaponSlots = FixedWeaponSlots;
		ArmorSlots = FixedArmorSlots;
		ActiveSkillSlots = FixedActiveSkillSlots;
		PassiveSkillSlots = FixedPassiveSkillSlots;
	}
#if WITH_EDITORONLY_DATA
	if (!Catalog.IsEmpty() || !ItemSources.IsEmpty())
	{
		UE_LOG(LogTemp, Warning,
		       TEXT("빌드 Rules %s에 레거시 Catalog/ItemSources가 남아 있습니다. 에디터에서 MigrateLegacyCatalog를 실행하세요."),
		       *GetPathName());
	}
#endif
}

#if WITH_EDITOR
TArray<UDataAsset*> UNF_BuildRulesDataAsset::FindUncollectedSources() const
{
	TArray<UDataAsset*> Result;
	if (SourceDirectories.IsEmpty())
	{
		return Result;
	}

	FARFilter Filter;
	Filter.bRecursivePaths = true;
	Filter.bRecursiveClasses = true;
	Filter.ClassPaths.Add(UDataAsset::StaticClass()->GetClassPathName());
	for (const FDirectoryPath& Directory : SourceDirectories)
	{
		if (!Directory.Path.IsEmpty())
		{
			Filter.PackagePaths.Add(FName(Directory.Path));
		}
	}
	if (Filter.PackagePaths.IsEmpty())
	{
		return Result;
	}

	TArray<FAssetData> Assets;
	IAssetRegistry::GetChecked().GetAssets(Filter, Assets);
	Assets.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });
	for (const FAssetData& Asset : Assets)
	{
		const UClass* AssetClass = Asset.GetClass();
		if (!AssetClass || AssetClass->HasAnyClassFlags(CLASS_Abstract) ||
			!AssetClass->ImplementsInterface(UNF_BuildItemSource::StaticClass()))
		{
			continue;
		}
		const FSoftObjectPath Path = Asset.GetSoftObjectPath();
		if (ExcludedSources.ContainsByPredicate([&Path](const TSoftObjectPtr<UDataAsset>& Excluded)
		{
			return Excluded.ToSoftObjectPath() == Path;
		}))
		{
			continue;
		}
		// @Owner: 황준현 | 2026-11-25. ItemId를 입력한 원본만 상점 항목이다. 작업 중인 DA는 ID를 비워 두면 수집되지 않는다.
		UDataAsset* Source = Cast<UDataAsset>(Asset.GetAsset());
		if (IsValid(Source) && !FNF_BuildItemInfo::GetItemId(Source).IsNone() && !Items.Contains(Source))
		{
			Result.Add(Source);
		}
	}
	return Result;
}

void UNF_BuildRulesDataAsset::CollectItemsFromDirectories()
{
	const TArray<UDataAsset*> NewSources = FindUncollectedSources();
	// @Owner: 황준현 | 2026-11-25. 기존 등록 항목에도 제외 목록을 적용한다. ID를 대신 만들지는 않는다.
	TArray<UDataAsset*> RemovedSources;
	for (UDataAsset* Source : Items)
	{
		const FSoftObjectPath SourcePath(Source);
		const bool bExcluded = ExcludedSources.ContainsByPredicate(
			[&SourcePath](const TSoftObjectPtr<UDataAsset>& Excluded)
			{
				return Excluded.ToSoftObjectPath() == SourcePath;
			});
		if (!IsValid(Source) || FNF_BuildItemInfo::GetItemId(Source).IsNone() || bExcluded)
		{
			RemovedSources.Add(Source);
		}
	}
	if (NewSources.IsEmpty() && RemovedSources.IsEmpty())
	{
		return;
	}
	Modify();
	for (UDataAsset* Source : RemovedSources)
	{
		Items.Remove(Source);
		if (IsValid(Source))
		{
			UE_LOG(LogTemp, Log, TEXT("빌드 Rules %s: %s는 ItemId가 비어 있거나 제외 목록에 있어 상점에서 제외했습니다."),
			       *GetName(), *Source->GetName());
		}
	}
	for (UDataAsset* Source : NewSources)
	{
		Items.Add(Source);
		UE_LOG(LogTemp, Log, TEXT("빌드 Rules %s: %s(ItemId=%s)를 자동 추가했습니다."),
		       *GetName(), *Source->GetName(), *FNF_BuildItemInfo::GetItemId(Source).ToString());
	}
}

void UNF_BuildRulesDataAsset::MigrateLegacyCatalog()
{
	if (Catalog.IsEmpty() && ItemSources.IsEmpty())
	{
		UE_LOG(LogTemp, Log, TEXT("빌드 Rules %s: 옮길 레거시 데이터가 없습니다."), *GetName());
		return;
	}
	Modify();

	TMap<UDataAsset*, FName> AssignedIds;
	// 이전 실행에서 성공한 원본의 ID를 재시도 중 다른 레거시 연결로 덮어쓰지 않는다.
	for (UDataAsset* Source : Items)
	{
		const FName ItemId = FNF_BuildItemInfo::GetItemId(Source);
		if (IsValid(Source) && !ItemId.IsNone())
		{
			AssignedIds.Add(Source, ItemId);
		}
	}
	TArray<int32> MigratedIndices;
	TSet<FName> MigratedIds;
	int32 MigratedCount = 0;
	for (int32 Index = 0; Index < Catalog.Num(); ++Index)
	{
		const UNF_BuildItemDefinitionDataAsset* Definition = Catalog[Index];
		if (!IsValid(Definition) || Definition->ItemId.IsNone())
		{
			continue;
		}
		UDataAsset* Source = ItemSources.FindRef(Definition->ItemId);
		UNF_BuildItemSourceDataAsset* TypedSource = Cast<UNF_BuildItemSourceDataAsset>(Source);
		if (!IsValid(TypedSource))
		{
			UE_LOG(LogTemp, Error, TEXT("레거시 이전 실패: ItemId %s의 원본이 없거나 BuildIdentity를 지원하지 않습니다 (%s)."),
			       *Definition->ItemId.ToString(), *GetNameSafe(Source));
			continue;
		}
		if (const FName* Existing = AssignedIds.Find(TypedSource))
		{
			if (*Existing != Definition->ItemId)
			{
				UE_LOG(LogTemp, Error,
				       TEXT("레거시 이전 실패: 원본 %s가 ItemId %s와 %s에 함께 연결되어 있습니다. 하나의 원본은 하나의 ID만 가질 수 있습니다. %s는 건너뜁니다."),
				       *TypedSource->GetName(), *Existing->ToString(), *Definition->ItemId.ToString(),
				       *Definition->ItemId.ToString());
				continue;
			}
		}
		AssignedIds.Add(TypedSource, Definition->ItemId);

		TypedSource->Modify();
		TypedSource->BuildIdentity.ItemId = Definition->ItemId;
		TypedSource->BuildIdentity.DisplayName = Definition->DisplayName;
		Items.AddUnique(TypedSource);
		MigratedIndices.Add(Index);
		MigratedIds.Add(Definition->ItemId);
		++MigratedCount;
	}

	// @Owner: 황준현 | 2026-11-25. 성공한 연결만 제거하고 실패한 연결은 수정·재시도할 수 있게 보존한다.
	for (int32 Index = MigratedIndices.Num() - 1; Index >= 0; --Index)
	{
		Catalog.RemoveAt(MigratedIndices[Index]);
	}
	for (const FName ItemId : MigratedIds)
	{
		const bool bStillReferenced = Catalog.ContainsByPredicate(
			[ItemId](const TObjectPtr<UNF_BuildItemDefinitionDataAsset>& Definition)
			{
				return IsValid(Definition) && Definition->ItemId == ItemId;
			});
		if (!bStillReferenced)
		{
			ItemSources.Remove(ItemId);
		}
	}
	UE_LOG(LogTemp, Log,
	       TEXT("빌드 Rules %s: %d개 항목을 옮겼습니다. 남은 레거시 Catalog %d개, ItemSources %d개. Rules와 수정된 원본 DA를 저장하고, 남은 연결을 해결한 뒤 래퍼 삭제를 검토하세요."),
	       *GetName(), MigratedCount, Catalog.Num(), ItemSources.Num());
}

void UNF_BuildRulesDataAsset::PreSave(FObjectPreSaveContext ObjectSaveContext)
{
	Super::PreSave(ObjectSaveContext);
	// 쿡·자동 저장 중에는 목록을 바꾸지 않는다. 사람이 저장할 때만 새 원본을 반영한다.
	if (!ObjectSaveContext.IsCooking() && !ObjectSaveContext.IsProceduralSave())
	{
		CollectItemsFromDirectories();
	}
}

EDataValidationResult UNF_BuildRulesDataAsset::IsDataValid(FDataValidationContext& Context) const
{
	EDataValidationResult Result = Super::IsDataValid(Context);
	auto AddError = [&Context, &Result](const FString& Message)
	{
		Context.AddError(FText::FromString(Message));
		Result = EDataValidationResult::Invalid;
	};

	if (!HasFixedSlotCounts())
	{
		AddError(TEXT("슬롯 수는 무기 1, 방어구 3, 액티브 3, 패시브 2로 고정입니다."));
	}

	if (!Catalog.IsEmpty() || !ItemSources.IsEmpty())
	{
		AddError(TEXT("레거시 Catalog/ItemSources가 남아 있습니다. MigrateLegacyCatalog 버튼을 실행하고 저장하세요."));
	}

	// 카탈로그: 중복 ID, 조회 실패, 부위 미지정 방어구. 런타임 검증기는 이런 항목을 조용히 제외한다.
	TMap<FName, const UDataAsset*> SeenItemIds;
	TSet<FName> ReportedDuplicates;
	for (int32 Index = 0; Index < Items.Num(); ++Index)
	{
		UDataAsset* Source = Items[Index];
		if (!IsValid(Source))
		{
			AddError(FString::Printf(TEXT("Items[%d]이 비어 있습니다."), Index));
			continue;
		}
		const FName ItemId = FNF_BuildItemInfo::GetItemId(Source);
		if (ItemId.IsNone())
		{
			AddError(FString::Printf(TEXT("Items[%d] %s의 ItemId가 비어 있거나 빌드 원본(NF_BuildItemSource)이 아닙니다. Rules를 저장하면 제외됩니다."),
			                         Index, *Source->GetName()));
			continue;
		}
		if (const UDataAsset* const* Previous = SeenItemIds.Find(ItemId))
		{
			if (!ReportedDuplicates.Contains(ItemId))
			{
				AddError(FString::Printf(TEXT("ItemId %s가 %s와 %s에 중복되어 있습니다. 중복된 항목은 모두 상점에서 거절됩니다."),
				                         *ItemId.ToString(), *GetNameSafe(*Previous), *Source->GetName()));
				ReportedDuplicates.Add(ItemId);
			}
			continue;
		}
		SeenItemIds.Add(ItemId, Source);

		FNF_BuildItemData Data;
		if (!ResolveSource(Source, Data))
		{
			AddError(FString::Printf(TEXT("ItemId %s의 원본 %s에서 빌드 정보를 읽지 못했습니다. 원본 DA 설정(코스트·종류·클래스)을 확인하세요."),
			                         *ItemId.ToString(), *Source->GetName()));
			continue;
		}
		if (Data.ItemType == ENF_ItemType::Armor && FNF_BuildItemSlots::GetDefaultSlotIndex(Data) == INDEX_NONE)
		{
			AddError(FString::Printf(TEXT("방어구 %s의 부위(머리/상의/하의)가 지정되지 않았습니다."), *ItemId.ToString()));
		}
	}

	for (const UDataAsset* Source : FindUncollectedSources())
	{
		Context.AddWarning(FText::FromString(FString::Printf(
			TEXT("%s는 ItemId가 있고 자동 수집 폴더에 있지만 Items에 없습니다. Rules를 저장하면 추가됩니다. 상점에서 빼려면 원본의 ItemId를 비우거나 ExcludedSources에 넣으세요."),
			*Source->GetName())));
	}

	// 기본 빌드: 런타임과 같은 검증기로 구성·슬롯을 검사한다. 코스트는 아래에서 초기 설정과 비교한다.
	const FNF_BuildValidation FallbackValidation = UNF_BuildSystemSubsystem::ValidateSelections(this, MAX_int32, FallbackBuild);
	if (FallbackValidation.Result != ENF_BuildResult::Success)
	{
		AddError(FString::Printf(TEXT("FallbackBuild가 유효하지 않습니다: %s"), *FallbackValidation.Message.ToString()));
	}
	else
	{
		// 초기 설정 DA는 Rules를 참조하지 않으므로 프로젝트의 모든 초기 설정과 비교한다.
		TArray<FAssetData> SettingsAssets;
		IAssetRegistry::GetChecked().GetAssetsByClass(
			UNF_BuildInitialSettings::StaticClass()->GetClassPathName(), SettingsAssets, true);
		for (const FAssetData& Asset : SettingsAssets)
		{
			const UNF_BuildInitialSettings* Settings = Cast<UNF_BuildInitialSettings>(Asset.GetAsset());
			if (IsValid(Settings) && FallbackValidation.TotalCost > Settings->InitialCostLimit)
			{
				AddError(FString::Printf(
					TEXT("FallbackBuild 합계 코스트 %d가 %s의 InitialCostLimit %d보다 큽니다. 매치 시작 기본 빌드가 실패합니다."),
					FallbackValidation.TotalCost, *Settings->GetName(), Settings->InitialCostLimit));
			}
		}
	}
	return Result;
}
#endif

int32 UNF_BuildRulesDataAsset::GetSlotCount(ENF_ItemType ItemType) const
{
	switch (ItemType)
	{
	case ENF_ItemType::Weapon:
		return WeaponSlots;
	case ENF_ItemType::Armor:
		return ArmorSlots;
	case ENF_ItemType::ActiveSkill:
		return ActiveSkillSlots;
	case ENF_ItemType::PassiveSkill:
		return PassiveSkillSlots;
	default:
		return 0;
	}
}
