#include "NFGA_MonsterBasicAttack.h"
#include "AIController.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Animation/AnimMontage.h"
#include "Common/GAS/Tags/NFTag_Monster.h"

UNFGA_MonsterBasicAttack::UNFGA_MonsterBasicAttack()
{
    InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

    FGameplayTagContainer AssetTags = GetAssetTags();
    AssetTags.AddTag(
        NFTag_Monster::Ability_Monster_BasicAttack);
    SetAssetTags(AssetTags);

    ActivationOwnedTags.AddTag(
        NFTag_Monster::State_Monster_Attacking);

    ActivationBlockedTags.AddTag(
        NFTag_Monster::State_Monster_Dead);

    ActivationBlockedTags.AddTag(
        NFTag_Monster::State_Monster_Stunned);

    ActivationBlockedTags.AddTag(
        NFTag_Monster::State_Monster_Attacking);
}

void UNFGA_MonsterBasicAttack::ActivateAbility(
    const FGameplayAbilitySpecHandle Handle,
    const FGameplayAbilityActorInfo* ActorInfo,
    const FGameplayAbilityActivationInfo ActivationInfo,
    const FGameplayEventData* TriggerEventData)
{     
    const auto ValidMontages = AttackMontages.FilterByPredicate([](const TObjectPtr<UAnimMontage>& Montage)
    {
        return IsValid(Montage.Get());
    });

    UAnimMontage* SelectedMontage = AttackMontage;
    if (!ValidMontages.IsEmpty())
    {
        SelectedMontage = ValidMontages[FMath::RandHelper(ValidMontages.Num())].Get();
    }
    
    if (!SelectedMontage || !CommitAbility(
        Handle,
        ActorInfo,
        ActivationInfo))
    {
        EndAbility(
            Handle,
            ActorInfo,
            ActivationInfo,
            true,
            true);

        return;
    }

    if (ActorInfo->IsNetAuthority())
    {
        if (ANF_Monster* Monster = Cast<ANF_Monster>(ActorInfo->AvatarActor.Get()))
        {
            if (AAIController* Controller = Cast<AAIController>(Monster->GetController()))
            {
                Controller->StopMovement();
            }
            Monster->GetCharacterMovement()->StopMovementImmediately();
        }
    }

    UAbilityTask_PlayMontageAndWait* MontageTask =
        UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(
            this,
            NAME_None,
            SelectedMontage);

    MontageTask->OnCompleted.AddDynamic(
        this,
        &UNFGA_MonsterBasicAttack::HandleMontageCompleted);

    MontageTask->OnInterrupted.AddDynamic(
        this,
        &UNFGA_MonsterBasicAttack::HandleMontageInterrupted);

    MontageTask->OnCancelled.AddDynamic(
        this,
        &UNFGA_MonsterBasicAttack::HandleMontageInterrupted);

    MontageTask->ReadyForActivation();
}

void UNFGA_MonsterBasicAttack::HandleMontageCompleted()
{
    EndAbility(
        CurrentSpecHandle,
        CurrentActorInfo,
        CurrentActivationInfo,
        true,
        false);
}

void UNFGA_MonsterBasicAttack::HandleMontageInterrupted()
{
    EndAbility(
        CurrentSpecHandle,
        CurrentActorInfo,
        CurrentActivationInfo,
        true,
        true);
}
