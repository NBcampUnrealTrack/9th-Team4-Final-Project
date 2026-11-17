#include "Monster/NF_MonsterWaterPrisonComponent.h"

#include "AIController.h"
#include "AbilitySystemComponent.h"
#include "BrainComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "GAS/Abilities/Monster/NFGA_MonsterWaterPrison.h"
#include "GAS/Attributes/NF_MonsterAttributeSet.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerState.h"
#include "Monster/NF_Monster.h"
#include "Net/UnrealNetwork.h"

UNF_MonsterWaterPrisonComponent::UNF_MonsterWaterPrisonComponent()
{
	SetIsReplicatedByDefault(true);
}

void UNF_MonsterWaterPrisonComponent::BeginPlay()
{
	Super::BeginPlay();

	ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner());
	if (!IsValid(Monster)) { return; }

	UCapsuleComponent* Capsule = Monster->GetCapsuleComponent();
	WaterPrisonCollision = NewObject<USphereComponent>(Monster);
	WaterPrisonCollision->SetupAttachment(Capsule);
	WaterPrisonCollision->SetAbsolute(false, false, true);
	WaterPrisonCollision->InitSphereRadius(
		Capsule->GetScaledCapsuleHalfHeight() + FMath::Max(WaterPrisonCollisionPadding, 0.0f));
	WaterPrisonCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	WaterPrisonCollision->SetCollisionObjectType(ECC_Pawn);
	WaterPrisonCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
	WaterPrisonCollision->SetCollisionResponseToChannel(NF_WeaponProjectileChannel, ECR_Block);
	WaterPrisonCollision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	WaterPrisonCollision->SetGenerateOverlapEvents(false);
	WaterPrisonCollision->RegisterComponent();
	OnRep_Phase();
}

void UNF_MonsterWaterPrisonComponent::OnRep_Phase()
{
	if (!IsValid(WaterPrisonCollision)) { return; }

	ECollisionEnabled::Type CollisionEnabled = ECollisionEnabled::NoCollision;
	if (Phase == ENF_MonsterWaterPrisonPhase::Active)
	{
		CollisionEnabled = ECollisionEnabled::QueryOnly;
	}
	WaterPrisonCollision->SetCollisionEnabled(CollisionEnabled);
}

bool UNF_MonsterWaterPrisonComponent::TryHandleDamage(
	UNF_MonsterAttributeSet& Attributes, float Damage, APlayerState* Attacker)
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner());
	if (!IsValid(Monster) || !Monster->HasAuthority()) { return false; }

	if (Phase == ENF_MonsterWaterPrisonPhase::Preparing) { return true; }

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
		|| !FMath::IsFinite(WaterPrisonPreparationDuration)
		|| !GetWorld()) { return false; }

	ActiveAttributes = &Attributes;
	InitialKiller = Attacker;
	Phase = ENF_MonsterWaterPrisonPhase::Preparing;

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
	Attributes.SetHealth(1.0f);

	if (WaterPrisonPreparationDuration <= 0.0f)
	{
		ActivateWaterPrison();
		return true;
	}

	GetWorld()->GetTimerManager().SetTimer(WaterPrisonTimerHandle, this,
		&ThisClass::ActivateWaterPrison, WaterPrisonPreparationDuration, false);
	Monster->ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("Water prison preparing | Monster=%s | Duration=%.1f"),
		*GetNameSafe(Monster), WaterPrisonPreparationDuration);
	return true;
}

void UNF_MonsterWaterPrisonComponent::ActivateWaterPrison()
{
	if (Phase != ENF_MonsterWaterPrisonPhase::Preparing) { return; }

	WaterPrisonHealth = WaterPrisonMaxHealth;
	Phase = ENF_MonsterWaterPrisonPhase::Active;
	OnRep_Phase();

	GetWorld()->GetTimerManager().SetTimer(WaterPrisonTimerHandle, this,
		&ThisClass::HandleTimeout, WaterPrisonDuration, false);
	GetOwner()->ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("Water prison entered | Monster=%s | HP=%.1f | Duration=%.1f"),
		*GetNameSafe(GetOwner()), WaterPrisonHealth, WaterPrisonDuration);
}

void UNF_MonsterWaterPrisonComponent::HandleTimeout()
{
	Resolve(InitialKiller.Get(), true);
}

bool UNF_MonsterWaterPrisonComponent::ConsumeExplosionRequest()
{
	if (!bExplosionRequested) { return false; }

	bExplosionRequested = false;
	return true;
}

void UNF_MonsterWaterPrisonComponent::Resolve(APlayerState* Killer, bool bTimedOut)
{
	if (Phase != ENF_MonsterWaterPrisonPhase::Active) { return; }

	if (bTimedOut)
	{
		ResolveReason = ENF_MonsterWaterPrisonResolveReason::TimedOut;
	}
	else
	{
		ResolveReason = ENF_MonsterWaterPrisonResolveReason::Broken;
	}
	Phase = ENF_MonsterWaterPrisonPhase::Resolved;
	OnRep_Phase();
	GetWorld()->GetTimerManager().ClearTimer(WaterPrisonTimerHandle);
	UE_LOG(LogTemp, Log, TEXT("Water prison resolved | Monster=%s | TimedOut=%d"),
		*GetNameSafe(GetOwner()), bTimedOut);

	if (bTimedOut)
	{
		ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner());
		UAbilitySystemComponent* ASC = nullptr;
		if (IsValid(Monster))
		{
			ASC = Monster->GetAbilitySystemComponent();
		}

		bool bActivated = false;
		if (IsValid(ASC) && ExplosionAbilityClass)
		{
			bExplosionRequested = true;
			bActivated = ASC->TryActivateAbilityByClass(ExplosionAbilityClass, false);
			bExplosionRequested = false;
		}

		if (!bActivated)
		{
			UE_LOG(LogTemp, Warning, TEXT("Water prison explosion ability unavailable | Monster=%s | Ability=%s"),
				*GetNameSafe(Monster), *GetNameSafe(ExplosionAbilityClass.Get()));
		}
	}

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
	if (IsValid(WaterPrisonCollision))
	{
		WaterPrisonCollision->DestroyComponent();
	}
	Super::EndPlay(EndPlayReason);
}

void UNF_MonsterWaterPrisonComponent::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(UNF_MonsterWaterPrisonComponent, WaterPrisonHealth);
	DOREPLIFETIME(UNF_MonsterWaterPrisonComponent, Phase);
	DOREPLIFETIME(UNF_MonsterWaterPrisonComponent, ResolveReason);
}
