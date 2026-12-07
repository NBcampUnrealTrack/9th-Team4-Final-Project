#include "NFGA_HitReact.h"

#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"

#include "Common/GAS/Tags/NFTag_Player.h"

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
	
	//서버에서만 큐 실행 → 모든 클라로 멀티캐스트
	if (HasAuthority(&ActivationInfo) == true)
	{
		if (TriggerEventData != nullptr)
		{
			FGameplayCueParameters CueParameters;
			UAbilitySystemGlobals::Get().InitGameplayCueParameters(CueParameters, TriggerEventData->ContextHandle);
			
			//공격 종류 태그 전달 → 큐 BP에서 AggregatedSourceTags로 칼/총 구분
			CueParameters.AggregatedSourceTags = TriggerEventData->InstigatorTags;
			
			GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(NFTag_Player::GameplayCue_Player_HitReactSound, CueParameters);
			
			//몽타주 큐용 파라미터 (사운드 큐 파라미터는 그대로 두고 복사)
			FGameplayCueParameters HitReactCueParameters = CueParameters;
			//GA의 SourceObject(PlayerDataAsset)를 담아 GC가 HitReact_01/02를 꺼내 쓰게 함
			HitReactCueParameters.SourceObject = GetCurrentSourceObject();
			
			//피격 몽타주 GC 실행 (몽타주 선택·재생은 BP_NFGC_HitReact가 담당, ASC 몽타주 자리를 쓰지 않음)
			GetAbilitySystemComponentFromActorInfo()->ExecuteGameplayCue(NFTag_Player::GameplayCue_Player_HitReact, HitReactCueParameters);
		}
	}
	
	//몽타주 재생 없이 큐만 보내고 바로 종료
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

