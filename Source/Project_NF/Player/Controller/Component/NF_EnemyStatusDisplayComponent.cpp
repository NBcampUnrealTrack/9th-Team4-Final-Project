#include "NF_EnemyStatusDisplayComponent.h"

#include "AbilitySystemComponent.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Player/Data/DataAsset/NF_EnemyStatusDisplayDataAsset.h"
#include "Player/State/NF_PlayerState.h"
#include "NF_EnemyStatusWidgetComponent.h"
#include "UI/Data/Struct/NF_ViewModelContext.h"
#include "UI/ViewModel/Status/NF_EnemyStatusViewModel.h"

UNF_EnemyStatusDisplayComponent::UNF_EnemyStatusDisplayComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	SetIsReplicatedByDefault(false);
}

void UNF_EnemyStatusDisplayComponent::NotifyTeamHit(APawn* TargetPawn, double HitServerTime)
{
	if (GetNetMode() == NM_DedicatedServer || !FMath::IsFinite(HitServerTime))return;

	APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (!IsValid(Controller) || !Controller->IsLocalController()|| !IsValid(TargetPawn) || !IsValid(DisplayPolicy)) return;
	

	ANF_PlayerState* LocalState = Controller->GetPlayerState<ANF_PlayerState>();
	if (!IsValid(LocalState) || LocalState->GetNFTeamID() < 1)return;

	for (FNF_EnemyStatusEntry& Entry : Entries)
	{
		if (Entry.TargetPawn.Get() == TargetPawn)
		{
			Entry.LastHitServerTime = FMath::Max(Entry.LastHitServerTime, HitServerTime);
			return;
		}
	}

	FNF_EnemyStatusEntry& Entry = Entries.AddDefaulted_GetRef();
	Entry.TargetPawn = TargetPawn;
	Entry.LastHitServerTime = HitServerTime;
	Entry.ObserverTeamID = LocalState->GetNFTeamID();
	SetComponentTickEnabled(true);
}

void UNF_EnemyStatusDisplayComponent::RemoveEntryAt(int32 Index)
{
	FNF_EnemyStatusEntry& Entry = Entries[Index];
	ApplyDisplay(Entry, false);

	if (IsValid(Entry.ViewModel))
	{
		Entry.ViewModel->DeinitializeViewModel();
	}

	Entries.RemoveAtSwap(Index);
}

void UNF_EnemyStatusDisplayComponent::ClearTargets()
{
	SetComponentTickEnabled(false);
	while (!Entries.IsEmpty())
	{
		RemoveEntryAt(Entries.Num() - 1);
	}
}

void UNF_EnemyStatusDisplayComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	ClearTargets();
	Super::EndPlay(EndPlayReason);
}

bool UNF_EnemyStatusDisplayComponent::EnsurePresentation(FNF_EnemyStatusEntry& Entry)
{
	APlayerController* Controller = Cast<APlayerController>(GetOwner());
	APawn* TargetPawn = Entry.TargetPawn.Get();
	
	if (!IsValid(Controller) || !IsValid(TargetPawn)){return false;}

	if (!Entry.StatusWidgetComponent.IsValid())
	{
		Entry.StatusWidgetComponent = TargetPawn->FindComponentByClass<UNF_EnemyStatusWidgetComponent>();
	}

	if (!Entry.StatusWidgetComponent.IsValid()){return false;}

	ANF_PlayerState* TargetState = TargetPawn->GetPlayerState<ANF_PlayerState>();
	if (!IsValid(TargetState)){return false;}

	UAbilitySystemComponent* ASC = TargetState->GetAbilitySystemComponent();
	if (!IsValid(ASC)){return false;}

	const FGameplayAttribute Attributes[] =
	{
		UNF_PlayerStatusAttribute::GetHealthAttribute(),
		UNF_PlayerStatusAttribute::GetMaxHealthAttribute(),
		UNF_PlayerStatusAttribute::GetShieldAttribute(),
		UNF_PlayerStatusAttribute::GetMaxShieldAttribute()
	};

	for (const FGameplayAttribute& Attribute : Attributes)
	{
		if (!ASC->HasAttributeSetForAttribute(Attribute)){return false;}
	}

	if (!IsValid(Entry.ViewModel))
	{
		Entry.ViewModel = NewObject<UNF_EnemyStatusViewModel>(this);
	}

	if (Entry.BoundASC.Get() != ASC)
	{
		FNF_ViewModelContext Context;
		Context.LocalPlayer = Controller->GetLocalPlayer();
		Context.PlayerController = Controller;
		Context.PlayerState = TargetState;
		Context.Pawn = TargetPawn;
		Context.AbilitySystemComponent = ASC;
		Entry.ViewModel->UpdateViewModelContext(Context);
		Entry.BoundASC = ASC;
	}

	return true;
}

bool UNF_EnemyStatusDisplayComponent::EvaluateDisplay(FNF_EnemyStatusEntry& Entry, APawn* ObserverPawn)
{
	APawn* TargetPawn = Entry.TargetPawn.Get();
	if (!IsValid(ObserverPawn) || !IsValid(TargetPawn) || !IsValid(DisplayPolicy)){return false;}

	ANF_PlayerState* TargetState = TargetPawn->GetPlayerState<ANF_PlayerState>();
	if (!IsValid(TargetState) || TargetState->GetNFTeamID() < 1){return false;}

	const double DistanceSquared = FVector::DistSquared(ObserverPawn->GetActorLocation(), TargetPawn->GetActorLocation());
	const double MaxDistanceSquared = FMath::Square(static_cast<double>(DisplayPolicy->MaxDisplayDistance));
	if (DistanceSquared > MaxDistanceSquared){return false;}

	if (!EnsurePresentation(Entry)){return false;}

	UAbilitySystemComponent* ASC = Entry.BoundASC.Get();
	if (!IsValid(ASC)){return false;}

	if (DisplayPolicy->bHideWhenDead&& ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead)){return false;}

	if (DisplayPolicy->bHideWhenDowned&& ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed)){return false;}

	return true;
}

void UNF_EnemyStatusDisplayComponent::ApplyDisplay(FNF_EnemyStatusEntry& Entry, bool bDisplayAllowed)
{
	UNF_EnemyStatusWidgetComponent* StatusComponent = Entry.StatusWidgetComponent.Get();
	if (!IsValid(StatusComponent))
	{
		if (IsValid(Entry.ViewModel))
		{
			Entry.ViewModel->SetDisplayAllowed(bDisplayAllowed);
		}
		return;
	}

	// bDisplayAllowed는 위젯 컴포넌트가 페이드에 맞춰 바꾼다. (숨김은 페이드아웃이 끝난 뒤 false)

	APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (bDisplayAllowed)
	{
		StatusComponent->ShowStatus(Controller, Entry.ViewModel.Get());
	}
	else
	{
		StatusComponent->HideStatus(Controller);
	}
}

void UNF_EnemyStatusDisplayComponent::TickComponent(float DeltaTime, ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	APlayerController* Controller = Cast<APlayerController>(GetOwner());
	if (!IsValid(Controller) || !Controller->IsLocalController())
	{
		ClearTargets();
		return;
	}

	ANF_PlayerState* LocalState = Controller->GetPlayerState<ANF_PlayerState>();
	AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!IsValid(LocalState) || !IsValid(GameState) || !IsValid(DisplayPolicy))
	{
		for (FNF_EnemyStatusEntry& Entry : Entries)
		{
			ApplyDisplay(Entry, false);
		}
		return;
	}

	const double NowServerTime = GameState->GetServerWorldTimeSeconds();
	APawn* ObserverPawn = Controller->GetPawn();

	for (int32 Index = Entries.Num() - 1; Index >= 0; --Index)
	{
		FNF_EnemyStatusEntry& Entry = Entries[Index];
		APawn* TargetPawn = Entry.TargetPawn.Get();
		bool bRemoveEntry = false;

		if (!IsValid(TargetPawn))
		{
			bRemoveEntry = true;
		}
		else if (NowServerTime - Entry.LastHitServerTime >= DisplayPolicy->RevealDuration)
		{
			bRemoveEntry = true;
		}
		else if (LocalState->GetNFTeamID() != Entry.ObserverTeamID)
		{
			bRemoveEntry = true;
		}
		else
		{
			ANF_PlayerState* TargetState = TargetPawn->GetPlayerState<ANF_PlayerState>();
			if (IsValid(TargetState))
			{
				if (TargetState->GetNFTeamID() == LocalState->GetNFTeamID())
				{
					bRemoveEntry = true;
				}

				APawn* CurrentPawn = TargetState->GetPawn();
				if (IsValid(CurrentPawn) && CurrentPawn != TargetPawn)
				{
					bRemoveEntry = true;
				}
			}
		}

		if (bRemoveEntry)
		{
			RemoveEntryAt(Index);
			continue;
		}

		const bool bDisplayAllowed = EvaluateDisplay(Entry, ObserverPawn);
		ApplyDisplay(Entry, bDisplayAllowed);
	}

	if (Entries.IsEmpty())
	{
		SetComponentTickEnabled(false);
	}
}
