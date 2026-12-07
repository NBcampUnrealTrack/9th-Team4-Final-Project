#include "NF_PlayerCameraCosmeticComponent.h"

#include "Camera/CameraComponent.h"
#include "Component/MotionMatchingComponent.h"
#include "Curves/CurveFloat.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/SpringArmComponent.h"
#include "Player/Data/DataAsset/NF_PlayerCosmeticDataAsset.h"


UNF_PlayerCameraCosmeticComponent::UNF_PlayerCameraCosmeticComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
}


void UNF_PlayerCameraCosmeticComponent::BeginPlay()
{
	Super::BeginPlay();
	
	if (IsValid(GetOwner()) == false) return;
	
	CosmeticSpringArmComponent = GetOwner()->FindComponentByClass<USpringArmComponent>();
	MotionMatchingComponent = GetOwner()->FindComponentByClass<UMotionMatchingComponent>();
	CosmeticCameraComponent = GetOwner()->FindComponentByClass<UCameraComponent>();
	
	if (IsValid(CosmeticSpringArmComponent) == true)
	{
		DefaultCameraArmLength = CosmeticSpringArmComponent->TargetArmLength;
		CameraCollisionArmLength = DefaultCameraArmLength;
		//BP에 넣어 둔 Target Offset 원래 값 (앉기 높이 보정은 이 위에 더함)
		DefaultTargetOffset = CosmeticSpringArmComponent->TargetOffset;
	}
	
	//BP 카메라의 비네트 세기를 최종값으로 저장하고, 시작할 때는 꺼 둠
	if (IsValid(CosmeticCameraComponent) == true)
	{
		DefaultCameraVignetteIntensity = CosmeticCameraComponent->PostProcessSettings.VignetteIntensity;
		CosmeticCameraComponent->PostProcessSettings.bOverride_VignetteIntensity = true;
		CosmeticCameraComponent->PostProcessSettings.VignetteIntensity = 0.0f;
	}
	
	//앉을 때 캡슐이 내려가는 높이 계산 + 이동 컴포넌트(앉기 처리)가 끝난 뒤에 이 컴포넌트가 돌도록 순서 지정
	auto* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (IsValid(OwnerCharacter) == true)
	{
		UCharacterMovementComponent* CharacterMovementComponent = OwnerCharacter->GetCharacterMovement();
		if (IsValid(CharacterMovementComponent) == true)
		{
			CrouchCapsuleHeightGap = OwnerCharacter->GetDefaultHalfHeight() - CharacterMovementComponent->GetCrouchedHalfHeight();
			AddTickPrerequisiteComponent(CharacterMovementComponent);
		}
	}
	
	ConfigData();
}


void UNF_PlayerCameraCosmeticComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);
	
	auto* OwnerPawn = Cast<APawn>(GetOwner());
	if (IsValid(OwnerPawn) == false) return;
	
	if (OwnerPawn->IsLocallyControlled() == true)
	{
		//꺼진 기능은 계산을 건너뜀 (보정 0, Target Offset은 BP 값 그대로)
		if (bIsSprintCameraEnabled == true)
		{
			UpdateSprintCameraArmOffset(DeltaTime);
		}
		if (bIsCrouchCameraEnabled == true)
		{
			UpdateCrouchCameraArmOffset(DeltaTime);
		}
		UpdateCameraArmLength(DeltaTime);
		UpdateCameraVignette(DeltaTime);
	}
}


void UNF_PlayerCameraCosmeticComponent::ConfigData()
{
	checkf(IsValid(NF_PlayerCosmeticDataAsset) == true, TEXT("[%s]의 [NF_PlayerCameraCosmeticComponent]의 [NF_PlayerCosmeticDataAsset]가 삽입되어있지않습니다."), *GetNameSafe(GetOwner()));
	bIsSprintCameraEnabled = NF_PlayerCosmeticDataAsset->bIsSprintCameraEnabled;
	bIsCrouchCameraEnabled = NF_PlayerCosmeticDataAsset->bIsCrouchCameraEnabled;
	
	//꺼진 기능은 커브가 비어 있어도 멈추지 않음
	if (bIsSprintCameraEnabled == true)
	{
		checkf(IsValid(NF_PlayerCosmeticDataAsset->SprintCameraFarCurve) == true, TEXT("[%s]의 [NF_PlayerCameraCosmeticComponent]의 [NF_PlayerCosmeticDataAsset]의 [SprintCameraFarCurve]가 삽입되어있지않습니다."), *GetNameSafe(GetOwner()));
	}
	if (bIsCrouchCameraEnabled == true)
	{
		checkf(IsValid(NF_PlayerCosmeticDataAsset->CrouchCameraCloserCurve) == true, TEXT("[%s]의 [NF_PlayerCameraCosmeticComponent]의 [NF_PlayerCosmeticDataAsset]의 [CrouchCameraCloserCurve]가 삽입되어있지않습니다."), *GetNameSafe(GetOwner()));
	}
	
	SprintCameraArmCurve = NF_PlayerCosmeticDataAsset->SprintCameraFarCurve;
	CrouchCameraArmCurve = NF_PlayerCosmeticDataAsset->CrouchCameraCloserCurve;
	CrouchCameraExtraHeight = NF_PlayerCosmeticDataAsset->CrouchCameraExtraHeight;
	//앉아서 걸을 때 높이·보간 빠르기 읽기
	CrouchMoveCameraExtraHeight = NF_PlayerCosmeticDataAsset->CrouchMoveCameraExtraHeight;
	CrouchMoveCameraInterpSpeed = NF_PlayerCosmeticDataAsset->CrouchMoveCameraInterpSpeed;
	
	checkf(IsValid(NF_PlayerCosmeticDataAsset->CameraVignetteCurve) == true, TEXT("[%s]의 [NF_PlayerCameraCosmeticComponent]의 [NF_PlayerCosmeticDataAsset]의 [CameraVignetteCurve]가 삽입되어있지않습니다."), *GetNameSafe(GetOwner()));
	CameraVignetteCurve = NF_PlayerCosmeticDataAsset->CameraVignetteCurve;
	
	checkf(IsValid(NF_PlayerCosmeticDataAsset->CameraVignettePulseCurve) == true, TEXT("[%s]의 [NF_PlayerCameraCosmeticComponent]의 [NF_PlayerCosmeticDataAsset]의 [CameraVignettePulseCurve]가 삽입되어있지않습니다."), *GetNameSafe(GetOwner()));
	CameraVignettePulseCurve = NF_PlayerCosmeticDataAsset->CameraVignettePulseCurve;
	
	CameraCollisionNearSpeed = NF_PlayerCosmeticDataAsset->CameraCollisionNearSpeed;
	CameraCollisionFarSpeed = NF_PlayerCosmeticDataAsset->CameraCollisionFarSpeed;
}


void UNF_PlayerCameraCosmeticComponent::UpdateSprintCameraArmOffset(float DeltaTime)
{
	if (IsValid(MotionMatchingComponent) == false) return;
	if (IsValid(SprintCameraArmCurve) == false) return;
	
	//달리기 최고 속도 = 0, 질주 최고 속도 = 1
	const float RunMaxSpeed = MotionMatchingComponent->GetRunSpeeds().X;
	const float SprintMaxSpeed = MotionMatchingComponent->GetSprintSpeeds().X;
	if (SprintMaxSpeed <= RunMaxSpeed) return;
	
	//현재 속도가 두 지점 사이 어디쯤인지 (0 ~ 1)
	float SprintSpeedProgress = (GetOwner()->GetVelocity().Size2D() - RunMaxSpeed) / (SprintMaxSpeed - RunMaxSpeed);
	if (SprintSpeedProgress < 0.0f)
	{
		SprintSpeedProgress = 0.0f;
	}
	if (SprintSpeedProgress > 1.0f)
	{
		SprintSpeedProgress = 1.0f;
	}
	
	//커브에 그려진 X 범위(시작 ~ 끝)를 읽음 (0~1, 0~100 등 자유)
	float SprintCameraCurveMinX = 0.0f;
	float SprintCameraCurveMaxX = 0.0f;
	SprintCameraArmCurve->GetTimeRange(SprintCameraCurveMinX, SprintCameraCurveMaxX);
	
	//진행도(0~1)를 커브의 X 범위로 늘려서 넣음. Y = 기본 거리에 더할 길이(cm)
	const float SprintCameraCurveX = SprintCameraCurveMinX + (SprintSpeedProgress * (SprintCameraCurveMaxX - SprintCameraCurveMinX));
	SprintCameraArmOffset = SprintCameraArmCurve->GetFloatValue(SprintCameraCurveX);
}


void UNF_PlayerCameraCosmeticComponent::UpdateCrouchCameraArmOffset(float DeltaTime)
{
	if (IsValid(CrouchCameraArmCurve) == false) return;
	
	auto* OwnerCharacter = Cast<ACharacter>(GetOwner());
	if (IsValid(OwnerCharacter) == false) return;
	
	const UCharacterMovementComponent* CharacterMovementComponent = OwnerCharacter->GetCharacterMovement();
	if (IsValid(CharacterMovementComponent) == false) return;
	
	//커브 X = 시간(초). 마지막 키의 X = 다 가까워지는 데 걸리는 시간
	float CrouchCameraCurveMinTime = 0.0f;
	float CrouchCameraCurveMaxTime = 0.0f;
	CrouchCameraArmCurve->GetTimeRange(CrouchCameraCurveMinTime, CrouchCameraCurveMaxTime);
	
	//입력 방식(토글/홀드)과 무관하게 앉아 있는 상태면 시간 증가, 아니면 감소 (같은 커브를 거꾸로 타고 돌아옴)
	if (CharacterMovementComponent->IsCrouching() == true)
	{
		CrouchCameraElapsedTime += DeltaTime;
	}
	else
	{
		CrouchCameraElapsedTime -= DeltaTime;
	}
	
	if (CrouchCameraElapsedTime > CrouchCameraCurveMaxTime)
	{
		CrouchCameraElapsedTime = CrouchCameraCurveMaxTime;
	}
	if (CrouchCameraElapsedTime < CrouchCameraCurveMinTime)
	{
		CrouchCameraElapsedTime = CrouchCameraCurveMinTime;
	}
	
	//커브 Y = 가까워질 길이(cm). 최종 거리에서 뺀다
	CrouchCameraArmOffset = CrouchCameraArmCurve->GetFloatValue(CrouchCameraElapsedTime);
	
	//진행 비율 (0 ~ 1) = 현재 커브 값 / 커브 최대값
	float CrouchProgressRatio = 0.0f;
	const float CrouchCameraArmMaxOffset = CrouchCameraArmCurve->GetFloatValue(CrouchCameraCurveMaxTime);
	if (CrouchCameraArmMaxOffset > 0.0f)
	{
		CrouchProgressRatio = CrouchCameraArmOffset / CrouchCameraArmMaxOffset;
	}
	
	//캡슐이 즉시 내려간 만큼 다시 올려 두고, 진행 비율만큼 내려 줌 (일어설 때는 반대) → 높이도 커브 타이밍을 따름
	float CrouchCameraHeightOffset = 0.0f;
	if (CharacterMovementComponent->IsCrouching() == true)
	{
		CrouchCameraHeightOffset = CrouchCapsuleHeightGap;
	}
	CrouchCameraHeightOffset -= CrouchCapsuleHeightGap * CrouchProgressRatio;
	//데이터 에셋의 높이 추가값을 진행 비율(0~1)만큼 더함 (일어설 때는 비율이 줄어 원래 높이로 복귀)
	CrouchCameraHeightOffset += CrouchCameraExtraHeight * CrouchProgressRatio;
	
	//앉아 있고 수평으로 움직이는 중이면 목표 높이 = 데이터 에셋 값, 아니면 0
	float CrouchMoveCameraTargetHeight = 0.0f;
	if (CharacterMovementComponent->IsCrouching() == true && FMath::IsNearlyZero(CharacterMovementComponent->Velocity.Size2D()) == false)
	{
		CrouchMoveCameraTargetHeight = CrouchMoveCameraExtraHeight;
	}
	
	//현재 높이를 목표 쪽으로 보간해서 최종 높이에 더함 (멈추거나 일어서면 0으로 내려옴)
	CrouchMoveCameraHeightOffset = FMath::FInterpTo(CrouchMoveCameraHeightOffset, CrouchMoveCameraTargetHeight, DeltaTime, CrouchMoveCameraInterpSpeed);
	CrouchCameraHeightOffset += CrouchMoveCameraHeightOffset;
	
	if (IsValid(CosmeticSpringArmComponent) == false) return;
	CosmeticSpringArmComponent->TargetOffset = DefaultTargetOffset + FVector(0.0f, 0.0f, CrouchCameraHeightOffset);
}


void UNF_PlayerCameraCosmeticComponent::UpdateCameraArmLength(float DeltaTime)
{
	if (IsValid(CosmeticSpringArmComponent) == false) return;
	
	//장애물은 검사하지 않음 (BP SpringArm의 Do Collision Test = false). 질주(+)·앉기(-) 거리만 적용
	const float FinalCameraArmLength = DefaultCameraArmLength + SprintCameraArmOffset - CrouchCameraArmOffset;
	
	CosmeticSpringArmComponent->TargetArmLength = FinalCameraArmLength;
}


//켜기/끄기 상태만 바꿈. 실제 페이드는 UpdateCameraVignette가 Tick에서 진행
void UNF_PlayerCameraCosmeticComponent::SetCameraVignette(bool bIsVignetteOn)
{
	bIsCameraVignetteOn = bIsVignetteOn;
}


void UNF_PlayerCameraCosmeticComponent::UpdateCameraVignette(float DeltaTime)
{
	if (IsValid(CosmeticCameraComponent) == false) return;
	if (IsValid(CameraVignetteCurve) == false) return;
	if (IsValid(CameraVignettePulseCurve) == false) return;
	
	float CameraVignetteCurveMinTime = 0.0f;
	float CameraVignetteCurveMaxTime = 0.0f;
	CameraVignetteCurve->GetTimeRange(CameraVignetteCurveMinTime, CameraVignetteCurveMaxTime);
	
	//켜짐이면 시간 증가(페이드 인), 꺼짐이면 감소(같은 커브를 거꾸로 타고 페이드 아웃)
	if (bIsCameraVignetteOn == true)
	{
		CameraVignetteElapsedTime += DeltaTime;
	}
	else
	{
		CameraVignetteElapsedTime -= DeltaTime;
	}
	
	if (CameraVignetteElapsedTime > CameraVignetteCurveMaxTime)
	{
		CameraVignetteElapsedTime = CameraVignetteCurveMaxTime;
	}
	if (CameraVignetteElapsedTime < CameraVignetteCurveMinTime)
	{
		CameraVignetteElapsedTime = CameraVignetteCurveMinTime;
	}
	
	//두근거림 시간을 펄스 커브 길이 안에서 반복 (끝까지 가면 처음으로)
	float CameraVignettePulseCurveMinTime = 0.0f;
	float CameraVignettePulseCurveMaxTime = 0.0f;
	CameraVignettePulseCurve->GetTimeRange(CameraVignettePulseCurveMinTime, CameraVignettePulseCurveMaxTime);
	
	CameraVignettePulseElapsedTime += DeltaTime;
	if (CameraVignettePulseElapsedTime > CameraVignettePulseCurveMaxTime)
	{
		CameraVignettePulseElapsedTime = CameraVignettePulseCurveMinTime;
	}
	
	//BP 카메라 비네트 세기 × 페이드 커브(켜짐/꺼짐 전환) × 펄스 커브(켜진 동안 두근거림)
	const float CameraVignetteFadeRatio = CameraVignetteCurve->GetFloatValue(CameraVignetteElapsedTime);
	const float CameraVignettePulseRatio = CameraVignettePulseCurve->GetFloatValue(CameraVignettePulseElapsedTime);
	CosmeticCameraComponent->PostProcessSettings.VignetteIntensity = DefaultCameraVignetteIntensity * CameraVignetteFadeRatio * CameraVignettePulseRatio;
}
