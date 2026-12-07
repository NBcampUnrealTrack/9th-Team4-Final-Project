#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "NFGE_OutOfCombatHeal.generated.h"

// GA가 비전투 조건을 검사한 뒤 적용하는 1회 회복 GE.
UCLASS()
class PROJECT_NF_API UNFGE_OutOfCombatHeal : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UNFGE_OutOfCombatHeal();
};
