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
	
	void SetReviveInteractionRange(float NewValue) {ReviveInteractionRange = NewValue;}
	void SetInteractionRange(float NewValue) {InteractionRange = NewValue;}
	void SetInteractionDotAngle(float NewValue) {InteractionDotAngle = NewValue;}
	
	void SetIsDebugTest(bool NewValue) {bIsDebugTest = NewValue;}

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	UFUNCTION(Server, Reliable)
	void ServerRPC_TryInteraction(APlayerController* SendController, AActor* TargetActor);
	
	AActor* GetActorFromDotProduct();
	
	void FindAndPopUpInteractableActor();

	bool IsTeamPlayerWithDowned(AActor* OtherActor);
	void RequestInteractionPopUp(AActor* OtherActor, bool bShowPopUp);
	
	
private:
	UPROPERTY()
	TObjectPtr<AActor> TargetInteractableActor;
	FTimerHandle FindActorTimerHandle;
	float FindActorTimeRate = 0.1f;

	//DataAsset에 의해서 정해지는 값들임
	float ReviveInteractionRange = 0.0f;
	float InteractionRange = 0.0f;
	float InteractionDotAngle = 0.0f;
	bool bIsDebugTest = false;
	
	void DrawDebugInteractionRange(const FVector& OwnerLocation, const FVector& CameraViewDirection, 
	float LifeTime = 5.0f, FColor Color = FColor::Green);
	
	
	//FHitResult GetActorFromLineTrace();
};
