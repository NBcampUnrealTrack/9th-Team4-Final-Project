
#include "NF_ConsumableSlotViewModel.h"

#include "Player/Character/Component/NF_ConsumableComponent.h"
#include "GamePlay/ConsumableItems/Data/NF_ConsumableItemDataAsset.h"
#include "Core/Settings/Input/NF_KeyBindingSubsystem.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"

namespace
{
	// NF_KeyBindingSubsystem의 힐팩 사용 바인딩 Id
	const FName HealPackKeyBindingId(TEXT("UseHealPack"));

	// 쿨타임 원형 프로그래스/숫자 갱신 주기 (액티브 스킬 슬롯과 동일)
	constexpr float CooldownRefreshInterval = 0.1f;
}

void UNF_ConsumableSlotViewModel::OnInitializeViewModel()
{
	OnViewModelContextChanged();
}

void UNF_ConsumableSlotViewModel::OnViewModelContextChanged()
{
	const ULocalPlayer* LocalPlayer = GetViewModelContext().LocalPlayer.Get();
	BindKeyBinding(IsValid(LocalPlayer) ? LocalPlayer->GetSubsystem<UNF_KeyBindingSubsystem>() : nullptr);

	UNF_ConsumableComponent* NewComponent = nullptr;

	if (APawn* Pawn = GetViewModelContext().Pawn.Get())
	{
		NewComponent = Pawn->FindComponentByClass<UNF_ConsumableComponent>();
	}

	BindConsumableComponent(NewComponent);
}

void UNF_ConsumableSlotViewModel::OnDeinitializeViewModel()
{
	StopCooldownTimer();
	BindKeyBinding(nullptr);
	BindConsumableComponent(nullptr);
}

void UNF_ConsumableSlotViewModel::BindKeyBinding(UNF_KeyBindingSubsystem* NewKeyBinding)
{
	if (BoundKeyBinding.Get() == NewKeyBinding) return;

	if (UNF_KeyBindingSubsystem* Previous = BoundKeyBinding.Get())
	{
		Previous->OnKeyBindingsChanged.Remove(KeyBindingChangedHandle);
	}
	KeyBindingChangedHandle.Reset();
	BoundKeyBinding = NewKeyBinding;

	if (NewKeyBinding)
	{
		KeyBindingChangedHandle = NewKeyBinding->OnKeyBindingsChanged.AddUObject(this, &UNF_ConsumableSlotViewModel::RefreshSlot);
	}
}

FText UNF_ConsumableSlotViewModel::ResolveShortcutText() const
{
	FNF_KeyBindingInfo Info;
	const UNF_KeyBindingSubsystem* KeyBinding = BoundKeyBinding.Get();
	if (KeyBinding && KeyBinding->GetBinding(HealPackKeyBindingId, Info) && Info.CurrentKey.IsValid())
	{
		return UNF_KeyBindingSubsystem::GetKeyDisplayText(Info.CurrentKey);
	}
	return FText::GetEmpty();
}

void UNF_ConsumableSlotViewModel::BindConsumableComponent(UNF_ConsumableComponent* NewComponent)
{
	if (ConsumableComponent.Get() != NewComponent)
	{
		if (UNF_ConsumableComponent* Previous = ConsumableComponent.Get())
		{
			Previous->OnSlotsChanged.RemoveDynamic(this, &UNF_ConsumableSlotViewModel::RefreshSlot);
		}

		ConsumableComponent = NewComponent;

		if (NewComponent)
		{
			NewComponent->OnSlotsChanged.AddDynamic(this, &UNF_ConsumableSlotViewModel::RefreshSlot);
		}
	}

	RefreshSlot();
}

void UNF_ConsumableSlotViewModel::RefreshSlot()
{
	constexpr int32 PotionSlotIndex = 0;

	FNF_ConsumableSlotViewData ViewData;
	ViewData.ShortcutText = ResolveShortcutText();
	FNF_ConsumableSlot Slot;

	UNF_ConsumableComponent* Component = ConsumableComponent.Get();
	if (Component && Component->GetSlot(PotionSlotIndex, Slot) && Slot.ItemData)
	{
		ViewData.ItemId = Slot.ItemData->ItemId;
		ViewData.DisplayName = Slot.ItemData->DisplayName;
		ViewData.Icon = Slot.ItemData->GetItemIcon();
		ViewData.Quantity = Slot.Quantity;
		ViewData.CooldownRemainingSeconds = Component->GetSlotCooldownRemaining(PotionSlotIndex);
		ViewData.CooldownDurationSeconds = Slot.ItemData->CooldownDuration;
		ViewData.bUsageAllowed = ViewData.CooldownRemainingSeconds <= 0.0f;
	}

	UpdateSlot(ViewData);
	UpdateCooldownTimer();
}

void UNF_ConsumableSlotViewModel::UpdateSlot(const FNF_ConsumableSlotViewData& NewData)
{
	const int32 NewQuantity = FMath::Max(0, NewData.Quantity);

	bool bNewCanUse = false;

	if (!NewData.ItemId.IsNone() && NewQuantity > 0)
	{
		bNewCanUse = NewData.bUsageAllowed;
	}

	UE_MVVM_SET_PROPERTY_VALUE(SelectedItemId, NewData.ItemId);
	UE_MVVM_SET_PROPERTY_VALUE(SelectedItemName, NewData.DisplayName);
	UE_MVVM_SET_PROPERTY_VALUE(SelectedItemIcon, NewData.Icon);
	UE_MVVM_SET_PROPERTY_VALUE(Quantity, NewQuantity);
	UE_MVVM_SET_PROPERTY_VALUE(ShortcutText, NewData.ShortcutText);
	UE_MVVM_SET_PROPERTY_VALUE(bCanUse, bNewCanUse);

	const float NewRemaining = FMath::Max(0.0f, NewData.CooldownRemainingSeconds);
	// 복제 지연 등으로 남은 시간이 전체 시간보다 크게 오면 전체 시간을 남은 시간으로 맞춘다.
	const float NewDuration = FMath::Max(NewRemaining, NewData.CooldownDurationSeconds);

	if (UE_MVVM_SET_PROPERTY_VALUE(CooldownRemainingSeconds, NewRemaining))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownPercent);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownText);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownVisibility);
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(IsOnCooldown);
	}

	if (UE_MVVM_SET_PROPERTY_VALUE(CooldownDurationSeconds, NewDuration))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetCooldownPercent);
	}
}

bool UNF_ConsumableSlotViewModel::IsOnCooldown() const
{
	return CooldownRemainingSeconds > 0.0f;
}

float UNF_ConsumableSlotViewModel::GetCooldownPercent() const
{
	if (CooldownDurationSeconds <= 0.0f) { return 0.0f; }

	return FMath::Clamp(CooldownRemainingSeconds / CooldownDurationSeconds, 0.0f, 1.0f);
}

FText UNF_ConsumableSlotViewModel::GetCooldownText() const
{
	if (!IsOnCooldown()) { return FText::GetEmpty(); }

	return FText::AsNumber(FMath::CeilToInt(CooldownRemainingSeconds));
}

ESlateVisibility UNF_ConsumableSlotViewModel::GetCooldownVisibility() const
{
	if (IsOnCooldown()) { return ESlateVisibility::HitTestInvisible; }

	return ESlateVisibility::Collapsed;
}

UWorld* UNF_ConsumableSlotViewModel::ResolveTimerWorld() const
{
	if (const APlayerController* Controller = GetViewModelContext().PlayerController.Get())
	{
		return Controller->GetWorld();
	}

	if (const APawn* Pawn = GetViewModelContext().Pawn.Get())
	{
		return Pawn->GetWorld();
	}

	return nullptr;
}

void UNF_ConsumableSlotViewModel::UpdateCooldownTimer()
{
	if (!IsOnCooldown())
	{
		StopCooldownTimer();
		return;
	}

	UWorld* World = ResolveTimerWorld();
	if (!IsValid(World)) { return; }

	// 이미 같은 월드에서 돌고 있으면 그대로 둔다.
	if (TimerWorld.Get() == World && World->GetTimerManager().IsTimerActive(CooldownTimerHandle)) { return; }

	StopCooldownTimer();
	TimerWorld = World;
	World->GetTimerManager().SetTimer(
		CooldownTimerHandle,
		this,
		&ThisClass::RefreshSlot,
		CooldownRefreshInterval,
		true);
}

void UNF_ConsumableSlotViewModel::StopCooldownTimer()
{
	if (UWorld* World = TimerWorld.Get())
	{
		World->GetTimerManager().ClearTimer(CooldownTimerHandle);
	}

	CooldownTimerHandle.Invalidate();
	TimerWorld.Reset();
}
