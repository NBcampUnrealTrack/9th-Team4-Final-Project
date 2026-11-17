#include "NFGA_HitReact.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"

#include "Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "DSP/BufferDiagnostics.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Player/Data/NF_PlayerDataAsset.h"

UNFGA_HitReact::UNFGA_HitReact()
{
	// BPToCPP Auto-Generated Tag Setup Begin
	{
		FAbilityTriggerData TriggerData;
		TriggerData.TriggerTag = FGameplayTag(NFTag_Player::Player_Event_HitReact);
		TriggerData.TriggerSource = EGameplayAbilityTriggerSource::GameplayEvent;
		AbilityTriggers.Add(TriggerData);
	}
	// BPToCPP Auto-Generated Tag Setup End
	
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	bRetriggerInstancedAbility = true;
}

void UNFGA_HitReact::ActivateAbility(const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	UE_LOG(LogTemp, Warning,TEXT("Action HitReact!!"));
	
	//서버에서만 큐 실행 → 모든 클라로 멀티캐스트. 몽타주 실패와 무관하게 실행되도록 DataAsset 검사보다 위에 둠
	if (HasAuthority(&ActivationInfo) == true)
	{
		if (TriggerEventData != nullptr)
		{
			FGameplayCueParameters CueParameters;
			UAbilitySystemGlobals::Get().InitGameplayCueParameters(CueParameters, TriggerEventData->ContextHandle);
			
			//공격 종류 태그 전달 → 큐 BP에서 AggregatedSourceTags로 칼/총 구분
			CueParameters.AggregatedSourceTags = TriggerEventData->InstigatorTags;
			
			GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(NFTag_Player::GameplayCue_Player_HitReactSound, CueParameters);
		}
	}
	
	auto* NF_PlayerDataAsset = Cast<UNF_PlayerDataAsset>(GetCurrentSourceObject());
	if (IsValid(NF_PlayerDataAsset) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
	
	if (bIsBeenAlreadyAction == false)
	{
		bIsBeenAlreadyAction = true;
		HitReactMontage = NF_PlayerDataAsset->HitReact_01;
	}

	else
	{
		bIsBeenAlreadyAction = false;
		HitReactMontage = NF_PlayerDataAsset->HitReact_02;
	}
	
	UNF_GASFunctionLibrary::NF_PlayMontageAndWaitWithEndAbility(this, HitReactMontage);
}

