#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "UI/Data/Enum/NF_BuffStatusTypes.h"
#include "NF_BuffIconWidget.generated.h"

class UImage;
class UTextBlock;
class UTexture2D;

// 버프창 아이콘 한 칸. NF_BuffDebuffWidget이 생성하고 재사용한다.
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNF_BuffIconWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void SetBuffStatus(UTexture2D* Icon, const FNF_BuffStatusEntry& Status);

	const FNF_BuffStatusEntry& GetBuffStatus() const { return CurrentStatus; }

protected:
	UPROPERTY(meta = (BindWidget))
	TObjectPtr<UImage> IMG_Icon;

	// 있으면 스택이 2 이상일 때만 표시한다.
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_Stack;

private:
	UPROPERTY(Transient)
	FNF_BuffStatusEntry CurrentStatus;
};
