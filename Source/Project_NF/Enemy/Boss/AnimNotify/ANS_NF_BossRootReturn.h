#pragma once

#include "CoreMinimal.h"
#include "Animation/AnimNotifies/AnimNotifyState.h"
#include "ANS_NF_BossRootReturn.generated.h"

/**
 * Put this over a whole "walk back" montage (e.g. AS_SciFi_Dino_Gunner_Walk_B_RM_Montage).
 * Boss meshes do not consume root motion, so an attack whose root bone ends displaced (Attack1 lunges forward)
 * snaps back to the origin when it blends out. While this montage plays, the owning boss offsets its mesh so the
 * walk starts where the previous pose's root was and arrives at the origin when the montage's root motion ends.
 * Runs locally on every machine that plays the montage; nothing is replicated.
 */
UCLASS(meta = (DisplayName = "NF Boss Root Return"))
class PROJECT_NF_API UANS_NF_BossRootReturn : public UAnimNotifyState
{
	GENERATED_BODY()

public:
	virtual void NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation, float TotalDuration,
		const FAnimNotifyEventReference& EventReference) override;
	virtual FString GetNotifyName_Implementation() const override;
};
