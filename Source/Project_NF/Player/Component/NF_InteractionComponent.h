#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_InteractionComponent.generated.h"


UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_InteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_InteractionComponent();
	
	void TryInteraction(APlayerController* SendController);
	
	void SetInteractionRange(float NewValue) {InteractionRange = NewValue;}

protected:
	UFUNCTION(Server, Reliable)
	void ServerRPC_TryInteraction(APlayerController* SendController, AActor* TargetActor);
	
	FHitResult GetActorFromLineTrace();
	

private:
	float InteractionRange = 0.0f;
	
};
