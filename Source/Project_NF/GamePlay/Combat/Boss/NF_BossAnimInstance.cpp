#include "GamePlay/Combat/Boss/NF_BossAnimInstance.h"

#include "GamePlay/Combat/Boss/NF_BossBase.h"

void UNF_BossAnimInstance::NativeUpdateAnimation(const float DeltaSeconds)
{
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (const ANF_BossBase* Boss = Cast<ANF_BossBase>(GetOwningActor()))
	{
		BossStage = Boss->GetBossStage();
		bIsStage2 = BossStage >= 2;
		bIsDefeated = Boss->IsDefeated();
	}
}
