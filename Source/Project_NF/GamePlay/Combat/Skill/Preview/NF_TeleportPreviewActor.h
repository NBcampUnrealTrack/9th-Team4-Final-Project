#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Preview/NF_SkillPreviewActor.h"
#include "NF_TeleportPreviewActor.generated.h"

class UNF_AreaIndicatorComponent;

// 텔레포트 도착 공간이 유효할 때만 표시하는 로컬 프리뷰. BP에서 범위 표시 머티리얼 변경 가능.
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_TeleportPreviewActor : public ANF_SkillPreviewActor
{
	GENERATED_BODY()
public:
	ANF_TeleportPreviewActor();
protected:
	virtual void UpdatePreview_Implementation() override;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Teleport")
	TObjectPtr<UNF_AreaIndicatorComponent> AreaIndicator;
};
