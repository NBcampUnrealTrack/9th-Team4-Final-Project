#pragma once

#include "CoreMinimal.h"
#include "Components/Button.h"
#include "NF_BuildItemButton.generated.h"

// WBP_BuildCatalogEntry에 저장된 버튼 타입. 클릭 처리는 WBP에서 UButton::OnClicked에 연결한다.
UCLASS()
class PROJECT_NF_API UNF_BuildItemButton : public UButton
{
	GENERATED_BODY()
};
