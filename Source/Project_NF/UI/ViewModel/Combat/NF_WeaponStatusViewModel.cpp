#include "NF_WeaponStatusViewModel.h"

#include "AbilitySystemComponent.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Common/Component/NF_InteractionPopUpComponent.h"
#include "GamePlay/Weapons/WeaponBase/NF_WeaponBase.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "GamePlay/Weapons/Data/NF_WeaponDataAsset.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "UI/Data/DataAsset/NF_WeaponUIDataAsset.h"

namespace
{
	FText GetWeaponTypeText(ENF_WeaponType WeaponType)
	{
		switch (WeaponType)
		{
		case ENF_WeaponType::AR:
			return NSLOCTEXT("NFHUD", "WeaponAR", "돌격소총");
		case ENF_WeaponType::Pistol:
			return NSLOCTEXT("NFHUD", "WeaponPistol", "권총");
		case ENF_WeaponType::SG:
			return NSLOCTEXT("NFHUD", "WeaponSG", "산탄총");
		case ENF_WeaponType::SMG:
			return NSLOCTEXT("NFHUD", "WeaponSMG", "기관단총");
		case ENF_WeaponType::SR:
			return NSLOCTEXT("NFHUD", "WeaponSR", "저격소총");
		default:
			return NSLOCTEXT("NFHUD", "WeaponUnknown", "무기");
		}
	}
}

void UNF_WeaponStatusViewModel::OnInitializeViewModel()
{
	Super::OnInitializeViewModel();
	BindWeaponComponent();
	RefreshReloadPopUp();
}

void UNF_WeaponStatusViewModel::OnViewModelContextChanged()
{
	HideReloadPopUp();
	Super::OnViewModelContextChanged();
	BindWeaponComponent();
	RefreshReloadPopUp();
}

void UNF_WeaponStatusViewModel::OnDeinitializeViewModel()
{
	UnbindWeaponComponent();
	Super::OnDeinitializeViewModel();
}

void UNF_WeaponStatusViewModel::BindWeaponComponent()
{
	UNF_WeaponComponent* NewComponent = GetViewModelContext().WeaponComponent.Get();

	// 같은 유효한 컴포넌트면 기존 구독을 유지한다.
	if (IsValid(NewComponent) && BoundWeaponComponent.Get() == NewComponent)
	{
		return;
	}

	// 이전 컴포넌트와 무기의 구독을 해제하고 표시 정보를 비운다.
	UnbindWeaponComponent();
	if (!IsValid(NewComponent))
	{
		return;
	}

	BoundWeaponComponent = NewComponent;
	NewComponent->OnEquippedWeaponChanged.AddUObject(this, &ThisClass::HandleEquippedWeaponChanged);
	// HUD 생성 전에 이미 장착된 무기도 현재값으로 복원한다.
	SetObservedWeapon(NewComponent->GetEquippedWeapon());
}

void UNF_WeaponStatusViewModel::UnbindWeaponComponent()
{
	UNF_WeaponComponent* Component = BoundWeaponComponent.Get();
	if (IsValid(Component))
	{
		Component->OnEquippedWeaponChanged.RemoveAll(this);
	}

	BoundWeaponComponent.Reset();
	UnbindWeapon();
	ClearWeapon();
}

void UNF_WeaponStatusViewModel::SetObservedWeapon(ANF_WeaponBase* NewWeapon)
{
	UnbindWeapon();
	if (!IsValid(NewWeapon))
	{
		ClearWeapon();
		return;
	}

	BoundWeapon = NewWeapon;
	NewWeapon->OnCurrentAmmoChanged.AddUObject(this, &ThisClass::HandleCurrentAmmoChanged);
	NewWeapon->OnWeaponDataChanged.AddUObject(this, &ThisClass::HandleWeaponDataChanged);
	RefreshWeapon();
}

void UNF_WeaponStatusViewModel::UnbindWeapon()
{
	HideReloadPopUp();
	ANF_WeaponBase* Weapon = BoundWeapon.Get();
	if (IsValid(Weapon))
	{
		Weapon->OnCurrentAmmoChanged.RemoveAll(this);
		Weapon->OnWeaponDataChanged.RemoveAll(this);
	}

	BoundWeapon.Reset();
}

void UNF_WeaponStatusViewModel::HandleEquippedWeaponChanged(ANF_WeaponBase* NewWeapon)
{
	SetObservedWeapon(NewWeapon);
}

void UNF_WeaponStatusViewModel::HandleCurrentAmmoChanged(int32)
{
	RefreshWeapon();
}

void UNF_WeaponStatusViewModel::RefreshWeapon()
{
	ANF_WeaponBase* Weapon = BoundWeapon.Get();
	if (!IsValid(Weapon))
	{
		ClearWeapon();
		return;
	}

	const UNF_WeaponDataAsset* Data = Weapon->GetWeaponData();
	if (!IsValid(Data))
	{
		ClearWeapon();
		return;
	}

	UE_MVVM_SET_PROPERTY_VALUE(WeaponName, GetWeaponTypeText(Data->WeaponType));
	if (UE_MVVM_SET_PROPERTY_VALUE(MagazineAmmo, FMath::Max(0, Weapon->GetCurrentAmmo())))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMagazineAmmoText);
	}
	if (UE_MVVM_SET_PROPERTY_VALUE(MagazineSize, FMath::Max(0, Data->MagazineSize)))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMagazineSizeText);
	}
	UE_MVVM_SET_PROPERTY_VALUE(bHasWeapon, true);

	UTexture2D* NewSilhouette = nullptr;
	if (IsValid(WeaponUIData))
	{
		if (const TObjectPtr<UTexture2D>* Found = WeaponUIData->WeaponSilhouettes.Find(Data->WeaponType))
		{
			NewSilhouette = Found->Get();
		}
	}
	SetWeaponSilhouette(NewSilhouette);

	if (!IsValid(WeaponUIData))
	{
		RefreshReloadPopUp();
		return;
	}

	const float LowAmmoThreshold = WeaponUIData->LowAmmoThreshold;
	const bool bNewLowAmmo = bHasWeapon && MagazineSize > 0
		&& static_cast<double>(MagazineAmmo) <= static_cast<double>(MagazineSize) * LowAmmoThreshold;
	if (UE_MVVM_SET_PROPERTY_VALUE(bLowAmmo, bNewLowAmmo))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMagazineAmmoColor);
	}

	RefreshReloadPopUp();
}

void UNF_WeaponStatusViewModel::ClearWeapon()
{
	HideReloadPopUp();
	UE_MVVM_SET_PROPERTY_VALUE(bHasWeapon, false);
	SetWeaponSilhouette(nullptr);
	UE_MVVM_SET_PROPERTY_VALUE(WeaponName, NSLOCTEXT("NFHUD", "NoWeapon", "무기 없음"));
	if (UE_MVVM_SET_PROPERTY_VALUE(MagazineAmmo, 0))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMagazineAmmoText);
	}
	if (UE_MVVM_SET_PROPERTY_VALUE(MagazineSize, 0))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMagazineSizeText);
	}
	if (UE_MVVM_SET_PROPERTY_VALUE(bLowAmmo, false))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMagazineAmmoColor);
	}
}

void UNF_WeaponStatusViewModel::BindAbilitySystemDelegates()
{
	Super::BindAbilitySystemDelegates();

	const auto Delegate = FOnGameplayEffectTagCountChanged::FDelegate::CreateUObject(
		this, &ThisClass::HandleReloadPromptTagChanged);

	BindGameplayTagChanged(NFTag_Player::Player_State_Reload, Delegate);
	BindGameplayTagChanged(NFTag_LifeState::State_Life_Dead, Delegate);
	BindGameplayTagChanged(NFTag_Player::Player_State_Death, Delegate);
}

void UNF_WeaponStatusViewModel::RefreshFromAbilitySystem()
{
	Super::RefreshFromAbilitySystem();
	RefreshReloadPopUp();
}

void UNF_WeaponStatusViewModel::HandleReloadPromptTagChanged(
	FGameplayTag /*Tag*/, int32 /*NewCount*/)
{
	RefreshReloadPopUp();
}

void UNF_WeaponStatusViewModel::HandleWeaponDataChanged()
{
	RefreshWeapon();
}

bool UNF_WeaponStatusViewModel::ShouldShowReloadPopUp() const
{
	APlayerController* Controller = GetViewModelContext().PlayerController.Get();
	if (!IsValid(Controller) || !Controller->IsLocalController())
	{
		return false;
	}

	const UWorld* World = Controller->GetWorld();
	if (!IsValid(World) || World->GetNetMode() == NM_DedicatedServer)
	{
		return false;
	}

	ANF_WeaponBase* Weapon = BoundWeapon.Get();
	UNF_WeaponComponent* Component = BoundWeaponComponent.Get();
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (!IsValid(Weapon) || !IsValid(Component) || !IsValid(ASC))
	{
		return false;
	}

	// 컨텍스트 교체 도중 이전 Pawn의 무기를 표시하지 않는다.
	if (Component != GetViewModelContext().WeaponComponent.Get()
		|| Component->GetEquippedWeapon() != Weapon)
	{
		return false;
	}

	const UNF_WeaponDataAsset* Data = Weapon->GetWeaponData();
	if (!IsValid(Data) || Data->MagazineSize <= 0 || Weapon->GetCurrentAmmo() > 0)
	{
		return false;
	}

	// bIsReloading은 별도 변경 알림이 없으므로 UI는 GAS 태그를 구독한다.
	if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Reload)
		|| ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)
		|| ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death))
	{
		return false;
	}

	return true;
}

void UNF_WeaponStatusViewModel::RefreshReloadPopUp()
{
	if (!ShouldShowReloadPopUp())
	{
		HideReloadPopUp();
		return;
	}

	ANF_WeaponBase* Weapon = BoundWeapon.Get();
	APlayerController* Controller = GetViewModelContext().PlayerController.Get();
	UNF_InteractionPopUpComponent* PopUp = Weapon->GetReloadPopUpComponent();
	if (!IsValid(PopUp))
	{
		HideReloadPopUp();
		return;
	}

	if (ShownReloadPopUp.Get() == PopUp
		&& ShownReloadController.Get() == Controller
		&& PopUp->IsVisible())
	{
		return;
	}

	HideReloadPopUp();
	PopUp->ShowPopUp(Controller);
	if (PopUp->IsVisible())
	{
		ShownReloadPopUp = PopUp;
		ShownReloadController = Controller;
	}
}

void UNF_WeaponStatusViewModel::HideReloadPopUp()
{
	UNF_InteractionPopUpComponent* PopUp = ShownReloadPopUp.Get();
	APlayerController* Controller = ShownReloadController.Get();
	if (IsValid(PopUp))
	{
		if (IsValid(Controller))
		{
			PopUp->HidePopUp(Controller);
		}
		else
		{
			PopUp->SetVisibility(false);
		}
	}

	ShownReloadPopUp.Reset();
	ShownReloadController.Reset();
}

void UNF_WeaponStatusViewModel::SetWeaponSilhouette(UTexture2D* NewSilhouette)
{
	if (UE_MVVM_SET_PROPERTY_VALUE(WeaponSilhouette, NewSilhouette))
	{
		UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetWeaponSilhouetteVisibility);
	}
}

ESlateVisibility UNF_WeaponStatusViewModel::GetWeaponSilhouetteVisibility() const
{
	return IsValid(WeaponSilhouette) ? ESlateVisibility::HitTestInvisible : ESlateVisibility::Hidden;
}

FText UNF_WeaponStatusViewModel::GetMagazineAmmoText() const
{
	return FText::AsNumber(FMath::Max(0, MagazineAmmo));
}

FText UNF_WeaponStatusViewModel::GetMagazineSizeText() const
{
	return FText::AsNumber(FMath::Max(0, MagazineSize));
}

FSlateColor UNF_WeaponStatusViewModel::GetMagazineAmmoColor() const
{
	checkf(IsValid(WeaponUIData),
		TEXT("[NF HUD] 잔탄 색상 조회 전에 유효한 WeaponUIData를 지정해야 합니다."));

	if (bLowAmmo)
	{
		return FSlateColor(WeaponUIData->LowAmmoColor);
	}

	return FSlateColor(WeaponUIData->NormalAmmoColor);
}

void UNF_WeaponStatusViewModel::SetUIData(UNF_WeaponUIDataAsset* NewData)
{
	if (!IsValid(NewData))
	{
		UE_LOG(LogTemp, Error, TEXT("[NF HUD] SetUIData에 유효한 NF_WeaponUIDataAsset이 필요합니다."));
		return;
	}

	WeaponUIData = NewData;
	RefreshWeapon();
	UE_MVVM_BROADCAST_FIELD_VALUE_CHANGED(GetMagazineAmmoColor);
}
