#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotify.h"
#include "GameplayTagContainer.h"
#include "AN_NF_BossGameplayEvent.generated.h"

/**
 * Sends EventTag as a GameplayEvent to the boss that owns the mesh, on the authority only.
 * Boss pattern GAs wait for these events (e.g. Event.Boss.GravityWell.Fire) to time gameplay to the animation.
 * Note: boss montages are played through ANF_SkillCastVisual, which skips dedicated servers, so on a dedicated
 * server the notify never fires; patterns therefore keep a timer fallback with the same timing.
 */
UCLASS(meta = (DisplayName = "NF Boss Gameplay Event"))
class PROJECT_NF_API UAN_NF_BossGameplayEvent : public UAnimNotify
{
	GENERATED_BODY()

public:
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Boss", meta = (Categories = "Event.Boss"))
	FGameplayTag EventTag;

	virtual void Notify(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
		const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;
};
