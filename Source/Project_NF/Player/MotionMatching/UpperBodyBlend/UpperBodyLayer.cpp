#include "UpperBodyLayer.h"
#include "Animation/AnimSequenceBase.h"
#include "Animation/BlendSpace.h"
#include "Animation/AnimMontage.h"
#include "PoseSearch/PoseSearchDatabase.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"

namespace UpperBodyLayerState
{
	const int32 Idle = 0;
	const int32 Walk = 1;
	const int32 Run = 2;
	const int32 Sprint = 3;
	const int32 Air = 4;
	const int32 Crouch = 5;
}

namespace UpperBodyLayerTurnTwist
{
	// 비틀기를 나눠 받는 허리 본 수 (상체 레이어 그래프 spine_01·02·03)
	const float BoneCount = 3.0f;
}

namespace UpperBodyLayerHandIK
{
	// 전신 동작(파쿠르 등)이 시작·끝날 때 왼손 IK를 끄고 켜는 시간(초). 바로 켜면 아직 파쿠르 자세인 팔을 총까지 한 번에 당겨 어깨가 접힘
	const float FullBodyActionIKBlendTime = 0.3f;

	// 무기를 쥔 오른손 뼈 (보이는 메시 왼손 IK의 기준)
	const FName RightHandBoneName = TEXT("hand_r");

	// 무기 메시가 붙어 있는 가장 가까운 스켈레탈 메시 (무기 액터 안의 컴포넌트는 건너뜀)
	const USkeletalMeshComponent* FindHoldingSkeletalMesh(const UMeshComponent* WeaponMeshComponent)
	{
		// 캐릭터가 직접 가진 무기 메시인지 (NF_Player의 LaserMeshComponent / SwordMeshComponent 등)
		bool bIsCharacterOwnedWeapon = false;
		if (Cast<ACharacter>(WeaponMeshComponent->GetOwner()) != nullptr)
		{
			bIsCharacterOwnedWeapon = true;
		}

		const USceneComponent* ParentComponent = WeaponMeshComponent->GetAttachParent();
		while (ParentComponent != nullptr)
		{
			const auto* ParentSkeletalMesh = Cast<USkeletalMeshComponent>(ParentComponent);

			// 캐릭터가 직접 가진 무기는 처음 만나는 스켈레탈 메시(VisualMesh)가 들고 있는 메시
			if (ParentSkeletalMesh != nullptr && bIsCharacterOwnedWeapon == true) return ParentSkeletalMesh;

			if (ParentSkeletalMesh != nullptr && ParentSkeletalMesh->GetOwner() != WeaponMeshComponent->GetOwner()) return ParentSkeletalMesh;

			ParentComponent = ParentComponent->GetAttachParent();
		}

		return nullptr;
	}
}


UAnimSequenceBase* UUpperBodyLayer::GetPoseAnimation(int32 StateIndex) const
{
	if (StateIndex == UpperBodyLayerState::Idle) return Idle;
	if (StateIndex == UpperBodyLayerState::Walk) return Walk;
	if (StateIndex == UpperBodyLayerState::Run) return Run;
	if (StateIndex == UpperBodyLayerState::Sprint) return Sprint;
	if (StateIndex == UpperBodyLayerState::Air) return Air;
	if (StateIndex == UpperBodyLayerState::Crouch) return Crouch;

	return nullptr;
}


UUpperBodyLayerAnimInstance::UUpperBodyLayerAnimInstance()
{
	// 구동용 ABP에서 재생한 몽타주가 이 ABP의 UpperBody 슬롯에서도 재생되도록
	SetUseMainInstanceMontageEvaluationData(true);
}


void UUpperBodyLayerAnimInstance::SetWeaponMesh(UMeshComponent* NewWeaponMesh)
{
	WeaponMesh = NewWeaponMesh;
}


void UUpperBodyLayerAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	auto* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (IsValid(Character) == false) return;

	const UUpperBodyLayer* DataAsset = FindCurrentDataAsset(Character);

	// 보이는 메시가 읽을 현재 무기 DA 저장 (없으면 None)
	CurrentDataAsset = DataAsset;

	const int32 StateIndex = GetCurrentStateIndex(Character);
	const bool bIsLocalCombat = UpdateCombatState(Character, DataAsset, StateIndex, DeltaSeconds);

	// 조준 자세 여부 = 컴포넌트의 조준 상태(복제됨 → 다른 클라이언트도 같은 값)
	// 질주 막기 함수가 없으면 질주 중에는 무시 (질주 중 사격 불가 규칙), 있으면 전투가 질주를 끄므로 바로 조준
	// 조준 상태를 못 읽는 프로젝트면 이 화면의 전투 태세 판정을 그대로 사용
	bIsAiming = false;
	if (IsValid(DataAsset) == true && IsFullBodyActionPlaying() == false && (SprintBlockFunctionName.IsNone() == false || StateIndex != UpperBodyLayerState::Sprint))
	{
		if (AimStatePropertyPath.IsEmpty() == true)
		{
			bIsAiming = bIsLocalCombat;
		}
		else
		{
			bIsAiming = ReadIsAiming();
		}
	}

	// [추가] 조준 시작 시 DA 기억, 조준이 끝나면 비움
	if (bIsAiming == false)
	{
		AimStartDataAsset.Reset();
	}
	else if (AimStartDataAsset.IsValid() == false)
	{
		AimStartDataAsset = DataAsset;
	}
	// 조준 중 무기 DA가 바뀌면(검 → 총 등) 지금 무기 DA로 교체 → 아래 AimIdle 선택에서 새 무기 조준 자세로 바로 블렌드 시작
	//변경: 줌·사격 키를 실제로 누르고 있을 때만 교체 (근접공격이 끝나 조준이 1프레임 늦게 꺼지는 동안 총 조준 자세로 튀지 않게)
	else if (AimStartDataAsset.Get() != DataAsset && (bIsZoomHeld == true || bIsFireHeld == true))
	{
		AimStartDataAsset = DataAsset;
	}

	float AimBlendSpeed = 1000.0f;
	if (IsValid(DataAsset) == true && DataAsset->AimBlendTime > KINDA_SMALL_NUMBER)
	{
		AimBlendSpeed = 1.0f / DataAsset->AimBlendTime;
	}

	// [변경] 진입은 AimBlendTime, 복귀(조준 → 평상시)만 AimBlendOutTime 속도로 섞음
	float AimTargetAlpha = 0.0f;
	if (bIsAiming == true)
	{
		AimTargetAlpha = 1.0f;
	}

	float AimAlphaSpeed = AimBlendSpeed;
	if (AimTargetAlpha < AimAlpha && IsValid(DataAsset) == true && DataAsset->AimBlendOutTime > KINDA_SMALL_NUMBER)
	{
		AimAlphaSpeed = 1.0f / DataAsset->AimBlendOutTime;
	}

	AimAlpha = FMath::FInterpConstantTo(AimAlpha, AimTargetAlpha, DeltaSeconds, AimAlphaSpeed);

	UAnimSequenceBase* TargetAnimation = nullptr;
	float BlendTime = 0.2f;
	if (IsValid(DataAsset) == true)
	{
		TargetAnimation = DataAsset->GetPoseAnimation(StateIndex);
		BlendTime = DataAsset->BlendTime;
		// [변경] 조준을 시작한 DA와 같을 때만 AimIdle 사용
		if (bIsAiming == true && IsValid(DataAsset->AimIdle) == true && DataAsset == AimStartDataAsset.Get())
		{
			TargetAnimation = DataAsset->AimIdle;
			BlendTime = DataAsset->AimBlendTime;
		}
	}

	float BlendSpeed = 1000.0f;
	if (BlendTime > KINDA_SMALL_NUMBER)
	{
		BlendSpeed = 1.0f / BlendTime;
	}

	float TargetWeight = 0.0f;
	if (IsValid(TargetAnimation) == true)
	{
		UpdatePoseAnimation(TargetAnimation);
		TargetWeight = 1.0f;
	}

	UpperBodyWeight = FMath::FInterpConstantTo(UpperBodyWeight, TargetWeight, DeltaSeconds, BlendSpeed);

	float TargetPoseBlendAlpha = 0.0f;
	if (bIsPoseBActive == true)
	{
		TargetPoseBlendAlpha = 1.0f;
	}

	PoseBlendAlpha = FMath::FInterpConstantTo(PoseBlendAlpha, TargetPoseBlendAlpha, DeltaSeconds, BlendSpeed);

	SpineBlendWeight = 1.0f;
	if (IsValid(DataAsset) == true)
	{
		SpineBlendWeight = DataAsset->SpineAimWeight;
	}

	UpdateAimLocomotion(DataAsset, StateIndex, DeltaSeconds, AimBlendSpeed);
	UpdateRelaxedAimOffset(DataAsset, StateIndex, DeltaSeconds);
	UpdateAimConvergence(Character, DataAsset);
	UpdateTurnTwist(Character);
	UpdateAimOffset(Character, DataAsset, DeltaSeconds);
	UpdateLeftHandIK(DataAsset, DeltaSeconds);
}


UUpperBodyLayer* UUpperBodyLayerAnimInstance::FindCurrentDataAsset(const ACharacter* Character) const
{
	const FName EntryName = ReadEnumEntryName(Character, WeaponEnumPropertyName);
	if (EntryName.IsNone() == true) return nullptr;

	return DataAssetByEntryName.FindRef(EntryName);
}


// 공중 → 앉기 → 서 있음(속도) → Gait(Walk·Run·Sprint) 순서로 판정
int32 UUpperBodyLayerAnimInstance::GetCurrentStateIndex(const ACharacter* Character) const
{
	const UCharacterMovementComponent* MovementComponent = Character->GetCharacterMovement();
	if (IsValid(MovementComponent) == true)
	{
		if (MovementComponent->IsFalling() == true) return UpperBodyLayerState::Air;
		if (MovementComponent->IsCrouching() == true) return UpperBodyLayerState::Crouch;
	}

	if (Character->GetVelocity().Size2D() < IdleSpeedThreshold) return UpperBodyLayerState::Idle;

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(MeshComponent) == false) return UpperBodyLayerState::Walk;

	const FName GaitName = ReadEnumEntryName(MeshComponent->GetAnimInstance(), GaitPropertyName);
	if (GaitName == FName(TEXT("Sprint"))) return UpperBodyLayerState::Sprint;
	if (GaitName == FName(TEXT("Run"))) return UpperBodyLayerState::Run;

	return UpperBodyLayerState::Walk;
}


// 전투 태세 판정: 무기 있음 + 전신 동작(파쿠르 등) 아님 + (항상 전투 / 줌 중 / 사격 중 / 사격을 멈춘 뒤 CombatHoldTime 이내). 질주 막기 함수가 없으면 질주 중에는 전투 태세 아님
// 직접 조종하는 캐릭터는 바뀔 때만 질주 막기·조준 요청을 켜고 끔 → 질주 취소, 이동 컴포넌트가 몸을 카메라 방향으로 돌리고, 조준 상태를 서버·다른 클라이언트에 전달
bool UUpperBodyLayerAnimInstance::UpdateCombatState(ACharacter* Character, const UUpperBodyLayer* DataAsset, int32 StateIndex, float DeltaSeconds)
{
	CombatTimeRemaining = FMath::Max(0.0f, CombatTimeRemaining - DeltaSeconds);

	bool bShouldCombat = false;
	if (IsValid(DataAsset) == true && IsFullBodyActionPlaying() == false && (SprintBlockFunctionName.IsNone() == false || StateIndex != UpperBodyLayerState::Sprint))
	{
		bShouldCombat = DataAsset->bAlwaysCombat == true || bIsZoomHeld == true || bIsFireHeld == true || CombatTimeRemaining > 0.0f;
	}

	// 조종이 풀린 캐릭터(사망·빙의 해제 등)는 이 화면이 켜 둔 질주 막기·조준 요청을 되돌림
	if (Character->IsLocallyControlled() == false)
	{
		ReleaseLocalRequests(Character);
		return bShouldCombat;
	}

	UpdateSprintBlock(Character, bShouldCombat);

	if (AimRequestFunctionName.IsNone() == true) return bShouldCombat;
	if (bShouldCombat == bHasRequestedAim) return bShouldCombat;

	if (CallAimRequest(Character, bShouldCombat) == true)
	{
		bHasRequestedAim = bShouldCombat;
	}

	return bShouldCombat;
}


void UUpperBodyLayerAnimInstance::SetZoomHeld(bool bIsHeld)
{
	bIsZoomHeld = bIsHeld;
}


// 방아쇠를 떼면 CombatHoldTime만큼 더 유지 후 평상시
void UUpperBodyLayerAnimInstance::SetFireHeld(bool bIsHeld)
{
	if (bIsFireHeld == true && bIsHeld == false)
	{
		const UUpperBodyLayer* DataAsset = FindCurrentDataAsset(Cast<ACharacter>(TryGetPawnOwner()));
		if (IsValid(DataAsset) == true)
		{
			CombatTimeRemaining = FMath::Max(CombatTimeRemaining, DataAsset->CombatHoldTime);
		}
	}

	bIsFireHeld = bIsHeld;
}


// 사격: 전투 태세 시간을 CombatHoldTime으로 채움 → 다음 업데이트에서 조준 요청. 몽타주는 구동용 ABP에서 재생 (UpperBody 슬롯이 받음)
// 전투 태세(조준 상태)는 조준 요청으로 다른 클라이언트에 전달되고, 사격 몽타주를 다른 화면에도 보이려면 사격 연출 쪽(보통 멀티캐스트)에서도 호출
bool UUpperBodyLayerAnimInstance::NotifyFire()
{
	auto* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (IsValid(Character) == false) return false;

	const UUpperBodyLayer* DataAsset = FindCurrentDataAsset(Character);
	if (IsValid(DataAsset) == false) return false;

	// 전신 동작 중에는 사격 무시 (같은 그룹 몽타주를 재생하면 파쿠르 몽타주가 끊김). 실제 공격을 막는 것은 프로젝트 쪽(GA 태그 등)
	if (IsFullBodyActionPlaying() == true) return false;

	CombatTimeRemaining = DataAsset->CombatHoldTime;

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(DataAsset->FireMontage) == true && IsValid(MeshComponent) == true && IsValid(MeshComponent->GetAnimInstance()) == true)
	{
		MeshComponent->GetAnimInstance()->Montage_Play(DataAsset->FireMontage);
	}

	return AimAlpha >= 0.99f && FMath::Abs(AimResidualYawDegrees) <= 15.0f;
}


// 캐릭터 컴포넌트 중 AimRequestFunctionName(bool 1개) 함수가 있는 첫 컴포넌트에 호출
bool UUpperBodyLayerAnimInstance::CallAimRequest(ACharacter* Character, bool bIsAimRequested) const
{
	TInlineComponentArray<UActorComponent*> Components(Character);
	for (UActorComponent* Component : Components)
	{
		if (IsValid(Component) == false) continue;

		UFunction* Function = Component->FindFunction(AimRequestFunctionName);
		if (Function == nullptr || Function->NumParms != 1 || Function->GetReturnProperty() != nullptr) continue;

		const FBoolProperty* Parameter = CastField<FBoolProperty>(Function->PropertyLink);
		if (Parameter == nullptr) continue;

		TArray<uint8> ParameterBuffer;
		ParameterBuffer.SetNumZeroed(Function->ParmsSize);
		Parameter->SetPropertyValue_InContainer(ParameterBuffer.GetData(), bIsAimRequested);
		Component->ProcessEvent(Function, ParameterBuffer.GetData());
		return true;
	}

	return false;
}


// 전투 태세 동안 질주 기능을 끔 (질주 취소 + 질주 입력 무시). 끝나면 이 클래스가 끈 경우만 다시 켬
// 전투 시작 때 이미 꺼져 있으면(게임 규칙으로 끈 경우) 건드리지 않음
void UUpperBodyLayerAnimInstance::UpdateSprintBlock(ACharacter* Character, bool bIsCombat)
{
	if (SprintBlockFunctionName.IsNone() == true) return;

	if (bIsCombat == true && bHasBlockedSprint == false)
	{
		if (IsSprintFeatureEnabled(Character) == false) return;

		if (CallSprintBlock(Character, false) == true)
		{
			bHasBlockedSprint = true;
		}

		return;
	}

	// 아직 꺼져 있을 때만 다시 켬 (전투 중 다른 곳에서 이미 켰으면 그대로)
	if (bIsCombat == false && bHasBlockedSprint == true)
	{
		if (IsSprintFeatureEnabled(Character) == false)
		{
			CallSprintBlock(Character, true);
		}

		bHasBlockedSprint = false;
	}
}


// 이 화면이 켜 둔 질주 막기·조준 요청을 되돌림
void UUpperBodyLayerAnimInstance::ReleaseLocalRequests(ACharacter* Character)
{
	if (bHasBlockedSprint == true)
	{
		CallSprintBlock(Character, true);
		bHasBlockedSprint = false;
	}

	if (bHasRequestedAim == true)
	{
		CallAimRequest(Character, false);
		bHasRequestedAim = false;
	}
}


// 레이어가 내려가거나 다시 연결될 때도 질주·조준 요청이 남지 않게 함
void UUpperBodyLayerAnimInstance::NativeUninitializeAnimation()
{
	auto* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (IsValid(Character) == true)
	{
		ReleaseLocalRequests(Character);
	}

	Super::NativeUninitializeAnimation();
}


// 캐릭터 컴포넌트 중 SprintBlockFunctionName(Enum, bool) 함수가 있는 첫 컴포넌트에 (Sprint 항목, 켜기/끄기)로 호출
bool UUpperBodyLayerAnimInstance::CallSprintBlock(ACharacter* Character, bool bIsSprintEnabled) const
{
	TInlineComponentArray<UActorComponent*> Components(Character);
	for (UActorComponent* Component : Components)
	{
		if (IsValid(Component) == false) continue;

		UFunction* Function = Component->FindFunction(SprintBlockFunctionName);
		if (Function == nullptr || Function->NumParms != 2 || Function->GetReturnProperty() != nullptr) continue;

		TArray<FProperty*> Parameters;
		for (TFieldIterator<FProperty> ParameterIterator(Function); ParameterIterator && (ParameterIterator->PropertyFlags & CPF_Parm) != 0; ++ParameterIterator)
		{
			Parameters.Add(*ParameterIterator);
		}

		if (Parameters.Num() != 2) continue;

		const FBoolProperty* BoolParameter = CastField<FBoolProperty>(Parameters[1]);
		if (BoolParameter == nullptr) continue;

		const UEnum* Enum = nullptr;
		const FEnumProperty* EnumParameter = CastField<FEnumProperty>(Parameters[0]);
		const FByteProperty* ByteParameter = CastField<FByteProperty>(Parameters[0]);
		if (EnumParameter != nullptr) Enum = EnumParameter->GetEnum();
		if (ByteParameter != nullptr) Enum = ByteParameter->Enum;
		if (Enum == nullptr) continue;

		int32 SprintIndex = INDEX_NONE;
		for (int32 EnumIndex = 0; EnumIndex < Enum->NumEnums(); ++EnumIndex)
		{
			if (Enum->GetNameStringByIndex(EnumIndex).Equals(TEXT("Sprint")) == true)
			{
				SprintIndex = EnumIndex;
				break;
			}
		}

		if (SprintIndex == INDEX_NONE) continue;

		TArray<uint8> ParameterBuffer;
		ParameterBuffer.SetNumZeroed(Function->ParmsSize);
		if (EnumParameter != nullptr)
		{
			EnumParameter->GetUnderlyingProperty()->SetIntPropertyValue(EnumParameter->ContainerPtrToValuePtr<void>(ParameterBuffer.GetData()), Enum->GetValueByIndex(SprintIndex));
		}
		else
		{
			ByteParameter->SetPropertyValue_InContainer(ParameterBuffer.GetData(), static_cast<uint8>(Enum->GetValueByIndex(SprintIndex)));
		}

		BoolParameter->SetPropertyValue_InContainer(ParameterBuffer.GetData(), bIsSprintEnabled);
		Component->ProcessEvent(Function, ParameterBuffer.GetData());
		return true;
	}

	return false;
}


// 질주 기능이 켜져 있는지 (컴포넌트 bool 변수 중 이름에 Sprint와 Enabled가 모두 있는 것, 못 찾으면 켜져 있다고 봄)
bool UUpperBodyLayerAnimInstance::IsSprintFeatureEnabled(const ACharacter* Character) const
{
	TInlineComponentArray<UActorComponent*> Components(Character);
	for (const UActorComponent* Component : Components)
	{
		if (IsValid(Component) == false) continue;
		if (Component->FindFunction(SprintBlockFunctionName) == nullptr) continue;

		for (TFieldIterator<FBoolProperty> PropertyIterator(Component->GetClass()); PropertyIterator; ++PropertyIterator)
		{
			const FString PropertyName = PropertyIterator->GetName();
			if (PropertyName.Contains(TEXT("Sprint")) == false || PropertyName.Contains(TEXT("Enabled")) == false) continue;

			return PropertyIterator->GetPropertyValue_InContainer(Component);
		}

		return true;
	}

	return true;
}


// 구동용 ABP가 루트 모션 몽타주(파쿠르·구르기 등 전신 동작)를 재생 중인지
bool UUpperBodyLayerAnimInstance::IsFullBodyActionPlaying() const
{
	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(MeshComponent) == false) return false;

	const UAnimInstance* MainInstance = MeshComponent->GetAnimInstance();
	if (IsValid(MainInstance) == false) return false;

	return MainInstance->GetRootMotionMontageInstance() != nullptr;
}


// 구동용 ABP의 조준 여부 (경로가 비어 있거나 못 찾으면 조준 안 함)
bool UUpperBodyLayerAnimInstance::ReadIsAiming() const
{
	if (AimStatePropertyPath.IsEmpty() == true) return false;

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(MeshComponent) == false) return false;

	return ReadBoolByPath(MeshComponent->GetAnimInstance(), AimStatePropertyPath);
}


// 재생 중인 칸과 다르면 비어 있는 쪽(A/B)에 새 애니를 넣고 그쪽으로 섞음
void UUpperBodyLayerAnimInstance::UpdatePoseAnimation(UAnimSequenceBase* TargetAnimation)
{
	UAnimSequenceBase* ActiveAnimation = PoseAnimationA;
	UAnimSequenceBase* InactiveAnimation = PoseAnimationB;
	if (bIsPoseBActive == true)
	{
		ActiveAnimation = PoseAnimationB;
		InactiveAnimation = PoseAnimationA;
	}

	if (ActiveAnimation == TargetAnimation) return;

	if (UpperBodyWeight <= KINDA_SMALL_NUMBER || IsValid(ActiveAnimation) == false)
	{
		PoseAnimationA = TargetAnimation;
		PoseAnimationB = TargetAnimation;
		return;
	}

	if (InactiveAnimation != TargetAnimation)
	{
		if (bIsPoseBActive == true)
		{
			PoseAnimationA = TargetAnimation;
		}
		else
		{
			PoseAnimationB = TargetAnimation;
		}
	}

	if (bIsPoseBActive == true)
	{
		bIsPoseBActive = false;
		return;
	}

	bIsPoseBActive = true;
}


// 두 손 무기 + 무기 메시 지정 + 소켓 있음일 때만 왼손을 소켓 위치로 (커브 DisableLeftHandIK = 1이면 해제)
void UUpperBodyLayerAnimInstance::UpdateLeftHandIK(const UUpperBodyLayer* DataAsset, float DeltaSeconds)
{
	LeftHandIKAlpha = 0.0f;
	LeftHandIKTargetAlpha = 0.0f;

	// 파쿠르·구르기 등 루트 모션 몽타주(전신 동작) 중에는 왼손 IK를 끔. 시작·끝에서 FullBodyActionIKBlendTime 동안 서서히 (TargetAlpha에 곱하므로 VisualMesh 쪽 HandIK도 같이)
	float TargetFullBodyActionIKScale = 1.0f;
	if (IsFullBodyActionPlaying() == true)
	{
		TargetFullBodyActionIKScale = 0.0f;
	}

	FullBodyActionIKScale = FMath::FInterpConstantTo(FullBodyActionIKScale, TargetFullBodyActionIKScale, DeltaSeconds, 1.0f / UpperBodyLayerHandIK::FullBodyActionIKBlendTime);

	if (IsValid(DataAsset) == false) return;
	if (DataAsset->bIsTwoHanded == false) return;

	UMeshComponent* CurrentWeaponMesh = WeaponMesh.Get();
	if (IsValid(CurrentWeaponMesh) == false) return;
	if (CurrentWeaponMesh->DoesSocketExist(DataAsset->LeftHandSocketName) == false) return;

	LeftHandSocketName = DataAsset->LeftHandSocketName;
	LeftHandDataAsset = DataAsset;
	LeftHandIKLocation = CurrentWeaponMesh->GetSocketLocation(DataAsset->LeftHandSocketName);

	float DisableCurveValue = 0.0f;
	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(MeshComponent) == true && IsValid(MeshComponent->GetAnimInstance()) == true)
	{
		DisableCurveValue = FMath::Clamp(MeshComponent->GetAnimInstance()->GetCurveValue(TEXT("DisableLeftHandIK")), 0.0f, 1.0f);
	}

	LeftHandIKTargetAlpha = UpperBodyWeight * (1.0f - DisableCurveValue) * FullBodyActionIKScale;

	// 총이 다른 메시(보이는 메시 등)에 붙어 있으면 이 메시는 IK 하지 않음 → 그 메시의 UUpperBodyLayerHandIKAnimInstance가 적용
	if (UpperBodyLayerHandIK::FindHoldingSkeletalMesh(CurrentWeaponMesh) != GetSkelMeshComponent()) return;

	LeftHandIKAlpha = LeftHandIKTargetAlpha;
}


// 전투 태세에서 캡슐은 조준 방향으로 바로 돌지만 몸(루트 본)은 제자리 회전으로 늦게 따라옴
// 남은 각도(캡슐 - 몸)만큼 허리를 비틀어 상체·총이 바로 조준 방향을 보게 함. 다리가 따라온 만큼 비틀기가 줄어듦
void UUpperBodyLayerAnimInstance::UpdateTurnTwist(const ACharacter* Character)
{
	TurnTwistYawDegrees = 0.0f;
	AimResidualYawDegrees = 0.0f;

	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(MeshComponent) == true && MeshComponent->GetNumBones() > 0)
	{
		const float BodyYaw = MeshComponent->GetSocketRotation(MeshComponent->GetBoneName(0)).Yaw - MeshComponent->GetRelativeRotation().Yaw;
		const float RawLagYaw = FRotator::NormalizeAxis(Character->GetActorRotation().Yaw - BodyYaw);
		float LagYaw = FMath::Clamp(RawLagYaw, -MaxTurnTwist, MaxTurnTwist);

		// MaxTurnTwist를 넘는 각도는 ±180°에 가까울수록 비틀기를 0으로 줄임
		// → ±180°에서 부호가 바뀌어도 허리가 반대로 튀지 않음 (항상 현재 각도만 사용, 이전 값 누적 없음)
		const float AbsoluteLagYaw = FMath::Abs(RawLagYaw);
		if (AbsoluteLagYaw > MaxTurnTwist && MaxTurnTwist < 180.0f)
		{
			LagYaw = LagYaw * (180.0f - AbsoluteLagYaw) / (180.0f - MaxTurnTwist);
		}

		TurnTwistYawDegrees = LagYaw * AimAlpha;

		// 조준점 보정 좌우 각도를 허리 비틀기에 더함 (Aim Offset에 좌우 샘플이 없는 무기도 적용됨)
		TurnTwistYawDegrees = TurnTwistYawDegrees + AimCorrectionRotation.Yaw;

		// 남은 각도도 보정된 조준 방향 기준 (NotifyFire·IsAimPoseReady의 15° 판정이 보정 때문에 어긋나지 않게)
		AimResidualYawDegrees = FRotator::NormalizeAxis(Character->GetBaseAimRotation().Yaw + AimCorrectionRotation.Yaw - (BodyYaw + TurnTwistYawDegrees));
	}

	TurnTwistRotation = FRotator(0.0f, TurnTwistYawDegrees / UpperBodyLayerTurnTwist::BoneCount, 0.0f);
}


// 총구가 카메라 방향과 평행하지 않고 카메라 정면 선 위 고정 거리 지점을 향하도록 보정 각도 계산 (조준 중에만, 적 유무와 상관없이 항상 같은 기준)
// 카메라 위치는 스프링암 공식으로 직접 계산 → 본인(카메라 방향)·다른 클라이언트(캡슐 Yaw + 복제 Pitch) 모두 같은 공식, 네트워크 전송 없음 (카메라 랙은 제외)
void UUpperBodyLayerAnimInstance::UpdateAimConvergence(const ACharacter* Character, const UUpperBodyLayer* DataAsset)
{
	AimCorrectionRotation = FRotator::ZeroRotator;
	if (IsValid(DataAsset) == false) return;
	if (DataAsset->bUseAimConvergence == false) return;
	if (AimAlpha <= 0.0f) return;

	const USpringArmComponent* SpringArmComponent = Character->FindComponentByClass<USpringArmComponent>();
	if (IsValid(SpringArmComponent) == false) return;

	const FRotator AimRotation = Character->GetBaseAimRotation();
	const FVector ArmOrigin = SpringArmComponent->GetComponentLocation() + SpringArmComponent->TargetOffset;
	FVector CameraLocation = ArmOrigin - AimRotation.Vector() * SpringArmComponent->TargetArmLength;
	CameraLocation = CameraLocation + FRotationMatrix(AimRotation).TransformVector(SpringArmComponent->SocketOffset);

	// 카메라 정면 선 위 고정 거리 지점 = 총구가 향할 지점
	const FVector ConvergenceLocation = CameraLocation + AimRotation.Vector() * DataAsset->AimConvergenceDistance;

	// 기준점 = 총을 드는 쪽 어깨 본 (없으면 눈높이)
	FVector AimOriginLocation = Character->GetPawnViewLocation();
	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(MeshComponent) == true && MeshComponent->DoesSocketExist(DataAsset->AimOriginBoneName) == true)
	{
		AimOriginLocation = MeshComponent->GetSocketLocation(DataAsset->AimOriginBoneName);
	}

	const FVector AimVector = ConvergenceLocation - AimOriginLocation;
	if (AimVector.IsNearlyZero() == true) return;

	FRotator CorrectionRotation = (AimVector.Rotation() - AimRotation).GetNormalized();

	// 미세 조정 각도를 더한 뒤 상한 적용
	CorrectionRotation.Yaw = CorrectionRotation.Yaw + DataAsset->AimYawOffset;
	CorrectionRotation.Pitch = CorrectionRotation.Pitch + DataAsset->AimPitchOffset;

	CorrectionRotation.Yaw = FMath::Clamp(CorrectionRotation.Yaw, -DataAsset->MaxAimCorrectionAngle, DataAsset->MaxAimCorrectionAngle);
	CorrectionRotation.Pitch = FMath::Clamp(CorrectionRotation.Pitch, -DataAsset->MaxAimCorrectionAngle, DataAsset->MaxAimCorrectionAngle);
	CorrectionRotation.Roll = 0.0f;

	AimCorrectionRotation = CorrectionRotation * AimAlpha;
}


// 무기 데이터 에셋에 Aim Offset이 있을 때만 조준 각도만큼 상체를 돌림
// 각도는 AimInterpSpeed로 부드럽게 따라가고, Aim Offset 축 단위(각도 또는 -1~1)로 바꿔서 넘김
void UUpperBodyLayerAnimInstance::UpdateAimOffset(const ACharacter* Character, const UUpperBodyLayer* DataAsset, float DeltaSeconds)
{
	AimOffsetAlpha = 0.0f;
	if (IsValid(DataAsset) == false) return;

	// 좌우는 실제 몸(루트 본) 방향 기준. 캡슐이 먼저 돌고 몸이 제자리 회전으로 따라가는 동안에도 상체가 조준 방향을 봄
	FRotator AimDelta = (Character->GetBaseAimRotation() - Character->GetActorRotation()).GetNormalized();
	const USkeletalMeshComponent* MeshComponent = GetSkelMeshComponent();
	if (IsValid(MeshComponent) == true && MeshComponent->GetNumBones() > 0)
	{
		const float BodyYaw = MeshComponent->GetSocketRotation(MeshComponent->GetBoneName(0)).Yaw - MeshComponent->GetRelativeRotation().Yaw;
		AimDelta.Yaw = FRotator::NormalizeAxis(Character->GetBaseAimRotation().Yaw - BodyYaw);
	}

	const float TargetYaw = FMath::Clamp(AimDelta.Yaw, -MaxAimYaw, MaxAimYaw);
	// 위아래는 조준점 보정 각도를 더함 (좌우는 허리 비틀기가 처리)
	const float TargetPitch = FMath::Clamp(AimDelta.Pitch + AimCorrectionRotation.Pitch, -90.0f, 90.0f);

	if (DataAsset->AimInterpSpeed > KINDA_SMALL_NUMBER)
	{
		AimYawDegrees = FMath::FInterpTo(AimYawDegrees, TargetYaw, DeltaSeconds, DataAsset->AimInterpSpeed);
		AimPitchDegrees = FMath::FInterpTo(AimPitchDegrees, TargetPitch, DeltaSeconds, DataAsset->AimInterpSpeed);
	}
	else
	{
		AimYawDegrees = TargetYaw;
		AimPitchDegrees = TargetPitch;
	}

	// 무기 Aim Offset이 없으면 각도만 계산 (평상시 고개 돌리기에서 사용)
	if (IsValid(DataAsset->AimOffset) == false) return;

	// 몸 → 캡슐 각도는 허리 비틀기가 맡으므로 Aim Offset 좌우는 캡슐 기준 남은 각도만
	CurrentAimOffset = DataAsset->AimOffset;
	const float ActorRelativeYaw = FMath::Clamp(FRotator::NormalizeAxis(Character->GetBaseAimRotation().Yaw - Character->GetActorRotation().Yaw), -MaxAimYaw, MaxAimYaw);
	AimYaw = ConvertToAimOffsetAxis(DataAsset->AimOffset, 0, FMath::Lerp(AimYawDegrees, ActorRelativeYaw, AimAlpha));
	AimPitch = ConvertToAimOffsetAxis(DataAsset->AimOffset, 1, AimPitchDegrees);

	// 조준 자세가 있는 무기는 조준 중에만, 없는 무기는 상체 애니가 섞인 만큼
	AimOffsetAlpha = UpperBodyWeight;
	if (IsValid(DataAsset->AimIdle) == true)
	{
		AimOffsetAlpha = FMath::Min(AimAlpha, UpperBodyWeight);
	}
}


// 조준 중 + 걷기·뛰기 + 조준 이동 데이터베이스 있음일 때만 다리까지 조준 이동 모션매칭으로 섞음
// 서 있을 때는 원래 모션매칭 다리 (제자리 회전 애니 사용)
void UUpperBodyLayerAnimInstance::UpdateAimLocomotion(const UUpperBodyLayer* DataAsset, int32 StateIndex, float DeltaSeconds, float AimBlendSpeed)
{
	UPoseSearchDatabase* TargetDatabase = nullptr;
	if (IsValid(DataAsset) == true)
	{
		TargetDatabase = DataAsset->AimLocomotionDatabase;
	}

	const bool bIsMoving = StateIndex == UpperBodyLayerState::Walk || StateIndex == UpperBodyLayerState::Run;
	float TargetAlpha = 0.0f;
	if (bIsAiming == true && bIsMoving == true && IsValid(TargetDatabase) == true)
	{
		CurrentAimDatabase = TargetDatabase;
		TargetAlpha = 1.0f;
	}

	AimLocomotionAlpha = FMath::FInterpConstantTo(AimLocomotionAlpha, TargetAlpha, DeltaSeconds, AimBlendSpeed);
}


// 평상시 태세(조준 자세가 풀린 만큼)에 고개를 카메라 쪽으로 (모션매칭 Strafe 때 쓰는 고개 Aim Offset, 좌우 ±MaxAimYaw). 공중에서는 끔
// 몸이 이동 방향을 볼 때만 사용. 몸이 카메라를 따라 도는 동안(항상 Strafe 프로젝트 등)은 구동용 ABP가 같은 고개 Aim Offset을 이미 적용하므로 끔 (두 번 돌지 않게)
void UUpperBodyLayerAnimInstance::UpdateRelaxedAimOffset(const UUpperBodyLayer* DataAsset, int32 StateIndex, float DeltaSeconds)
{
	bool bIsBodyFollowingMovement = false;
	const ACharacter* Character = Cast<ACharacter>(TryGetPawnOwner());
	if (IsValid(Character) == true && IsValid(Character->GetCharacterMovement()) == true)
	{
		bIsBodyFollowingMovement = Character->GetCharacterMovement()->bOrientRotationToMovement;
	}

	float TargetAlpha = 0.0f;
	if (IsValid(DataAsset) == true && IsValid(RelaxedAimOffset) == true && StateIndex != UpperBodyLayerState::Air && bIsBodyFollowingMovement == true)
	{
		TargetAlpha = 1.0f - AimAlpha;
		RelaxedAimYaw = ConvertToAimOffsetAxis(RelaxedAimOffset, 0, AimYawDegrees);
		RelaxedAimPitch = ConvertToAimOffsetAxis(RelaxedAimOffset, 1, AimPitchDegrees);
	}

	RelaxedAimAlpha = FMath::FInterpTo(RelaxedAimAlpha, TargetAlpha, DeltaSeconds, 8.0f);
}


// 축 범위가 -1~1 이내면 비율형(각도 / 90), 아니면 각도형으로 보고 축 범위 안으로 자름
float UUpperBodyLayerAnimInstance::ConvertToAimOffsetAxis(const UBlendSpace* AimOffsetAsset, int32 AxisIndex, float Degrees)
{
	const FBlendParameter& Axis = AimOffsetAsset->GetBlendParameter(AxisIndex);

	float AxisValue = Degrees;
	if (FMath::Abs(Axis.Min) <= 1.001f && FMath::Abs(Axis.Max) <= 1.001f)
	{
		AxisValue = Degrees / 90.0f;
	}

	return FMath::Clamp(AxisValue, Axis.Min, Axis.Max);
}


// "구조체변수.bool변수" 또는 "bool변수" 경로를 따라가 값을 읽음 (못 찾으면 false)
bool UUpperBodyLayerAnimInstance::ReadBoolByPath(const UObject* Owner, const FString& PropertyPath)
{
	if (IsValid(Owner) == false) return false;

	TArray<FString> Segments;
	PropertyPath.ParseIntoArray(Segments, TEXT("."), true);
	if (Segments.Num() == 0) return false;

	const UStruct* CurrentStruct = Owner->GetClass();
	const void* CurrentContainer = Owner;
	for (int32 SegmentIndex = 0; SegmentIndex < Segments.Num(); ++SegmentIndex)
	{
		const FProperty* Property = CurrentStruct->FindPropertyByName(FName(*Segments[SegmentIndex]));
		if (Property == nullptr) return false;

		const bool bIsLastSegment = SegmentIndex == Segments.Num() - 1;
		if (bIsLastSegment == true)
		{
			const FBoolProperty* BoolProperty = CastField<FBoolProperty>(Property);
			if (BoolProperty == nullptr) return false;

			return BoolProperty->GetPropertyValue_InContainer(CurrentContainer);
		}

		const FStructProperty* StructProperty = CastField<FStructProperty>(Property);
		if (StructProperty == nullptr) return false;

		CurrentContainer = StructProperty->ContainerPtrToValuePtr<void>(CurrentContainer);
		CurrentStruct = StructProperty->Struct;
	}

	return false;
}


// Enum 변수의 현재 항목 이름 (BP Enum이면 에디터에 보이는 이름)
FName UUpperBodyLayerAnimInstance::ReadEnumEntryName(const UObject* Owner, FName PropertyName)
{
	if (IsValid(Owner) == false) return NAME_None;
	if (PropertyName.IsNone() == true) return NAME_None;

	const FProperty* Property = Owner->GetClass()->FindPropertyByName(PropertyName);
	if (Property == nullptr) return NAME_None;

	const void* ValuePointer = Property->ContainerPtrToValuePtr<void>(Owner);
	const UEnum* Enum = nullptr;
	int64 Value = 0;
	if (const FEnumProperty* EnumProperty = CastField<FEnumProperty>(Property))
	{
		Enum = EnumProperty->GetEnum();
		Value = EnumProperty->GetUnderlyingProperty()->GetSignedIntPropertyValue(ValuePointer);
	}
	else if (const FByteProperty* ByteProperty = CastField<FByteProperty>(Property))
	{
		Enum = ByteProperty->Enum;
		Value = ByteProperty->GetPropertyValue(ValuePointer);
	}

	if (Enum == nullptr) return NAME_None;

	const int32 EntryIndex = Enum->GetIndexByValue(Value);
	if (EntryIndex == INDEX_NONE) return NAME_None;

	return FName(*Enum->GetAuthoredNameStringByIndex(EntryIndex));
}


void UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(ACharacter* Character, UMeshComponent* WeaponMesh)
{
	if (IsValid(Character) == false) return;

	USkeletalMeshComponent* MeshComponent = Character->GetMesh();
	if (IsValid(MeshComponent) == false) return;

	MeshComponent->ForEachAnimInstance([WeaponMesh](UAnimInstance* AnimInstance)
	{
		auto* UpperBodyInstance = Cast<UUpperBodyLayerAnimInstance>(AnimInstance);
		if (IsValid(UpperBodyInstance) == false) return;

		UpperBodyInstance->SetWeaponMesh(WeaponMesh);
	});
}


bool UUpperBodyLayerLibrary::NotifyUpperBodyOnFire(ACharacter* Character)
{
	if (IsValid(Character) == false) return false;

	USkeletalMeshComponent* MeshComponent = Character->GetMesh();
	if (IsValid(MeshComponent) == false) return false;

	bool bIsReady = false;
	MeshComponent->ForEachAnimInstance([&bIsReady](UAnimInstance* AnimInstance)
	{
		auto* UpperBodyInstance = Cast<UUpperBodyLayerAnimInstance>(AnimInstance);
		if (IsValid(UpperBodyInstance) == false) return;

		bIsReady = UpperBodyInstance->NotifyFire();
	});

	return bIsReady;
}


void UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(ACharacter* Character, bool bIsZooming)
{
	if (IsValid(Character) == false) return;

	USkeletalMeshComponent* MeshComponent = Character->GetMesh();
	if (IsValid(MeshComponent) == false) return;

	MeshComponent->ForEachAnimInstance([bIsZooming](UAnimInstance* AnimInstance)
	{
		auto* UpperBodyInstance = Cast<UUpperBodyLayerAnimInstance>(AnimInstance);
		if (IsValid(UpperBodyInstance) == false) return;

		UpperBodyInstance->SetZoomHeld(bIsZooming);
	});
}


void UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(ACharacter* Character, bool bIsFiring)
{
	if (IsValid(Character) == false) return;

	USkeletalMeshComponent* MeshComponent = Character->GetMesh();
	if (IsValid(MeshComponent) == false) return;

	MeshComponent->ForEachAnimInstance([bIsFiring](UAnimInstance* AnimInstance)
	{
		auto* UpperBodyInstance = Cast<UUpperBodyLayerAnimInstance>(AnimInstance);
		if (IsValid(UpperBodyInstance) == false) return;

		UpperBodyInstance->SetFireHeld(bIsFiring);
	});
}


// NotifyFire 반환과 같은 기준: 조준 자세로 다 섞였고 총구가 조준 방향에서 15° 안
bool UUpperBodyLayerAnimInstance::IsAimPoseReady() const
{
	const UUpperBodyLayer* DataAsset = FindCurrentDataAsset(Cast<ACharacter>(TryGetPawnOwner()));
	if (IsValid(DataAsset) == false) return true;
	if (AimAlpha < 0.99f) return false;
	if (FMath::Abs(AimResidualYawDegrees) > 15.0f) return false;

	// 지금 재생 중인 포즈 칸과 그 칸의 섞임 정도
	UAnimSequenceBase* ActivePoseAnimation = PoseAnimationA;
	float ActivePoseWeight = 1.0f - PoseBlendAlpha;
	if (bIsPoseBActive == true)
	{
		ActivePoseAnimation = PoseAnimationB;
		ActivePoseWeight = PoseBlendAlpha;
	}

	// 지금 무기 DA의 AimIdle이 재생 칸에 들어가 있고 블렌드까지 끝났을 때만 준비 완료 (무기별 자세 판정)
	if (IsValid(DataAsset->AimIdle) == true)
	{
		if (ActivePoseAnimation != DataAsset->AimIdle) return false;
		if (ActivePoseWeight < 0.99f) return false;
	}

	return true;
}


bool UUpperBodyLayerLibrary::IsUpperBodyAimReady(ACharacter* Character)
{
	if (IsValid(Character) == false) return true;

	USkeletalMeshComponent* MeshComponent = Character->GetMesh();
	if (IsValid(MeshComponent) == false) return true;

	// 상체 레이어가 없는 캐릭터는 기다릴 자세가 없음
	bool bIsReady = true;
	MeshComponent->ForEachAnimInstance([&bIsReady](UAnimInstance* AnimInstance)
	{
		const auto* UpperBodyInstance = Cast<UUpperBodyLayerAnimInstance>(AnimInstance);
		if (IsValid(UpperBodyInstance) == false) return;

		bIsReady = UpperBodyInstance->IsAimPoseReady();
	});

	return bIsReady;
}


void UUpperBodyLayerHandIKAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	LeftHandIKAlpha = 0.0f;

	// 매 프레임 팔꿈치 보정 초기화 (조건이 안 맞으면 보정 없음)
	RightElbowIKAlpha = 0.0f;
	RightElbowJointOffset = FVector::ZeroVector;

	USkeletalMeshComponent* OwnerMeshComponent = GetSkelMeshComponent();
	if (IsValid(OwnerMeshComponent) == false) return;

	auto* Character = Cast<ACharacter>(GetOwningActor());
	if (IsValid(Character) == false) return;
	if (IsValid(Character->GetMesh()) == false) return;

	// 구동용 메시의 상체 레이어에서 무기 메시·소켓 이름·IK 세기를 읽음
	const UUpperBodyLayerAnimInstance* UpperBodyInstance = nullptr;
	Character->GetMesh()->ForEachAnimInstance([&UpperBodyInstance](UAnimInstance* AnimInstance)
	{
		if (UpperBodyInstance != nullptr) return;

		UpperBodyInstance = Cast<UUpperBodyLayerAnimInstance>(AnimInstance);
	});

	if (IsValid(UpperBodyInstance) == false) return;

	// 조준 섞임만큼 현재 무기 DA의 이 ABP용 팔꿈치 오프셋 적용. 왼손 IK 조기 리턴보다 앞이라 한 손 무기(권총)도 동작
	const UUpperBodyLayer* CurrentDataAsset = UpperBodyInstance->GetCurrentDataAsset();
	if (IsValid(CurrentDataAsset) == true)
	{
		const FVector* ElbowOffset = CurrentDataAsset->AimRightElbowOffsetByVisualAnimClass.Find(GetClass());
		if (ElbowOffset != nullptr)
		{
			RightElbowJointOffset = *ElbowOffset;
			RightElbowIKAlpha = UpperBodyInstance->GetAimAlpha();
		}
	}

	if (UpperBodyInstance->GetLeftHandIKTargetAlpha() <= 0.0f) return;

	const UMeshComponent* CurrentWeaponMesh = UpperBodyInstance->GetWeaponMesh();
	if (IsValid(CurrentWeaponMesh) == false) return;
	if (UpperBodyLayerHandIK::FindHoldingSkeletalMesh(CurrentWeaponMesh) != OwnerMeshComponent) return;
	if (OwnerMeshComponent->DoesSocketExist(UpperBodyLayerHandIK::RightHandBoneName) == false) return;

	// 총은 오른손에 고정 → 오른손에서 본 소켓 위치는 항상 같음. 같은 프레임 값끼리 계산하므로 이동 중에도 밀리지 않음
	const FTransform RightHandTransform = OwnerMeshComponent->GetSocketTransform(UpperBodyLayerHandIK::RightHandBoneName, RTS_World);

	// 무기 DA의 표에서 이 ABP의 왼손 오프셋을 찾음. 표에 없으면 FindRef가 기본값(Identity = 보정 없음)을 돌려줌
	FTransform LeftHandOffset = FTransform::Identity;
	const UUpperBodyLayer* LeftHandDataAsset = UpperBodyInstance->GetLeftHandDataAsset();
	if (IsValid(LeftHandDataAsset) == true)
	{
		LeftHandOffset = LeftHandDataAsset->LeftHandOffsetByVisualAnimClass.FindRef(GetClass());
	}

	// 오프셋을 소켓 기준으로 먼저 적용 → 조준·무기 회전을 따라 보정도 같이 돎
	const FTransform SocketTransform = CurrentWeaponMesh->GetSocketTransform(UpperBodyInstance->GetLeftHandSocketName(), RTS_World);
	const FTransform CorrectedSocketTransform = LeftHandOffset * SocketTransform;
	LeftHandIKOffset = RightHandTransform.InverseTransformPosition(CorrectedSocketTransform.GetLocation());

	// 보정된 소켓 회전을 왼손 회전 목표로 사용
	LeftHandIKRotation = CorrectedSocketTransform.Rotator();

	LeftHandIKAlpha = UpperBodyInstance->GetLeftHandIKTargetAlpha();
}
