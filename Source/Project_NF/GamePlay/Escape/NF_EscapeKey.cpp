#include "GamePlay/Escape/NF_EscapeKey.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/Component/Escape/NF_EscapeKeyComponent.h"
#include "GameFramework/PlayerController.h"
#include "Player/State/NF_PlayerState.h"

ANF_EscapeKey::ANF_EscapeKey()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	
	TObjectPtr<USceneComponent> Scene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(Scene);
	
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->SetupAttachment(Scene);
	Collision->InitSphereRadius(100.0f);

	VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh"));
	VisualMesh->SetupAttachment(Scene);
	VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	NF_InteractionPopUpComponent = CreateDefaultSubobject<UNF_InteractionPopUpComponent>(TEXT("NF_InteractionPopUpComponent"));
	NF_InteractionPopUpComponent->SetupAttachment(Scene);
}

void ANF_EscapeKey::InitializePickup(UNF_EscapeKeyComponent* InKeyComponent)
{
	if (!HasAuthority() || !IsValid(InKeyComponent))return;

	KeyComponent = InKeyComponent;
	bPickupEnabled = false;
}

void ANF_EscapeKey::ActivatePickup()
{
	if (!HasAuthority() || !KeyComponent.IsValid())return;

	bPickupEnabled = true;
	ForceNetUpdate();
}

void ANF_EscapeKey::NF_Interaction(const APlayerController* InteractedController)
{
	//디버깅 로그 (민웅)
	UE_LOG(LogTemp, Warning,
		TEXT("[EscapeKey] Interaction: Authority=%d Enabled=%d Controller=%s ComponentValid=%d"),
		HasAuthority(),
		bPickupEnabled,
		*GetNameSafe(InteractedController),
		KeyComponent.IsValid());
	//디버깅 로그 끝
	
	if (!HasAuthority() ||!bPickupEnabled ||!IsValid(InteractedController) ||!KeyComponent.IsValid())return;

	ANF_PlayerState* PlayerState =InteractedController->GetPlayerState<ANF_PlayerState>();

	//KeyComponent->TryPickup(PlayerState, this);
	//디버깅 로그 (민웅)
	const bool bSuccess = KeyComponent->TryPickup(PlayerState, this);

	UE_LOG(LogTemp, Warning,
		TEXT("[EscapeKey] Pickup: Player=%s Success=%d"),
		*GetNameSafe(PlayerState),
		bSuccess);
	//디버깅 로그 끝
}

bool ANF_EscapeKey::IsPickupEnabled() const
{
	return bPickupEnabled;
}
