#include "GamePlay/BuildSystem/Player/NF_BuildComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "GamePlay/BuildSystem/Core/NF_BuildSystemSubsystem.h"
#include "GamePlay/BuildSystem/Data/NF_BuildRulesDataAsset.h"
#include "GAS/Tags/NFTag_Build.h"
#include "GamePlay/BuildSystem/GamePlay/BuildShop/NF_BuildShopZone.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "Misc/ScopeExit.h"
#include "Player/Character/NF_Player.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/Character/NF_PlayerLevelAttribute.h"

UNF_BuildComponent::UNF_BuildComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickInterval = 0.2f;
	SetIsReplicatedByDefault(true);
}

void UNF_BuildComponent::BeginPlay()
{
	Super::BeginPlay();
	if (GetOwner()->HasAuthority())
	{
		InitializeDefaultBuildEntitlements();
	}
}

void UNF_BuildComponent::InitializeDefaultBuildEntitlements()
{
	if (IsValid(GetOwner()) && GetOwner()->IsA<ANF_Player>())
	{
		RefreshPlayerCost();
		return;
	}

	// 외부 시스템이 먼저 전달한 개인별 조건을 기본값으로 덮어쓰지 않는다.
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority() || bEntitlementsInitialized ||
	    (!IsValid(InitialSettings) && !bInitializeEntitlementsFromDefaults))
	{
		return;
	}

	const int32 StartingCostLimit = IsValid(InitialSettings) ? InitialSettings->InitialCostLimit : InitialCostLimit;
	if (!UpdateBuildCostLimit(StartingCostLimit))
	{
		UE_LOG(LogTemp, Warning, TEXT("빌드 초기 조건 적용 실패: %s. 초기 설정 DA의 코스트를 확인하세요."),
		       *GetNameSafe(GetOwner()));
	}
}

UAbilitySystemComponent* UNF_BuildComponent::ResolveAbilitySystem() const
{
	if (IsValid(AbilitySystem))
	{
		return AbilitySystem;
	}
	const IAbilitySystemInterface* Provider = Cast<IAbilitySystemInterface>(GetOwner());
	return Provider ? Provider->GetAbilitySystemComponent() : nullptr;
}

bool UNF_BuildComponent::BeginBuildSession(ANF_BuildShopZone* Shop)
{
	if (bApplyingBuild || !FNF_BuildShopSession::CanStart(GetOwner(), Shop) ||
	    !InitializeAbilitySystem(ResolveAbilitySystem()) ||
	    AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Locked))
	{
		return false;
	}
	if (CurrentShop == Shop && Session.MatchesController(GetOwner()))
		return true;

	Session.Begin(GetOwner(), AbilitySystem);
	CurrentShop = Shop;
	SetComponentTickEnabled(true);
	GetOwner()->ForceNetUpdate();
	OnRep_CurrentShop();
	return true;
}

void UNF_BuildComponent::CloseBuildSession()
{
	if (!GetOwner()->HasAuthority())
	{
		ServerCloseBuildSession();
		return;
	}
	if (!CurrentShop && !Session.IsActive())
	{
		RefreshBuildTick();
		return;
	}
	Session.End();
	CurrentShop = nullptr;
	RefreshBuildTick();
	GetOwner()->ForceNetUpdate();
	OnRep_CurrentShop();
}

void UNF_BuildComponent::ServerCloseBuildSession_Implementation()
{
	CloseBuildSession();
}

void UNF_BuildComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction)
{
	Super::TickComponent(DeltaTime, TickType, TickFunction);
	if (bApplyingBuild) return;
	if (GetOwner()->HasAuthority() && Grants.HasPendingRemovals())
	{
		// GE 제거 콜백에서 빌드를 재진입해 변경하지 못하도록 보호한다.
		TGuardValue<bool> ApplyGuard(bApplyingBuild, true);
		Grants.RetryPendingRemovals();
	}
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (IsValid(CurrentShop) && Pawn && Pawn->IsLocallyControlled())
	{
		const auto Access = GetSkillSlotAccess();
		if (Access.bActiveC != ObservedSlotAccess.bActiveC || Access.bPassiveB != ObservedSlotAccess.bPassiveB ||
		    Access.PlayerLevel != ObservedSlotAccess.PlayerLevel)
		{
			ObservedSlotAccess = Access;
			OnDraftChanged.Broadcast();
		}
	}
	if (GetOwner()->HasAuthority() && !Session.CanContinue(GetOwner(), CurrentShop, AbilitySystem))
	{
		CloseBuildSession();
	}
	RefreshBuildTick();
}

void UNF_BuildComponent::RefreshBuildTick()
{
	// @Owner: 황준현 | 2026-11-30. 상점을 닫아도 서버의 미회수 GE는 0.2초 간격으로 재시도한다.
	SetComponentTickEnabled(IsValid(CurrentShop) ||
		(GetOwner()->HasAuthority() && (Session.IsActive() || Grants.HasPendingRemovals())));
}

UNF_BuildSystemSubsystem* UNF_BuildComponent::GetBuildService() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UNF_BuildSystemSubsystem>() : nullptr;
}

FNF_BuildSkillSlotAccess UNF_BuildComponent::GetSkillSlotAccess() const
{
	const UAbilitySystemComponent* ASC = ResolveAbilitySystem();
	const auto* Level = ASC ? ASC->GetSet<UNF_PlayerLevelAttribute>() : nullptr;
	return {Level && Level->bIsActiveSkillC_UnLocked, Level && Level->bIsPassiveSkillB_UnLocked,
	        Level ? FMath::Max(1, FMath::FloorToInt(Level->GetCurrentLevel())) : 1};
}

FNF_BuildQueryContext UNF_BuildComponent::MakeQueryContext() const
{
	return {GetRules(),          CostLimit,    bEntitlementsInitialized, CurrentBuild, Draft.Selections,
	        Draft.PickedItemIds, EquippedItems, GetSkillSlotAccess()};
}

FText UNF_BuildComponent::GetItemDisplayName(FName ItemId) const
{
	return FNF_BuildItemInfo::GetDisplayName(GetItemSource(ItemId));
}

bool UNF_BuildComponent::ResolveItemData(FName ItemId, FNF_BuildItemData& OutData) const
{
	OutData = FNF_BuildItemData();
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	return Service && Service->ResolveItemData(MakeQueryContext(), ItemId, OutData);
}

TArray<UDataAsset*> UNF_BuildComponent::GetCatalogItems(ENF_ItemType ItemType, ENF_ArmorSlot ArmorPart) const
{
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	return Service ? Service->GetCatalogItems(MakeQueryContext(), ItemType, ArmorPart) : TArray<UDataAsset*>{};
}

UDataAsset* UNF_BuildComponent::GetSlotItem(ENF_ItemType ItemType, int32 SlotIndex, bool bUseDraft) const
{
	const TArray<FNF_BuildSelection>& Selections = bUseDraft ? Draft.Selections : CurrentBuild;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		UDataAsset* Source = GetItemSource(Selection.ItemId);
		FNF_BuildItemData Data;
		if (Source && ResolveItemData(Selection.ItemId, Data) && Data.ItemType == ItemType &&
		    Selection.SlotIndex == SlotIndex && FNF_BuildItemSlots::CanUseSlot(Data, SlotIndex))
		{
			return Source;
		}
	}
	return nullptr;
}

bool UNF_BuildComponent::CanEditDraft() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled() && IsValid(CurrentShop) && !bAwaitingBuildResult;
}

bool UNF_BuildComponent::RejectOverCostPlacement(FName ItemId, TConstArrayView<int32> CandidateSlots)
{
	// 상한이 아직 정해지지 않았으면 판단하지 않는다(검증 단계에서 InvalidRules로 막힌다).
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	if (!bEntitlementsInitialized || !Service || CandidateSlots.IsEmpty())
	{
		return false;
	}

	int32 CheapestCost = MAX_int32;
	for (const int32 SlotIndex : CandidateSlots)
	{
		const int32 SlotCost = Service->GetCostAfterPlacement(MakeQueryContext(), ItemId, SlotIndex);
		if (SlotCost >= 0) CheapestCost = FMath::Min(CheapestCost, SlotCost);
	}
	if (CheapestCost == MAX_int32 || CheapestCost <= CostLimit)
	{
		return false;
	}

	FNF_BuildValidation Reason;
	Reason.Result = ENF_BuildResult::CostLimitExceeded;
	Reason.TotalCost = CheapestCost;
	Reason.CostLimit = CostLimit;
	Reason.Message = FText::FromString(TEXT("코스트를 초과했습니다"));
	OnDraftSelectionRejected.Broadcast(Reason);
	return true;
}

bool UNF_BuildComponent::RejectFullPassiveSlots(FName ItemId)
{
	// @Owner: 황준현 | 2026-11-30. 열린 패시브 칸(해금 전 1칸, 해금 후 2칸)이 모두 차 있으면
	// 다른 패시브로 바꾸지 않고, 기존 패시브를 먼저 해제하도록 안내한다.
	// 이미 장착된 같은 패시브를 다시 고른 경우 그 칸은 빈 칸으로 본다.
	const UNF_BuildRulesDataAsset* Rules = GetRules();
	const int32 SlotCount = IsValid(Rules) ? Rules->GetSlotCount(ENF_ItemType::PassiveSkill) : 0;
	const int32 OpenSlots = GetSkillSlotAccess().bPassiveB ? SlotCount : FMath::Min(SlotCount, 1);
	if (OpenSlots < 1 ||
	    Draft.FindEmptySlot(ENF_ItemType::PassiveSkill, OpenSlots,
	                        [this](FName Id, FNF_BuildItemData& Out) { return ResolveItemData(Id, Out); }, ItemId) != INDEX_NONE)
	{
		return false;
	}

	FNF_BuildValidation Reason;
	Reason.Result = ENF_BuildResult::SlotFull;
	Reason.CostLimit = CostLimit;
	Reason.Message = FText::FromString(TEXT("패시브 슬롯이 가득 찼습니다"));
	OnDraftSelectionRejected.Broadcast(Reason);
	return true;
}

bool UNF_BuildComponent::SelectDraftItem(FName ItemId)
{
	if (!CanEditDraft())
		return false;

	// @Owner: 황준현 | 2026-11-16. 넣으면 코스트 상한을 넘는 항목은 Draft에 넣지 않는다.
	// 액티브 스킬은 칸을 아직 고르지 않았으므로, 어느 칸에 놓아도 넘을 때만 막는다.
	FNF_BuildItemData Data;
	const UNF_BuildRulesDataAsset* Rules = GetRules();
	if (IsValid(Rules) && ResolveItemData(ItemId, Data))
	{
		const int32 RequiredLevel = Data.ItemType == ENF_ItemType::Weapon
			? Rules->GetRequiredWeaponLevel(GetItemSource(ItemId)) : 1;
		if (GetSkillSlotAccess().PlayerLevel < RequiredLevel)
		{
			FNF_BuildValidation Reason;
			Reason.Result = ENF_BuildResult::ItemNotUnlocked;
			Reason.Message = FText::Format(FText::FromString(TEXT("플레이어 레벨 {0}에 해금됩니다.")),
				FText::AsNumber(RequiredLevel));
			OnDraftSelectionRejected.Broadcast(Reason);
			return false;
		}
		if (Data.ItemType == ENF_ItemType::PassiveSkill && RejectFullPassiveSlots(ItemId))
		{
			return false;
		}
		const auto Access = GetSkillSlotAccess();
		TArray<int32, TInlineAllocator<3>> CandidateSlots;
		const int32 EmptyPassiveSlot = Data.ItemType == ENF_ItemType::PassiveSkill && Access.bPassiveB
			? Draft.FindEmptySlot(ENF_ItemType::PassiveSkill, Rules->GetSlotCount(ENF_ItemType::PassiveSkill),
				[this](FName Id, FNF_BuildItemData& Out) { return ResolveItemData(Id, Out); }, ItemId)
			: INDEX_NONE;
		if (EmptyPassiveSlot != INDEX_NONE)
		{
			CandidateSlots.Add(EmptyPassiveSlot);
		}
		else if (Data.ItemType == ENF_ItemType::ActiveSkill || (Data.ItemType == ENF_ItemType::PassiveSkill && Access.bPassiveB))
		{
			for (int32 SlotIndex = 0; SlotIndex < Rules->GetSlotCount(Data.ItemType); ++SlotIndex)
			{
				if (Access.Allows(Data.ItemType, SlotIndex)) CandidateSlots.Add(SlotIndex);
			}
		}
		else
		{
			CandidateSlots.Add(FNF_BuildItemSlots::GetDefaultSlotIndex(Data));
		}
		if (RejectOverCostPlacement(ItemId, CandidateSlots))
		{
			return false;
		}
	}
	const bool bChanged = Draft.SelectItem(
	    ItemId, GetRules(), [this](FName Id, FNF_BuildItemData& Data) { return ResolveItemData(Id, Data); }, GetSkillSlotAccess().bPassiveB);
	if (bChanged)
		OnDraftChanged.Broadcast();
	return bChanged;
}

bool UNF_BuildComponent::AssignSelectedActiveSkill(int32 SlotIndex)
{
	return AssignSelectedSkill(ENF_ItemType::ActiveSkill, SlotIndex);
}

bool UNF_BuildComponent::AssignSelectedSkill(ENF_ItemType Type, int32 SlotIndex)
{
	if (!CanEditDraft() || Draft.PendingType != Type || !GetSkillSlotAccess().Allows(Type, SlotIndex))
		return false;
	// 고른 칸에 놓으면 코스트 상한을 넘는 경우 칸 선택 대기를 유지한 채 거절한다.
	const int32 TargetSlot[] = {SlotIndex};
	if (!Draft.PendingSkill.IsNone() && RejectOverCostPlacement(Draft.PendingSkill, TargetSlot))
		return false;
	const bool bChanged = Draft.AssignSkill(
	    SlotIndex, GetRules(), [this](FName Id, FNF_BuildItemData& Data) { return ResolveItemData(Id, Data); });
	if (bChanged)
		OnDraftChanged.Broadcast();
	return bChanged;
}

bool UNF_BuildComponent::RemoveDraftItem(FName ItemId)
{
	if (!CanEditDraft() || !Draft.Remove(ItemId))
	{
		return false;
	}
	OnDraftChanged.Broadcast();
	return true;
}

bool UNF_BuildComponent::RevertDraftItem(FName ItemId)
{
	if (!CanEditDraft() || !Draft.Revert(ItemId))
	{
		return false;
	}
	OnDraftChanged.Broadcast();
	return true;
}

bool UNF_BuildComponent::RevertDraftSlot(ENF_ItemType ItemType, int32 SlotIndex)
{
	if (!CanEditDraft())
		return false;
	const bool bChanged =
	    Draft.RevertSlot(ItemType, SlotIndex, CurrentBuild,
	                     [this](FName Id, FNF_BuildItemData& Data) { return ResolveItemData(Id, Data); });
	if (bChanged)
		OnDraftChanged.Broadcast();
	return bChanged;
}

void UNF_BuildComponent::ApplyDraftBuild()
{
	if (CanEditDraft() && Draft.PendingSkill.IsNone() &&
	    PreviewBuild(Draft.Selections).Result == ENF_BuildResult::Success)
	{
		bAwaitingBuildResult = true;
		OnDraftChanged.Broadcast();
		SendApplyBuild(Draft.Selections, CurrentShop, Draft.PickedItemIds.Array());
	}
}

void UNF_BuildComponent::OnRep_CurrentShop()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn && Pawn->IsLocallyControlled())
	{
		// @Owner: 황준현 | 2026-11-20. 상점을 열면 확정 빌드(CurrentBuild)가 선택된 상태로 시작한다.
		// 기존 장착 항목도 코스트에 포함된다. 적용하지 않고 닫으면 CurrentBuild는 그대로다.
		if (IsValid(CurrentShop))
		{
			ObservedSlotAccess = GetSkillSlotAccess();
			Draft.BeginFromBuild(CurrentBuild);
		}
		else
		{
			Draft.Reset();
		}

		RefreshBuildTick();
		OnDraftChanged.Broadcast();
	}

	const ENF_BuildShopUIState SessionState =
	    IsValid(CurrentShop) ? ENF_BuildShopUIState::BuildOpened : ENF_BuildShopUIState::BuildClosed;

	OnBuildShopStateChanged.Broadcast(SessionState);

	FNF_BuildShopSession::NotifyLocalState(GetOwner(), SessionState);
}

void UNF_BuildComponent::OnRep_BuildConfiguration()
{
	OnDraftChanged.Broadcast();
}

bool UNF_BuildComponent::InitializeAbilitySystem(UAbilitySystemComponent* InAbilitySystem)
{
	if (!GetOwner()->HasAuthority() || bApplyingBuild || !IsValid(InAbilitySystem) ||
	    InAbilitySystem->GetAvatarActor() != GetOwner() ||
	    (Grants.HasAppliedItems() && AbilitySystem != InAbilitySystem))
	{
		return false;
	}
	AbilitySystem = InAbilitySystem;
	RefreshPlayerCost();
	return true;
}

bool UNF_BuildComponent::SetPlayerLevel(int32 NewLevel)
{
	// @Owner: 황준현 | 2026-10-20. 진행 시스템의 레벨 결정을 빌드 유효성으로 거절하지 않는다.
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority() || bApplyingBuild || NewLevel < 1)
	{
		return false;
	}
	PlayerLevel = NewLevel;
	GetOwner()->ForceNetUpdate();
	OnDraftChanged.Broadcast();
	return true;
}

FNF_BuildValidation UNF_BuildComponent::PreviewBuild(const TArray<FNF_BuildSelection>& Selections) const
{
	if (const UNF_BuildSystemSubsystem* Service = GetBuildService())
	{
		return Service->PreviewBuild(MakeQueryContext(), Selections);
	}
	FNF_BuildValidation Result;
	Result.Result = ENF_BuildResult::InvalidRules;
	Result.Message = FText::FromString(TEXT("빌드 서브시스템이 준비되지 않았습니다."));
	return Result;
}

FNF_BuildShopPreview UNF_BuildComponent::GetShopPreview() const
{
	if (const UNF_BuildSystemSubsystem* Service = GetBuildService())
	{
		return Service->GetShopPreview(MakeQueryContext());
	}
	FNF_BuildShopPreview Preview;
	Preview.Validation = PreviewBuild(Draft.Selections);
	return Preview;
}

void UNF_BuildComponent::RequestApplyBuild(const TArray<FNF_BuildSelection>& Selections, ANF_BuildShopZone* ShopZone)
{
	SendApplyBuild(Selections, ShopZone, {});
}

void UNF_BuildComponent::SendApplyBuild(const TArray<FNF_BuildSelection>& Selections, ANF_BuildShopZone* ShopZone,
                                        const TArray<FName>& PaidItemIds)
{
	if (GetOwner()->HasAuthority())
	{
		CompleteLocalBuildRequest(ApplyBuildOnServer(Selections, ShopZone, PaidItemIds));
	}
	else
	{
		ServerApplyBuild(Selections, ShopZone, PaidItemIds);
	}
}

void UNF_BuildComponent::ServerApplyBuild_Implementation(const TArray<FNF_BuildSelection>& Selections,
                                                         ANF_BuildShopZone* ShopZone, const TArray<FName>& PaidItemIds)
{
	// PaidItemIds와 무관하게 서버가 기존 장착품을 포함한 전체 선택 비용을 검증한다.
	ClientBuildRequestCompleted(ApplyBuildOnServer(Selections, ShopZone, PaidItemIds));
}

void UNF_BuildComponent::ClientBuildRequestCompleted_Implementation(const FNF_BuildValidation& Validation)
{
	// The replicated CurrentBuild is the source of truth; RPC and property arrival order may differ.
	CompleteLocalBuildRequest(Validation);
}

void UNF_BuildComponent::CompleteLocalBuildRequest(const FNF_BuildValidation& Validation)
{
	bAwaitingBuildResult = false;
	OnDraftChanged.Broadcast();
	OnBuildRequestCompleted.Broadcast(Validation);
}

FNF_BuildValidation UNF_BuildComponent::ApplyBuildOnServer(const TArray<FNF_BuildSelection>& Selections,
                                                           ANF_BuildShopZone* ShopZone,
                                                           const TArray<FName>& PaidItemIds)
{
	FNF_BuildValidation Validation;

	auto Fail = [&Validation](ENF_BuildResult Result, const TCHAR* Message) {
		Validation.Result = Result;
		Validation.Message = FText::FromString(Message);
		return Validation;
	};

	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority())
	{
		return Fail(ENF_BuildResult::NotAuthority, TEXT("빌드 적용은 서버에서만 가능합니다."));
	}

	if (CurrentShop != ShopZone || !Session.CanApply(GetOwner(), ShopZone))
	{
		return Fail(ENF_BuildResult::NotInBuildZone, TEXT("상점과 먼저 상호작용하고 사용 조건을 만족해야 합니다."));
	}

	return CommitBuildOnServer(Selections, ShopZone->GetRules(), PaidItemIds);
}

bool UNF_BuildComponent::ApplyFallbackBuildForMatchStart(ANF_BuildShopZone* Shop)
{
	UNF_BuildSystemSubsystem* Service = GetBuildService();
	if (!Service || !IsValid(GetOwner()) || !GetOwner()->HasAuthority() || bApplyingBuild ||
	    !Service->CanApplyFallbackBuild(Shop, GetOwner()))
	{
		return false;
	}
	const UNF_BuildRulesDataAsset* Rules = Shop->GetRules();
	if (!InitializeAbilitySystem(ResolveAbilitySystem()))
	{
		return false;
	}
	// 플레이어는 AttributeSet에서 코스트를 읽고, 일반 액터는 기존 초기 설정을 사용한다.
	// 그래도 준비되지 않으면 무기 없이 출격하지 않도록 원인을 남긴다.
	if (!bEntitlementsInitialized)
	{
		InitializeDefaultBuildEntitlements();
	}
	if (!bEntitlementsInitialized)
	{
		UE_LOG(LogTemp, Error,
		       TEXT("기본 빌드 적용 실패: %s의 코스트 상한이 초기화되지 않았습니다. 플레이어 AttributeSet과 초기 코스트 설정을 확인하세요."),
		       *GetNameSafe(GetOwner()));
		return false;
	}
	TArray<FNF_BuildSelection> Selections;
	const ENF_BuildFallbackAction Action = Service->PrepareFallbackBuild(
	    Shop, GetOwner(), CostLimit, CurrentBuild,
	    AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Ready), Selections, GetSkillSlotAccess());
	if (Action == ENF_BuildFallbackAction::Reject)
		return false;
	if (Action == ENF_BuildFallbackAction::KeepCurrent)
		return true;
	// 기본 빌드는 모든 항목을 유료로 계산한다. 기존 장착 항목이 겹쳐도 상한 검사를 건너뛰지 않는다.
	TArray<FName> PaidItemIds;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		PaidItemIds.Add(Selection.ItemId);
	}
	const FNF_BuildValidation Validation = CommitBuildOnServer(Selections, Rules, PaidItemIds);
	const bool bSucceeded = Validation.Result == ENF_BuildResult::Success && IsValid(AbilitySystem) &&
	                        AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Ready);
	// 페이즈 만료는 기본 장착만 확정한다. 열려 있는 상점에서는 편집을 이어간다.
	if (!bSucceeded)
	{
		// 잠금 상태 등 정상적인 거절도 이 경로를 지나므로 경고로 남긴다.
		UE_LOG(LogTemp, Warning, TEXT("기본 빌드 적용 실패: %s, Rules=%s, 결과=%d, 코스트 %d / %d, 사유: %s"),
		       *GetNameSafe(GetOwner()), *GetNameSafe(Rules), static_cast<int32>(Validation.Result),
		       Validation.TotalCost, CostLimit, *Validation.Message.ToString());
	}
	return bSucceeded;
}

void UNF_BuildComponent::MarkBuildReady()
{
	if (!AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Ready))
	{
		// UE 5.7 API로 서버 태그와 소유 클라이언트의 카운트를 함께 갱신한다.
		ReadyAbilitySystem = AbilitySystem;
		bOwnsReadyTag = true;
		AbilitySystem->AddLooseGameplayTag(NFTag_Build::State_Build_Ready, 1,
		                                   EGameplayTagReplicationState::CountToOwner);
	}
}

bool UNF_BuildComponent::RestoreSavedBuild()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!IsValid(Pawn) || !Pawn->HasAuthority()) return false;
	const ANF_PlayerState* PlayerState = Pawn->GetPlayerState<ANF_PlayerState>();
	if (!IsValid(PlayerState)) return false;
	// 새 Pawn마다 한 번 적용한다. 이미 확정된 빌드가 있으면 재빙의해도 다시 부여하지 않는다.
	if (!CurrentBuild.IsEmpty()) return true;
	const FNF_SavedPlayerBuild Snapshot = PlayerState->GetSavedBuild();
	if (!IsValid(Snapshot.Rules)) return true; // 최초 스폰은 기존 기본 빌드 경로에서 처리한다.
	return RestoreConfirmedBuild(Snapshot.Rules, Snapshot.Selections);
}

bool UNF_BuildComponent::RestoreConfirmedBuild(const UNF_BuildRulesDataAsset* Rules,
	const TArray<FNF_BuildSelection>& Selections)
{
	if (!GetOwner()->HasAuthority() || !InitializeAbilitySystem(ResolveAbilitySystem())) return false;
	const FNF_BuildValidation Result = CommitBuildOnServer(Selections, Rules, {}, true);
	if (Result.Result != ENF_BuildResult::Success)
	{
		UE_LOG(LogTemp, Error, TEXT("Build restore failed: %s"), *Result.Message.ToString());
		return false;
	}
	Draft.Reset();
	Draft.Selections = CurrentBuild;
	OnDraftChanged.Broadcast();
	return true;
}

FNF_BuildValidation UNF_BuildComponent::CommitBuildOnServer(const TArray<FNF_BuildSelection>& Selections,
                                                            const UNF_BuildRulesDataAsset* Rules,
                                                            const TArray<FName>& PaidItemIds, bool bRestoring)
{
	FNF_BuildValidation Validation;
	auto Fail = [&Validation](ENF_BuildResult Result, const TCHAR* Message) {
		Validation.Result = Result;
		Validation.Message = FText::FromString(Message);
		return Validation;
	};

	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority())
	{
		return Fail(ENF_BuildResult::NotAuthority, TEXT("빌드 적용은 서버에서만 가능합니다."));
	}

	if (bApplyingBuild)
	{
		return Fail(ENF_BuildResult::BuildBlocked, TEXT("빌드 적용이 진행 중입니다."));
	}
	TGuardValue<bool> ApplyGuard(bApplyingBuild, true);
	ON_SCOPE_EXIT { RefreshBuildTick(); };

	if (!Grants.RetryPendingRemovals())
	{
		return Fail(ENF_BuildResult::BuildBlocked, TEXT("이전 장착 효과를 정리 중입니다. 정리가 완료된 후 다시 적용하세요."));
	}

	if (!IsValid(AbilitySystem) || AbilitySystem->GetAvatarActor() != GetOwner())
	{
		return Fail(ENF_BuildResult::MissingAbilitySystem,
		            TEXT("플레이어 ASC의 ActorInfo와 빌드 컴포넌트를 연결해야 합니다."));
	}

	if (AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Locked))
	{
		return Fail(ENF_BuildResult::BuildBlocked, TEXT("현재 상태에서는 빌드를 교체할 수 없습니다."));
	}

	// 상점 검사는 이 함수에 넣지 않는다.
	TMap<FName, FNF_BuildItemData> SelectedData;
	RefreshPlayerCost();
	if (!bEntitlementsInitialized)
	{
		return PreviewBuild(Selections);
	}
	UNF_BuildSystemSubsystem* Service = GetBuildService();
	if (!Service)
		return Fail(ENF_BuildResult::InvalidRules, TEXT("빌드 서브시스템이 준비되지 않았습니다."));
	// 확정 장비 복원은 재구매 비용을 부과하지 않고 슬롯과 원본의 유효성을 검사한다.
	Validation = bRestoring
		? Service->ValidateSelections(Rules, CostLimit, Selections, &SelectedData, &Selections, GetSkillSlotAccess())
		: Service->ValidateBuild(Rules, CostLimit, Selections, CurrentBuild, PaidItemIds, &SelectedData, GetSkillSlotAccess());
	if (Validation.Result != ENF_BuildResult::Success)
	{
		return Validation;
	}

	// ItemId는 상점 간에도 같은 항목을 뜻해야 한다. 서로 다른 원본에 기존 GAS 핸들을 재사용하지 않는다.
	for (const FNF_BuildSelection& Selection : Selections)
	{
		for (const FNF_BuildEquippedItem& Equipped : EquippedItems)
		{
			if (!Equipped.ItemId.IsNone() && Equipped.ItemId == Selection.ItemId &&
			    Equipped.Source != Rules->FindItemSource(Selection.ItemId))
			{
				return Fail(ENF_BuildResult::InvalidRules,
				            TEXT("상점 간 동일 ItemId의 원본이 일치해야 합니다."));
			}
		}
	}

	if (!Grants.Stage(GetOwner(), AbilitySystem, Rules, Selections, SelectedData))
	{
		return Fail(ENF_BuildResult::GrantFailed, TEXT("GAS 부여에 실패했습니다. 기존 빌드를 유지합니다."));
	}

	// 장비 교체가 성공하기 전까지 기존 GAS를 보존한다.
	if (!Equipment.ApplyEquipmentSelection(GetOwner(), Selections, SelectedData))
	{
		Grants.Rollback(AbilitySystem);
		return Fail(ENF_BuildResult::GrantFailed,
		            TEXT("장비 적용 실패: 원본 DA·장비 컴포넌트·무기 DA 수신 구현을 확인하세요."));
	}
	Grants.Commit(AbilitySystem, Selections);

	EquippedItems.Reset();
	for (const FNF_BuildSelection& Selection : Selections)
	{
		FNF_BuildEquippedItem& Item = EquippedItems.AddDefaulted_GetRef();
		Item.ItemId = Selection.ItemId;
		Item.Source = Rules->FindItemSource(Selection.ItemId);
		Item.ItemData = Grants.GetItemDataChecked(Selection.ItemId);
	}
	CurrentBuild = Selections;
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (ANF_PlayerState* PlayerState = Pawn->GetPlayerState<ANF_PlayerState>())
		{
			PlayerState->SaveConfirmedBuild(Rules, CurrentBuild);
		}
	}
	GetOwner()->ForceNetUpdate();
	MarkBuildReady();
	OnRep_CurrentBuild();
	Validation.Message = FText::FromString(Grants.HasPendingRemovals()
		? TEXT("빌드는 적용했지만 이전 장착 효과 정리가 지연되고 있습니다. 정리 완료 전에는 다시 적용할 수 없습니다.")
		: TEXT("빌드를 적용했습니다."));
	return Validation;
}

void UNF_BuildComponent::OnRep_CurrentBuild()
{
	// 적용 결과를 기다릴 때만 확정된 빌드로 맞춘다. 상점을 연 동안 이전 빌드가 다시 채워지면 안 된다.
	if (CurrentShop && bAwaitingBuildResult)
	{
		Draft.Selections = CurrentBuild;
		OnDraftChanged.Broadcast();
	}
	OnBuildChanged.Broadcast();
}

void UNF_BuildComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UAbilitySystemComponent* CostASC = ObservedCostASC.Get())
	{
		CostASC->GetGameplayAttributeValueChangeDelegate(
			UNF_PlayerLevelAttribute::GetCurrentCostAttribute()).Remove(CostChangedHandle);
	}
	ObservedCostASC.Reset();
	CostChangedHandle.Reset();
	CurrentShop = nullptr;
	if (GetOwner()->HasAuthority())
	{
		Session.End();
		if (bOwnsReadyTag && ReadyAbilitySystem.IsValid())
		{
			ReadyAbilitySystem->RemoveLooseGameplayTag(NFTag_Build::State_Build_Ready, 1,
			                                           EGameplayTagReplicationState::CountToOwner);
			bOwnsReadyTag = false;
			ReadyAbilitySystem.Reset();
		}
		Equipment.Release(GetOwner());
		Grants.Release(AbilitySystem);
	}
	Super::EndPlay(EndPlayReason);
}

void UNF_BuildComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(UNF_BuildComponent, CurrentBuild, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UNF_BuildComponent, PlayerLevel, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UNF_BuildComponent, EquippedItems, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UNF_BuildComponent, CurrentShop, COND_OwnerOnly);

	DOREPLIFETIME_CONDITION(UNF_BuildComponent, CostLimit, COND_OwnerOnly);
	DOREPLIFETIME_CONDITION(UNF_BuildComponent, bEntitlementsInitialized, COND_OwnerOnly);
}

bool UNF_BuildComponent::UpdateBuildCostLimit(int32 NewCostLimit)
{
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority() || bApplyingBuild || NewCostLimit < 0)
	{
		return false;
	}

	// 플레이어 한도는 AttributeSet을 원본으로 사용한다. 일반 액터의 기존 호출은 지원한다.
	if (GetOwner()->IsA<ANF_Player>())
	{
		RefreshPlayerCost();
		return bEntitlementsInitialized && CostLimit == NewCostLimit;
	}

	CostLimit = NewCostLimit;
	bEntitlementsInitialized = true;

	GetOwner()->ForceNetUpdate();
	OnRep_BuildEntitlements();
	return true;
}

void UNF_BuildComponent::OnRep_BuildEntitlements()
{
	OnBuildEntitlementsChanged.Broadcast();
	OnDraftChanged.Broadcast();
}

UNF_BuildRulesDataAsset* UNF_BuildComponent::GetRules() const
{
	return IsValid(CurrentShop) ? CurrentShop->GetRules() : nullptr;
}

UDataAsset* UNF_BuildComponent::GetItemSource(FName ItemId) const
{
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	return Service ? Service->GetItemSource(MakeQueryContext(), ItemId) : nullptr;
}

void UNF_BuildComponent::RefreshPlayerCost()
{
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority()) return;
	const ANF_Player* Player = Cast<ANF_Player>(GetOwner());
	if (!Player) return;
	UAbilitySystemComponent* CostASC = Player->GetAbilitySystemComponent();
	if (ObservedCostASC.Get() != CostASC)
	{
		if (UAbilitySystemComponent* Previous = ObservedCostASC.Get())
		{
			Previous->GetGameplayAttributeValueChangeDelegate(
				UNF_PlayerLevelAttribute::GetCurrentCostAttribute()).Remove(CostChangedHandle);
		}
		ObservedCostASC = CostASC;
		CostChangedHandle.Reset();
		if (IsValid(CostASC))
		{
			CostChangedHandle = CostASC->GetGameplayAttributeValueChangeDelegate(
				UNF_PlayerLevelAttribute::GetCurrentCostAttribute()).AddWeakLambda(this,
				[this](const FOnAttributeChangeData&) { RefreshPlayerCost(); });
		}
	}

	const bool bReady = IsValid(CostASC) && CostASC->GetSet<UNF_PlayerLevelAttribute>() != nullptr;
	const int32 NewLimit = bReady ? GetCurrentCostToInteractedPlayer() : 0;
	if (CostLimit == NewLimit && bEntitlementsInitialized == bReady) return;
	CostLimit = NewLimit;
	bEntitlementsInitialized = bReady;
	GetOwner()->ForceNetUpdate();
	OnRep_BuildEntitlements();
}

int32 UNF_BuildComponent::GetCurrentCostToInteractedPlayer() const
{
	auto* NF_Player = Cast<ANF_Player>(GetOwner());
	if (IsValid(NF_Player) == false)
		return 0;

	UAbilitySystemComponent* ASC = NF_Player->GetAbilitySystemComponent();
	if (IsValid(ASC) == false)
		return 0;

	auto* NF_PlayerLevelAttribute = ASC->GetSet<UNF_PlayerLevelAttribute>();
	if (IsValid(NF_PlayerLevelAttribute) == false)
		return 0;

	int32 CurrentCost = NF_PlayerLevelAttribute->GetCurrentCost();

	return CurrentCost;
}
