#include "NFGA_MonsterWaterPrison.h"

#include "Enemy/Monster/Character/NF_Monster.h"
#include "Enemy/Monster/Component/NF_MonsterWaterPrisonComponent.h"

UNFGA_MonsterWaterPrison::UNFGA_MonsterWaterPrison()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

void UNFGA_MonsterWaterPrison::ActivateAbility(
	const FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetAvatarActorFromActorInfo());
	UNF_MonsterWaterPrisonComponent* WaterPrison = nullptr;
	if (IsValid(Monster) && Monster->HasAuthority())
	{
		WaterPrison = Monster->FindComponentByClass<UNF_MonsterWaterPrisonComponent>();
	}

	if (!IsValid(WaterPrison) || !WaterPrison->ConsumeExplosionRequest()
		|| !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	UE_LOG(LogTemp, Log, TEXT("Water prison explosion | Monster=%s | Radius=%.1f"),
		*GetNameSafe(Monster), ExplosionRadius);
	Monster->ApplyLandingDamage(
		Monster->GetActorLocation(),
		ExplosionRadius,
		ExplosionDamageMultiplier,
		false);
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
