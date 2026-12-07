#include "Animation/MotionMatchingAnimInstance.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Component/MotionMatchingComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"

void UMotionMatchingAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();

	CacheOwnerReferences();
	CopyComponentValues();
}


void UMotionMatchingAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);

	// 빙의 변경·리스폰 등으로 소유 캐릭터가 바뀌었을 수 있으므로 비어 있으면 다시 찾는다
	if (IsValid(OwningCharacter) == false || IsValid(MotionMatchingComponent) == false)
	{
		CacheOwnerReferences();
	}

	CopyComponentValues();

	// 매 프레임 기절 태그 여부를 복사 (ABP 기어가기 전환용)
	bIsOwnerDowned = false;
	const UAbilitySystemComponent* AbilitySystemComponent = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(OwningCharacter);
	if (IsValid(AbilitySystemComponent) == true && AbilitySystemComponent->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true)
	{
		bIsOwnerDowned = true;
	}
	
	// 기절 중 사망(DownedDeath + Dead)이면 사망 몽타주 밑의 기본 포즈도 크롤로 유지해 선 자세가 섞이지 않게 함
	if (IsValid(AbilitySystemComponent) == true && AbilitySystemComponent->HasMatchingGameplayTag(NFTag_Player::Player_State_DownedDeath) == true)
	{
		if (AbilitySystemComponent->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true)
		{
			bIsOwnerDowned = true;
		}
	}
	
	// 사망 중이면 ABP에서 IK 계열(Stride Warping / Foot Placement / Leg IK)을 끔
	bIsOwnerDead = false;
	if (IsValid(AbilitySystemComponent) == true && AbilitySystemComponent->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true)
	{
		bIsOwnerDead = true;
	}
}


UCharacterMovementComponent* UMotionMatchingAnimInstance::GetOwningCharacterMovement() const
{
	if (IsValid(OwningCharacter) == false) return nullptr;

	return OwningCharacter->GetCharacterMovement();
}


void UMotionMatchingAnimInstance::SetTraversalInteractionTransform(const FTransform& NewInteractionTransform)
{
	TraversalInteractionTransform = NewInteractionTransform;
}


FTransform UMotionMatchingAnimInstance::GetTraversalInteractionTransformFromAnimInstance(const UAnimInstance* AnimInstance)
{
	const UMotionMatchingAnimInstance* MotionMatchingAnimInstance = Cast<UMotionMatchingAnimInstance>(AnimInstance);
	if (IsValid(MotionMatchingAnimInstance) == false) return FTransform::Identity;

	return MotionMatchingAnimInstance->TraversalInteractionTransform;
}


void UMotionMatchingAnimInstance::CacheOwnerReferences()
{
	OwningCharacter = Cast<ACharacter>(TryGetPawnOwner());
	MotionMatchingComponent = nullptr;
	if (IsValid(OwningCharacter) == false) return;

	MotionMatchingComponent = OwningCharacter->FindComponentByClass<UMotionMatchingComponent>();
}


void UMotionMatchingAnimInstance::CopyComponentValues()
{
	if (IsValid(MotionMatchingComponent) == false) return;

	OwnerGait = MotionMatchingComponent->GetGait();
	OwnerInputState = MotionMatchingComponent->GetCharacterInputState();
	OwnerLandVelocity = MotionMatchingComponent->GetLandVelocity();
	bIsOwnerJustLanded = MotionMatchingComponent->IsJustLanded();
}
