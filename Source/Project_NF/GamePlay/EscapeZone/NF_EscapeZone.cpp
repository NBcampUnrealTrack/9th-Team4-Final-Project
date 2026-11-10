#include "GamePlay/EscapeZone/NF_EscapeZone.h"

#include "Components/SphereComponent.h"
#include "Core/NF_GameMode.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Player/State/NF_PlayerState.h"

ANF_EscapeZone::ANF_EscapeZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	
	TObjectPtr<USceneComponent> Scene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(Scene);
	
	EscapeRange = CreateDefaultSubobject<USphereComponent>(TEXT("EscapeRange"));
	EscapeRange->SetupAttachment(Scene);
	EscapeRange->InitSphereRadius(300.0f);
	EscapeRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EscapeRange->SetCollisionResponseToAllChannels(ECR_Ignore);
	EscapeRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	EscapeRange->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	EscapeRange->SetGenerateOverlapEvents(true);
	EscapeRange->OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleRangeEndOverlap);
	
	NF_InteractionPopUpComponent = CreateDefaultSubobject<UNF_InteractionPopUpComponent>(TEXT("NF_InteractionPopUpComponent"));
	NF_InteractionPopUpComponent->SetupAttachment(Scene);
}

void ANF_EscapeZone::NF_Interaction(const APlayerController* InteractedController)
{
	UE_LOG(LogTemp, Warning, TEXT("[Escape] Interaction Zone=%s Controller=%s Authority=%d"),
		*GetNameSafe(this), *GetNameSafe(InteractedController), HasAuthority());
	if (!HasAuthority() || !IsValid(InteractedController) || InteractedController->GetWorld() != GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] Rejected: InvalidAuthorityOrControllerWorld"));
		return;
	}

	ANF_GameMode* GameMode = GetWorld()->GetAuthGameMode<ANF_GameMode>();
	ANF_PlayerState* Requester = InteractedController->GetPlayerState<ANF_PlayerState>();

	if (IsValid(GameMode) && IsValid(Requester))
	{
		const bool bStarted = GameMode->RequestEscape(this, Requester);
		UE_LOG(LogTemp, Warning, TEXT("[Escape] RequestResult Started=%d Requester=%s"), bStarted, *GetNameSafe(Requester));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] Rejected: MissingGameModeOrPlayerState GameMode=%s Requester=%s"),
			*GetNameSafe(GameMode), *GetNameSafe(Requester));
	}
}

bool ANF_EscapeZone::ContainsPawn(const APawn* Pawn) const
{
	if (!IsValid(Pawn) || Pawn->GetWorld() != GetWorld()) return false;

	const float Radius = EscapeRange->GetScaledSphereRadius();
	return FVector::DistSquared(EscapeRange->GetComponentLocation(), Pawn->GetActorLocation()) <= FMath::Square(Radius);
}

float ANF_EscapeZone::GetTeamEscapeDuration() const
{
	if (!FMath::IsFinite(TeamEscapeDuration)) return 10.0f;
	return FMath::Max(0.1f, TeamEscapeDuration);
}

float ANF_EscapeZone::GetSoloEscapeDuration() const
{
	if (!FMath::IsFinite(SoloEscapeDuration)) return 20.0f;
	return FMath::Max(0.1f, SoloEscapeDuration);
}

FNF_EscapeProgress ANF_EscapeZone::GetEscapeProgress() const
{
	return EscapeProgress;
}

void ANF_EscapeZone::AuthoritySetProgress(const FNF_EscapeProgress& NewProgress)
{
	if (!HasAuthority()) return;

	EscapeProgress = NewProgress;
	ForceNetUpdate();
}

void ANF_EscapeZone::OnRep_EscapeProgress()
{
	OnEscapeProgressChanged(EscapeProgress);
}

void ANF_EscapeZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_EscapeZone, EscapeProgress);
}

void ANF_EscapeZone::HandleRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!HasAuthority()) return;

	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!IsValid(Pawn) || ContainsPawn(Pawn)) return;

	if (ANF_GameMode* GameMode = GetWorld()->GetAuthGameMode<ANF_GameMode>())
	{
		GameMode->NotifyEscapeRangeExited(this, Pawn->GetPlayerState<ANF_PlayerState>());
	}
}
