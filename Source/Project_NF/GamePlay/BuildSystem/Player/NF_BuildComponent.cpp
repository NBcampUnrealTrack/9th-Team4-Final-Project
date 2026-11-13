#include "GAS/Tags/NFTag_Player.h"
#include "GamePlay/BuildSystem/Player/NF_BuildComponent.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "GamePlay/BuildSystem/Core/NF_BuildSystemSubsystem.h"
#include "GamePlay/BuildSystem/Data/NF_BuildRulesDataAsset.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h"
#include "GAS/Tags/NFTag_Build.h"
#include "GamePlay/BuildSystem/GamePlay/BuildShop/NF_BuildShopZone.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GAS/Manager/NF_BuildGEComponent.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "Net/UnrealNetwork.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"
#include "GamePlay/Combat/Armor/NF_ArmorBase.h"
#include "GamePlay/Combat/Armor/NF_ArmorComponent.h"
#include "GamePlay/Combat/Armor/NF_ArmorDataAsset.h"
#include "Player/Character/NF_Player.h"
#include "Player/Character/NF_PlayerLevelAttribute.h"

void FNF_BuildDraft::Reset()
{
	Selections.Reset();
	PickedItemIds.Reset();
	PendingActiveSkill = NAME_None;
}

void FNF_BuildDraft::Place(FName ItemId, int32 SlotIndex, TFunctionRef<bool(const FNF_BuildSelection&)> ShouldReplace)
{
	Selections.RemoveAll(ShouldReplace);
	FNF_BuildSelection& Selection = Selections.AddDefaulted_GetRef();
	Selection.ItemId = ItemId;
	Selection.SlotIndex = SlotIndex;
	PickedItemIds.Add(ItemId);
}

bool FNF_BuildDraft::Remove(FName ItemId)
{
	if (Selections.RemoveAll([ItemId](const FNF_BuildSelection& Item) { return Item.ItemId == ItemId; }) == 0)
	{
		return false;
	}
	PickedItemIds.Remove(ItemId);
	return true;
}

bool FNF_BuildDraft::Revert(FName ItemId)
{
	if (PendingActiveSkill == ItemId)
	{
		PendingActiveSkill = NAME_None;
		return true;
	}
	return Remove(ItemId);
}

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
	// 외부 시스템이 먼저 전달한 개인별 조건을 기본값으로 덮어쓰지 않는다.
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority() ||
		bEntitlementsInitialized || (!IsValid(InitialSettings) && !bInitializeEntitlementsFromDefaults))
	{
		return;
	}

	const int32 StartingCostLimit = IsValid(InitialSettings) ? InitialSettings->InitialCostLimit : InitialCostLimit;
	if (!UpdateBuildCostLimit(StartingCostLimit))
	{
		UE_LOG(LogTemp, Warning,
		       TEXT("빌드 초기 조건 적용 실패: %s. 초기 설정 DA의 코스트를 확인하세요."),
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
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!GetOwner()->HasAuthority() || bApplyingBuild || !Pawn || !Cast<APlayerController>(Pawn->GetController()) ||
		!IsValid(Shop) || Shop->GetWorld() != GetWorld() || !Shop->CanBuild(Pawn) ||
		!InitializeAbilitySystem(ResolveAbilitySystem()) ||
		AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Locked))
	{
		return false;
	}
	if (CurrentShop == Shop && SessionController.Get() == Pawn->GetController())
	{
		return true;
	}
	CurrentShop = Shop;
	SessionController = Cast<APlayerController>(Pawn->GetController());
	if (IsValid(AbilitySystem) == true)
	{
		AbilitySystem->AddLooseGameplayTag(NFTag_Player::State_Interaction_Active, 1, EGameplayTagReplicationState::CountToOwner);
	}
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
	SetComponentTickEnabled(false);
	if (!CurrentShop && !SessionController.IsValid())
	{
		return;
	}
	CurrentShop = nullptr;
	SessionController.Reset();
	if (IsValid(AbilitySystem) == true)
	{
		AbilitySystem->RemoveLooseGameplayTag(NFTag_Player::State_Interaction_Active, 1, EGameplayTagReplicationState::CountToOwner);
	}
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
	if (!GetOwner()->HasAuthority())
	{
		return;
	}
	APawn* Pawn = Cast<APawn>(GetOwner());
	if (!IsValid(CurrentShop) || !CurrentShop->CanBuild(GetOwner()) ||
		!Pawn || !SessionController.IsValid() || Pawn->GetController() != SessionController.Get() || !IsValid(
			AbilitySystem) ||
		AbilitySystem->GetAvatarActor() != GetOwner() ||
		AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Locked))
	{
		CloseBuildSession();
	}
}

UNF_BuildSystemSubsystem* UNF_BuildComponent::GetBuildService() const
{
	return GetWorld() ? GetWorld()->GetSubsystem<UNF_BuildSystemSubsystem>() : nullptr;
}

FNF_BuildQueryContext UNF_BuildComponent::MakeQueryContext() const
{
	return {GetRules(), CostLimit, bEntitlementsInitialized, CurrentBuild, Draft.Selections, Draft.PickedItemIds, EquippedItems};
}

UNF_BuildItemDefinitionDataAsset* UNF_BuildComponent::FindItemDefinition(FName ItemId) const
{
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	return Service ? Service->FindItemDefinition(MakeQueryContext(), ItemId) : nullptr;
}

bool UNF_BuildComponent::ResolveItemData(FName ItemId, FNF_BuildItemData& OutData) const
{
	OutData = FNF_BuildItemData();
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	return Service && Service->ResolveItemData(MakeQueryContext(), ItemId, OutData);
}

TArray<UNF_BuildItemDefinitionDataAsset*> UNF_BuildComponent::GetCatalogItems(
	ENF_ItemType ItemType, ENF_ArmorSlot ArmorPart) const
{
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	return Service ? Service->GetCatalogItems(MakeQueryContext(), ItemType, ArmorPart)
		: TArray<UNF_BuildItemDefinitionDataAsset*>{};
}

UNF_BuildItemDefinitionDataAsset* UNF_BuildComponent::GetSlotItem(
	ENF_ItemType ItemType, int32 SlotIndex, bool bUseDraft) const
{
	const TArray<FNF_BuildSelection>& Selections = bUseDraft ? Draft.Selections : CurrentBuild;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		UNF_BuildItemDefinitionDataAsset* Definition = FindItemDefinition(Selection.ItemId);
		FNF_BuildItemData Data;
		if (Definition && ResolveItemData(Selection.ItemId, Data) && Data.ItemType == ItemType &&
			Selection.SlotIndex == SlotIndex && FNF_BuildItemSlots::CanUseSlot(Data, SlotIndex))
		{
			return Definition;
		}
	}
	return nullptr;
}

bool UNF_BuildComponent::CanEditDraft() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn && Pawn->IsLocallyControlled() && IsValid(CurrentShop) && !bAwaitingBuildResult;
}

bool UNF_BuildComponent::SelectDraftItem(FName ItemId)
{
	const UNF_BuildRulesDataAsset* Rules = GetRules();
	FNF_BuildItemData Data;
	if (!CanEditDraft() || !IsValid(Rules) || !ResolveItemData(ItemId, Data) || Rules->GetSlotCount(Data.ItemType) < 1)
	{
		return false;
	}
	Draft.PendingActiveSkill = Data.ItemType == ENF_ItemType::ActiveSkill ? ItemId : NAME_None;
	if (Draft.PendingActiveSkill.IsNone())
	{
		const int32 TargetSlotIndex = FNF_BuildItemSlots::GetDefaultSlotIndex(Data);
		if (!FNF_BuildItemSlots::CanUseSlot(Data, TargetSlotIndex) || TargetSlotIndex >= Rules->GetSlotCount(
			Data.ItemType))
		{
			return false;
		}
		Draft.Place(ItemId, TargetSlotIndex, [this, Data, TargetSlotIndex](const FNF_BuildSelection& Selection)
		{
			FNF_BuildItemData Existing;
			return ResolveItemData(Selection.ItemId, Existing) && Existing.ItemType == Data.ItemType && Selection.
				SlotIndex == TargetSlotIndex;
		});
	}
	OnDraftChanged.Broadcast();
	return true;
}

bool UNF_BuildComponent::AssignSelectedActiveSkill(int32 SlotIndex)
{
	const UNF_BuildRulesDataAsset* Rules = GetRules();
	FNF_BuildItemData Data;
	if (!CanEditDraft() || !IsValid(Rules) || !ResolveItemData(Draft.PendingActiveSkill, Data) || Data.ItemType !=
		ENF_ItemType::ActiveSkill ||
		SlotIndex < 0 || SlotIndex > 1 || SlotIndex >= Rules->ActiveSkillSlots)
	{
		return false;
	}
	Draft.Place(Draft.PendingActiveSkill, SlotIndex, [this, SlotIndex](const FNF_BuildSelection& Selection)
	{
		FNF_BuildItemData Existing;
		const bool bResolved = ResolveItemData(Selection.ItemId, Existing);
		return Selection.ItemId == Draft.PendingActiveSkill ||
			(bResolved && Existing.ItemType == ENF_ItemType::ActiveSkill && Selection.SlotIndex == SlotIndex);
	});
	Draft.PendingActiveSkill = NAME_None;
	OnDraftChanged.Broadcast();
	return true;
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
	{
		return false;
	}

	auto IsInSlot = [this, ItemType, SlotIndex](const FNF_BuildSelection& Selection)
	{
		FNF_BuildItemData Data;
		return Selection.SlotIndex == SlotIndex && ResolveItemData(Selection.ItemId, Data) && Data.ItemType == ItemType;
	};

	bool bChanged = false;
	for (int32 Index = Draft.Selections.Num() - 1; Index >= 0; --Index)
	{
		if (IsInSlot(Draft.Selections[Index]))
		{
			Draft.PickedItemIds.Remove(Draft.Selections[Index].ItemId);
			Draft.Selections.RemoveAt(Index);
			bChanged = true;
		}
	}

	if (const FNF_BuildSelection* Equipped = CurrentBuild.FindByPredicate(IsInSlot))
	{
		// 같은 아이템이 다른 칸(액티브 스킬)으로 옮겨져 있었다면 원래 칸으로 되돌린다.
		const FName EquippedId = Equipped->ItemId;
		Draft.Selections.RemoveAll([EquippedId](const FNF_BuildSelection& Selection) { return Selection.ItemId == EquippedId; });
		Draft.Selections.Add(*Equipped);
		Draft.PickedItemIds.Remove(EquippedId);
		bChanged = true;
	}

	if (bChanged)
	{
		OnDraftChanged.Broadcast();
	}
	return bChanged;
}

void UNF_BuildComponent::ApplyDraftBuild()
{
	if (CanEditDraft() && Draft.PendingActiveSkill.IsNone() && PreviewBuild(Draft.Selections).Result == ENF_BuildResult::Success)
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
		// 상점을 열 때마다 빈 빌드에서 시작한다. 적용하면 이번에 고른 항목만 남고 이전 빌드는 모두 빠진다.
		// 적용하지 않고 닫으면 CurrentBuild는 그대로다.
		Draft.Reset();

		OnDraftChanged.Broadcast();
	}

	const ENF_BuildShopUIState SessionState =
		IsValid(CurrentShop)
			? ENF_BuildShopUIState::BuildOpened
			: ENF_BuildShopUIState::BuildClosed;

	OnBuildShopStateChanged.Broadcast(SessionState);

	// 상점 사용 상태가 다른 플레이어에게 적용되지 않도록 대상 컨트롤러를 함께 전달한다.
	APlayerController* SendController = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (IsValid(SendController))
	{
		NF_BROADCAST_TO_PLAYER_DELEGATE_TwoParams(OnInteractBuildShop, SendController, SessionState);
	}
}

void UNF_BuildComponent::OnRep_BuildConfiguration()
{
	OnDraftChanged.Broadcast();
}

bool UNF_BuildComponent::InitializeAbilitySystem(UAbilitySystemComponent* InAbilitySystem)
{
	if (!GetOwner()->HasAuthority() || bApplyingBuild || !IsValid(InAbilitySystem) ||
		InAbilitySystem->GetAvatarActor() != GetOwner() ||
		(!AppliedItems.IsEmpty() && AbilitySystem != InAbilitySystem))
	{
		return false;
	}
	AbilitySystem = InAbilitySystem;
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

void UNF_BuildComponent::ServerApplyBuild_Implementation(
	const TArray<FNF_BuildSelection>& Selections, ANF_BuildShopZone* ShopZone, const TArray<FName>& PaidItemIds)
{
	// 클라이언트가 보낸 목록은 장착 항목의 무료 처리를 없애기만 하므로 코스트를 줄일 수 없다.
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


FNF_BuildValidation UNF_BuildComponent::ApplyBuildOnServer(
	const TArray<FNF_BuildSelection>& Selections,
	ANF_BuildShopZone* ShopZone,
	const TArray<FName>& PaidItemIds)
{
	FNF_BuildValidation Validation;

	auto Fail = [&Validation](ENF_BuildResult Result, const TCHAR* Message)
	{
		Validation.Result = Result;
		Validation.Message = FText::FromString(Message);
		return Validation;
	};

	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority())
	{
		return Fail(
			ENF_BuildResult::NotAuthority,
			TEXT("빌드 적용은 서버에서만 가능합니다."));
	}

	const APawn* PlayerPawn = Cast<APawn>(GetOwner());

	if (!IsValid(ShopZone) ||
		CurrentShop != ShopZone ||
		!SessionController.IsValid() ||
		!PlayerPawn ||
		PlayerPawn->GetController() != SessionController.Get() ||
		ShopZone->GetWorld() != GetWorld() ||
		!ShopZone->CanBuild(GetOwner()))
	{
		return Fail(
			ENF_BuildResult::NotInBuildZone,
			TEXT("상점과 먼저 상호작용하고 사용 조건을 만족해야 합니다."));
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
	// @Owner: 황준현 | 2026-11-05. 외부 진행 시스템이 아직 코스트를 주지 않았으면 초기 설정 DA로 먼저 채운다.
	// 그래도 준비되지 않으면 무기 없이 출격하지 않도록 원인을 남긴다.
	if (!bEntitlementsInitialized)
	{
		InitializeDefaultBuildEntitlements();
	}
	if (!bEntitlementsInitialized)
	{
		UE_LOG(LogTemp, Error,
		       TEXT("기본 빌드 적용 실패: %s의 코스트 상한이 초기화되지 않았습니다. 빌드 컴포넌트의 InitialSettings DA를 지정하세요."),
		       *GetNameSafe(GetOwner()));
		return false;
	}
	TArray<FNF_BuildSelection> Selections;
	const ENF_BuildFallbackAction Action = Service->PrepareFallbackBuild(
		Shop, GetOwner(), CostLimit, CurrentBuild,
		AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Ready), Selections);
	if (Action == ENF_BuildFallbackAction::Reject) return false;
	if (Action == ENF_BuildFallbackAction::KeepCurrent) return true;
	// 기본 빌드는 모든 항목을 유료로 계산한다. 기존 장착 항목이 겹쳐도 상한 검사를 건너뛰지 않는다.
	TArray<FName> PaidItemIds;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		PaidItemIds.Add(Selection.ItemId);
	}
	const FNF_BuildValidation Validation = CommitBuildOnServer(Selections, Rules, PaidItemIds);
	const bool bSucceeded = Validation.Result == ENF_BuildResult::Success &&
		IsValid(AbilitySystem) && AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Ready);
	if (bSucceeded)
	{
		CloseBuildSession();
	}
	else
	{
		// 잠금 상태 등 정상적인 거절도 이 경로를 지나므로 경고로 남긴다.
		UE_LOG(LogTemp, Warning,
		       TEXT("기본 빌드 적용 실패: %s, Rules=%s, 결과=%d, 코스트 %d / %d, 사유: %s"),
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
		AbilitySystem->AddLooseGameplayTag(
			NFTag_Build::State_Build_Ready, 1, EGameplayTagReplicationState::CountToOwner);
	}
}

FNF_BuildValidation UNF_BuildComponent::CommitBuildOnServer(
	const TArray<FNF_BuildSelection>& Selections, const UNF_BuildRulesDataAsset* Rules, const TArray<FName>& PaidItemIds)
{
	FNF_BuildValidation Validation;
	auto Fail = [&Validation](ENF_BuildResult Result, const TCHAR* Message)
	{
		Validation.Result = Result;
		Validation.Message = FText::FromString(Message);
		return Validation;
	};

	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority())
	{
		return Fail(
			ENF_BuildResult::NotAuthority,
			TEXT("빌드 적용은 서버에서만 가능합니다."));
	}

	if (bApplyingBuild)
	{
		return Fail(ENF_BuildResult::BuildBlocked, TEXT("빌드 적용이 진행 중입니다."));
	}
	TGuardValue<bool> ApplyGuard(bApplyingBuild, true);

	RetryEffectRemovals();
	if (!PendingEffectRemovals.IsEmpty())
	{
		return Fail(ENF_BuildResult::BuildBlocked, TEXT("Previous build effects could not be removed."));
	}

	if (!IsValid(AbilitySystem) ||
		AbilitySystem->GetAvatarActor() != GetOwner())
	{
		return Fail(
			ENF_BuildResult::MissingAbilitySystem,
			TEXT("플레이어 ASC의 ActorInfo와 빌드 컴포넌트를 연결해야 합니다."));
	}

	if (AbilitySystem->HasMatchingGameplayTag(
		NFTag_Build::State_Build_Locked))
	{
		return Fail(
			ENF_BuildResult::BuildBlocked,
			TEXT("현재 상태에서는 빌드를 교체할 수 없습니다."));
	}

	// 상점 검사는 이 함수에 넣지 않는다.
	TMap<FName, FNF_BuildItemData> SelectedData;
	if (!bEntitlementsInitialized)
	{
		return PreviewBuild(Selections);
	}
	const UNF_BuildSystemSubsystem* Service = GetBuildService();
	if (!Service) return Fail(ENF_BuildResult::InvalidRules, TEXT("빌드 서브시스템이 준비되지 않았습니다."));
	Validation = Service->ValidateBuild(Rules, CostLimit, Selections, CurrentBuild, PaidItemIds, &SelectedData);
	if (Validation.Result != ENF_BuildResult::Success)
	{
		return Validation;
	}

	// ItemId는 상점 간에도 같은 항목을 뜻해야 한다. 서로 다른 원본에 기존 GAS 핸들을 재사용하지 않는다.
	for (const FNF_BuildSelection& Selection : Selections)
	{
		for (const FNF_BuildEquippedItem& Equipped : EquippedItems)
		{
			if (IsValid(Equipped.Definition) && Equipped.Definition->ItemId == Selection.ItemId &&
				(Equipped.Definition != Rules->FindItemDefinition(Selection.ItemId) ||
					Equipped.Source != Rules->ItemSources.FindRef(Selection.ItemId)))
			{
				return Fail(ENF_BuildResult::InvalidRules, TEXT("상점 간 동일 ItemId의 정의와 원본이 일치해야 합니다."));
			}
		}
	}

	TMap<FName, FNF_BuildGrantHandles> StagedItems;
	TSet<FName> SelectedIds;
	for (const FNF_BuildSelection& Selection : Selections)
	{
		SelectedIds.Add(Selection.ItemId);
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
		if (!GrantItem(Definition, Rules->ItemSources.FindRef(Selection.ItemId).Get(), 
			SelectedData.FindChecked(Selection.ItemId), Selection.SlotIndex, Handles))
		{
			RevokeItem(Handles);
			for (const TPair<FName, FNF_BuildGrantHandles>& Staged : StagedItems)
			{
				RevokeItem(Staged.Value);
			}
			return Fail(ENF_BuildResult::GrantFailed, TEXT("GAS 부여에 실패했습니다. 기존 빌드를 유지합니다."));
		}
		StagedItems.Add(Selection.ItemId, MoveTemp(Handles));
	}

	// 장비 전체 적용이 성공하기 전에는 기존 GAS 부여를 회수하지 않는다.
	if (!ApplyEquipmentSelection(Selections, SelectedData))
	{
		for (const TPair<FName, FNF_BuildGrantHandles>& Staged : StagedItems)
		{
			RevokeItem(Staged.Value);
		}
		return Fail(ENF_BuildResult::GrantFailed, TEXT("장비 적용 실패: 원본 DA·장비 컴포넌트·무기 DA 수신 구현을 확인하세요."));
	}

	for (auto Iterator = AppliedItems.CreateIterator(); Iterator; ++Iterator)
	{
		if (!SelectedIds.Contains(Iterator.Key()))
		{
			RevokeItem(Iterator.Value());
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

	EquippedItems.Reset();
	for (const FNF_BuildSelection& Selection : Selections)
	{
		FNF_BuildEquippedItem& Item = EquippedItems.AddDefaulted_GetRef();
		Item.Definition = Rules->FindItemDefinition(Selection.ItemId);
		Item.Source = Rules->ItemSources.FindRef(Selection.ItemId);
		Item.ItemData = AppliedItems.FindChecked(Selection.ItemId).ItemData;
	}
	CurrentBuild = Selections;
	GetOwner()->ForceNetUpdate();
	MarkBuildReady();
	OnRep_CurrentBuild();
	Validation.Message = FText::FromString(TEXT("빌드를 적용했습니다."));
	return Validation;
}

// @Owner: 황준현 | 2026-10-15. 빌드는 무기 선택과 생성을, 무기 컴포넌트는 장착과 전투를 담당한다.
bool UNF_BuildComponent::ApplyWeaponSelection(const TArray<FNF_BuildSelection>& Selections,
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
		ReleaseBuildWeapon();
		return true;
	}
	UNF_WeaponComponent* Weapons = GetOwner()->FindComponentByClass<UNF_WeaponComponent>();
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
	Parameters.Owner = GetOwner();
	Parameters.Instigator = Cast<APawn>(GetOwner());
	ANF_WeaponBase* NewWeapon = GetWorld()->SpawnActor<ANF_WeaponBase>(
		SelectedWeapon->WeaponClass, GetOwner()->GetActorTransform(), Parameters);
	if (!NewWeapon)
	{
		return false;
	}
	if (!ApplyWeaponData(NewWeapon, *SelectedWeapon))
	{
		UE_LOG(LogTemp, Warning, TEXT("빌드 무기 DA 적용 실패: ItemId=%s, Source=%s, Class=%s. "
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

void UNF_BuildComponent::ReleaseBuildWeapon()
{
	if (ANF_WeaponBase* Weapon = BuildWeapon.Get())
	{
		if (UNF_WeaponComponent* Weapons = GetOwner()->FindComponentByClass<UNF_WeaponComponent>())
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

bool UNF_BuildComponent::GrantItem(
	UNF_BuildItemDefinitionDataAsset* Definition, UObject* ItemSource, const FNF_BuildItemData& Data, int32 SlotIndex,
	FNF_BuildGrantHandles& OutHandles)
{
	if (!IsValid(Definition))
	{
		return false;
	}
	
	OutHandles.Definition = Definition;
	OutHandles.ItemData = Data;
	
	const bool bIsSkill=
			Data.ItemType == ENF_ItemType::ActiveSkill || Data.ItemType == ENF_ItemType::PassiveSkill;
	
	const int32 InputId = 
		Data.ItemType == ENF_ItemType::ActiveSkill ? SlotIndex : INDEX_NONE;
	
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
		OutHandles.AbilityHandle = AbilitySystem->GiveAbility(
			FGameplayAbilitySpec(Data.AbilityClass,Data.AbilityLevel, InputId, Definition));
		
		if (!OutHandles.AbilityHandle.IsValid())
		{
			return false;
		}
	}
	

	if (Data.EquippedEffects.IsEmpty())
	{
		return true;
	}

	UNF_BuildGEComponent* Effects = GetOwner()->FindComponentByClass<UNF_BuildGEComponent>();
	if (!IsValid(Effects))
	{
		UE_LOG(LogTemp, Error, TEXT("Missing BuildGEComponent for item %s"), *Definition->ItemId.ToString());
		return false;
	}

	OutHandles.EffectOwner = Effects;
	FString Error;
	if (!Effects->ApplyEquippedEffects(AbilitySystem, Data.EquippedEffects, Data.AbilityLevel,
		Definition, OutHandles.EffectApplyId, Error))
	{
		UE_LOG(LogTemp, Error, TEXT("Build GE grant failed for %s: %s"), *Definition->ItemId.ToString(), *Error);
		return false;
	}
	return true;
}

void UNF_BuildComponent::RevokeItem(const FNF_BuildGrantHandles& Handles)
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

void UNF_BuildComponent::RetryEffectRemovals()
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
	CurrentShop = nullptr;
	if (GetOwner()->HasAuthority())
	{
		if (bOwnsReadyTag && ReadyAbilitySystem.IsValid())
		{
			ReadyAbilitySystem->RemoveLooseGameplayTag(
				NFTag_Build::State_Build_Ready, 1, EGameplayTagReplicationState::CountToOwner);
			bOwnsReadyTag = false;
			ReadyAbilitySystem.Reset();
		}
		ReleaseBuildWeapon();
		ReleaseBuildArmors();
		for (const TPair<FName, FNF_BuildGrantHandles>& Item : AppliedItems)
		{
			RevokeItem(Item.Value);
		}
		AppliedItems.Empty();
		RetryEffectRemovals();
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
	if (!IsValid(GetOwner()) ||
		!GetOwner()->HasAuthority() ||
		bApplyingBuild ||
		NewCostLimit < 0)
	{
		return false;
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

// @Owner: 황준현 | 2026-10-28. 방어구를 준비하고, 무기까지 성공한 뒤 이전 액터를 정리한다.
bool UNF_BuildComponent::ApplyEquipmentSelection(const TArray<FNF_BuildSelection>& Selections,
                                                 const TMap<FName, FNF_BuildItemData>& SelectedData)
{
	if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority()) return false;
	UNF_ArmorComponent* Armors = GetOwner()->FindComponentByClass<UNF_ArmorComponent>();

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
	auto DiscardSpawned = [&Spawned]()
	{
		for (ANF_ArmorBase* Armor : Spawned)
		{
			if (IsValid(Armor)) Armor->Destroy();
		}
	};

	// 먼저 전 부위의 생성과 DA 적용을 마친다. 이 단계에서는 기존 장비를 건드리지 않는다.
	for (const FNF_BuildSelection& Selection : Selections)
	{
		const FNF_BuildItemData& Data = SelectedData.FindChecked(Selection.ItemId);
		if (Data.ItemType != ENF_ItemType::Armor || !Data.ArmorClass) continue;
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
		Params.Owner = GetOwner();
		Params.Instigator = Cast<APawn>(GetOwner());
		ANF_ArmorBase* Next = GetWorld()->SpawnActor<ANF_ArmorBase>(
			Data.ArmorClass, GetOwner()->GetActorTransform(), Params);
		if (Next) Spawned.Add(Next);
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
		if (!IsValid(Armor) || SelectedSlots.Contains(Armor->GetArmorSlot())) continue;
		if (IsValid(Armors) && Armors->GetEquippedArmor(Armor->GetArmorSlot()) == Armor)
		{
			Changes.Add({Armor->GetArmorSlot(), Armor, nullptr});
		}
	}

	int32 AppliedCount = 0;
	auto Rollback = [&]()
	{
		for (int32 Index = AppliedCount - 1; Index >= 0; --Index)
		{
			const FArmorChange& Change = Changes[Index];
			if (IsValid(Change.Previous))
			{
				if (!Armors->EquipArmor(Change.Previous))
				{
					UE_LOG(LogTemp, Error, TEXT("빌드 방어구 복원 실패: %s, Slot=%d"),
					       *GetNameSafe(GetOwner()), static_cast<int32>(Change.Slot));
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
		const bool bApplied = Change.Next
			                      ? Armors->EquipArmor(Change.Next)
			                      : Armors->UnequipArmor(Change.Slot) == Change.Previous;
		if (!bApplied)
		{
			Rollback();
			return false;
		}
		++AppliedCount;
	}

	// 무기는 실패 시 기존 액터를 보존한다. 성공 이후에는 실패 가능한 장착 단계를 두지 않는다.
	if (!ApplyWeaponSelection(Selections, SelectedData))
	{
		Rollback();
		return false;
	}

	TSet<ANF_ArmorBase*> Retired;
	for (const FArmorChange& Change : Changes)
	{
		if (IsValid(Change.Previous)) Retired.Add(Change.Previous);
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
	for (ANF_ArmorBase* Armor : Retired) Armor->Destroy();
	return true;
}

void UNF_BuildComponent::ReleaseBuildArmors()
{
	UNF_ArmorComponent* Armors = GetOwner()->FindComponentByClass<UNF_ArmorComponent>();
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

bool UNF_BuildComponent::ApplyWeaponData(ANF_WeaponBase* Weapon, const FNF_BuildItemData& Data)
{
	if (!IsValid(Weapon) || !Weapon->HasAuthority() || !IsValid(Data.WeaponData)) return false;
	if (Weapon->GetWeaponData() == Data.WeaponData.Get()) return true;
	INF_BuildWeaponDataReceiver* Receiver = Cast<INF_BuildWeaponDataReceiver>(Weapon);
	return Receiver && Receiver->ApplyBuildWeaponData(Data.WeaponData.Get()) &&
		Weapon->GetWeaponData() == Data.WeaponData.Get();
}


int32 UNF_BuildComponent::GetCurrentCostToInteractedPlayer() const
{
	auto* NF_Player = Cast<ANF_Player>(GetOwner());
	if (IsValid(NF_Player) == false) return 0;
	
	UAbilitySystemComponent* ASC = NF_Player->GetAbilitySystemComponent();
	if (IsValid(ASC) == false) return 0;
	
	auto* NF_PlayerLevelAttribute = ASC->GetSet<UNF_PlayerLevelAttribute>();
	if (IsValid(NF_PlayerLevelAttribute) == false) return 0;
	
	int32 CurrentCost = NF_PlayerLevelAttribute->GetCurrentCost();
	
	return CurrentCost;
}
