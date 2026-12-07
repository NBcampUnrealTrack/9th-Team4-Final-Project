#include "BTService_NF_MonsterUpdateLastLc.h"

#include "BehaviorTree/BehaviorTreeComponent.h"
#include "BehaviorTree/BlackboardComponent.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "Enemy/Monster/Character/NF_Monster.h"

UBTService_NF_MonsterUpdateLastLc::
UBTService_NF_MonsterUpdateLastLc()
{
	NodeName = TEXT("Update Monster Last Known Location");

	bNotifyTick = true;

	Interval = 0.25f;
	RandomDeviation = 0.0f;
}

void UBTService_NF_MonsterUpdateLastLc::TickNode(
	UBehaviorTreeComponent& OwnerComp,
	uint8* NodeMemory,
	float DeltaSeconds)
{
	Super::TickNode(
		OwnerComp,
		NodeMemory,
		DeltaSeconds);

	ANF_MonsterAIController* MonsterAIController =
		Cast<ANF_MonsterAIController>(
			OwnerComp.GetAIOwner());

	if (!MonsterAIController) {	return;	}

	MonsterAIController->UpdateLastKnownLocation();

	UBlackboardComponent* BlackboardComponent = OwnerComp.GetBlackboardComponent();
	if (!BlackboardComponent) { return; }

	const ANF_Monster* Monster = Cast<ANF_Monster>(MonsterAIController->GetPawn());
	const AActor* TargetActor = MonsterAIController->GetCurrentTargetActor();
	bool bInBasicAttackRange = false;

	if (IsValid(Monster) && IsValid(TargetActor))
	{
		// 기본 공격 태스크와 같은 시작 사거리와 3D 거리 기준을 사용한다.
		const float StartRange = Monster->GetBasicAttackStartRange();
		bInBasicAttackRange = StartRange > 0.0f
			&& FVector::DistSquared(Monster->GetActorLocation(), TargetActor->GetActorLocation())
				<= FMath::Square(StartRange);
	}

	BlackboardComponent->SetValueAsBool(TEXT("TargetInBasicAttackRange"), bInBasicAttackRange);
}
