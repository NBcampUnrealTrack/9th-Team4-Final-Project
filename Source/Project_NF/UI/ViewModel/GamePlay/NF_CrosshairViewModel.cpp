#include "UI/ViewModel/GamePlay/NF_CrosshairViewModel.h"

#include "AbilitySystemComponent.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/WidgetLayoutLibrary.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "UI/SubSystem/NF_UIManagerSubsystem.h"

void UNF_CrosshairViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();
	BindWeaponComponent();
	BindVisibilityUIManager();
}

void UNF_CrosshairViewModel::OnViewModelContextChanged()
{
	Super::OnViewModelContextChanged();
	BindWeaponComponent();
	BindVisibilityUIManager();
}

void UNF_CrosshairViewModel::OnDeinitializeViewModel()
{
	if (VisibilityUIManager.IsValid())
	{
		VisibilityUIManager->OnInteractiveScreensChanged.RemoveAll(this);
	}
	VisibilityUIManager.Reset();
	
	UnbindWeaponComponent();
	UE_MVVM_SET_PROPERTY_VALUE(ActiveCrosshairClass, TSubclassOf<UUserWidget>());
	Super::OnDeinitializeViewModel();
}

void UNF_CrosshairViewModel::BindAbilitySystemDelegates()
{
	BindGameplayTagChanged(
		NFTag_LifeState::State_Life_Dead,
		FOnGameplayEffectTagCountChanged::FDelegate::CreateUObject(this, &ThisClass::HandleDeadTagChanged));
}

void UNF_CrosshairViewModel::RefreshFromAbilitySystem()
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	const bool bMenuOpen = VisibilityUIManager.IsValid()&& VisibilityUIManager->IsCrosshairBlockingScreenOpen();

	ESlateVisibility NewVisibility = ESlateVisibility::Hidden;
	
	if (IsValid(ASC) && !bMenuOpen&& !ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead))
	{
		NewVisibility = ESlateVisibility::HitTestInvisible;
	}

	UE_MVVM_SET_PROPERTY_VALUE(CrosshairVisibility, NewVisibility);
}

void UNF_CrosshairViewModel::BindWeaponComponent()
{
	UNF_WeaponComponent* NewComponent = GetViewModelContext().WeaponComponent.Get();

	// 같은 유효한 컴포넌트면 기존 구독을 유지한다.
	if (IsValid(NewComponent) && BoundWeaponComponent.Get() == NewComponent) return;


	UnbindWeaponComponent();
	BoundWeaponComponent = NewComponent;

	if (IsValid(NewComponent))
	{
		EquippedWeaponChangedHandle =
			NewComponent->OnEquippedWeaponChanged.AddUObject(this, &ThisClass::HandleEquippedWeaponChanged);
		ZoomActiveChangedHandle =
			NewComponent->OnZoomActiveChanged.AddUObject(this, &ThisClass::HandleZoomActiveChanged);
		LocalShotFiredHandle =
			NewComponent->OnLocalShotFired.AddUObject(this, &ThisClass::HandleLocalShotFired);
	}

	// 이미 장착된 무기와 줌 상태를 반영하고, 컴포넌트가 없으면 표시를 비운다.
	RefreshCrosshair();
}

void UNF_CrosshairViewModel::UnbindWeaponComponent()
{
	UNF_WeaponComponent* Component = BoundWeaponComponent.Get();
	if (IsValid(Component))
	{
		Component->OnEquippedWeaponChanged.Remove(EquippedWeaponChangedHandle);
		Component->OnZoomActiveChanged.Remove(ZoomActiveChangedHandle);
		Component->OnLocalShotFired.Remove(LocalShotFiredHandle);
	}

	EquippedWeaponChangedHandle.Reset();
	ZoomActiveChangedHandle.Reset();
	LocalShotFiredHandle.Reset();
	BoundWeaponComponent.Reset();
}

TSubclassOf<UUserWidget> UNF_CrosshairViewModel::ResolveCrosshairClass() const
{
	UNF_WeaponComponent* Component = BoundWeaponComponent.Get();
	if (!IsValid(Component)) return {};

	ANF_WeaponBase* Weapon = Component->GetEquippedWeapon();
	if (!IsValid(Weapon)) return {};

	const UNF_WeaponDataAsset* Data = Weapon->GetWeaponData();
	if (!IsValid(Data)) return {};

	if (Component->IsZooming() && Data->ZoomMode == ENF_ZoomMode::Scope && Data->ScopeWidgetClass != nullptr)
	{
		return Data->ScopeWidgetClass;
	}

	return {};
}

void UNF_CrosshairViewModel::RefreshCrosshair()
{
	const TSubclassOf<UUserWidget> NewClass = ResolveCrosshairClass();
	UE_MVVM_SET_PROPERTY_VALUE(ActiveCrosshairClass, NewClass);
}

void UNF_CrosshairViewModel::HandleEquippedWeaponChanged(ANF_WeaponBase* /*NewWeapon*/)
{
	RefreshCrosshair();
}

void UNF_CrosshairViewModel::HandleZoomActiveChanged(bool /*bZoomActive*/)
{
	RefreshCrosshair();
}

void UNF_CrosshairViewModel::HandleLocalShotFired(ANF_WeaponBase* FiredWeapon)
{
	UNF_WeaponComponent* Component = BoundWeaponComponent.Get();
	if (!IsValid(Component) || !IsValid(FiredWeapon))return;

	// 현재 연결 대상의 장착 무기인지 다시 확인한다.
	if (Component->GetEquippedWeapon() != FiredWeapon)return;
	
	OnShotFeedbackRequested.Broadcast();
}

void UNF_CrosshairViewModel::BindVisibilityUIManager()
{
	auto* NewManager = ULocalPlayer::GetSubsystem<UNF_UIManagerSubsystem>(GetViewModelContext().LocalPlayer.Get());

	if (VisibilityUIManager.Get() != NewManager)
	{
		if (VisibilityUIManager.IsValid())
		{
			VisibilityUIManager->OnInteractiveScreensChanged.RemoveAll(this);
		}

		VisibilityUIManager = NewManager;
		if (IsValid(NewManager))
		{
			NewManager->OnInteractiveScreensChanged.AddUObject(this, &ThisClass::RefreshFromAbilitySystem);
		}
	}

	RefreshFromAbilitySystem();
}

void UNF_CrosshairViewModel::HandleDeadTagChanged(FGameplayTag Tag, int32 NewCount)
{
	RefreshFromAbilitySystem();
}

void UNF_CrosshairViewModel::RefreshShotBlockedIndicator(APlayerController* OwningPlayer)
{
	ESlateVisibility NewVisibility = ESlateVisibility::Collapsed;
	const UNF_WeaponComponent* WeaponComponent = BoundWeaponComponent.Get();

	// 기존 크로스헤어의 사망 태그 및 메뉴 표시 조건을 함께 따릅니다.
	if (CrosshairVisibility == ESlateVisibility::HitTestInvisible
		&& IsValid(OwningPlayer)
		&& OwningPlayer->IsLocalController()
		&& IsValid(WeaponComponent))
	{
		FVector BlockedLocation;
		FVector2D WidgetPosition;

		if (WeaponComponent->QueryShotObstruction(BlockedLocation)
			&& UWidgetLayoutLibrary::ProjectWorldLocationToWidgetPosition(
				OwningPlayer, BlockedLocation, WidgetPosition, true))
		{
			UE_MVVM_SET_PROPERTY_VALUE(ShotBlockedPosition, WidgetPosition);
			NewVisibility = ESlateVisibility::HitTestInvisible;
		}
	}

	UE_MVVM_SET_PROPERTY_VALUE(ShotBlockedVisibility, NewVisibility);
}
