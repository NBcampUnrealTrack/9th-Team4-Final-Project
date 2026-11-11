#include "Monster/NF_MonsterWaterPrisonComponent.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "BrainComponent.h"
#include "Engine/World.h"
#include "GAS/Attributes/NF_MonsterAttributeSet.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Monster/NF_Monster.h"
#include "Net/UnrealNetwork.h"

UNF_MonsterWaterPrisonComponent::UNF_MonsterWaterPrisonComponent()
{
	SetIsReplicatedByDefault(true);
}

bool UNF_MonsterWaterPrisonComponent::TryHandleDamage(
	UNF_MonsterAttributeSet& Attributes, float Damage, APlayerState* Attacker)
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner());
	if (!IsValid(Monster) || !Monster->HasAuthority()) { return false; }

	if (Phase == ENF_MonsterWaterPrisonPhase::Active)
	{
		WaterPrisonHealth = FMath::Max(WaterPrisonHealth - Damage, 0.0f);
		UE_LOG(LogTemp, Log, TEXT("Water prison hit | Monster=%s | HP=%.1f"),
			*GetNameSafe(Monster), WaterPrisonHealth);
		if (WaterPrisonHealth <= 0.0f)
		{
			Resolve(Attacker, false);
		}
		return true;
	}

	if (Phase != ENF_MonsterWaterPrisonPhase::Available
		|| Attributes.GetHealth() <= 0.0f || Damage < Attributes.GetHealth()
		|| !FMath::IsFinite(WaterPrisonMaxHealth) || WaterPrisonMaxHealth <= 0.0f
		|| !FMath::IsFinite(WaterPrisonDuration) || WaterPrisonDuration <= 0.0f
		|| !GetWorld()) { return false; }

	ActiveAttributes = &Attributes;
	InitialKiller = Attacker;
	WaterPrisonHealth = WaterPrisonMaxHealth;
	Phase = ENF_MonsterWaterPrisonPhase::Active;

	if (AAIController* Controller = Cast<AAIController>(Monster->GetController()))
	{
		if (UBrainComponent* Brain = Controller->GetBrainComponent())
		{
			Brain->StopLogic(TEXT("MonsterWaterPrison"));
		}
		Controller->StopMovement();
		Controller->ClearFocus(EAIFocusPriority::Gameplay);
	}

	if (UAbilitySystemComponent* ASC = Monster->GetAbilitySystemComponent())
	{
		ASC->CancelAllAbilities();
	}

	Monster->GetCharacterMovement()->DisableMovement();
	if (Phase != ENF_MonsterWaterPrisonPhase::Active) { return true; }
	Attributes.SetHealth(1.0f);
	if (Phase != ENF_MonsterWaterPrisonPhase::Active) { return true; }

	GetWorld()->GetTimerManager().SetTimer(WaterPrisonTimerHandle, this,
		&ThisClass::HandleTimeout, WaterPrisonDuration, false);
	Monster->ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("Water prison entered | Monster=%s | HP=%.1f | Duration=%.1f"),
		*GetNameSafe(Monster), WaterPrisonHealth, WaterPrisonDuration);
	return true;
}

void UNF_MonsterWaterPrisonComponent::HandleTimeout()
{
	Resolve(InitialKiller.Get(), true);
}

void UNF_MonsterWaterPrisonComponent::Resolve(APlayerState* Killer, bool bTimedOut)
{
	if (Phase != ENF_MonsterWaterPrisonPhase::Active) { return; }

	Phase = ENF_MonsterWaterPrisonPhase::Resolved;
	GetWorld()->GetTimerManager().ClearTimer(WaterPrisonTimerHandle);
	UE_LOG(LogTemp, Log, TEXT("Water prison resolved | Monster=%s | TimedOut=%d"),
		*GetNameSafe(GetOwner()), bTimedOut);

	if (UNF_MonsterAttributeSet* Attributes = ActiveAttributes.Get())
	{
		Attributes->ConfirmOutOfHealth(Killer);
	}
}

void UNF_MonsterWaterPrisonComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaterPrisonTimerHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void UNF_MonsterWaterPrisonComponent::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_MonsterWaterPrisonComponent, WaterPrisonHealth);
	DOREPLIFETIME(UNF_MonsterWaterPrisonComponent, Phase);
}
