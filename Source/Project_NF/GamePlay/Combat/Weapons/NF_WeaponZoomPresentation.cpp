#include "GamePlay/Combat/Weapons/NF_WeaponZoomPresentation.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/Combat/Weapons/NF_WeaponDataAsset.h"
#include "Camera/CameraComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/SpringArmComponent.h"
#include "UpperBodyBlend/UpperBodyLayer.h"

void UNF_WeaponZoomPresentation::RemoveAppliedZoomArmLength()
{
	if (IsValid(ZoomSpringArmComponent))
		ZoomSpringArmComponent->TargetArmLength -= AppliedZoomArmLengthOffset;
	AppliedZoomArmLengthOffset = 0.f;
}

bool UNF_WeaponZoomPresentation::IsControllingZoomSpringArm() const
{
	return bControllingZoomSpringArm && IsValid(ZoomSpringArmComponent);
}

void UNF_WeaponZoomPresentation::UpdateScopedMeshes(bool bHide, AActor* Owner, ANF_WeaponBase* EquippedWeapon)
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

	const APawn* Pawn = Cast<APawn>(Owner);
	if (Pawn == nullptr || Pawn->IsLocallyControlled() == false) return;
	for (AActor* Actor : {Owner, static_cast<AActor*>(EquippedWeapon)})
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

void UNF_WeaponZoomPresentation::UpdateScopeCameraAttachment(bool bAttach, AActor* Owner, ANF_WeaponBase* EquippedWeapon)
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
		for (const auto& Entry : ScopeMeshTickOptions)
		{
			if (Entry.Key.IsValid()) Entry.Key->VisibilityBasedAnimTickOption = Entry.Value;
		}
		ScopeMeshTickOptions.Reset();
		OriginalCameraParent.Reset();
		bScopeCameraAttached = false;
		return;
	}

	if (bScopeCameraAttached || !bControllingZoomCamera || !IsValid(ZoomCameraComponent) || !IsValid(EquippedWeapon)) return;
	UStaticMeshComponent* Mesh = EquippedWeapon->GetWeaponMesh();
	const FName Socket = EquippedWeapon->GetScopeSocketName();
	if (!IsValid(Mesh) || !Mesh->DoesSocketExist(Socket)) return;

	OriginalCameraParent = ZoomCameraComponent->GetAttachParent();
	OriginalCameraSocket = ZoomCameraComponent->GetAttachSocketName();
	OriginalCameraTransform = ZoomCameraComponent->GetRelativeTransform();
	bOriginalAbsoluteLocation = ZoomCameraComponent->IsUsingAbsoluteLocation();
	bOriginalAbsoluteRotation = ZoomCameraComponent->IsUsingAbsoluteRotation();
	bOriginalAbsoluteScale = ZoomCameraComponent->IsUsingAbsoluteScale();
	bOriginalUsePawnControlRotation = ZoomCameraComponent->bUsePawnControlRotation;
	if (!ZoomCameraComponent->AttachToComponent(Mesh, FAttachmentTransformRules::KeepWorldTransform, Socket)) return;

	ZoomCameraComponent->SetAbsolute(false, true, true);
	ZoomCameraComponent->SetRelativeLocation(FVector::ZeroVector);
	ZoomCameraComponent->bUsePawnControlRotation = true;
	if (const APawn* Pawn = Cast<APawn>(Owner)) ZoomCameraComponent->SetWorldRotation(Pawn->GetViewRotation());
	bScopeCameraAttached = true;

	for (AActor* Actor : {Owner, static_cast<AActor*>(EquippedWeapon)})
	{
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Actor);
		for (USkeletalMeshComponent* SkeletalMesh : Meshes)
		{
			ScopeMeshTickOptions.Add(SkeletalMesh, SkeletalMesh->VisibilityBasedAnimTickOption);
			SkeletalMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		}
	}
}

void UNF_WeaponZoomPresentation::UpdateScopeCameraProjection(bool bApply, ANF_WeaponBase* EquippedWeapon)
{
	// 이전 보정을 먼저 제거하여 정사영 이동량이 프레임마다 누적되지 않게 한다.
	if (bScopeCameraProjected)
	{
		if (IsValid(ZoomCameraComponent))
			ZoomCameraComponent->SetRelativeLocation(UnprojectedCameraRelativeLocation);
		bScopeCameraProjected = false;
	}
	if (!bApply || !IsValid(ZoomCameraComponent) || !IsValid(EquippedWeapon)) return;

	const UStaticMeshComponent* Mesh = EquippedWeapon->GetWeaponMesh();
	const FName MuzzleSocket = EquippedWeapon->GetMuzzleSocketName();
	if (!IsValid(Mesh) || !Mesh->DoesSocketExist(MuzzleSocket)) return;

	UnprojectedCameraRelativeLocation = ZoomCameraComponent->GetRelativeLocation();
	const FVector CameraLocation = ZoomCameraComponent->GetComponentLocation();
	const FVector Direction = ZoomCameraComponent->GetForwardVector();
	const FVector MuzzleLocation = Mesh->GetSocketLocation(MuzzleSocket);
	const FVector ProjectedLocation = CameraLocation + Direction *
		FVector::DotProduct(MuzzleLocation - CameraLocation, Direction);
	// SetWorldLocation이 부모 좌표계의 상대 오프셋으로 변환한다. 이후 스프링 암을 따라간다.
	ZoomCameraComponent->SetWorldLocation(ProjectedLocation, false);
	bScopeCameraProjected = true;
}

void UNF_WeaponZoomPresentation::Restore()
{
	UpdateScopeCameraProjection(false);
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

void UNF_WeaponZoomPresentation::Initialize(UNF_WeaponComponent& WeaponComponent)
{
	ZoomSpringArmComponent = WeaponComponent.GetOwner()->FindComponentByClass<USpringArmComponent>();
	ZoomCameraComponent = WeaponComponent.GetOwner()->FindComponentByClass<UCameraComponent>();

	if (IsValid(ZoomSpringArmComponent))
		ZoomSpringArmComponent->AddTickPrerequisiteComponent(&WeaponComponent);
}

void UNF_WeaponZoomPresentation::ExitScope()
{
	UpdateScopeCameraProjection(false);
	UpdateScopeCameraAttachment(false);
	UpdateScopedMeshes(false);
	bScopeViewActive = false;
}

bool UNF_WeaponZoomPresentation::Update(UNF_WeaponComponent& WeaponComponent, float DeltaTime)
{
	UpdateScopeCameraProjection(false);
	AActor* Owner = WeaponComponent.GetOwner();
	ANF_WeaponBase* EquippedWeapon = WeaponComponent.GetEquippedWeapon();
	const bool bZoomActive = WeaponComponent.IsZooming();
	const APawn* Pawn = Cast<APawn>(Owner);
	
	if (Pawn == nullptr || Pawn->IsLocallyControlled() == false)
	{
		Restore();
		return false;
	}

	if (bControllingZoomCamera && (!IsValid(ZoomCameraComponent) || !ZoomCameraComponent->IsActive() ||
		PresentedZoomWeapon.Get() != EquippedWeapon))
		Restore();

	const bool bApplyZoom = bZoomActive && WeaponComponent.CanZoom();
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
			UUpperBodyLayerLibrary::IsUpperBodyAimReady(Cast<ACharacter>(Owner)));
		UpdateScopeCameraAttachment(bShowScope && ZoomData->bAttachScopeCameraToMuzzle, Owner, EquippedWeapon);
		UpdateScopeCameraProjection(bShowScope && !ZoomData->bAttachScopeCameraToMuzzle, EquippedWeapon);
		UpdateScopedMeshes(bShowScope && ZoomData->bHideMeshesWhileScoped, Owner, EquippedWeapon);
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
		
		if (!bApplyZoom && bSpringArmRestored &&
			FMath::IsNearlyEqual(ZoomCameraComponent->FieldOfView, TargetFOV, 0.01f))
			Restore();
	}
	
	return bZoomActive || bControllingZoomCamera;
}

