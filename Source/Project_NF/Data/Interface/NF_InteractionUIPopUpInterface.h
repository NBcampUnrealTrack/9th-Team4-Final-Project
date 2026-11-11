#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Component/NF_InteractionPopUpComponent.h"
#include "UObject/Interface.h"
#include "NF_InteractionUIPopUpInterface.generated.h"

class APlayerController;

UINTERFACE()
class UNF_InteractionUIPopUpInterface : public UInterface
{
	GENERATED_BODY()
};

class PROJECT_NF_API INF_InteractionUIPopUpInterface
{
	GENERATED_BODY()

public:
	virtual void ShowInteractionPopUp(APlayerController* ViewingController, bool IsShow)
	{
		AActor* ShowActor = Cast<AActor>(_getUObject());
		if (!IsValid(ShowActor)) return;

		UNF_InteractionPopUpComponent* PopUpComponent =ShowActor->FindComponentByClass<UNF_InteractionPopUpComponent>();
		if (!IsValid(PopUpComponent)) return;
		
		if (IsShow == false)
		{
			PopUpComponent->HidePopUp(ViewingController);
			return;
		}
		
		PopUpComponent->ShowPopUp(ViewingController);
	}

	//virtual void HideInteractionPopUp(APlayerController* ViewingController);
};


