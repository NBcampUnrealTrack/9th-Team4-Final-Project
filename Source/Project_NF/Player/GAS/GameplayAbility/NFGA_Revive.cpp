#include "NFGA_Revive.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Player/Character/Component/NF_PlayerLifeComponent.h"
#include "GameFramework/Pawn.h"
#include "Engine/World.h"
#include "TimerManager.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystemComponent.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Core/Gamemodes/NF_GameMode.h"
#include "Player/State/NF_PlayerState.h"

UNFGA_Revive::UNFGA_Revive()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	
	//김명현 추가 (서버와 클라 모두 돌아가도록 함)
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerInitiated;
	
	FGameplayTagContainer AssetTags = GetAssetTags();
	AssetTags.AddTag(NFTag_LifeState::Ability_Life_Revive);
	SetAssetTags(AssetTags);
}

bool UNFGA_Revive::SetReviveTarget(APawn* InTargetPawn)
{
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	
	if (!ActorInfo || !ActorInfo->IsNetAuthority())
	{
		return false;
	}
	
	if (IsActive())
	{
		return false;
	}
	
	if (!IsValid(InTargetPawn) || InTargetPawn->IsActorBeingDestroyed())
	{
		return false;
	}
	
	if (ActorInfo->AvatarActor.Get() == InTargetPawn)
	{
		return false;
	}
	
	PendingReviveTarget = InTargetPawn;
	
	return true;
}

void UNFGA_Revive::ClearPendingReviveTarget()
{
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || IsActive())
	{
		return;
	}
	
	PendingReviveTarget.Reset();
}

void UNFGA_Revive::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	
	//김명현 추가 Start (모션 추가를 위한 로직)
	auto* NF_PlayerDataAsset = Cast<UNF_PlayerDataAsset>(GetCurrentSourceObject());
	if (IsValid(NF_PlayerDataAsset) == false) return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	
	UAbilityTask_PlayMontageAndWait* ReviveMontageTask = 
		UNF_GASFunctionLibrary::NF_PlayMontageAndWait(this, NF_PlayerDataAsset->ReviveMontage);
	if (ReviveMontageTask == nullptr) return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		
	ReviveMontageTask->ReadyForActivation();
	
	if (ActorInfo == nullptr) return EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
	if (ActorInfo->IsNetAuthority() == false) return;
	//김명현 추가 End
	
	
	APawn* ReviverPawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !IsValid(ReviverPawn))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	APawn* TargetPawn = PendingReviveTarget.Get();
	
	PendingReviveTarget.Reset();
	
	if (!IsValid(TargetPawn))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	UNF_PlayerLifeComponent* TargetLifeComponent =
		TargetPawn->FindComponentByClass<UNF_PlayerLifeComponent>();
	
	if (!IsValid(TargetLifeComponent) || !TargetLifeComponent->CanReviveFrom(ReviverPawn))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetPawn);
	
	if (!IsValid(TargetASC))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	float Duration = TargetASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetReviveDurationAttribute());
	
	if (Duration <= 0.0f)
	{
		Duration = FMath::Max(ReviveDurationSeconds, 0.1f);
		
		TargetASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetReviveDurationAttribute(), Duration);
	}
	
	if (!TargetLifeComponent->PauseDownedHealthDrain(ReviverPawn))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	ActiveReviveTarget = TargetPawn;
	
	UWorld* World = GetWorld();
	
	if (!IsValid(World))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	UAbilitySystemComponent* ReviverASC = ActorInfo->AbilitySystemComponent.Get();
	
	if (!IsValid(ReviverASC))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	
	ANF_GameMode* GameMode = World->GetAuthGameMode<ANF_GameMode>();
	ANF_PlayerState* ReviverPlayerState = ReviverPawn->GetPlayerState<ANF_PlayerState>();
	
	if (IsValid(GameMode) && IsValid(ReviverPlayerState))
	{
		ObservedGameMode = GameMode;
		ActiveReviverPlayerState = ReviverPlayerState;

		PlayerLeavingHandle = GameMode->OnMatchPlayerLeaving.AddUObject(this, &UNFGA_Revive::HandleMatchPlayerLeaving);
	}
	
	const FGameplayTag ReviveStateTag = FGameplayTag::RequestGameplayTag(FName(TEXT("State.Life.Revive")));
	
	ReviveTagASC = TargetASC;
	TargetASC->SetLooseGameplayTagCount(ReviveStateTag,1, EGameplayTagReplicationState::TagAndCountToAll);
	
	const FGameplayTag InteractionTag(FGameplayTag::RequestGameplayTag(FName(TEXT("State.Interaction.Active"))));
	
	InteractionTagASC = ReviverASC;
	ReviverASC->AddLooseGameplayTag(InteractionTag, 1, EGameplayTagReplicationState::TagAndCountToAll);
	
	bInteractionTagApplied = true;
	
	TargetASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetReviveProgressAttribute(), 0.0f);
	
	World->GetTimerManager().SetTimer(
		ReviveTimerHandle, this, &UNFGA_Revive::CompleteRevive, Duration, false);
	
	World->GetTimerManager().SetTimer(
		ReviveValidationTimerHandle, this, &UNFGA_Revive::CheckReviveProgress, 0.1f, true);
}

void UNFGA_Revive::CompleteRevive()
{
	if (!IsActive())
	{
		return;
	}
	
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	
	APawn* ReviverPawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	
	APawn* TargetPawn = ActiveReviveTarget.Get();
	
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !IsValid(ReviverPawn) || !IsValid(TargetPawn))
	{
		EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true, true);
		return;
	}
	
	UNF_PlayerLifeComponent* TargetLifeComponent =
		TargetPawn->FindComponentByClass<UNF_PlayerLifeComponent>();
	
	if (!IsValid(TargetLifeComponent) || !TargetLifeComponent->CanReviveFrom(ReviverPawn))
	{
		EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true, true);
		return;
	}
	
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetPawn);
	
	if (!IsValid(TargetASC))
	{
		EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true, true);
		return;
	}
	
	const float Duration = TargetASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetReviveDurationAttribute());
	
	const bool bReviveSucceeded = TargetLifeComponent->Revive();
	
	// 성공한 경우에만 진행률 완료 처리
	if (bReviveSucceeded)
	{
		TargetASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetReviveProgressAttribute(), Duration);
	}
	
	EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true, !bReviveSucceeded);
}

void UNFGA_Revive::CheckReviveProgress()
{
	if (!IsActive())
	{
		return;
	}
	
	const  FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	
	APawn* ReviverPawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	
	APawn* TargetPawn = ActiveReviveTarget.Get();
	
	UNF_PlayerLifeComponent* TargetLifeComponent =
		IsValid(TargetPawn) ? TargetPawn->FindComponentByClass<UNF_PlayerLifeComponent>() : nullptr;
	
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !IsValid(ReviverPawn) || !IsValid(TargetLifeComponent)
		|| !TargetLifeComponent->CanReviveFrom(ReviverPawn))
	{
		EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true, true);
	
		return;
	}
	
	//김명현 추가 Start (소생자가 움직이면 바로 취소)
	const float ReviveCancelSpeed = 10.0f;
	if (ReviverPawn->GetVelocity().SizeSquared2D() > FMath::Square(ReviveCancelSpeed))
	{
		EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true, true);
		return;
	}
	//김명현 추가 End
	
	UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetPawn);
	
	if (!IsValid(TargetASC))
	{
		EndAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true, true);
		return;
	}
	
	// 소생 진행률 어트리뷰트 갱신
	if (UWorld* World = GetWorld())
	{
		FTimerManager& TimerManager = World->GetTimerManager();
		
		if (TimerManager.IsTimerActive(ReviveTimerHandle))
		{
			const float ElapsedTime = TimerManager.GetTimerElapsed(ReviveTimerHandle);
			const float Duration = TargetASC->GetNumericAttribute(
				UNF_PlayerStatusAttribute::GetReviveDurationAttribute());
			
			TargetASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetReviveProgressAttribute(),
		   FMath::Clamp(ElapsedTime, 0.0f, Duration));
		}
	}
}

void UNFGA_Revive::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (ANF_GameMode* GameMode = ObservedGameMode.Get())
	{
		if (PlayerLeavingHandle.IsValid())
		{
			GameMode->OnMatchPlayerLeaving.Remove(PlayerLeavingHandle);
		}
	}
	
	PlayerLeavingHandle.Reset();
	ObservedGameMode.Reset();
	ActiveReviverPlayerState.Reset();
	
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(ReviveTimerHandle);
		World->GetTimerManager().ClearTimer(ReviveValidationTimerHandle);
	}
	
	APawn* TargetPawn = ActiveReviveTarget.Get();
	APawn* ReviverPawn = ActorInfo ? Cast<APawn>(ActorInfo->AvatarActor.Get()) : nullptr;
	
	if (IsValid(TargetPawn))
	{
		UAbilitySystemComponent* TargetASC = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(TargetPawn);
		
		if (IsValid(TargetASC))
		{
			TargetASC->SetNumericAttributeBase(UNF_PlayerStatusAttribute::GetReviveProgressAttribute(), 0.0f);
		}
		
		UNF_PlayerLifeComponent* TargetLifeComponent = 
			TargetPawn->FindComponentByClass<UNF_PlayerLifeComponent>();
		
		if (IsValid(TargetLifeComponent))
		{
			TargetLifeComponent->ResumeDownedHealthDrain(ReviverPawn);
		}
	}
	
	if (UAbilitySystemComponent* ReviverASC = ReviveTagASC.Get())
	{
		const FGameplayTag ReviveStateTag = FGameplayTag::RequestGameplayTag(FName(TEXT("State.Life.Revive")));
		
		ReviverASC->SetLooseGameplayTagCount(ReviveStateTag, 0, EGameplayTagReplicationState::TagAndCountToAll);
	}
	
	ReviveTagASC.Reset();
	
	if (bInteractionTagApplied)
	{
		if (UAbilitySystemComponent* ReviverASC = InteractionTagASC.Get())
		{
			const FGameplayTag InteractionTag = FGameplayTag::RequestGameplayTag(FName(TEXT("State.Interaction.Active")));
			
			ReviverASC->RemoveLooseGameplayTag(InteractionTag, 1, EGameplayTagReplicationState::TagAndCountToAll);
		}
	}
	
	InteractionTagASC.Reset();
	bInteractionTagApplied = false;
	
	PendingReviveTarget.Reset();
	ActiveReviveTarget.Reset();
	
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}

void UNFGA_Revive::HandleMatchPlayerLeaving(ANF_PlayerState* LeavingPlayerState, APawn* LeavingPawn)
{
	if (!IsActive())
	{
		return;
	}
	
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	
	if (!ActorInfo || !ActorInfo->IsNetAuthority())
	{
		return;
	}
	
	if (!IsValid(LeavingPlayerState) || ActiveReviverPlayerState.Get() != LeavingPlayerState)
	{
		return;
	}
	CancelAbility(GetCurrentAbilitySpecHandle(), ActorInfo, GetCurrentActivationInfo(), true);
}
