#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "NF_WeaponZoomPresentation.generated.h"

class ANF_WeaponBase;
class UNF_WeaponComponent;
class UCameraComponent;
class USpringArmComponent;
class UMeshComponent;
class USceneComponent;
class USkeletalMeshComponent;
enum class EVisibilityBasedAnimTickOption : uint8;

UCLASS()
class PROJECT_NF_API UNF_WeaponZoomPresentation : public UObject
{
	GENERATED_BODY()

public:
	void Initialize(UNF_WeaponComponent& WeaponComponent);
	bool Update(UNF_WeaponComponent& WeaponComponent, float DeltaTime);
	void ExitScope();
	void Restore();
	bool IsControllingZoomSpringArm() const;
	void RemoveAppliedZoomArmLength();

private:
	void UpdateScopedMeshes(bool bHide, AActor* Owner = nullptr, ANF_WeaponBase* EquippedWeapon = nullptr);
	void UpdateScopeCameraAttachment(bool bAttach, AActor* Owner = nullptr, ANF_WeaponBase* EquippedWeapon = nullptr);
	void UpdateScopeCameraProjection(bool bApply, ANF_WeaponBase* EquippedWeapon = nullptr);
	bool bScopeCameraProjected = false;
	FVector UnprojectedCameraRelativeLocation = FVector::ZeroVector;
	bool bScopeViewActive = false;
	bool bScopeCameraAttached = false;
	TWeakObjectPtr<USceneComponent> OriginalCameraParent;
	FName OriginalCameraSocket;
	FTransform OriginalCameraTransform;
	bool bOriginalAbsoluteLocation = false;
	bool bOriginalAbsoluteRotation = false;
	bool bOriginalAbsoluteScale = false;
	bool bOriginalUsePawnControlRotation = false;
	TMap<TWeakObjectPtr<USkeletalMeshComponent>, EVisibilityBasedAnimTickOption> ScopeMeshTickOptions;
	TArray<TWeakObjectPtr<UMeshComponent>> HiddenScopeMeshes;
	TWeakObjectPtr<ANF_WeaponBase> PresentedZoomWeapon;
	float ActiveZoomInterpSpeed = 12.f;
	// 참조는 유지하고 줌/복귀 진행 상태만 별도로 관리한다.
	bool bControllingZoomCamera = false;
	bool bControllingZoomSpringArm = false;
	float UnzoomedFieldOfView = 100.f;
	float CurrentZoomArmLengthOffset = 0.f;
	float AppliedZoomArmLengthOffset = 0.f;
	FVector CurrentZoomSocketOffset = FVector::ZeroVector;

	UPROPERTY()
	TObjectPtr<USpringArmComponent> ZoomSpringArmComponent;

	UPROPERTY()
	TObjectPtr<UCameraComponent> ZoomCameraComponent;

};
