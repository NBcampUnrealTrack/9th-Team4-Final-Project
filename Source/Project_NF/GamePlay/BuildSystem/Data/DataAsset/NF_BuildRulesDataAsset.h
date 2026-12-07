#pragma once

#include "CoreMinimal.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "Engine/DataAsset.h"
#include "Engine/EngineTypes.h"
#include "NF_BuildRulesDataAsset.generated.h"

/**
 * @Owner: 황준현 | 2026-10-26.
 * [레거시] 예전 상점 래퍼. 2026-11-25부터 ItemId/DisplayName은 원본 DA의 BuildIdentity가 소유한다.
 * 기존 래퍼 에셋을 로드하기 위해 유지한다. 새 상점 항목은 원본 DA를 Items에 등록한다.
 */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_BuildItemDefinitionDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build")
	FName ItemId;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build")
	FText DisplayName;
};

/** @Owner: 황준현 | 2026-11-04. 공통 시작 설정. 런타임 플레이어 상태는 컴포넌트가 보관한다. */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_BuildInitialSettings : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build", meta = (ClampMin = "0"))
	int32 InitialCostLimit = 10;
};

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_BuildRulesDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UNF_BuildRulesDataAsset();

	// @Owner: 황준현 | 2026-12-04. 원본 DA 참조로 분류한다. 파일명이나 코스트로 티어를 추측하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build|WeaponUnlock", meta = (ClampMin = "1"))
	int32 Tier2UnlockLevel = 3;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build|WeaponUnlock", meta = (ClampMin = "1"))
	int32 Tier3UnlockLevel = 8;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build|WeaponUnlock")
	TArray<TSoftObjectPtr<UDataAsset>> Tier2Weapons;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build|WeaponUnlock")
	TArray<TSoftObjectPtr<UDataAsset>> Tier3Weapons;

	int32 GetRequiredWeaponLevel(const UObject* Source) const;

	/**
	 * @Owner: 황준현 | 2026-11-25. 상점에 올라가는 원본 DA 목록. ID·이름·코스트·종류는 모두 원본에서 읽는다.
	 * SourceDirectories를 지정하면 Rules 저장 시 자동으로 채워지므로 직접 편집할 필요가 없다.
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build",
		meta = (MustImplement = "/Script/Project_NF.NF_BuildItemSource"))
	TArray<TObjectPtr<UDataAsset>> Items;

	/** 같은 ID가 여러 개면 첫 번째. 런타임 검증은 중복 ID를 모두 거절한다. */
	UDataAsset* FindItemSource(FName ItemId) const;

	TArray<FNF_BuildCatalogItem> ReadCatalog() const;

	bool ResolveItemData(FName ItemId, FNF_BuildItemData& OutData) const;

	// @Owner: 황준현 | 2026-11-05. 슬롯 구성은 무기·방어구·입력 코드가 전제하는 고정값이다.
	// 에디터에서 바꿀 수 없게 표시만 하고, 이전에 다른 값으로 저장된 에셋은 PostLoad에서 고정값으로 되돌린다.
	static constexpr int32 FixedWeaponSlots = 1;
	static constexpr int32 FixedArmorSlots = 3;
	static constexpr int32 FixedActiveSkillSlots = 3;
	static constexpr int32 FixedPassiveSkillSlots = 2;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Build|Slots")
	int32 WeaponSlots = FixedWeaponSlots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Build|Slots")
	int32 ArmorSlots = FixedArmorSlots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Build|Slots")
	int32 ActiveSkillSlots = FixedActiveSkillSlots;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Build|Slots")
	int32 PassiveSkillSlots = FixedPassiveSkillSlots;

	bool HasFixedSlotCounts() const;

	int32 GetSlotCount(ENF_ItemType ItemType) const;

	// @Owner: 황준현 | 2026-10-19
	// 빌드 제한시간 종료 시 미준비 플레이어에게 적용할 기본 구성.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build|Fallback")
	TArray<FNF_BuildSelection> FallbackBuild;

	virtual void PostLoad() override;

#if WITH_EDITORONLY_DATA
	/**
	 * @Owner: 황준현 | 2026-11-25. 이 폴더(하위 포함)에서 BuildIdentity.ItemId를 입력한 원본 DA만 Rules 저장 시 Items에 자동 추가한다.
	 * ItemId가 빈 원본은 상점에 올라가지 않으므로 작업 중인 DA는 ID를 비워 두면 된다.
	 * 예: /Game/ProjectNF/Dev/GamePlay/Combat/Skill. 비우면 자동 수집하지 않는다.
	 */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|AutoCollect", meta = (ContentDir, LongPackageName))
	TArray<FDirectoryPath> SourceDirectories;

	/** 자동 수집 폴더 안에 있지만 상점에 올리지 않을 원본(보스 전용 스킬, 테스트 DA 등). */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|AutoCollect",
		meta = (MustImplement = "/Script/Project_NF.NF_BuildItemSource"))
	TArray<TSoftObjectPtr<UDataAsset>> ExcludedSources;
#endif

#if WITH_EDITOR
	/** SourceDirectories에서 ItemId가 있는 원본을 추가하고, ID가 비었거나 제외 목록에 있는 항목은 뺀다. Rules 저장 시에도 실행된다. */
	UFUNCTION(CallInEditor, Category = "NF|Build|AutoCollect")
	void CollectItemsFromDirectories();

	virtual void PreSave(FObjectPreSaveContext ObjectSaveContext) override;

	/** 저장·데이터 검증 시 카탈로그와 기본 빌드 설정 오류를 알린다. */
	virtual EDataValidationResult IsDataValid(class FDataValidationContext& Context) const override;

private:
	/** SourceDirectories에 있고 ItemId가 있으나 Items·ExcludedSources에 없는 원본. */
	TArray<UDataAsset*> FindUncollectedSources() const;
#endif
};
