#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponentConfigDataAsset.h"

#include "GameFramework/Character.h"
#include "GameFramework/SpringArmComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/MeshComponent.h"
#include "Engine/World.h"
#include "GAS/Abilities/NFGA_WeaponFire.h"
#include "GAS/Abilities/NFGA_WeaponZoom.h"
#include "GAS/Abilities/NFGA_WeaponReload.h"
#include "Camera/CameraComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "Net/UnrealNetwork.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "Player/Character/NF_Player.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

UNF_WeaponComponent::UNF_WeaponComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
	SetIsReplicatedByDefault(true);
}

void UNF_WeaponComponent::RemoveAppliedZoomArmLength()
{
	if (IsValid(ZoomSpringArmComponent))
		ZoomSpringArmComponent->TargetArmLength -= AppliedZoomArmLengthOffset;
	AppliedZoomArmLengthOffset = 0.f;
}

bool UNF_WeaponComponent::IsControllingZoomSpringArm() const
{
	return bControllingZoomSpringArm && IsValid(ZoomSpringArmComponent);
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

	ZoomSpringArmComponent = GetOwner()->FindComponentByClass<USpringArmComponent>();
	ZoomCameraComponent = GetOwner()->FindComponentByClass<UCameraComponent>();
	// 기본 거리와 줌 보정이 합쳐진 뒤 스프링 암이 카메라 위치를 계산한다.
	if (IsValid(ZoomSpringArmComponent))
		ZoomSpringArmComponent->AddTickPrerequisiteComponent(this);
	
	if (APawn* OwnerPawn = Cast<APawn>(GetOwner()))
	{
		OwnerPawn->ReceiveControllerChangedDelegate.AddDynamic(this, &ThisClass::OnPawnControllerChanged);
	}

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
	if (GetOwner()->HasAuthority()) StopZoom();
	RestoreZoomCamera();
	SetComponentTickEnabled(bZoomActive);
}

void UNF_WeaponComponent::StartFire()
{
	if (GetOwner()->HasAuthority() == false)
	{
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
		ServerStopFire();
		return;
	}
	
	bFireInputHeld = false;
	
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
	if (bZoomActive) bScopeExitAimPending = false;
	else
	{
		BeginScopeExitAimCorrection();
		UpdateScopeCameraAttachment(false);
		UpdateScopedMeshes(false);
		bScopeViewActive = false;
	}
	SetComponentTickEnabled(true);
	OnZoomActiveChanged.Broadcast(bZoomActive);
}

void UNF_WeaponComponent::UpdateScopedMeshes(bool bHide)
{
	if (bHide == false)
	{
		for (const auto& Mesh : HiddenScopeMeshes)
		{
			if (Mesh.IsValid()) Mesh->SetHiddenInGame(false);
		}
		HiddenScopeMeshes.Reset();
		return;
	}

	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (Pawn == nullptr || Pawn->IsLocallyControlled() == false) return;
	for (AActor* Actor : {GetOwner(), static_cast<AActor*>(EquippedWeapon.Get())})
	{
		if (IsValid(Actor) == false) continue;
		TInlineComponentArray<UMeshComponent*> Meshes(Actor);
		for (UMeshComponent* Mesh : Meshes)
		{
			if (!Mesh->bHiddenInGame)
			{
				HiddenScopeMeshes.Add(Mesh);
				Mesh->SetHiddenInGame(true);
			}
		}
	}
}

void UNF_WeaponComponent::UpdateScopeCameraAttachment(bool bAttach)
{
	if (bAttach == false)
	{
		if (bScopeCameraAttached && bControllingZoomCamera && IsValid(ZoomCameraComponent))
		{
			if (OriginalCameraParent.IsValid())
			{
				ZoomCameraComponent->AttachToComponent(OriginalCameraParent.Get(), FAttachmentTransformRules::KeepWorldTransform, OriginalCameraSocket);
			}
			else
			{
				ZoomCameraComponent->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			}
			ZoomCameraComponent->SetAbsolute(bOriginalAbsoluteLocation, bOriginalAbsoluteRotation, bOriginalAbsoluteScale);
			if (OriginalCameraParent.IsValid()) ZoomCameraComponent->SetRelativeTransform(OriginalCameraTransform);
			ZoomCameraComponent->bUsePawnControlRotation = bOriginalUsePawnControlRotation;
		}
		ScopeCameraWorldOffset = FVector::ZeroVector;
		OriginalCameraParent.Reset();
		bScopeCameraAttached = false;
		return;
	}

	if (bScopeCameraAttached)
	{
		if (bControllingZoomCamera && IsValid(ZoomCameraComponent))
			ZoomCameraComponent->SetWorldLocation(GetOwner()->GetActorLocation() + ScopeCameraWorldOffset);
		return;
	}
	if (!bControllingZoomCamera || !IsValid(ZoomCameraComponent) || !IsValid(EquippedWeapon)) return;
	UStaticMeshComponent* Mesh = EquippedWeapon->GetWeaponMesh();
	const FName Socket = EquippedWeapon->GetScopeSocketName();
	if (!IsValid(Mesh) || !Mesh->DoesSocketExist(Socket)) return;

	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const UNF_WeaponDataAsset* WeaponData = EquippedWeapon->GetWeaponData();
	if (!Controller || !Controller->IsLocalController() || !IsValid(WeaponData) || !GetWorld()) return;
	
	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * FMath::Max(WeaponData->AimTraceDistance, 1.f);
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ScopeEntryAim), false, GetOwner());
	TraceParams.AddIgnoredActor(EquippedWeapon.Get());
	FHitResult AimHit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(
		AimHit, ViewLocation, TraceEnd, ECC_Visibility, TraceParams);
	const FVector ScopeAimPoint = bHit && !AimHit.bStartPenetrating ? AimHit.ImpactPoint : TraceEnd;
	const FVector ScopeLocation = Mesh->GetSocketLocation(Socket);

	OriginalCameraParent = ZoomCameraComponent->GetAttachParent();
	OriginalCameraSocket = ZoomCameraComponent->GetAttachSocketName();
	OriginalCameraTransform = ZoomCameraComponent->GetRelativeTransform();
	bOriginalAbsoluteLocation = ZoomCameraComponent->IsUsingAbsoluteLocation();
	bOriginalAbsoluteRotation = ZoomCameraComponent->IsUsingAbsoluteRotation();
	bOriginalAbsoluteScale = ZoomCameraComponent->IsUsingAbsoluteScale();
	bOriginalUsePawnControlRotation = ZoomCameraComponent->bUsePawnControlRotation;
	if (!ZoomCameraComponent->AttachToComponent(GetOwner()->GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform)) return;
	
	ScopeCameraWorldOffset = ScopeLocation - GetOwner()->GetActorLocation();
	ZoomCameraComponent->SetAbsolute(true, true, true);
	ZoomCameraComponent->SetWorldLocation(ScopeLocation);
	ZoomCameraComponent->bUsePawnControlRotation = true;
	if (!ScopeLocation.Equals(ScopeAimPoint, KINDA_SMALL_NUMBER))
	{
		const FRotator ScopeRotation = UKismetMathLibrary::FindLookAtRotation(ScopeLocation, ScopeAimPoint);

		Controller->SetControlRotation(ScopeRotation);
		ZoomCameraComponent->SetWorldRotation(ScopeRotation);
	}
	bScopeCameraAttached = true;
}

void UNF_WeaponComponent::BeginScopeExitAimCorrection()
{
	bScopeExitAimPending = false;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	const APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	const UNF_WeaponDataAsset* Data = PresentedZoomWeapon.IsValid() ? PresentedZoomWeapon->GetWeaponData() : nullptr;
	if (!bScopeCameraAttached || !bControllingZoomCamera || !IsValid(ZoomCameraComponent) || !ZoomCameraComponent->IsActive() ||
		!Controller || !Controller->IsLocalController() || !IsValid(Data) || !GetWorld()) return;

	// Capture the scoped view before restoring the third-person camera attachment.
	FVector ViewLocation;
	FRotator ViewRotation;
	Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	const FVector TraceEnd = ViewLocation + ViewRotation.Vector() * FMath::Max(Data->AimTraceDistance, 1.f);
	FCollisionQueryParams TraceParams(SCENE_QUERY_STAT(ScopeExitAim), false, GetOwner());
	TraceParams.AddIgnoredActor(PresentedZoomWeapon.Get());
	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TraceEnd, ECC_Visibility, TraceParams);
	ScopeExitAimPoint = bHit && !Hit.bStartPenetrating ? Hit.ImpactPoint : TraceEnd;
	ScopeExitLastControlRotation = Controller->GetControlRotation();
	ScopeExitAimTimeRemaining = 0.3f;
	ScopeExitAimStableFrames = 0;
	bScopeExitAimPending = true;
}

void UNF_WeaponComponent::UpdateScopeExitAimCorrection(float DeltaTime)
{
	if (!bScopeExitAimPending) return;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	APlayerController* Controller = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (bZoomActive || bScopeCameraAttached || !bControllingZoomCamera || !IsValid(ZoomCameraComponent) || !ZoomCameraComponent->IsActive() ||
		!Controller || !Controller->IsLocalController() ||
		!Controller->GetControlRotation().Equals(ScopeExitLastControlRotation, 0.001f))
	{
		// New player input (or another system changing control rotation) takes priority.
		bScopeExitAimPending = false;
		return;
	}

	ScopeExitAimTimeRemaining -= DeltaTime;
	const FVector CameraLocation = ZoomCameraComponent->GetComponentLocation();
	if (ScopeExitAimTimeRemaining <= 0.f || CameraLocation.Equals(ScopeExitAimPoint, KINDA_SMALL_NUMBER))
	{
		bScopeExitAimPending = false;
		return;
	}

	const FRotator DesiredRotation = UKismetMathLibrary::FindLookAtRotation(CameraLocation, ScopeExitAimPoint);
	const FRotator Correction = (DesiredRotation - ZoomCameraComponent->GetComponentRotation()).GetNormalized();
	ScopeExitAimStableFrames = Correction.Equals(FRotator::ZeroRotator, 0.01f) ? ScopeExitAimStableFrames + 1 : 0;
	if (ScopeExitAimStableFrames >= 2)
	{
		bScopeExitAimPending = false;
		return;
	}

	// Preserve the camera's original relative rotation. Let the spring arm consume control
	// rotation naturally; the next tick corrects any position change caused by that rotation.
	ScopeExitLastControlRotation = (Controller->GetControlRotation() + Correction).GetNormalized();
	Controller->SetControlRotation(ScopeExitLastControlRotation);
}

void UNF_WeaponComponent::RestoreZoomCamera()
{
	bScopeExitAimPending = false;
	UpdateScopeCameraAttachment(false);
	UpdateScopedMeshes(false);
	if (bControllingZoomCamera && IsValid(ZoomCameraComponent)) ZoomCameraComponent->SetFieldOfView(UnzoomedFieldOfView);
	if (IsControllingZoomSpringArm())
	{
		RemoveAppliedZoomArmLength();
		ZoomSpringArmComponent->SocketOffset -= CurrentZoomSocketOffset;
	}
	AppliedZoomArmLengthOffset = 0.f;
	CurrentZoomArmLengthOffset = 0.f;
	CurrentZoomSocketOffset = FVector::ZeroVector;
	bControllingZoomSpringArm = false;
	bControllingZoomCamera = false;
	PresentedZoomWeapon.Reset();
	bScopeViewActive = false;
}

void UNF_WeaponComponent::TickComponent(float DeltaTime, ELevelTick TickType,
	FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	
	if (GetOwner()->HasAuthority() && bZoomActive && !CanZoom())
		StopZoom();

	const APawn* Pawn = Cast<APawn>(GetOwner());
	
	if (Pawn == nullptr || Pawn->IsLocallyControlled() == false)
	{
		RestoreZoomCamera();
		SetComponentTickEnabled(GetOwner()->HasAuthority() && bZoomActive);
		return;
	}

	if (bControllingZoomCamera && (!IsValid(ZoomCameraComponent) || !ZoomCameraComponent->IsActive() ||
		PresentedZoomWeapon.Get() != EquippedWeapon.Get()))
		RestoreZoomCamera();

	const bool bApplyZoom = bZoomActive && CanZoom();
	const UNF_WeaponDataAsset* ZoomData = bApplyZoom ? EquippedWeapon->GetWeaponData() : nullptr;
	
	if (!bControllingZoomCamera && bApplyZoom && IsValid(ZoomCameraComponent) && ZoomCameraComponent->IsActive())
	{
		UnzoomedFieldOfView = ZoomCameraComponent->FieldOfView;
		PresentedZoomWeapon = EquippedWeapon;
		bControllingZoomCamera = true;
	}
	
	if (bControllingZoomCamera && IsValid(ZoomCameraComponent))
	{
		if (ZoomData) ActiveZoomInterpSpeed = FMath::Max(0.f, ZoomData->ZoomInterpSpeed);
		const bool bUseScope = ZoomData && ZoomData->ZoomMode == ENF_ZoomMode::Scope;
		const bool bShowScope = bUseScope && (bScopeViewActive ||
			UUpperBodyLayerLibrary::IsUpperBodyAimReady(Cast<ACharacter>(GetOwner())));
		UpdateScopeCameraAttachment(bShowScope && ZoomData->bAttachScopeCameraToMuzzle);
		UpdateScopeExitAimCorrection(DeltaTime);
		UpdateScopedMeshes(bShowScope && ZoomData->bHideMeshesWhileScoped);
		bScopeViewActive = bShowScope;
		const float TargetFOV = bApplyZoom && (!bUseScope || bShowScope)
			? FMath::Min(UnzoomedFieldOfView, FMath::Clamp(ZoomData->ZoomFieldOfView, 5.f, 170.f))
			: UnzoomedFieldOfView;
		
		ZoomCameraComponent->SetFieldOfView(FMath::FInterpTo(ZoomCameraComponent->FieldOfView, TargetFOV, DeltaTime, ActiveZoomInterpSpeed));

		const bool bApplySpringArmZoom = ZoomData && ZoomData->ZoomMode == ENF_ZoomMode::Aim &&
			ZoomData->bOverrideZoomSpringArm;
		if (bApplySpringArmZoom && !bControllingZoomSpringArm && IsValid(ZoomSpringArmComponent))
		{
			bControllingZoomSpringArm = true;
		}

		bool bSpringArmRestored = true;
		if (IsControllingZoomSpringArm())
		{
			const float TargetArmLengthOffset = bApplySpringArmZoom
				? ZoomData->ZoomTargetArmLength : 0.f;
			const FVector TargetSocketOffset = bApplySpringArmZoom
				? ZoomData->ZoomSocketOffset : FVector::ZeroVector;
			RemoveAppliedZoomArmLength();
			ZoomSpringArmComponent->SocketOffset -= CurrentZoomSocketOffset;
			CurrentZoomArmLengthOffset = FMath::FInterpTo(
				CurrentZoomArmLengthOffset, TargetArmLengthOffset, DeltaTime, ActiveZoomInterpSpeed);
			CurrentZoomSocketOffset = FMath::VInterpTo(
				CurrentZoomSocketOffset, TargetSocketOffset, DeltaTime, ActiveZoomInterpSpeed);
			// 실제 적용량을 저장해야 0으로 제한된 거리도 정확히 복원할 수 있다.
			const float BaseArmLength = ZoomSpringArmComponent->TargetArmLength;
			AppliedZoomArmLengthOffset = FMath::Max(0.f, BaseArmLength + CurrentZoomArmLengthOffset) - BaseArmLength;
			ZoomSpringArmComponent->TargetArmLength += AppliedZoomArmLengthOffset;
			ZoomSpringArmComponent->SocketOffset += CurrentZoomSocketOffset;
			bSpringArmRestored = FMath::IsNearlyZero(CurrentZoomArmLengthOffset, 0.01f) &&
				CurrentZoomSocketOffset.IsNearlyZero(0.01f);
		}
		
		if (!bApplyZoom && !bScopeExitAimPending && bSpringArmRestored &&
			FMath::IsNearlyEqual(ZoomCameraComponent->FieldOfView, TargetFOV, 0.01f))
			RestoreZoomCamera();
	}
	
	if (!bZoomActive && !bControllingZoomCamera)
		SetComponentTickEnabled(false);
}

void UNF_WeaponComponent::ServerToggleZoom_Implementation() { ToggleZoom(); }
void UNF_WeaponComponent::ServerStartZoom_Implementation() { StartZoom(); }
void UNF_WeaponComponent::ServerStopZoom_Implementation() { StopZoom(); }

void UNF_WeaponComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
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
