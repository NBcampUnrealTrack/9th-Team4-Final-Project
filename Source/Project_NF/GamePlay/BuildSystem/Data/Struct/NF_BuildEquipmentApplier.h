#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"

class AActor;

// @Owner: 황준현 | 2026-11-13
// 플레이어별 장비 액터와 교체/복구를 소유한다. RPC와 빌드 확정은 BuildComponent가 담당한다.
struct PROJECT_NF_API FNF_BuildEquipmentApplier
{
	bool ApplyEquipmentSelection(AActor* Owner, const TArray<FNF_BuildSelection>& Selections,
	                             const TMap<FName, FNF_BuildItemData>& SelectedData);
	void Release(AActor* Owner);
	static bool ApplyWeaponData(ANF_WeaponBase* Weapon, const FNF_BuildItemData& Data);

private:
	bool ApplyWeaponSelection(AActor* Owner, const TArray<FNF_BuildSelection>& Selections,
	                          const TMap<FName, FNF_BuildItemData>& SelectedData);
	void ReleaseBuildWeapon(AActor* Owner);
	void ReleaseBuildArmors(AActor* Owner);

	TMap<FName, TWeakObjectPtr<ANF_ArmorBase>> BuildArmors;
	TWeakObjectPtr<ANF_WeaponBase> BuildWeapon;
	FName BuildWeaponItemId;
};
