#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_PlayerCameraCosmeticComponent.generated.h"

class UCurveFloat;
class UCameraComponent;
class USpringArmComponent;
class UMotionMatchingComponent;
class UNF_PlayerCosmeticDataAsset;

UCLASS(ClassGroup = (NF), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_PlayerCameraCosmeticComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_PlayerCameraCosmeticComponent();
	
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;
	
	//카메라 비네트 켜기/끄기 (켜고 끌 때 CameraVignetteCurve로 페이드). BP_NFGC_LowHealth에서 호출
	UFUNCTION(BlueprintCallable, Category = "NF_Cosmetic")
	void SetCameraVignette(bool bIsVignetteOn);
	
	//어트리뷰트 셋(서버)에서 저체력 비율을 읽기 위한 getter
	UNF_PlayerCosmeticDataAsset* GetPlayerCosmeticDataAsset() const { return NF_PlayerCosmeticDataAsset; }

protected:
	virtual void BeginPlay() override;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF_Cosmetic")
	TObjectPtr<UNF_PlayerCosmeticDataAsset> NF_PlayerCosmeticDataAsset;

private:
	void ConfigData();
	
	void UpdateSprintCameraArmOffset(float DeltaTime);
	
	void UpdateCrouchCameraArmOffset(float DeltaTime);
	
	void UpdateCameraArmLength(float DeltaTime);
	
	void UpdateCameraVignette(float DeltaTime);
	
	UPROPERTY()
	TObjectPtr<USpringArmComponent> CosmeticSpringArmComponent;
	
	UPROPERTY()
	TObjectPtr<UCameraComponent> CosmeticCameraComponent;
	
	UPROPERTY()
	TObjectPtr<UMotionMatchingComponent> MotionMatchingComponent;
	
	float DefaultCameraArmLength = 200.0f;
	
	float CameraCollisionArmLength = 200.0f;
	
	UPROPERTY()
	TObjectPtr<UCurveFloat> SprintCameraArmCurve;
	
	UPROPERTY()
	TObjectPtr<UCurveFloat> CrouchCameraArmCurve;
	
	UPROPERTY()
	TObjectPtr<UCurveFloat> CameraVignetteCurve;
	
	UPROPERTY()
	TObjectPtr<UCurveFloat> CameraVignettePulseCurve;
	
	float DefaultCameraVignetteIntensity = 0.0f;
	
	bool bIsCameraVignetteOn = false;
	
	float CameraVignetteElapsedTime = 0.0f;
	
	float CameraVignettePulseElapsedTime = 0.0f;
	
	bool bIsSprintCameraEnabled = true;
	
	bool bIsCrouchCameraEnabled = true;
	
	float CameraCollisionNearSpeed = 30.0f;
	
	float CameraCollisionFarSpeed = 5.0f;
	
	float SprintCameraArmOffset = 0.0f;
	
	float CrouchCameraElapsedTime = 0.0f;
	
	float CrouchCameraArmOffset = 0.0f;
	
	FVector DefaultTargetOffset = FVector::ZeroVector;
	
	//데이터 에셋에서 읽은 앉기 카메라 높이 추가값
	float CrouchCameraExtraHeight = 0.0f;
	
	//데이터 에셋에서 읽은 앉아서 걸을 때 높이 추가값 / 보간 빠르기
	float CrouchMoveCameraExtraHeight = 0.0f;
	
	float CrouchMoveCameraInterpSpeed = 5.0f;
	
	//지금 보간 중인 앉아서 걸을 때 높이 (0 ~ CrouchMoveCameraExtraHeight)
	float CrouchMoveCameraHeightOffset = 0.0f;
	
	float CrouchCapsuleHeightGap = 0.0f;
};
