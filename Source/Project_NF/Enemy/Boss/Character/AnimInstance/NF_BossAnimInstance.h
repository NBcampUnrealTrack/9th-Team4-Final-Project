#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "NF_BossAnimInstance.generated.h"

/**
 * Parent class for boss Animation Blueprints. Mirrors the replicated boss state every frame so the AnimGraph
 * can pick the stage idle (bIsStage2) and the death pose (bIsDefeated). Pattern and stage-transition montages
 * play through the graph's DefaultSlot.
 */
UCLASS()
class PROJECT_NF_API UNF_BossAnimInstance : public UAnimInstance
{
	GENERATED_BODY()

public:
	virtual void NativeUpdateAnimation(float DeltaSeconds) override;

protected:
	UPROPERTY(BlueprintReadOnly, Category = "NF|Boss|Animation")
	int32 BossStage = 1;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Boss|Animation")
	bool bIsStage2 = false;

	UPROPERTY(BlueprintReadOnly, Category = "NF|Boss|Animation")
	bool bIsDefeated = false;
};
