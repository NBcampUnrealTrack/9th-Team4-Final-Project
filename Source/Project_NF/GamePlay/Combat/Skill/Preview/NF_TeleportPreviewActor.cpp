#include "GamePlay/Combat/Skill/Preview/NF_TeleportPreviewActor.h"

#include "GamePlay/Combat/Components/NF_AreaIndicatorComponent.h"
#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Teleport.h"

ANF_TeleportPreviewActor::ANF_TeleportPreviewActor()
{
	bAutomaticComposition = false;
	AreaIndicator = CreateDefaultSubobject<UNF_AreaIndicatorComponent>(TEXT("AreaIndicator"));
}

void ANF_TeleportPreviewActor::UpdatePreview_Implementation()
{
	const auto* Teleport = Cast<UNFGA_Teleport>(GetSourceAbility());
	FVector Ground, Arrival;
	FNF_SkillPreviewData Data;
	if (Teleport && GetPreviewData(Data) && Teleport->GetTeleportPreview(Ground, Arrival))
	{
		SetActorLocation(Ground);
		AreaIndicator->ShowArea(Ground, Data.DisplayRadius, FVector::UpVector);
	}
	else { AreaIndicator->HideArea(); }
}
