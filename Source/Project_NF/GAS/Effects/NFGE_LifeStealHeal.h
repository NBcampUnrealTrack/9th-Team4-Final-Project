#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "NFGE_LifeStealHeal.generated.h"

// 흡혈로 HP만 회복한다. 실드에는 Modifier를 적용하지 않는다.
UCLASS()
class PROJECT_NF_API UNFGE_LifeStealHeal : public UGameplayEffect
{
	GENERATED_BODY()
public:
	UNFGE_LifeStealHeal();
};
