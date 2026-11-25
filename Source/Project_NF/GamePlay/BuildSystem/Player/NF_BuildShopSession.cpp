#include "GamePlay/BuildSystem/Player/NF_BuildShopSession.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/BuildSystem/GamePlay/BuildShop/NF_BuildShopZone.h"
#include "GAS/Tags/NFTag_Build.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"

bool FNF_BuildShopSession::CanStart(AActor* Owner, ANF_BuildShopZone* Shop)
{
	const APawn* Pawn = Cast<APawn>(Owner);
	return IsValid(Owner) && Owner->HasAuthority() && Pawn && Cast<APlayerController>(Pawn->GetController()) &&
	       IsValid(Shop) && Shop->GetWorld() == Owner->GetWorld() && Shop->CanBuild(Owner);
}

bool FNF_BuildShopSession::MatchesController(AActor* Owner) const
{
	const APawn* Pawn = Cast<APawn>(Owner);
	return Pawn && Controller.IsValid() && Pawn->GetController() == Controller.Get();
}

bool FNF_BuildShopSession::CanApply(AActor* Owner, ANF_BuildShopZone* Shop) const
{
	return CanStart(Owner, Shop) && MatchesController(Owner);
}

bool FNF_BuildShopSession::CanContinue(AActor* Owner, ANF_BuildShopZone* Shop,
                                       UAbilitySystemComponent* AbilitySystem) const
{
	return CanApply(Owner, Shop) && IsValid(AbilitySystem) && AbilitySystem->GetAvatarActor() == Owner &&
	       !AbilitySystem->HasMatchingGameplayTag(NFTag_Build::State_Build_Locked);
}

void FNF_BuildShopSession::Begin(AActor* Owner, UAbilitySystemComponent* AbilitySystem)
{
	const APawn* Pawn = Cast<APawn>(Owner);
	if (!IsValid(Owner) || !Owner->HasAuthority() || !Pawn || !IsValid(AbilitySystem))
		return;

	// 다른 상점으로 전환해도 이 세션의 태그 기여분은 한 개만 유지한다.
	if (!bOwnsInteractionTag || InteractionAbilitySystem.Get() != AbilitySystem)
	{
		End();
		InteractionAbilitySystem = AbilitySystem;
		AbilitySystem->AddLooseGameplayTag(NFTag_Player::State_Interaction_Active, 1,
		                                   EGameplayTagReplicationState::CountToOwner);
		bOwnsInteractionTag = true;
	}
	Controller = Cast<APlayerController>(Pawn->GetController());
}

void FNF_BuildShopSession::End()
{
	if (bOwnsInteractionTag && InteractionAbilitySystem.IsValid())
	{
		InteractionAbilitySystem->RemoveLooseGameplayTag(NFTag_Player::State_Interaction_Active, 1,
		                                                 EGameplayTagReplicationState::CountToOwner);
	}
	Controller.Reset();
	InteractionAbilitySystem.Reset();
	bOwnsInteractionTag = false;
}

void FNF_BuildShopSession::NotifyLocalState(AActor* Owner, ENF_BuildShopUIState State)
{
	const APawn* Pawn = Cast<APawn>(Owner);
	APlayerController* PlayerController = Pawn ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	if (IsValid(PlayerController))
	{
		UWorld* World = Owner->GetWorld();
		UNF_PlayerActionDelegateSubsystem* Actions =
		    World ? World->GetSubsystem<UNF_PlayerActionDelegateSubsystem>() : nullptr;
		if (IsValid(Actions))
		{
			Actions->OnInteractBuildShop.Broadcast(PlayerController, State);
		}
	}
}
