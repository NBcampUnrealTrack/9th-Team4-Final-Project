#include "GamePlay/BuildSystem/Player/NF_BuildEquipmentApplier.h"

#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/BuildSystem/Core/NF_BuildSystemSubsystem.h"
#include "GamePlay/Combat/Armor/NF_ArmorBase.h"
#include "GamePlay/Combat/Armor/NF_ArmorComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"

bool FNF_BuildEquipmentApplier::ApplyWeaponSelection(AActor* Owner, const TArray<FNF_BuildSelection>& Selections,
                                                     const TMap<FName, FNF_BuildItemData>& SelectedData)
{
	const FNF_BuildItemData* SelectedWeapon = nullptr;
	FName SelectedWeaponId;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		const FNF_BuildItemData* Definition = SelectedData.Find(Selection.ItemId);
		if (Definition && Definition->ItemType == ENF_ItemType::Weapon && Definition->WeaponClass)
		{
			// 팀 공용 무기 컴포넌트는 무기 한 개의 장착만 지원한다.
			if (SelectedWeapon || Selection.SlotIndex != 0)
			{
				return false;
			}
			SelectedWeapon = Definition;
			SelectedWeaponId = Selection.ItemId;
		}
	}
	if (!SelectedWeapon)
	{
		ReleaseBuildWeapon(Owner);
		return true;
	}
	UNF_WeaponComponent* Weapons = Owner->FindComponentByClass<UNF_WeaponComponent>();
	if (!Weapons)
	{
		return false;
	}
	if (BuildWeapon.IsValid() && BuildWeaponItemId == SelectedWeaponId &&
	    Weapons->GetEquippedWeapon() == BuildWeapon.Get() &&
	    BuildWeapon->GetClass() == SelectedWeapon->WeaponClass.Get() &&
	    BuildWeapon->GetWeaponData() == SelectedWeapon->WeaponData.Get())
	{
		return true; // 동일한 무기를 유지하여 탄약과 재장전 상태를 보존한다.
	}
	FActorSpawnParameters Parameters;
	Parameters.Owner = Owner;
	Parameters.Instigator = Cast<APawn>(Owner);
	ANF_WeaponBase* NewWeapon = Owner->GetWorld()->SpawnActor<ANF_WeaponBase>(SelectedWeapon->WeaponClass,
	                                                                          Owner->GetActorTransform(), Parameters);
	if (!NewWeapon)
	{
		return false;
	}
	if (!ApplyWeaponData(NewWeapon, *SelectedWeapon))
	{
		UE_LOG(LogTemp, Warning,
		       TEXT("빌드 무기 DA 적용 실패: ItemId=%s, Source=%s, Class=%s. "
		            "공용 BP의 티어 교체에는 INF_BuildWeaponDataReceiver 구현이 필요합니다."),
		       *SelectedWeaponId.ToString(), *GetNameSafe(SelectedWeapon->WeaponData.Get()),
		       *GetNameSafe(SelectedWeapon->WeaponClass.Get()));
		NewWeapon->Destroy();
		return false;
	}
	ANF_WeaponBase* PreviousWeapon = Weapons->GetEquippedWeapon();
	if (!Weapons->EquipWeapon(NewWeapon))
	{
		NewWeapon->Destroy();
		return false;
	}
	ANF_WeaponBase* PreviousBuildWeapon = BuildWeapon.Get();
	BuildWeapon = NewWeapon;
	BuildWeaponItemId = SelectedWeaponId;
	// 상점 교체가 성공하면 분리된 이전 무기를 제거한다. 기본 무기도 제거 대상에 포함한다.
	if (IsValid(PreviousWeapon))
	{
		PreviousWeapon->Destroy();
	}
	if (IsValid(PreviousBuildWeapon) && PreviousBuildWeapon != PreviousWeapon)
	{
		PreviousBuildWeapon->Destroy();
	}
	return true;
}

void FNF_BuildEquipmentApplier::ReleaseBuildWeapon(AActor* Owner)
{
	if (ANF_WeaponBase* Weapon = BuildWeapon.Get())
	{
		if (UNF_WeaponComponent* Weapons = Owner->FindComponentByClass<UNF_WeaponComponent>())
		{
			if (Weapons->GetEquippedWeapon() == Weapon)
			{
				Weapons->UnequipWeapon();
			}
		}
		Weapon->Destroy();
	}
	BuildWeapon.Reset();
	BuildWeaponItemId = NAME_None;
}

bool FNF_BuildEquipmentApplier::ApplyEquipmentSelection(AActor* Owner, const TArray<FNF_BuildSelection>& Selections,
                                                        const TMap<FName, FNF_BuildItemData>& SelectedData)
{
	if (!IsValid(Owner) || !Owner->HasAuthority())
		return false;
	UNF_ArmorComponent* Armors = Owner->FindComponentByClass<UNF_ArmorComponent>();

	struct FArmorChange
	{
		ENF_ArmorSlot Slot;
		ANF_ArmorBase* Previous = nullptr;
		ANF_ArmorBase* Next = nullptr;
	};
	TArray<FArmorChange> Changes;
	TArray<ANF_ArmorBase*> Spawned;
	TMap<FName, TWeakObjectPtr<ANF_ArmorBase>> NextArmors;
	TSet<ENF_ArmorSlot> SelectedSlots;
	auto DiscardSpawned = [&Spawned]() {
		for (ANF_ArmorBase* Armor : Spawned)
		{
			if (IsValid(Armor))
				Armor->Destroy();
		}
	};

	// 먼저 전 부위의 생성과 DA 적용을 마친다. 이 단계에서는 기존 장비를 건드리지 않는다.
	for (const FNF_BuildSelection& Selection : Selections)
	{
		const FNF_BuildItemData& Data = SelectedData.FindChecked(Selection.ItemId);
		if (Data.ItemType != ENF_ItemType::Armor || !Data.ArmorClass)
			continue;
		if (!IsValid(Armors) || !UNF_BuildSystemSubsystem::IsArmorDefinitionCompatible(Data) ||
		    SelectedSlots.Contains(Data.ArmorSlot))
		{
			DiscardSpawned();
			return false;
		}
		SelectedSlots.Add(Data.ArmorSlot);
		ANF_ArmorBase* Previous = Armors->GetEquippedArmor(Data.ArmorSlot);
		const TWeakObjectPtr<ANF_ArmorBase>* Tracked = BuildArmors.Find(Selection.ItemId);
		if (Tracked && Tracked->IsValid() && Tracked->Get() == Previous &&
		    Previous->GetClass() == Data.ArmorClass.Get() && Previous->GetArmorData() == Data.ArmorData.Get())
		{
			NextArmors.Add(Selection.ItemId, Previous);
			continue;
		}

		FActorSpawnParameters Params;
		Params.Owner = Owner;
		Params.Instigator = Cast<APawn>(Owner);
		ANF_ArmorBase* Next =
		    Owner->GetWorld()->SpawnActor<ANF_ArmorBase>(Data.ArmorClass, Owner->GetActorTransform(), Params);
		if (Next)
			Spawned.Add(Next);
		if (!IsValid(Next) || !Next->SetArmorData(Data.ArmorData.Get()))
		{
			DiscardSpawned();
			return false;
		}
		NextArmors.Add(Selection.ItemId, Next);
		Changes.Add({Data.ArmorSlot, Previous, Next});
	}

	// 선택에서 빠진 부위는 빌드가 추적하는 액터만 해제한다.
	for (const auto& Entry : BuildArmors)
	{
		ANF_ArmorBase* Armor = Entry.Value.Get();
		if (!IsValid(Armor) || SelectedSlots.Contains(Armor->GetArmorSlot()))
			continue;
		if (IsValid(Armors) && Armors->GetEquippedArmor(Armor->GetArmorSlot()) == Armor)
		{
			Changes.Add({Armor->GetArmorSlot(), Armor, nullptr});
		}
	}

	int32 AppliedCount = 0;
	auto Rollback = [&]() {
		for (int32 Index = AppliedCount - 1; Index >= 0; --Index)
		{
			const FArmorChange& Change = Changes[Index];
			if (IsValid(Change.Previous))
			{
				if (!Armors->EquipArmor(Change.Previous))
				{
					UE_LOG(LogTemp, Error, TEXT("빌드 방어구 복원 실패: %s, Slot=%d"), *GetNameSafe(Owner),
					       static_cast<int32>(Change.Slot));
				}
			}
			else if (Armors->GetEquippedArmor(Change.Slot) == Change.Next)
			{
				Armors->UnequipArmor(Change.Slot);
			}
		}
		DiscardSpawned();
	};
	for (const FArmorChange& Change : Changes)
	{
		const bool bApplied =
		    Change.Next ? Armors->EquipArmor(Change.Next) : Armors->UnequipArmor(Change.Slot) == Change.Previous;
		if (!bApplied)
		{
			Rollback();
			return false;
		}
		++AppliedCount;
	}

	// 무기는 실패 시 기존 액터를 보존한다. 성공 이후에는 실패 가능한 장착 단계를 두지 않는다.
	if (!ApplyWeaponSelection(Owner, Selections, SelectedData))
	{
		Rollback();
		return false;
	}

	TSet<ANF_ArmorBase*> Retired;
	for (const FArmorChange& Change : Changes)
	{
		if (IsValid(Change.Previous))
			Retired.Add(Change.Previous);
	}
	for (const auto& Entry : BuildArmors)
	{
		const TWeakObjectPtr<ANF_ArmorBase>* Kept = NextArmors.Find(Entry.Key);
		if (Entry.Value.IsValid() && (!Kept || Kept->Get() != Entry.Value.Get()))
		{
			Retired.Add(Entry.Value.Get());
		}
	}
	BuildArmors = MoveTemp(NextArmors);
	for (ANF_ArmorBase* Armor : Retired)
		Armor->Destroy();
	return true;
}

void FNF_BuildEquipmentApplier::ReleaseBuildArmors(AActor* Owner)
{
	UNF_ArmorComponent* Armors = Owner->FindComponentByClass<UNF_ArmorComponent>();
	for (const auto& Entry : BuildArmors)
	{
		if (ANF_ArmorBase* Armor = Entry.Value.Get())
		{
			if (IsValid(Armors) && Armors->GetEquippedArmor(Armor->GetArmorSlot()) == Armor)
			{
				Armors->UnequipArmor(Armor->GetArmorSlot());
			}
			Armor->Destroy();
		}
	}
	BuildArmors.Reset();
}

bool FNF_BuildEquipmentApplier::ApplyWeaponData(ANF_WeaponBase* Weapon, const FNF_BuildItemData& Data)
{
	if (!IsValid(Weapon) || !Weapon->HasAuthority() || !IsValid(Data.WeaponData))
		return false;
	if (Weapon->GetWeaponData() == Data.WeaponData.Get())
		return true;
	INF_BuildWeaponDataReceiver* Receiver = Cast<INF_BuildWeaponDataReceiver>(Weapon);
	return Receiver && Receiver->ApplyBuildWeaponData(Data.WeaponData.Get()) &&
	       Weapon->GetWeaponData() == Data.WeaponData.Get();
}

void FNF_BuildEquipmentApplier::Release(AActor* Owner)
{
	if (!IsValid(Owner) || !Owner->HasAuthority())
		return;
	ReleaseBuildWeapon(Owner);
	ReleaseBuildArmors(Owner);
}
