#include "Monster/AI/Tasks/BTTask_NF_MonsterLightningRoar.h"
#include "AIController.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "BehaviorTree/BehaviorTreeComponent.h"
#include "GameFramework/Pawn.h"
#include "GameplayAbilitySpec.h"
#include "GAS/Tags/NFTag_Monster.h"

UBTTask_NF_MonsterLightningRoar::UBTTask_NF_MonsterLightningRoar()
{
	NodeName = TEXT("Monster Lightning Roar");
	bNotifyTick = true;
}

EBTNodeResult::Type UBTTask_NF_MonsterLightningRoar::ExecuteTask(
	UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const AAIController* Controller = OwnerComp.GetAIOwner();
	if (!Controller || !Controller->HasAuthority()) { return EBTNodeResult::Failed; }
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Controller->GetPawn());
	if (!ASC) { return EBTNodeResult::Failed; }
	FGameplayTagContainer Tags;
	Tags.AddTag(NFTag_Monster::Ability_Monster_LightningRoar);
	if (ASC->TryActivateAbilitiesByTag(Tags, false)) { return EBTNodeResult::InProgress; }
	return EBTNodeResult::Failed;
}

void UBTTask_NF_MonsterLightningRoar::TickTask(
	UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory, float DeltaSeconds)
{
	Super::TickTask(OwnerComp, NodeMemory, DeltaSeconds);
	const AAIController* Controller = OwnerComp.GetAIOwner();
	if (!Controller) { FinishLatentTask(OwnerComp, EBTNodeResult::Failed); return; }
	UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Controller->GetPawn());
	if (!ASC) { FinishLatentTask(OwnerComp, EBTNodeResult::Failed); return; }
	FGameplayTagContainer Tags;
	Tags.AddTag(NFTag_Monster::Ability_Monster_LightningRoar);
	TArray<FGameplayAbilitySpec*> Specs;
	ASC->GetActivatableGameplayAbilitySpecsByAllMatchingTags(Tags, Specs, false);
	for (const FGameplayAbilitySpec* Spec : Specs)
	{
		if (Spec && Spec->IsActive()) { return; }
	}
	FinishLatentTask(OwnerComp, EBTNodeResult::Succeeded);
}

EBTNodeResult::Type UBTTask_NF_MonsterLightningRoar::AbortTask(
	UBehaviorTreeComponent& OwnerComp, uint8* NodeMemory)
{
	const AAIController* Controller = OwnerComp.GetAIOwner();
	if (Controller)
	{
		UAbilitySystemComponent* ASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Controller->GetPawn());
		if (ASC)
		{
			FGameplayTagContainer Tags;
			Tags.AddTag(NFTag_Monster::Ability_Monster_LightningRoar);
			ASC->CancelAbilities(&Tags);
		}
	}
	return EBTNodeResult::Aborted;
}
