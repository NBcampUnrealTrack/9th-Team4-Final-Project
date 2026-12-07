#include "NFGA_Downed.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Player/Character/Component/NF_PlayerLifeComponent.h"
#include "Common/GAS/GEManager/Data/NF_PlayerGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"

UNFGA_Downed::UNFGA_Downed()
{
	// 캐릭마다 별도로 GA 상태 관리
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	
	// 서버에서 기절 행동 처리
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
	
	ActivationOwnedTags.AddTag(NFTag_Player::Player_State_Invincible);
	
	FGameplayTagContainer AssetTags = GetAssetTags();
	AssetTags.AddTag(NFTag_LifeState::Ability_Life_Downed);
	SetAssetTags(AssetTags);
}

void UNFGA_Downed::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	const bool bIsServer = ActorInfo && ActorInfo->IsNetAuthority();
	
	UKismetSystemLibrary::PrintString(this, FString::Printf(TEXT("[Downed] GA 실행 - %s"),
		bIsServer ? TEXT("SERVER") : TEXT("CLIENT")), true, true,
		bIsServer ? FColor::Green : FColor::Magenta, 5.0f);
	
	UAbilitySystemComponent* ASC = GetAbilitySystemComponentFromActorInfo();
	if (IsValid(ASC) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	// 기절 순간 사격·근접공격·스킬 등 실행 중인 GA를 이 GA만 빼고 모두 취소
	ASC->CancelAllAbilities(this);
	
	auto* NF_PlayerDataAsset = Cast<UNF_PlayerDataAsset>(GetCurrentSourceObject());
	if (IsValid(NF_PlayerDataAsset) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	auto* MontageTask = UNF_GASFunctionLibrary::NF_PlayMontageAndWait(this, NF_PlayerDataAsset->DownedMontage);
	if (MontageTask == nullptr) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::OnTaskEnd);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::OnTaskEnd);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::OnTaskEnd);
	MontageTask->ReadyForActivation();
	
	// OnPlayerDisableMovement();
	
	const float MaxDownedHealth = ASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetMaxDownedHealthAttribute());
	ASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetDownedHealthAttribute(), MaxDownedHealth);
	
	const auto& NF_DownedHPDecrease_GEClass = UNF_GEManagerSubsystem::FindEffect(this, &UNF_PlayerGEDataAsset::NF_DownedHPDecrease_GEClass);
	UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelfWithSetByCaller(GetAbilitySystemComponentFromActorInfo(), NF_DownedHPDecrease_GEClass,
		NF_PlayerDataAsset->DownedHPDecreaseAmount,NFTag_Player::Data_Damage);
}

void UNFGA_Downed::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	ACharacter* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	
	const bool bIsServer = ActorInfo && ActorInfo->IsNetAuthority();
	
	UKismetSystemLibrary::PrintString(
	Character,
	FString::Printf(
		TEXT("[Downed] GA 종료 - %s"),
		bIsServer ? TEXT("SERVER") : TEXT("CLIENT")),
	true, true,
	bIsServer ? FColor::Green : FColor::Magenta,
	5.0f);
	
	if (IsValid(Character))
	{
		UNF_PlayerLifeComponent* LifeComponent = Character->FindComponentByClass<UNF_PlayerLifeComponent>();
		
		// 소생해서 Alive가 되면 이동 가능
		if (IsValid(LifeComponent) && LifeComponent->GetLifeState() == ENFPlayerLifeState::Alive)
		{
			if (UCharacterMovementComponent* Movement = Character->GetCharacterMovement())
			{
				Movement->SetMovementMode(MOVE_Walking);
			}
		}
	}
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
