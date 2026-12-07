#pragma once

#include "CoreMinimal.h"
#include "Common/Data/Enum/NF_ItemTypes.h"
#include "GamePlay/Armor/Data/NF_ArmorTypes.h"
#include "Engine/DataAsset.h"
#include "UObject/Interface.h"
#include "NF_BuildTypesInterface.generated.h"

class UNF_BuildRulesDataAsset;
class UTexture2D;

UENUM(BlueprintType)
enum class ENF_BuildResult : uint8
{
	Success,
	NotAuthority,
	NotInBuildZone,
	BuildBlocked,
	MissingAbilitySystem,
	InvalidRules,
	UnknownItem,
	DuplicateItem,
	InvalidSlot,
	RequiredWeaponMissing,
	CostLimitExceeded,
	InvalidGrant,
	GrantFailed,
	ItemNotUnlocked,
	// @Owner: 황준현 | 2026-11-30. 열린 칸이 모두 차 있어 새 항목을 넣을 수 없다(기존 항목 해제 필요).
	SlotFull
};


// @Owner: 황준현 | 2026-10-15
// 로컬 플레이어의 빌드 상점 UI 표시 상태.
UENUM(BlueprintType)
enum class ENF_BuildShopUIState : uint8
{
	None UMETA(DisplayName = "None"),
	BuildOpened UMETA(DisplayName = "빌드창 열림"),
	BuildClosed UMETA(DisplayName = "빌드창 닫힘")
};

/** The client submits identity/slot only. Costs and GAS classes come from server data. */
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BuildSelection
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|Build")
	FName ItemId;

	/** Zero-based slot within the item's category. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NF|Build", meta = (ClampMin = "0"))
	int32 SlotIndex = 0;
};

USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BuildValidation
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build")
	ENF_BuildResult Result = ENF_BuildResult::Success;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build")
	int32 TotalCost = 0;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build")
	int32 CostLimit = 0;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Build")
	FText Message;
};

class ANF_ArmorBase;
class ANF_WeaponBase;
class UNF_WeaponDataAsset;
class UNF_ArmorDataAsset;
class UGameplayAbility;
class UGameplayEffect;

/** @Owner: 황준현 | 2026-10-26. 원본에서 조회한 결과. 빌드 DA에 저장하는 설정이 아니다. */
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BuildItemData
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	ENF_ItemType ItemType = static_cast<ENF_ItemType>(255);

	// 미연결 원본을 무료 항목으로 취급하지 않는다. 0 코스트는 원본이 명시적으로 반환해야 한다.
	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	int32 Cost = -1;

	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	ENF_ArmorSlot ArmorSlot = ENF_ArmorSlot::None;

	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	TSubclassOf<ANF_WeaponBase> WeaponClass;

	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	TSubclassOf<ANF_ArmorBase> ArmorClass;

	// @Owner: 황준현 | 2026-10-28. Rules가 선택한 원본에서 채우는 티어별 참조.
	UPROPERTY(BlueprintReadOnly, Transient, Category = "NF|Build|Source")
	TObjectPtr<UNF_WeaponDataAsset> WeaponData;

	UPROPERTY(BlueprintReadOnly, Transient, Category = "NF|Build|Source")
	TObjectPtr<UNF_ArmorDataAsset> ArmorData;

	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	TSubclassOf<UGameplayAbility> AbilityClass;

	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	int32 AbilityLevel = 1;

	// GA 자체의 PassiveEffects와 중복 부여하지 않는다. 원본 담당자가 수명을 구분한다.
	UPROPERTY(BlueprintReadWrite, Transient, Category = "NF|Build|Source")
	TArray<TSubclassOf<UGameplayEffect>> EquippedEffects;
};

/** @Owner: 황준현 | 2026-11-25. 상점 식별 정보. 원본 DA가 직접 소유하므로 래퍼 DA가 필요 없다. */
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BuildItemIdentity
{
	GENERATED_BODY()

	/**
	 * 서버 검증·저장·FallbackBuild가 쓰는 ID. 입력한 원본만 자동 수집 폴더에서 상점에 올라가고, 비워 두면 상점에서 빠진다.
	 * 이미 쓰는 ID는 바꾸지 않는다(저장된 빌드·FallbackBuild가 참조한다).
	 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build")
	FName ItemId;

	/** 상점 표시 이름. 비우면 ItemId를 표시한다. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Build")
	FText DisplayName;
};

UINTERFACE(BlueprintType, Blueprintable)
class PROJECT_NF_API UNF_BuildItemSource : public UInterface
{
	GENERATED_BODY()
};

/** 원본 DA 담당자가 구현한다. 서버/클라이언트에서 같은 정적 원본을 부작용 없이 조회해야 한다. */
class PROJECT_NF_API INF_BuildItemSource
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "NF|Build|Source")
	bool GetBuildItemData(FNF_BuildItemData& OutData) const;
	virtual bool GetBuildItemData_Implementation(FNF_BuildItemData& OutData) const;

	// @Owner: 황준현 | 2026-11-12. 상점 툴팁 등 UI 표시 전용 정보. 서버 검증과 복제에는 쓰지 않는다.
	// 설명 문구는 원본 DA에 직접 적고, 수치 줄은 DA에 이미 있는 값으로 만들어 설명과 실제 값이 어긋나지 않게 한다.
	virtual FText GetBuildItemDescription() const { return FText::GetEmpty(); }
	virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const {}
	virtual UTexture2D* GetBuildItemIcon() const { return nullptr; }

	// @Owner: 황준현 | 2026-11-25. 상점 식별 정보. UNF_BuildItemSourceDataAsset이 구현한다.
	virtual const FNF_BuildItemIdentity* GetBuildIdentity() const { return nullptr; }
};

/** 원본 DA에서 상점 식별 정보를 읽는다. 원본이 아니면 None/빈 텍스트. */
struct PROJECT_NF_API FNF_BuildItemInfo
{
	/** 저장된 Identity.ItemId만 반환한다. 식별 정보가 없으면 None. */
	static FName GetItemId(const UObject* Source);
	/** Identity.DisplayName, 비어 있으면 ItemId. */
	static FText GetDisplayName(const UObject* Source);
};

/** 빌드 슬롯 정책은 각 파트의 원본 데이터와 분리한다. */
class PROJECT_NF_API FNF_BuildItemSlots
{
public:
	static int32 GetDefaultSlotIndex(const FNF_BuildItemData& Data);
	static bool CanUseSlot(const FNF_BuildItemData& Data, int32 SlotIndex);
};

class UNF_WeaponDataAsset;

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UNF_BuildWeaponDataReceiver : public UInterface
{
	GENERATED_BODY()
};

// @Owner: 황준현 | 2026-10-28. 무기 담당자가 구현할 서버 장착 전 초기화 계약.
// 성공 시 GetWeaponData()가 NewData를 반환해야 한다. 탄약/외형 초기화와
// WeaponData 복제 및 클라이언트 갱신은 무기 구현이 담당한다.
class PROJECT_NF_API INF_BuildWeaponDataReceiver
{
	GENERATED_BODY()

public:
	virtual bool ApplyBuildWeaponData(UNF_WeaponDataAsset* NewData) = 0;
};

// 한 번의 조회에서만 사용하는 원본 데이터. 해석 실패 시 Data.Cost는 -1이다.
struct FNF_BuildCatalogItem
{
	FName ItemId;
	FNF_BuildItemData Data;
	UDataAsset* Source = nullptr;

	bool IsValidItem() const { return !ItemId.IsNone() && IsValid(Source); }
};

struct FNF_BuildPreviewItem : FNF_BuildCatalogItem
{
	FNF_BuildPreviewItem() = default;
	explicit FNF_BuildPreviewItem(const FNF_BuildCatalogItem& Item) : FNF_BuildCatalogItem(Item) {}

	int32 SlotIndex = INDEX_NONE;
	int32 CostAfterSelection = INDEX_NONE;
	int32 RequiredPlayerLevel = 1;
	bool bLevelLocked = false;
	// @Owner: 황준현 | 2026-11-16. 고르면 코스트 상한을 넘는 항목. 이미 Draft에 있는 항목은 빼는 동작이라 false.
	bool bExceedsCostLimit = false;
};

struct FNF_BuildShopPreview
{
	FNF_BuildValidation Validation;
	int32 DisplayCost = 0;
	TArray<FNF_BuildPreviewItem> Draft;
	TArray<FNF_BuildPreviewItem> Catalog;
};

/** @Owner: 황준현 | 2026-11-01. 장착 항목만 소유 클라이언트에 전달하는 확정 데이터. */
USTRUCT()
struct PROJECT_NF_API FNF_BuildEquippedItem
{
	GENERATED_BODY()

	UPROPERTY()
	FName ItemId;

	UPROPERTY()
	TObjectPtr<UDataAsset> Source;

	UPROPERTY()
	FNF_BuildItemData ItemData;
};

// 호출 중에만 사용하는 플레이어 상태 참조. 서브시스템에 저장하지 않는다.
struct FNF_BuildSkillSlotAccess
{
	bool bActiveC = false;
	bool bPassiveB = false;
	// 서버는 ASC의 실제 레벨을 전달한다. 기본값은 초기 레벨로 제한한다.
	int32 PlayerLevel = 1;

	bool Allows(ENF_ItemType Type, int32 Index) const
	{
		if (Type == ENF_ItemType::ActiveSkill && Index == 2) return bActiveC;
		if (Type == ENF_ItemType::PassiveSkill && Index == 1) return bPassiveB;
		return true;
	}
};

struct FNF_BuildQueryContext
{
	const UNF_BuildRulesDataAsset* Rules;
	int32 CostLimit;
	bool bInitialized;
	const TArray<FNF_BuildSelection>& CurrentBuild;
	const TArray<FNF_BuildSelection>& DraftBuild;
	const TSet<FName>& PickedItemIds;
	const TArray<FNF_BuildEquippedItem>& EquippedItems;
	FNF_BuildSkillSlotAccess SkillSlots{};
};

enum class ENF_BuildFallbackAction : uint8
{
	Reject,
	KeepCurrent,
	Apply
};

USTRUCT()
struct FNF_SavedPlayerBuild
{
	GENERATED_BODY()

	UPROPERTY()
	TObjectPtr<UNF_BuildRulesDataAsset> Rules;

	UPROPERTY()
	TArray<FNF_BuildSelection> Selections;
};
