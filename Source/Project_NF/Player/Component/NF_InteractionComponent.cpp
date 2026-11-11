#include "NF_InteractionComponent.h"

#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Data/Interface/NF_InteractionInterface.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"


UNF_InteractionComponent::UNF_InteractionComponent()
{
	SetIsReplicatedByDefault(true);
	
}

void UNF_InteractionComponent::TryInteraction(APlayerController* SendController)
{
	FHitResult TraceResult = GetActorFromLineTrace();
	
	ServerRPC_TryInteraction(SendController, TraceResult.GetActor());
}


void UNF_InteractionComponent::ServerRPC_TryInteraction_Implementation(APlayerController* SendController,
                                                                       AActor* TargetActor)
{
	UE_LOG(LogTemp, Warning, TEXT("ServerRPC_상호작용"));
	
	if (UNF_PlayerActionDelegateSubsystem::IsControllerMatchedToThisPawn(SendController, Cast<APawn>(GetOwner())) == false) return;
	if (IsValid(TargetActor) == false) return;
	
	auto* NF_InteractionInterface = Cast<INF_InteractionInterface>(TargetActor);
	if (NF_InteractionInterface != nullptr)
	{
		NF_InteractionInterface->NF_Interaction(SendController);
	}
	
	TArray<UActorComponent*> TargetActorComponent = TargetActor->GetComponentsByInterface(UNF_InteractionInterface::StaticClass());
	for (UActorComponent* InteractionComponent : TargetActorComponent)
	{
		auto* InteractionInterfaceComponent = Cast<INF_InteractionInterface>(InteractionComponent);
		if (InteractionInterfaceComponent == nullptr) continue;

		InteractionInterfaceComponent->NF_Interaction(SendController);
	}
}


FHitResult UNF_InteractionComponent::GetActorFromLineTrace()
{
	FHitResult TraceResult;
	
	auto* CameraComponent = GetOwner()->FindComponentByClass<UCameraComponent>();
	
	const FVector ViewLocation = CameraComponent->GetComponentLocation(); 
	const FVector ViewDirection = CameraComponent->GetForwardVector();
				
	float PawnDepthOnView = FVector::DotProduct(GetOwner()->GetActorLocation() - ViewLocation, ViewDirection);
	if (PawnDepthOnView < 0.0f)
	{
		PawnDepthOnView = 0.0f;
	}
				
	const FVector Start = ViewLocation + (ViewDirection * PawnDepthOnView);
	const FVector End = Start + (ViewDirection * InteractionRange); 
				
	TArray<AActor*> ActorsToIgnore;   //자기 자신은 검출 제외
	ActorsToIgnore.Add(GetOwner());
				
	const bool bHit = UKismetSystemLibrary::LineTraceSingle( 
	this,
	Start,
	End,
	ETraceTypeQuery::TraceTypeQuery1,
	false,
	ActorsToIgnore, 
	EDrawDebugTrace::ForDuration,
	TraceResult,
	true,
	FColor::Red,
	FColor::Green,
	5.0f
	);
				
	if (bHit == false) return TraceResult;
	
	return TraceResult;
}


