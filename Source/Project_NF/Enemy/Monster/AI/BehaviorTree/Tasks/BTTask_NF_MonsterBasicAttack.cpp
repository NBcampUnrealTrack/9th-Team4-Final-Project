#include "BTTask_NF_MonsterBasicAttack.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemInterface.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "GameFramework/Pawn.h"
#include "GameplayAbilitySpec.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "Enemy/Monster/Character/NF_Monster.h"

namespace
{
	bool IsBasicAttackAbilityActive(const UAbilitySystemComponent* MonsterASC)
	{
		if (!MonsterASC)
		{
			return false;
		}

		FGameplayTagContainer AbilityTags;
		AbilityTags.AddTag(NFTag_Monster::Ability_Monster_BasicAttack);

		TArray<FGameplayAbilitySpec*> MatchingAbilitySpecs;
		MonsterASC->GetActivatableGameplayAbilitySpecsByAllMatchingTags(
			AbilityTags,
			MatchingAbilitySpecs,
			false);

		for (const FGameplayAbilitySpec* AbilitySpec : MatchingAbilitySpecs)
		{
			if (AbilitySpec && AbilitySpec->IsActive())
			{
				return true;
			}
		}

		return false;
	}
}

UBTTask_NF_MonsterBasicAttack::UBTTask_NF_MonsterBasicAttack()
{
	NodeName = TEXT("Monster Basic Attack");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_NF_MonsterBasicAttack::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory)
{
	ANF_MonsterAIController* MonsterAIController =
		Cast<ANF_MonsterAIController>(OwnerComp.GetAIOwner());
	if (!IsValid(MonsterAIController)) { return EBTNodeResult::Failed; }

	ANF_Monster* Monster = Cast<ANF_Monster>(MonsterAIController->GetPawn());
	AActor* TargetActor = MonsterAIController->GetCurrentTargetActor();
	if (!IsValid(Monster) || !IsValid(TargetActor)) { return EBTNodeResult::Failed; }

	const float StartRange = Monster->GetBasicAttackStartRange();
	if (StartRange <= 0.0f || FVector::DistSquared(
		Monster->GetActorLocation(), TargetActor->GetActorLocation()) > FMath::Square(StartRange))
	{
		return EBTNodeResult::Failed;
	}

	UAbilitySystemComponent* MonsterASC = Monster->GetAbilitySystemComponent();
	if (!MonsterASC) { return EBTNodeResult::Failed; }

	FGameplayTagContainer AbilityTags;

	AbilityTags.AddTag(
		NFTag_Monster::Ability_Monster_BasicAttack);

	const bool bActivated =
		MonsterASC->TryActivateAbilitiesByTag(
			AbilityTags,
			true);

	return bActivated
		? EBTNodeResult::InProgress
		: EBTNodeResult::Failed;
}

void UBTTask_NF_MonsterBasicAttack::TickTask(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	Super::TickTask(OwnerComp, NodeMemory, DeltaSeconds);

	AAIController* OwnerAIController = OwnerComp.GetAIOwner();
	APawn* MonsterPawn = OwnerAIController
		? OwnerAIController->GetPawn()
		: nullptr;
	IAbilitySystemInterface* AbilitySystemInterface =
		Cast<IAbilitySystemInterface>(MonsterPawn);
	UAbilitySystemComponent* MonsterASC = AbilitySystemInterface
		? AbilitySystemInterface->GetAbilitySystemComponent()
		: nullptr;

	if (!MonsterASC)
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	ANF_MonsterAIController* MonsterController =
		Cast<ANF_MonsterAIController>(OwnerAIController);
	AActor* TargetActor = MonsterController
		? MonsterController->GetCurrentTargetActor()
		: nullptr;

	if (!IsValid(TargetActor))
	{
		FGameplayTagContainer AbilityTags;
		AbilityTags.AddTag(NFTag_Monster::Ability_Monster_BasicAttack);
		MonsterASC->CancelAbilities(&AbilityTags, nullptr, nullptr);

		FinishLatentTask(OwnerComp, EBTNodeResult::Failed);
		return;
	}

	if (!IsBasicAttackAbilityActive(MonsterASC))
	{
		FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
	}
}
