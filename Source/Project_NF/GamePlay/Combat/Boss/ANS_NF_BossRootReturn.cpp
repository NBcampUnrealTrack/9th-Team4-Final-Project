#include "GamePlay/Combat/Boss/ANS_NF_BossRootReturn.h"

#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"

void UANS_NF_BossRootReturn::NotifyBegin(USkeletalMeshComponent* MeshComp, UAnimSequenceBase* Animation,
	float TotalDuration, const FAnimNotifyEventReference& EventReference)
{
	Super::NotifyBegin(MeshComp, Animation, TotalDuration, EventReference);
	ANF_BossBase* Boss = MeshComp ? Cast<ANF_BossBase>(MeshComp->GetOwner()) : nullptr;
	if (IsValid(Boss) && Boss->GetBossSkeletalMesh() == MeshComp)
	{
		Boss->BeginMontageRootReturn(Cast<UAnimMontage>(Animation));
	}
}

FString UANS_NF_BossRootReturn::GetNotifyName_Implementation() const
{
	return TEXT("NF Boss Root Return");
}
