// NF_SkillSlotViewModel.cpp

#include "NF_SkillSlotViewModel.h"
#include "Player/GAS/Attribute/NF_PlayerLevelAttribute.h"

#include "AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GameplayAbilitySpec.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "GamePlay/BuildSystem/Data/DataAsset/NF_BuildRulesDataAsset.h"
#include "Player/Character/Component/NF_BuildComponent.h"
#include "GamePlay/Skill/Data/NF_SkillDataAsset.h"
#include "GamePlay/Skill/Passive/NFGA_PassiveSkillBase.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Core/Settings/Input/NF_KeyBindingSubsystem.h"
#include "Engine/LocalPlayer.h"

namespace
{
	UTexture2D* ResolveSkillIcon(const UNF_BuildComponent* Build, FName ItemId)
	{
		if (!IsValid(Build) || ItemId.IsNone()) { return nullptr; }

		const UNF_SkillDataAsset* SkillData = Cast<UNF_SkillDataAsset>(Build->GetItemSource(ItemId));

		if (!IsValid(SkillData)) { return nullptr; }

		return SkillData->GetSkillIcon();
	}

	// 패시브 효과가 켜져 있는 동안 서버가 추가하는 GameplayCue 태그. 클라이언트에도 복제된다.
	FGameplayTag ResolvePassiveActiveCueTag(const UDataAsset* Item)
	{
		const UNF_PassiveSkillDataAsset* PassiveData = Cast<UNF_PassiveSkillDataAsset>(Item);
		if (!IsValid(PassiveData)) { return FGameplayTag(); }

		if (PassiveData->ActiveCueTag.IsValid()) { return PassiveData->ActiveCueTag; }

		const UClass* AbilityClass = PassiveData->AbilityClass.Get();
		const UNFGA_PassiveSkillBase* PassiveAbility = AbilityClass ? Cast<UNFGA_PassiveSkillBase>(AbilityClass->GetDefaultObject()) : nullptr;
		const UNF_PassiveSkillDataAsset* Defaults = IsValid(PassiveAbility) ? PassiveAbility->GetPassiveData() : nullptr;

		return IsValid(Defaults) ? Defaults->ActiveCueTag : FGameplayTag();
	}

	// 액티브 슬롯 인덱스에 대응하는 키 바인딩 Id (NF_KeyBindingSubsystem 정의와 일치해야 한다).
	FName GetActiveSlotKeyBindingId(int32 SlotIndex)
	{
		switch (SlotIndex)
		{
		case 0: return TEXT("Skill1");
		case 1: return TEXT("Skill2");
		case 2: return TEXT("Skill3");
		default: return NAME_None;
		}
	}

	// 서버 전용 스킬이 실행되는 동안 NFGA_SkillBase가 소유 클라이언트에 복제하는 슬롯 태그.
	FGameplayTag GetActiveSlotStateTag(int32 SlotIndex)
	{
		switch (SlotIndex)
		{
		case 0: return NFTag_Skill::State_Skill_ActiveSlot_0;
		case 1: return NFTag_Skill::State_Skill_ActiveSlot_1;
		case 2: return NFTag_Skill::State_Skill_ActiveSlot_2;
		default: return FGameplayTag();
		}
	}
}

bool UNF_SkillSlotViewModel::ConfigureSlot(ENF_ItemType InSlotType, int32 InSlotIndex)
{
	switch (InSlotType)
	{
	case ENF_ItemType::ActiveSkill:
		if (InSlotIndex < 0 || InSlotIndex > 2) { return false; }
		break;

	case ENF_ItemType::PassiveSkill:
		if (InSlotIndex < 0 || InSlotIndex > 1) { return false; }
		break;

	default:
		return false;
	}

	StopRefreshTimer();
	if (IsViewModelInitialized()) { UnbindSources(); }

	SlotType = InSlotType;
	SlotIndex = InSlotIndex;

	if (UE_MVVM_SET_PROPERTY_VALUE(bIsPassive, InSlotType == ENF_ItemType::PassiveSkill))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetShortcutVisibility);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownText);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownVisibility);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetSkillIconOpacity);
		BroadcastFrameState();
	}

	if (IsViewModelInitialized())
	{
		BindSources();
		StartRefreshTimer();
	}
	else
	{
		RefreshUnlockState();
	}
	return true;
}

void UNF_SkillSlotViewModel::SetSkillIcon(FName InSkillId, UTexture2D* InIcon)
{
	if (SkillId != InSkillId) return;

	if (UE_MVVM_SET_PROPERTY_VALUE(SkillIcon, InIcon))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetSkillIconVisibility);
	}
}

float UNF_SkillSlotViewModel::GetCooldownPercent() const
{
	if (CooldownDurationSeconds <= 0.0f) { return 0.0f; }

	return FMath::Clamp(CooldownRemainingSeconds / CooldownDurationSeconds, 0.0f, 1.0f);
}

FText UNF_SkillSlotViewModel::GetCooldownText() const
{
	if (!ShouldShowCooldown()) { return FText::GetEmpty(); }

	return FText::AsNumber(FMath::CeilToInt(CooldownRemainingSeconds));
}

ESlateVisibility UNF_SkillSlotViewModel::GetSkillIconVisibility() const
{
	if (bIsEquipped && IsValid(SkillIcon)) { return ESlateVisibility::HitTestInvisible; }

	return ESlateVisibility::Hidden;
}

ESlateVisibility UNF_SkillSlotViewModel::GetShortcutVisibility() const
{
	// 패시브는 입력 키가 없다. 액티브는 잠김/미장착이어도 키 박스가 항상 보이므로 키를 표시한다.
	if (bIsPassive || ShortcutText.IsEmpty()) { return ESlateVisibility::Collapsed; }

	return ESlateVisibility::HitTestInvisible;
}

ESlateVisibility UNF_SkillSlotViewModel::GetCooldownVisibility() const
{
	if (ShouldShowCooldown()) { return ESlateVisibility::HitTestInvisible; }

	return ESlateVisibility::Collapsed;
}

float UNF_SkillSlotViewModel::GetSkillIconOpacity() const
{
	if (bIsEquipped && (bIsPassive || bCanUse)) { return 1.0f; }

	return 0.35f;
}

bool UNF_SkillSlotViewModel::IsFrameLocked() const
{
	return !bIsUnlocked || !bIsEquipped;
}

ESlateVisibility UNF_SkillSlotViewModel::GetLockedFrameVisibility() const
{
	return IsFrameLocked() ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
}

ESlateVisibility UNF_SkillSlotViewModel::GetDefaultFrameVisibility() const
{
	return !IsFrameLocked() && !bIsSkillActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
}

ESlateVisibility UNF_SkillSlotViewModel::GetActivatedFrameVisibility() const
{
	return !IsFrameLocked() && bIsSkillActive ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Collapsed;
}

void UNF_SkillSlotViewModel::BroadcastFrameState()
{
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetLockedFrameVisibility);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetDefaultFrameVisibility);
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetActivatedFrameVisibility);
}

bool UNF_SkillSlotViewModel::ShouldShowCooldown() const
{
	return bIsEquipped && !bIsPassive && CooldownRemainingSeconds > 0.0f;
}

void UNF_SkillSlotViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();

	BindSources();
	StartRefreshTimer();
}

void UNF_SkillSlotViewModel::OnViewModelContextChanged()
{
	StopRefreshTimer();
	UnbindSources();

	Super::OnViewModelContextChanged();

	BindSources();
	StartRefreshTimer();
}

void UNF_SkillSlotViewModel::OnDeinitializeViewModel()
{
	StopRefreshTimer();
	UnbindSources();

	Super::OnDeinitializeViewModel();
}

void UNF_SkillSlotViewModel::RefreshFromAbilitySystem()
{
	RefreshSlot();
}

void UNF_SkillSlotViewModel::BindSources()
{
	BindKeyBinding();

	APawn* Pawn = GetViewModelContext().Pawn.Get();

	if (IsValid(Pawn))
	{
		BuildComponent = Pawn->FindComponentByClass<UNF_BuildComponent>();
	}

	if (UNF_BuildComponent* Build = BuildComponent.Get())
	{
		Build->OnBuildChanged.AddUniqueDynamic(this, &ThisClass::RefreshSlot);
	}

	if (IsLevelLockedSlot())
	{
		if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
		{
			for (UAttributeSet* Set : ASC->GetSpawnedAttributes())
			{
				auto* Level = Cast<UNF_PlayerLevelAttribute>(Set);
				if (!Level) continue;
				BoundLevelAttribute = Level;
				if (SlotType == ENF_ItemType::ActiveSkill)
				{
					UnlockChangedHandle = Level->OnActiveSkillCUnLocked.AddUObject(this, &ThisClass::RefreshUnlockState);
				}
				else
				{
					UnlockChangedHandle = Level->OnPassiveSkillCUnLocked.AddUObject(this, &ThisClass::RefreshUnlockState);
				}
				break;
			}
		}
	}
	RefreshUnlockState();
}

void UNF_SkillSlotViewModel::UnbindSources()
{
	if (UNF_BuildComponent* Build = BuildComponent.Get())
	{
		Build->OnBuildChanged.RemoveDynamic(this, &ThisClass::RefreshSlot);
	}
	
	if (UNF_PlayerLevelAttribute* Level = BoundLevelAttribute.Get())
	{
		if (SlotType == ENF_ItemType::ActiveSkill)
		{
			Level->OnActiveSkillCUnLocked.Remove(UnlockChangedHandle);
		}
		else
		{
			Level->OnPassiveSkillCUnLocked.Remove(UnlockChangedHandle);
		}
	}
	
	BuildComponent.Reset();
	UnbindKeyBinding();

	UnlockChangedHandle.Reset();
	BoundLevelAttribute.Reset();
}

void UNF_SkillSlotViewModel::BindKeyBinding()
{
	const ULocalPlayer* LocalPlayer = GetViewModelContext().LocalPlayer.Get();
	UNF_KeyBindingSubsystem* KeyBinding = IsValid(LocalPlayer) ? LocalPlayer->GetSubsystem<UNF_KeyBindingSubsystem>() : nullptr;

	if (BoundKeyBinding.Get() != KeyBinding)
	{
		UnbindKeyBinding();
		if (IsValid(KeyBinding))
		{
			BoundKeyBinding = KeyBinding;
			KeyBindingChangedHandle = KeyBinding->OnKeyBindingsChanged.AddUObject(this, &ThisClass::RefreshShortcutText);
		}
	}

	RefreshShortcutText();
}

void UNF_SkillSlotViewModel::UnbindKeyBinding()
{
	if (UNF_KeyBindingSubsystem* KeyBinding = BoundKeyBinding.Get())
	{
		KeyBinding->OnKeyBindingsChanged.Remove(KeyBindingChangedHandle);
	}

	KeyBindingChangedHandle.Reset();
	BoundKeyBinding.Reset();
}

void UNF_SkillSlotViewModel::RefreshShortcutText()
{
	FText NewShortcutText;

	const FName BindingId = SlotType == ENF_ItemType::ActiveSkill ? GetActiveSlotKeyBindingId(SlotIndex) : NAME_None;
	FNF_KeyBindingInfo Info;
	if (!BindingId.IsNone() && IsValid(BoundKeyBinding.Get()) && BoundKeyBinding->GetBinding(BindingId, Info) && Info.CurrentKey.IsValid())
	{
		NewShortcutText = UNF_KeyBindingSubsystem::GetKeyDisplayText(Info.CurrentKey);
	}

	if (UE_MVVM_SET_PROPERTY_VALUE(ShortcutText, NewShortcutText))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetShortcutVisibility);
	}
}

bool UNF_SkillSlotViewModel::IsLevelLockedSlot() const
{
	return (SlotType == ENF_ItemType::ActiveSkill && SlotIndex == 2)
		|| (SlotType == ENF_ItemType::PassiveSkill && SlotIndex == 1);
}

ESlateVisibility UNF_SkillSlotViewModel::GetLockVisibility() const
{
	if (bIsUnlocked) { return ESlateVisibility::Collapsed; }
	return ESlateVisibility::HitTestInvisible;
}

void UNF_SkillSlotViewModel::RefreshUnlockState()
{
	bool bNewUnlocked = SlotIndex != INDEX_NONE && !IsLevelLockedSlot();
	if (const UNF_PlayerLevelAttribute* Level = BoundLevelAttribute.Get())
	{
		if (SlotType == ENF_ItemType::ActiveSkill)
		{
			bNewUnlocked = Level->bIsActiveSkillC_UnLocked;
		}
		else
		{
			bNewUnlocked = Level->bIsPassiveSkillB_UnLocked;
		}
	}

	if (bIsUnlocked != bNewUnlocked)
	{
		bIsUnlocked = bNewUnlocked;
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetLockVisibility);
		BroadcastFrameState();
	}
	RefreshSlot();
}

void UNF_SkillSlotViewModel::RefreshSlot()
{
	FName NewSkillId = NAME_None;
	FText NewSkillName;
	UTexture2D* NewSkillIcon = nullptr;

	float NewRemainingSeconds = 0.0f;
	float NewDurationSeconds = 0.0f;
	bool bNewCanUse = false;
	bool bNewSkillActive = false;
	FGameplayTag PassiveActiveCueTag;

	const UNF_BuildComponent* Build = BuildComponent.Get();
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();

	// 현재 적용된 빌드에서 이 슬롯의 스킬을 찾는다.
	// 상점에서 수정 중인 DraftBuild는 HUD에 표시하지 않는다.
	if (bIsUnlocked && SlotIndex >= 0 && IsValid(Build))
	{
		for (const FNF_BuildSelection& Selection : Build->GetCurrentBuild())
		{
			if (Selection.SlotIndex != SlotIndex)continue;

			const UDataAsset* Item = Build->GetItemSource(Selection.ItemId);
			
			FNF_BuildItemData ItemData;
			if (!IsValid(Item) ||!Build->ResolveItemData(Selection.ItemId, ItemData) ||ItemData.ItemType != SlotType)
			{
				continue;
			}
			NewSkillId = Selection.ItemId;
			NewSkillName = FNF_BuildItemInfo::GetDisplayName(Item);
			NewSkillIcon = ResolveSkillIcon(Build, Selection.ItemId);
			PassiveActiveCueTag = ResolvePassiveActiveCueTag(Item);
			break;
		}
	}

	const bool bActiveSlot = SlotType == ENF_ItemType::ActiveSkill;

	// 액티브 스킬만 GAS InputID 1/2에 연결되어 있다.
	if (bActiveSlot && !NewSkillId.IsNone() && IsValid(Build) && IsValid(ASC) && ASC->AbilityActorInfo.IsValid())
	{
		const int32 ExpectedInputId = SlotIndex;

		for (const FGameplayAbilitySpec& Spec : ASC->GetActivatableAbilities())
		{
			if (Spec.InputID != ExpectedInputId) continue;

			const UGameplayAbility* Ability = Spec.GetPrimaryInstance();

			if (!IsValid(Ability)) { Ability = Spec.Ability; }

			if (!IsValid(Ability)) break;

			Ability->GetCooldownTimeRemainingAndDuration(
				Spec.Handle, ASC->AbilityActorInfo.Get(), NewRemainingSeconds, NewDurationSeconds);

			bNewSkillActive = Spec.IsActive();

			// 상점 안에서는 입력이 스킬 발동 대신 슬롯 선택에 쓰임.
			if (Build->GetCurrentShop() == nullptr)
			{
				bNewCanUse = Ability->CanActivateAbility(Spec.Handle, ASC->AbilityActorInfo.Get());
			}

			break;
		}
	}

	if (bActiveSlot && !NewSkillId.IsNone() && IsValid(ASC))
	{
		const FGameplayTag SlotStateTag = GetActiveSlotStateTag(SlotIndex);
		if (SlotStateTag.IsValid() && ASC->HasMatchingGameplayTag(SlotStateTag))
		{
			bNewSkillActive = true;
		}
	}

	if (!bActiveSlot && !NewSkillId.IsNone() && PassiveActiveCueTag.IsValid() && IsValid(ASC))
	{
		bNewSkillActive = ASC->HasMatchingGameplayTag(PassiveActiveCueTag);
	}

	UE_MVVM_SET_PROPERTY_VALUE(SkillId, NewSkillId);
	UE_MVVM_SET_PROPERTY_VALUE(SkillName, NewSkillName);
	// 빈 슬롯, 원본 누락, 아이콘 미지정 시에도 이전 이미지를 정리한다.
	if (UE_MVVM_SET_PROPERTY_VALUE(SkillIcon, NewSkillIcon))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetSkillIconVisibility);
	}
	if (UE_MVVM_SET_PROPERTY_VALUE(bIsEquipped, !NewSkillId.IsNone()))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetSkillIconVisibility);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetShortcutVisibility);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownText);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownVisibility);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetSkillIconOpacity);
		BroadcastFrameState();
	}
	if (UE_MVVM_SET_PROPERTY_VALUE(bIsSkillActive, bNewSkillActive))
	{
		BroadcastFrameState();
	}
	if (UE_MVVM_SET_PROPERTY_VALUE(bCanUse, bNewCanUse))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetSkillIconOpacity);
	}

	if (UE_MVVM_SET_PROPERTY_VALUE(CooldownRemainingSeconds, FMath::Max(0.0f, NewRemainingSeconds)))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownPercent);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownText);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownVisibility);
	}

	if (UE_MVVM_SET_PROPERTY_VALUE(CooldownDurationSeconds, FMath::Max(0.0f, NewDurationSeconds)))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownPercent);
	}
}

void UNF_SkillSlotViewModel::StartRefreshTimer()
{
	// 패시브도 ActiveCueTag 상태를 프레임에 반영하기 위해 갱신한다.
	if (SlotIndex == INDEX_NONE) return;
	
	APlayerController* Controller = GetViewModelContext().PlayerController.Get();

	if (!IsValid(Controller))return;

	UWorld* World = Controller->GetWorld();

	if (!IsValid(World))return;

	TimerWorld = World;

	World->GetTimerManager().SetTimer(
		RefreshTimerHandle,
		this,
		&ThisClass::RefreshSlot,
		0.1f,
		true);
	
}

void UNF_SkillSlotViewModel::StopRefreshTimer()
{
	if (UWorld* World = TimerWorld.Get())
	{
		World->GetTimerManager().ClearTimer(RefreshTimerHandle);
	}

	TimerWorld.Reset();
}
