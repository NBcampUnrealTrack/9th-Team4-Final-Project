#include "NF_InteractionComponent.h"

#include "AbilitySystemComponent.h"
#include "Camera/CameraComponent.h"
#include "Common/Data/Interface/NF_InteractionInterface.h"
#include "GamePlay/Escape/NF_EscapeZone.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Player/Character/NF_Player.h"
#include "Player/System/NF_PlayerActionDelegateSubsystem.h"
#include "Player/State/NF_PlayerState.h"


UNF_InteractionComponent::UNF_InteractionComponent()
{
	SetIsReplicatedByDefault(true);
	
}


void UNF_InteractionComponent::BeginPlay()
{
	Super::BeginPlay();
	
	GetWorld()->GetTimerManager().SetTimer(FindActorTimerHandle, this, &ThisClass::FindAndPopUpInteractableActor, FindActorTimeRate, true);
}


void UNF_InteractionComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	
	GetWorld()->GetTimerManager().ClearTimer(FindActorTimerHandle);
	
	Super::EndPlay(EndPlayReason);
}


void UNF_InteractionComponent::FindAndPopUpInteractableActor()
{
	//기절 또는 죽었을때에는 아예 아무것도 검사를 못하게 하기
	
	auto* OwnerPlayer = Cast<ANF_Player>(GetOwner());
	if (IsValid(OwnerPlayer) == false) return;
	
	UAbilitySystemComponent* ASC = OwnerPlayer->GetAbilitySystemComponent();
	if (IsValid(ASC) == false) return;
	
	if (OwnerPlayer->HasAuthority() == true || OwnerPlayer->IsLocallyControlled() == true)
	{
		AActor* LookAtTargetActor = GetActorFromDotProduct();
		
		if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death) == true ||
			ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true ||
			ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true)
		{
			RequestInteractionPopUp(LookAtTargetActor, false);
			return;	
		}
		
		//UAbilitySystemComponent* ASC = OwnerPlayer->GetAbilitySystemComponent();
		if (ASC->HasMatchingGameplayTag(NFTag_Player::State_Interaction_Active) == true)
		{
			LookAtTargetActor = nullptr;
		}
		
		if (TargetInteractableActor == LookAtTargetActor) return;
		
		RequestInteractionPopUp(LookAtTargetActor, true);
		RequestInteractionPopUp(TargetInteractableActor, false);
		
		TargetInteractableActor = LookAtTargetActor;
	}
}

void UNF_InteractionComponent::RequestInteractionPopUp(AActor* OtherActor, bool bShowPopUp)
{
	auto* OwnerPawn = Cast<APawn>(GetOwner());
	if (IsValid(OwnerPawn) == false) return;
	
	if (OwnerPawn->IsLocallyControlled() == true)
	{
		auto* PlayerController = Cast<APlayerController>(OwnerPawn->GetController());
		if (IsValid(PlayerController) == false) return;
		
		auto* PopUpUIButtonActor = Cast<INF_InteractionUIPopUpInterface>(OtherActor);
		if (PopUpUIButtonActor == nullptr) return;
		
		PopUpUIButtonActor->ShowInteractionPopUp(PlayerController, bShowPopUp);
	}
}


void UNF_InteractionComponent::TryInteraction(APlayerController* SendController)
{
	if (IsValid(TargetInteractableActor) == false) return;
	
	ServerRPC_TryInteraction(SendController, TargetInteractableActor);
	
}


AActor* UNF_InteractionComponent::GetActorFromDotProduct()
{
	auto* CameraComponent = GetOwner()->FindComponentByClass<UCameraComponent>();
	
	const FVector OwnerLocation = GetOwner()->GetActorLocation();
	const FVector CameraViewDirection = CameraComponent->GetForwardVector();
	
	TArray<TEnumAsByte<EObjectTypeQuery>> TargetObjectTypes;
	TargetObjectTypes.Add(EObjectTypeQuery::ObjectTypeQuery1);   //WorldStatic
	TargetObjectTypes.Add(EObjectTypeQuery::ObjectTypeQuery2);   //WorldDynamic
	TargetObjectTypes.Add(EObjectTypeQuery::ObjectTypeQuery3);   //Pawn
	
	//제외 할 액터 (자기 자신)
	TArray<AActor*> ActorsToIgnore; 
	ActorsToIgnore.Add(GetOwner());
	
	TArray<AActor*> OverlapActors;
	
	float SearchRange = InteractionRange;
	if (ReviveInteractionRange > InteractionRange)
	{
		SearchRange = ReviveInteractionRange;
	}
	
	UKismetSystemLibrary::SphereOverlapActors(
		this, OwnerLocation, SearchRange, TargetObjectTypes, 
		nullptr, ActorsToIgnore, OverlapActors);
	

	const float ViewAngle = FMath::DegreesToRadians(InteractionDotAngle);
	const float MinimumDot = FMath::Cos(ViewAngle);
	
	AActor* ClosestActor = nullptr;
	float ClosestDistance = SearchRange;
	
	for (AActor* TargetActor : OverlapActors)
	{
		if (Cast<INF_InteractionUIPopUpInterface>(TargetActor) == nullptr) continue;
		
		float TargetRange = InteractionRange;
		
		if (TargetActor->IsA<ANF_Player>() == true)
		{
			if (IsTeamPlayerWithDowned(TargetActor) == false) continue;
			
			//플레이어면 소생 범위로 교체
			TargetRange = ReviveInteractionRange;
		}
		
		auto* EscapeZone = Cast<ANF_EscapeZone>(TargetActor);
		if (IsValid(EscapeZone) == true)
		{
			TargetRange = EscapeZone->GetZoneRadius();
		}
		
		const FVector OwnerToTarget  = TargetActor->GetActorLocation() - OwnerLocation;
		
		const float OwnerDotTarget = FVector::DotProduct(CameraViewDirection, OwnerToTarget.GetSafeNormal());
		if (OwnerDotTarget < MinimumDot) continue;
		
		//타겟까지의 거리 cm
		const float DistanceToTarget = OwnerToTarget.Size();
		
		//대상별 범위 밖이면 제외
		if (DistanceToTarget > TargetRange) continue;
		
		if (DistanceToTarget < ClosestDistance)
		{
			ClosestActor = TargetActor;
			ClosestDistance = DistanceToTarget;
		}
	}
	
	DrawDebugInteractionRange(OwnerLocation, CameraViewDirection, FindActorTimeRate);
	
	return ClosestActor;
}


bool UNF_InteractionComponent::IsTeamPlayerWithDowned(AActor* OtherActor)
{
	if (IsValid(OtherActor) == false) return false;
	if (OtherActor == GetOwner()) return false;
	
	auto* OtherPlayer = Cast<ANF_Player>(OtherActor);
	if (IsValid(OtherPlayer) == false) return false;
	
	auto* OwnerPawn = Cast<APawn>(GetOwner());
	if (IsValid(OwnerPawn) == false) return false;
	
	auto* NF_PlayerState_Other = Cast<ANF_PlayerState>(OtherPlayer->GetPlayerState());
	if (IsValid(NF_PlayerState_Other) == false) return false;
		
	auto* NF_PlayerState_Local = Cast<ANF_PlayerState>(OwnerPawn->GetPlayerState());
	if (IsValid(NF_PlayerState_Local) == false) return false;
		
	auto* ASC_Other = NF_PlayerState_Other->GetAbilitySystemComponent();
	if (IsValid(ASC_Other) == false) return false;
	
	if (NF_PlayerState_Other == NF_PlayerState_Local) return false;
	if (NF_PlayerState_Other->GetNFTeamID() == NF_PlayerState_Local->GetNFTeamID())
	{
		if (ASC_Other->HasMatchingGameplayTag(NFTag_Player::Player_State_Death) == true) return false;
		if (ASC_Other->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true) return false;
		
		if (ASC_Other->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true) return true;
	}
	
	return false;
}



void UNF_InteractionComponent::ServerRPC_TryInteraction_Implementation(APlayerController* SendController, AActor* TargetActor)
{
	UE_LOG(LogTemp, Warning, TEXT("ServerRPC_상호작용"));
	
	if (UNF_PlayerActionDelegateSubsystem::IsControllerMatchedToThisPawn(SendController, Cast<APawn>(GetOwner())) == false) return;
	if (IsValid(TargetActor) == false) return;
	
	if (TargetActor == TargetInteractableActor)
	{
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
}


void UNF_InteractionComponent::DrawDebugInteractionRange(const FVector& OwnerLocation, const FVector& CameraViewDirection, 
	float LifeTime, FColor Color)
{
	if (bIsDebugTest == false) return;
	
	const float ViewAngle = FMath::DegreesToRadians(InteractionDotAngle);
	
	const FVector LeftEdgeDirection = CameraViewDirection.RotateAngleAxis(-InteractionDotAngle, FVector::UpVector);
	const FVector RightEdgeDirection = CameraViewDirection.RotateAngleAxis(InteractionDotAngle, FVector::UpVector);
	
	DrawDebugLine(GetWorld(), OwnerLocation, OwnerLocation + (LeftEdgeDirection * InteractionRange), 
		Color, false, LifeTime);
	DrawDebugLine(GetWorld(), OwnerLocation, OwnerLocation + (RightEdgeDirection * InteractionRange), 
		Color, false, LifeTime);
	
	DrawDebugCircleArc(GetWorld(), OwnerLocation, InteractionRange, CameraViewDirection, ViewAngle,
		16, Color, false, LifeTime);
}



/*FHitResult UNF_InteractionComponent::GetActorFromLineTrace()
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
}*/