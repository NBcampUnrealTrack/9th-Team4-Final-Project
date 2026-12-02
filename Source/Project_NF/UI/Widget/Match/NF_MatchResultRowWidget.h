#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Blueprint/IUserObjectListEntry.h"
#include "NF_MatchResultRowWidget.generated.h"

class UImage;

UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_MatchResultRowWidget : public UUserWidget, public IUserObjectListEntry
{
	GENERATED_BODY()

protected:
	virtual void NativeOnListItemObjectSet(UObject* ListItemObject) override;
	virtual void NativeOnEntryReleased() override;

	// 본인 행 하이라이트 이미지. 없으면 무시한다.
	UPROPERTY(BlueprintReadOnly, Category = "NF|UI|MatchResult", meta = (BindWidgetOptional))
	TObjectPtr<UImage> LocalPlayerStar;
};