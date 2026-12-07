#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "GamePlay/BuildSystem/Data/DataAsset/NF_BuildRulesDataAsset.h"
#include "GamePlay/BuildSystem/System/NF_BuildAbilityGrantManager.h"
#include "GamePlay/BuildSystem/Data/Struct/NF_BuildDraft.h"
#include "GamePlay/BuildSystem/Data/Struct/NF_BuildShopSession.h"
#include "GamePlay/BuildSystem/Data/Struct/NF_BuildEquipmentApplier.h"
#include "NF_BuildComponent.generated.h"

class ANF_BuildShopZone;
class UAbilitySystemComponent;
class UDataAsset;
class UNF_BuildInitialSettings;
class UNF_BuildSystemSubsystem;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNF_OnBuildChanged);

// @Owner: 황준현 | 2026-10-20. 코스트 상한 초기화·변경 알림. 기존 UI 바인딩 이름을 유지한다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNF_OnBuildEntitlementsChanged);

// @Owner: 황준현 | 2026-10-20
// 해당 BuildComponent 소유 플레이어의 상점 사용 상태를 전달한다.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNF_OnBuildShopStateChanged, ENF_BuildShopUIState, SessionState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNF_OnBuildRequestCompleted, const FNF_BuildValidation&, Validation);

// @Owner: 황준현 | 2026-11-16. 코스트 상한을 넘어 Draft에 넣지 않은 선택. Reason.TotalCost는 넣었을 때의 코스트.
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FNF_OnDraftSelectionRejected, const FNF_BuildValidation&, Reason);

/**
 * 플레이어 확정 빌드, 서버 승인/적용 순서, RPC/복제를 소유한다.
 * 편집·세션·장비·GAS 상태는 아래 전용 객체에 위임한다.
 * Attach to an owned replicated Pawn. The shop is never the client RPC owner.
 */
UCLASS(ClassGroup = (NF), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_BuildComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_BuildComponent();

	// @Owner: 황준현 | 2026-10-20. 권한 있는 진행·획득 시스템에서 호출한다.
	// 클라이언트 RPC로 제공하지 않는다.
	/** 서버 전용 코스트 갱신. 아이템 목록은 현재 상점 Catalog를 사용한다. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Build")
	bool UpdateBuildCostLimit(int32 NewCostLimit);

	UPROPERTY(BlueprintAssignable, Category = "NF|Build|Shop")
	FNF_OnBuildShopStateChanged OnBuildShopStateChanged;

	/** @Owner: 황준현 | 2026-10-19. Core 연동 객체에서만 호출하는 서버 기본 적용 경로. RPC가 아니다. */
	bool ApplyFallbackBuildForMatchStart(ANF_BuildShopZone* Shop);
	bool RestoreSavedBuild();
	bool RestoreConfirmedBuild(const UNF_BuildRulesDataAsset* Rules, const TArray<FNF_BuildSelection>& Selections);

	/** Called only from an authorized server interaction. */
	bool BeginBuildSession(ANF_BuildShopZone* Shop);

	UFUNCTION(BlueprintCallable, Category = "NF|Build")
	void CloseBuildSession();

	UFUNCTION(BlueprintPure, Category = "NF|Build")
	ANF_BuildShopZone* GetCurrentShop() const { return CurrentShop; }

	/** Active skills wait for a slot choice; other categories fill their first slot. */
	UFUNCTION(BlueprintCallable, Category = "NF|Build|Draft")
	bool SelectDraftItem(FName ItemId);

	UFUNCTION(BlueprintCallable, Category = "NF|Build|Draft")
	bool AssignSelectedActiveSkill(int32 SlotIndex);

	bool AssignSelectedSkill(ENF_ItemType Type, int32 SlotIndex);
	FNF_BuildSkillSlotAccess GetSkillSlotAccess() const;
	FName GetPendingSkill() const { return Draft.PendingSkill; }

	UFUNCTION(BlueprintCallable, Category = "NF|Build|Draft")
	bool RemoveDraftItem(FName ItemId);

	/** 이번 방문에서 고른 항목을 취소한다. 칸 선택을 기다리는 액티브 스킬이면 대기만 취소한다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Build|Draft")
	bool RevertDraftItem(FName ItemId);

	/** @Owner: 황준현 | 2026-11-12. 한 칸을 확정 빌드(CurrentBuild) 상태로 되돌린다.
	 * 확정 빌드에 있던 아이템은 다시 산 것으로 치지 않으므로 코스트가 추가되지 않는다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Build|Draft")
	bool RevertDraftSlot(ENF_ItemType ItemType, int32 SlotIndex);

	UFUNCTION(BlueprintCallable, Category = "NF|Build|Draft")
	void ApplyDraftBuild();

	UFUNCTION(BlueprintPure, Category = "NF|Build|Draft")
	TArray<FNF_BuildSelection> GetDraftBuild() const { return Draft.Selections; }

	UFUNCTION(BlueprintPure, Category = "NF|Build|Draft")
	FName GetPendingActiveSkill() const { return Draft.PendingType == ENF_ItemType::ActiveSkill ? GetPendingSkill() : NAME_None; }

	/** 이번 상점 방문에서 고른 항목. 장착 중인 항목도 다시 고르면 코스트를 낸다. */
	UFUNCTION(BlueprintPure, Category = "NF|Build|Draft")
	TArray<FName> GetPickedItemIds() const { return Draft.PickedItemIds.Array(); }

	UFUNCTION(BlueprintPure, Category = "NF|Build|Draft")
	bool IsAwaitingBuildResult() const { return bAwaitingBuildResult; }

	FNF_BuildShopPreview GetShopPreview() const;

	/** @Owner: 황준현 | 2026-11-25. 원본 DA의 BuildIdentity 표시 이름. 비어 있으면 ItemId. */
	UFUNCTION(BlueprintPure, Category = "NF|Build")
	FText GetItemDisplayName(FName ItemId) const;

	/** 각 파트의 원본을 조회한다. 미연결 상태를 무료 항목으로 처리하지 않는다. */
	UFUNCTION(BlueprintPure, Category = "NF|Build")
	bool ResolveItemData(FName ItemId, FNF_BuildItemData& OutData) const;

	/** @Owner: 황준현 | 2026-10-15. UI 분류 목록. 방어구의 None은 모든 부위를 조회한다. */
	UFUNCTION(BlueprintPure, Category = "NF|Build|Slots")
	TArray<UDataAsset*> GetCatalogItems(ENF_ItemType ItemType, ENF_ArmorSlot ArmorPart) const;

	/** 빈 슬롯이면 nullptr. bUseDraft가 false이면 서버에서 확정된 빌드를 조회한다. */
	UFUNCTION(BlueprintPure, Category = "NF|Build|Slots")
	UDataAsset* GetSlotItem(ENF_ItemType ItemType, int32 SlotIndex, bool bUseDraft) const;

	UPROPERTY(BlueprintAssignable, Category = "NF|Build|Draft")
	FNF_OnBuildChanged OnDraftChanged;

	/** 코스트 상한 때문에 선택·칸 배치를 거절했을 때. UI는 경고를 띄운다. */
	UPROPERTY(BlueprintAssignable, Category = "NF|Build|Draft")
	FNF_OnDraftSelectionRejected OnDraftSelectionRejected;

	UPROPERTY(BlueprintAssignable, Category = "NF|Build")
	FNF_OnBuildEntitlementsChanged OnBuildEntitlementsChanged;

	/** Wire an already initialized ASC. Reject replacing it while a build is equipped. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Build")
	bool InitializeAbilitySystem(UAbilitySystemComponent* InAbilitySystem);

	/** 기존 호출 호환용 레벨 기록. 상한은 UpdateBuildCostLimit로 갱신한다. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Build",
	          meta = (DeprecatedFunction, DeprecationMessage = "Use UpdateBuildCostLimit for cost changes."))
	bool SetPlayerLevel(int32 NewLevel);

	UFUNCTION(BlueprintPure, Category = "NF|Build")
	FNF_BuildValidation PreviewBuild(const TArray<FNF_BuildSelection>& Selections) const;

	UFUNCTION(BlueprintCallable, Category = "NF|Build")
	void RequestApplyBuild(const TArray<FNF_BuildSelection>& Selections, ANF_BuildShopZone* ShopZone);

	UFUNCTION(BlueprintPure, Category = "NF|Build")
	TArray<FNF_BuildSelection> GetCurrentBuild() const { return CurrentBuild; }

	UFUNCTION(BlueprintPure, Category = "NF|Build")
	int32 GetPlayerLevel() const { return PlayerLevel; }

	UFUNCTION(BlueprintPure, Category = "NF|Build")
	UNF_BuildRulesDataAsset* GetRules() const;

	/** 현재 상점 또는 확정된 장착 항목의 원본. 전체 규칙 DA를 플레이어에 저장하지 않는다. */
	UFUNCTION(BlueprintPure, Category = "NF|Build")
	UDataAsset* GetItemSource(FName ItemId) const;

	UPROPERTY(BlueprintAssignable, Category = "NF|Build")
	FNF_OnBuildChanged OnBuildChanged;

	UPROPERTY(BlueprintAssignable, Category = "NF|Build")
	FNF_OnBuildRequestCompleted OnBuildRequestCompleted;

protected:
	// @Owner: 황준현 | 2026-10-22. 외부 진행 시스템 연결 전 명시적으로 설정한 초기 조건을 사용한다.
	/** 지정하면 서버 BeginPlay에서 초기 코스트를 읽는다. 외부에서 먼저 초기화한 값은 유지한다. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Build|Initial Settings")
	TObjectPtr<UNF_BuildInitialSettings> InitialSettings;

	// 기존 BP 저장값을 읽기 위한 이행용 필드. DA 지정 시 사용하지 않는다.
	UPROPERTY()
	bool bInitializeEntitlementsFromDefaults = false;

	UPROPERTY()
	int32 InitialCostLimit = 0;

	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,
	                           FActorComponentTickFunction* TickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

private:
	UNF_BuildSystemSubsystem* GetBuildService() const;
	FNF_BuildSkillSlotAccess ObservedSlotAccess;
	FNF_BuildQueryContext MakeQueryContext() const;
	void InitializeDefaultBuildEntitlements();
	void RefreshBuildTick();

	UFUNCTION(Server, Reliable)
	void ServerCloseBuildSession();

	UFUNCTION()
	void OnRep_CurrentShop();

	UFUNCTION()
	void OnRep_BuildConfiguration();

	void RefreshPlayerCost();
	TWeakObjectPtr<UAbilitySystemComponent> ObservedCostASC;
	FDelegateHandle CostChangedHandle;

	UAbilitySystemComponent* ResolveAbilitySystem() const;
	bool CanEditDraft() const;
	// CandidateSlots 중 가장 싼 칸에 놓아도 코스트 상한을 넘으면 거절 알림을 보내고 true.
	bool RejectOverCostPlacement(FName ItemId, TConstArrayView<int32> CandidateSlots);
	// 열린 패시브 칸이 모두 차 있으면 거절 알림(SlotFull)을 보내고 true.
	bool RejectFullPassiveSlots(FName ItemId);
	void CompleteLocalBuildRequest(const FNF_BuildValidation& Validation);

	UPROPERTY(ReplicatedUsing = OnRep_CurrentShop)
	TObjectPtr<ANF_BuildShopZone> CurrentShop;

	UPROPERTY(Transient)
	FNF_BuildDraft Draft;

	bool bAwaitingBuildResult = false;
	FNF_BuildShopSession Session;
	UFUNCTION(Server, Reliable)
	void ServerApplyBuild(const TArray<FNF_BuildSelection>& Selections, ANF_BuildShopZone* ShopZone,
	                      const TArray<FName>& PaidItemIds);

	void SendApplyBuild(const TArray<FNF_BuildSelection>& Selections, ANF_BuildShopZone* ShopZone,
	                    const TArray<FName>& PaidItemIds);

	UFUNCTION(Client, Reliable)
	void ClientBuildRequestCompleted(const FNF_BuildValidation& Validation);

	UFUNCTION()
	void OnRep_CurrentBuild();

	// 일반 상점 요청의 접근 조건을 검사한다.
	FNF_BuildValidation ApplyBuildOnServer(const TArray<FNF_BuildSelection>& Selections, ANF_BuildShopZone* ShopZone,
	                                       const TArray<FName>& PaidItemIds);

	// @Owner: 황준현 | 2026-10-19
	// 접근 승인을 마친 요청의 코스트·슬롯 검증과 실제 적용을 담당한다.
	FNF_BuildValidation CommitBuildOnServer(const TArray<FNF_BuildSelection>& Selections,
	                                        const UNF_BuildRulesDataAsset* Rules, const TArray<FName>& PaidItemIds, bool bRestoring = false);

	FNF_BuildEquipmentApplier Equipment;

	UPROPERTY(Transient)
	FNF_BuildAbilityGrantManager Grants;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentBuild)
	TArray<FNF_BuildSelection> CurrentBuild;

	UPROPERTY(ReplicatedUsing = OnRep_CurrentBuild)
	TArray<FNF_BuildEquippedItem> EquippedItems;

	UPROPERTY(ReplicatedUsing = OnRep_BuildConfiguration)
	int32 PlayerLevel = 1;

	UPROPERTY(Transient)
	TObjectPtr<UAbilitySystemComponent> AbilitySystem;

	/** GAS callbacks must not recursively change a build mid-transaction. */
	bool bApplyingBuild = false;

	void MarkBuildReady();
	// 이 컴포넌트가 추가한 태그 기여분만 종료 시 회수한다.
	TWeakObjectPtr<UAbilitySystemComponent> ReadyAbilitySystem;
	bool bOwnsReadyTag = false;

	UFUNCTION()
	void OnRep_BuildEntitlements();

	UPROPERTY(ReplicatedUsing = OnRep_BuildEntitlements)
	int32 CostLimit = 0; // 플레이어 Attribute 코스트의 소유 클라이언트용 복제 값

	UPROPERTY(ReplicatedUsing = OnRep_BuildEntitlements)
	bool bEntitlementsInitialized = false;

public:
	int32 GetCurrentCostToInteractedPlayer() const;
};
