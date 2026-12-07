#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Common/Data/Interface/NF_InteractionInterface.h"
#include "Common/Data/Interface/NF_InteractionUIPopUpInterface.h"
#include "NF_EscapeKey.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UNF_EscapeKeyComponent;

UCLASS()
class PROJECT_NF_API ANF_EscapeKey : public AActor, public INF_InteractionInterface, public INF_InteractionUIPopUpInterface
{
	GENERATED_BODY()

public:
	ANF_EscapeKey();

	void InitializePickup(UNF_EscapeKeyComponent* InKeyComponent);
	void ActivatePickup();

	virtual void NF_Interaction(const APlayerController* InteractedController) override;

	bool IsPickupEnabled() const;

private:
	UPROPERTY(VisibleAnywhere, Category = "NF|Key")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "NF|Escape")
	TObjectPtr<UNF_InteractionPopUpComponent> NF_InteractionPopUpComponent;
	
	UPROPERTY(VisibleAnywhere, Category = "NF|Key")
	TObjectPtr<UStaticMeshComponent> VisualMesh;

	TWeakObjectPtr<UNF_EscapeKeyComponent> KeyComponent;

	bool bPickupEnabled = false;
};