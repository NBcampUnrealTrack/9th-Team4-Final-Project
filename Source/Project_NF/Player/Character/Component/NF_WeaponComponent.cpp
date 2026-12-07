#include "NF_WeaponComponent.h"
#include "GamePlay/Weapons/Combat/NF_WeaponZoomPresentation.h"
#include "GamePlay/Weapons/Data/NF_WeaponComponentConfigDataAsset.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Player/System/NF_PlayerActionDelegateSubsystem.h"
#include "Sound/SoundBase.h"

#include "GameFramework/Character.h"
#include "GamePlay/Weapons/WeaponBase/NF_WeaponBase.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "Common/GAS/GameplayAbility/NFGA_WeaponFire.h"
#include "Common/GAS/GameplayAbility/NFGA_WeaponZoom.h"
#include "Common/GAS/GameplayAbility/NFGA_WeaponReload.h"
#include "Components/SkeletalMeshComponent.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Weapons/Data/NF_WeaponDataAsset.h"
#include "Player/Character/NF_Player.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNF_WeaponComponent::UNF_WeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(true);
}

float UNF_WeaponComponent::CalculateYawRecoilDelta(float Step, float Limit, float RecoilMultiplier)
{
	const APawn* OwnerPawn = Cast<APawn>(GetOwner());
	if (!IsValid(OwnerPawn) || !OwnerPawn->IsLocallyControlled() ||
		!FMath::IsFinite(Step) || !FMath::IsFinite(Limit) || !FMath::IsFinite(RecoilMultiplier))
	{
		return 0.f;
	}

	const float MaxStep = FMath::Max(0.f, Step) * FMath::Max(0.f, RecoilMultiplier);
	if (!FMath::IsFinite(MaxStep) || MaxStep <= 0.f)
	{
		return 0.f;
	}

	const float MaxOffset = FMath::Max(0.f, Limit);
	// 무기 교체 등으로 한계가 줄어들어도 올바른 추첨 범위를 유지한다.
	const float BaseOffset = FMath::Clamp(CurrentRecoilYaw, -MaxOffset, MaxOffset);
	const float MinDelta = FMath::Max(-MaxStep, -MaxOffset - BaseOffset);
	const float MaxDelta = FMath::Min(MaxStep, MaxOffset - BaseOffset);
	const float NewOffset = FMath::Clamp(
		BaseOffset + FMath::FRandRange(MinDelta, MaxDelta), -MaxOffset, MaxOffset);
	const float DeltaYaw = NewOffset - CurrentRecoilYaw;
	CurrentRecoilYaw = NewOffset;
	return DeltaYaw;
}

void UNF_WeaponComponent::RemoveAppliedZoomArmLength()
{
	if (ZoomPresentation) ZoomPresentation->RemoveAppliedZoomArmLength();
}

bool UNF_WeaponComponent::IsControllingZoomSpringArm() const
{
	return ZoomPresentation && ZoomPresentation->IsControllingZoomSpringArm();
}

ENF_WeaponType UNF_WeaponComponent::GetEquippedWeaponType() const
{
	const UNF_WeaponDataAsset* WeaponData = IsValid(EquippedWeapon) ? EquippedWeapon->GetWeaponData() : nullptr;
	return IsValid(WeaponData) ? WeaponData->WeaponType : ENF_WeaponType::None;
}

FName UNF_WeaponComponent::GetEquippedWeaponSocketName() const
{
	const USceneComponent* WeaponRoot = IsValid(EquippedWeapon) ? EquippedWeapon->GetRootComponent() : nullptr;
	return IsValid(WeaponRoot) ? WeaponRoot->GetAttachSocketName() : NAME_None;
}

UStaticMeshComponent* UNF_WeaponComponent::GetEquippedWeaponMesh() const
{
	return IsValid(EquippedWeapon) ? EquippedWeapon->GetWeaponMesh() : nullptr;
}

void UNF_WeaponComponent::BeginPlay()
{
	Super::BeginPlay();

	if (IsValid(Config) == false)
		return;
	
	ZoomPresentation = NewObject<UNF_WeaponZoomPresentation>(this);
	ZoomPresentation->Initialize(*this);

	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		OwnerPawn->ReceiveControllerChangedDelegate.AddDynamic(this, &ThisClass::OnPawnControllerChanged);
	}
	RefreshHitConfirmSubscription();

	if (GetOwner()->HasAuthority() == false)
		return;
	
	if (IsValid(Config) && IsValid(EquippedWeapon) == false && Config->DefaultWeaponClass)
	{
		FActorSpawnParameters Params;
		Params.Owner = GetOwner();
		Params.Instigator = Cast<APawn>(GetOwner());

		if (ANF_WeaponBase* Weapon =
			GetWorld()->SpawnActor<ANF_WeaponBase>(
				Config->DefaultWeaponClass,
				FTransform::Identity,
				Params))
		{
			if (EquipWeapon(Weapon) == false)
			{
				Weapon->Destroy();
			}
		}
	}
}

bool UNF_WeaponComponent::EquipWeapon(ANF_WeaponBase* NewWeapon)
{
	auto* OwnerCharacter = Cast<ANF_Player>(GetOwner());
	
	if (IsValid(Config) == false || IsValid(NewWeapon) == false || IsValid(OwnerCharacter) == false)
		return false;
	
	if (OwnerCharacter->HasAuthority() == false)
		return false;
	
	if(bChangingWeapon)
		return false;
	
	if (NewWeapon->GetWorld() != GetWorld() || IsValid(OwnerCharacter->GetMesh()) ==false ||
		IsValid(NewWeapon->GetRootComponent()) == false)
		return false;

	if (NewWeapon->GetOwner() && NewWeapon->GetOwner() != OwnerCharacter)
		return false;

	if (EquippedWeapon == NewWeapon) 
		return true;

	TGuardValue<bool> ChangeGuard(bChangingWeapon, true);
	const UNF_WeaponDataAsset* WeaponData = NewWeapon->GetWeaponData();
	
	const ENF_WeaponType WeaponType = IsValid(WeaponData) ? WeaponData->WeaponType : ENF_WeaponType::None;
	// 전용 소켓이 없는 무기 종류는 기존 기본 소켓을 사용한다.
	FName WeaponSocketName = TEXT("WeaponKeepSocket");
	switch (WeaponType)
	{
	case ENF_WeaponType::AR:
		WeaponSocketName = Config->ARSocketName;
		break;
	case ENF_WeaponType::Pistol:
		WeaponSocketName = Config->PistolSocketName;
		break;
	case ENF_WeaponType::SG:
		WeaponSocketName = Config->SGSocketName;
		break;
	case ENF_WeaponType::SMG:
		WeaponSocketName = Config->SMGSocketName;
		break;
	case ENF_WeaponType::SR:
		WeaponSocketName = Config->SRSocketName;
		break;
	default:
		break;
	}
	
	if (NewWeapon->AttachToComponent(OwnerCharacter->VisualMesh,
		FAttachmentTransformRules::SnapToTargetNotIncludingScale, WeaponSocketName) == false)
		return false;

	UnequipWeaponInternal();
	NewWeapon->CancelReload();

	EquippedWeapon = NewWeapon;
	EquippedWeapon->SetOwner(OwnerCharacter);
	EquippedWeapon->SetInstigator(OwnerCharacter);
	
	//추가: 재장전 어빌리티를 입력 전에 미리 Give해서, 첫 R 입력 때 클라에 Spec이 없는 상황을 막음
	EnsureReloadAbility();
	
	EquippedWeapon->ForceNetUpdate();
	OwnerCharacter->ForceNetUpdate();
	OnEquippedWeaponChanged.Broadcast(EquippedWeapon.Get());

	return true;
}

ANF_WeaponBase* UNF_WeaponComponent::UnequipWeapon()
{
	if (IsValid(GetOwner()) == false || GetOwner()->HasAuthority() == false || bChangingWeapon)
		return nullptr;

	TGuardValue<bool> ChangeGuard(bChangingWeapon, true);
	const bool bHadWeapon = EquippedWeapon != nullptr;
	ANF_WeaponBase* OldWeapon = UnequipWeaponInternal();
	if (bHadWeapon)
	{
		OnEquippedWeaponChanged.Broadcast(nullptr);
	}
	return OldWeapon;
}

ANF_WeaponBase* UNF_WeaponComponent::UnequipWeaponInternal()
{
	CancelReload();
	StopFire();
	StopZoom();
	RestoreZoomCamera();
	
	ANF_WeaponBase* OldWeapon = nullptr;
	
	if (IsValid(EquippedWeapon))
	{
		OldWeapon = EquippedWeapon.Get();
	}
	
	EquippedWeapon = nullptr;
	
	if (OldWeapon)
	{
		OldWeapon->CancelReload();
		OldWeapon->DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
		OldWeapon->SetOwner(nullptr);
		OldWeapon->SetInstigator(nullptr);
		OldWeapon->ForceNetUpdate();
	}
	GetOwner()->ForceNetUpdate();
	return OldWeapon;
}

void UNF_WeaponComponent::RefreshWeaponDataPresentation(ANF_WeaponBase* ChangedWeapon)
{
	if (!IsValid(ChangedWeapon) || EquippedWeapon != ChangedWeapon) return;
	RestoreZoomCamera();
	SetComponentTickEnabled(bZoomActive);
}

void UNF_WeaponComponent::OnRep_EquippedWeapon()
{
	RestoreZoomCamera();
	SetComponentTickEnabled(bZoomActive);
	OnEquippedWeaponChanged.Broadcast(EquippedWeapon.Get());
}

void UNF_WeaponComponent::OnPawnControllerChanged(APawn* Pawn, AController* OldController, AController* NewController)
{
	RefreshHitConfirmSubscription();
	if (GetOwner()->HasAuthority()) StopZoom();
	RestoreZoomCamera();
	SetComponentTickEnabled(bZoomActive);
}

void UNF_WeaponComponent::RefreshHitConfirmSubscription()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	UNF_PlayerActionDelegateSubsystem* Subsystem = nullptr;
	if (IsValid(PC) && PC->IsLocalController() && GetWorld())
	{
		Subsystem = GetWorld()->GetSubsystem<UNF_PlayerActionDelegateSubsystem>();
	}

	if (Subsystem && HitConfirmSubsystem.Get() == Subsystem && HitConfirmHandle.IsValid()) return;
	RemoveHitConfirmSubscription();
	if (Subsystem)
	{
		HitConfirmSubsystem = Subsystem;
		HitConfirmHandle = Subsystem->OnWeaponHitConfirmed.AddUObject(this, &ThisClass::HandleWeaponHitConfirmed);
	}
}

void UNF_WeaponComponent::RemoveHitConfirmSubscription()
{
	if (UNF_PlayerActionDelegateSubsystem* Subsystem = HitConfirmSubsystem.Get())
	{
		Subsystem->OnWeaponHitConfirmed.Remove(HitConfirmHandle);
	}
	HitConfirmHandle.Reset();
	HitConfirmSubsystem.Reset();
}

void UNF_WeaponComponent::HandleWeaponHitConfirmed()
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* PC = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (!IsValid(PC) || !PC->IsLocalController()) return;

	const UNF_WeaponDataAsset* WeaponData = IsValid(EquippedWeapon) ? EquippedWeapon->GetWeaponData() : nullptr;
	if (!IsValid(WeaponData) || !IsValid(WeaponData->HitSound)) return;

	if (UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(this))
	{
		Audio->PlaySFX(WeaponData->HitSound.Get());
	}
}

void UNF_WeaponComponent::StartFire()
{
	if (GetOwner()->HasAuthority() == false)
	{
		bFireInputHeld = true;
		ServerStartFire();
		return;
	}

	if (bChangingWeapon || !IsValid(EquippedWeapon)) return;
	
	// 빠르게 재클릭해도 RPM 제한 유지
	if (bFireInputHeld) return;
	
	bFireInputHeld = true;
	
	if (EnsureFireAbility()) 
		FireASC->TryActivateAbility(FireAbilityHandle);
}

void UNF_WeaponComponent::StopFire()
{
	if (GetOwner()->HasAuthority() == false)
	{
		bFireInputHeld = false;
		ServerStopFire();
		return;
	}
	
	bFireInputHeld = false;
	// 입력을 놓아도 시작한 점사의 남은 탄은 발사한다.
	if (IsValid(EquippedWeapon) && EquippedWeapon->HasPendingShots())
	{
		return;
	}
	
	if (FireASC.IsValid() && FireAbilityHandle.IsValid())
	{
		FireASC->CancelAbilityHandle(FireAbilityHandle);
	}
}

void UNF_WeaponComponent::Reload()
{
	if (GetOwner()->HasAuthority() == false)
	{
		ServerReload();
		return;
	}

	if (bChangingWeapon || IsValid(EquippedWeapon) == false)
		return;

	if (EnsureReloadAbility())
	{
		ReloadASC->TryActivateAbility(ReloadAbilityHandle);
	}
}

void UNF_WeaponComponent::CancelReload()
{
	if (GetOwner()->HasAuthority() == false)
		return;
	
	if (ReloadASC.IsValid() && ReloadAbilityHandle.IsValid())
		ReloadASC->CancelAbilityHandle(ReloadAbilityHandle);
}

bool UNF_WeaponComponent::EnsureReloadAbility()
{
	if (IsValid(Config) == false)
		return false;

	if (ReloadASC.IsValid() && ReloadASC->GetAvatarActor() == GetOwner() &&
		ReloadASC->FindAbilitySpecFromHandle(ReloadAbilityHandle)) return true;

	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	if (ASC == nullptr || ASC->GetAvatarActor() != GetOwner() || Config->ReloadAbilityClass == nullptr)
		return false;

	if (ReloadASC.IsValid() && ReloadAbilityHandle.IsValid())
		ReloadASC->ClearAbility(ReloadAbilityHandle);
	
	ReloadASC = ASC;
	ReloadAbilityHandle = ASC->GiveAbility(FGameplayAbilitySpec(Config->ReloadAbilityClass, 1, INDEX_NONE, this));
	return ReloadAbilityHandle.IsValid();
}

bool UNF_WeaponComponent::EnsureFireAbility()
{
	if (IsValid(Config) == false)
		return false;

	if (FireASC.IsValid() && FireASC->GetAvatarActor() == GetOwner() &&
		FireASC->FindAbilitySpecFromHandle(FireAbilityHandle)) return true;
	
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	
	if (ASC == nullptr || ASC->GetAvatarActor() != GetOwner() || Config->FireAbilityClass == nullptr)
	{
		return false;
	}
	
	FireASC = ASC;
	FireAbilityHandle = ASC->GiveAbility(FGameplayAbilitySpec(Config->FireAbilityClass, 1, INDEX_NONE, this));
	return FireAbilityHandle.IsValid();
}

void UNF_WeaponComponent::ServerStartFire_Implementation() { StartFire(); }
void UNF_WeaponComponent::ServerStopFire_Implementation() { StopFire(); }
void UNF_WeaponComponent::ServerReload_Implementation() { Reload(); }

void UNF_WeaponComponent::ToggleZoom()
{
	if (GetOwner()->HasAuthority() == false)
	{
		ServerToggleZoom();
		return;
	}

	if (bZoomActive)
	{
		StopZoom();
	}
	else
	{
		StartZoom();
	}
}

bool UNF_WeaponComponent::CanZoom() const
{
	const UNF_WeaponDataAsset* Data = IsValid(EquippedWeapon) ? EquippedWeapon->GetWeaponData() : nullptr;
	return !bChangingWeapon && IsValid(Data) && Data->ZoomMode != ENF_ZoomMode::None;
}

float UNF_WeaponComponent::GetZoomSensitivityMultiplier() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn || !Pawn->IsLocallyControlled() || !bZoomActive || !CanZoom()) return 1.f;
	return FMath::Clamp(EquippedWeapon->GetWeaponData()->ZoomSensitivityMultiplier, 0.01f, 1.f);
}

void UNF_WeaponComponent::StartZoom()
{
	if (GetOwner()->HasAuthority() == false)
	{
		ServerStartZoom();
		return;
	}
	
	if (CanZoom() == false || bZoomActive)
		return;
	
	if (EnsureZoomAbility())
		ZoomASC->TryActivateAbility(ZoomAbilityHandle);
}

void UNF_WeaponComponent::StopZoom()
{
	if (GetOwner()->HasAuthority() == false)
	{
		ServerStopZoom();
		return;
	}
	
	if (ZoomASC.IsValid() && ZoomAbilityHandle.IsValid())
	{
		ZoomASC->CancelAbilityHandle(ZoomAbilityHandle);
	}
	
	SetZoomActive(false);
}

bool UNF_WeaponComponent::EnsureZoomAbility()
{
	if (IsValid(Config) == false)
		return false;

	if (ZoomASC.IsValid() && ZoomASC->GetAvatarActor() == GetOwner() &&
		ZoomASC->FindAbilitySpecFromHandle(ZoomAbilityHandle)) return true;

	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(GetOwner());
	
	if (ASC == nullptr || ASC->GetAvatarActor() != GetOwner() || Config->ZoomAbilityClass == nullptr)
		return false;
	
	if (ZoomASC.IsValid() && ZoomAbilityHandle.IsValid())
		ZoomASC->ClearAbility(ZoomAbilityHandle);
	
	ZoomASC = ASC;
	ZoomAbilityHandle = ASC->GiveAbility(FGameplayAbilitySpec(Config->ZoomAbilityClass, 1, INDEX_NONE, this));
	
	return ZoomAbilityHandle.IsValid();
}

void UNF_WeaponComponent::SetZoomActive(bool bActive)
{
	if (bZoomActive == bActive) return;
	bZoomActive = bActive;
	OnRep_ZoomActive();
	GetOwner()->ForceNetUpdate();
}

void UNF_WeaponComponent::OnRep_ZoomActive()
{
	UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(Cast<ACharacter>(GetOwner()), bZoomActive);
	if (!bZoomActive && ZoomPresentation) ZoomPresentation->ExitScope();
	SetComponentTickEnabled(true);
	OnZoomActiveChanged.Broadcast(bZoomActive);
}

void UNF_WeaponComponent::RestoreZoomCamera()
{
	if (ZoomPresentation) ZoomPresentation->Restore();
}

void UNF_WeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	if (GetOwner()->HasAuthority() && bZoomActive && !CanZoom())
		StopZoom();

	const bool bPresentationNeedsTick = ZoomPresentation && ZoomPresentation->Update(*this, DeltaTime);
	SetComponentTickEnabled(bPresentationNeedsTick || (GetOwner()->HasAuthority() && bZoomActive));
}

void UNF_WeaponComponent::ServerToggleZoom_Implementation() { ToggleZoom(); }
void UNF_WeaponComponent::ServerStartZoom_Implementation() { StartZoom(); }
void UNF_WeaponComponent::ServerStopZoom_Implementation() { StopZoom(); }

void UNF_WeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	RemoveHitConfirmSubscription();
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		OwnerPawn->ReceiveControllerChangedDelegate.RemoveDynamic(this, &ThisClass::OnPawnControllerChanged);
	}

	if (GetOwner()->HasAuthority())
	{
		CancelReload();
		if (ReloadASC.IsValid() && ReloadAbilityHandle.IsValid()) ReloadASC->ClearAbility(ReloadAbilityHandle);
		StopZoom();
		if (ZoomASC.IsValid() && ZoomAbilityHandle.IsValid()) ZoomASC->ClearAbility(ZoomAbilityHandle);
	}
	RestoreZoomCamera();

	if (GetOwner()->HasAuthority() && FireASC.IsValid())
	{
		StopFire();
		if (FireAbilityHandle.IsValid()) FireASC->ClearAbility(FireAbilityHandle);
	}
	
	Super::EndPlay(EndPlayReason);
}

void UNF_WeaponComponent::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_WeaponComponent, EquippedWeapon);
	DOREPLIFETIME(UNF_WeaponComponent, bZoomActive);
}

bool UNF_WeaponComponent::QueryShotObstruction(FVector& BlockedLocation) const
{
	BlockedLocation = FVector::ZeroVector;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!bZoomActive || !Pawn || !Pawn->IsLocallyControlled() || !IsValid(EquippedWeapon))
		return false;
	return EquippedWeapon->QueryShotObstruction(BlockedLocation);
}
