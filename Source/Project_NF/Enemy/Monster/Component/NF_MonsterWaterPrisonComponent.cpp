#include "NF_MonsterWaterPrisonComponent.h"

#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Core/Audio/NF_SoundLibrary.h"
#include "Engine/World.h"
#include "GameFramework/PlayerState.h"
#include "GamePlay/Armor/Data/NF_ArmorTypes.h"
#include "Enemy/Monster/GAS/GameplayAbility/NFGA_MonsterWaterPrison.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "Sound/SoundBase.h"

namespace
{
	const FName WaterPrisonShieldTag(TEXT("WaterPrisonShield"));
	constexpr float ShieldCollapseDuration = 0.5f;
}

UNF_MonsterWaterPrisonComponent::UNF_MonsterWaterPrisonComponent()
{
	SetIsReplicatedByDefault(true);
	WaterPrisonGenerateSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT(
		"/Game/ProjectNF/Dev/Resource/Sound/Monster/MonsterCommon/WaterPrisonGenerate2.WaterPrisonGenerate2")));
	WaterPrisonExplodeSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT(
		"/Game/ProjectNF/Dev/Resource/Sound/Monster/MonsterCommon/WaterPrisonExplode.WaterPrisonExplode")));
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
	OnRep_WaterPrisonHealth();

	if (Phase == ENF_MonsterWaterPrisonPhase::Resolved)
	{
		if (ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner()))
		{
			StartShieldCollapse();
			Monster->BeginCorpseRemoval();
		}
	}
}

void UNF_MonsterWaterPrisonComponent::StartShieldCollapse()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!IsValid(Owner) || !World || World->GetNetMode() == NM_DedicatedServer
		|| ShieldCollapseTimerHandle.IsValid()) { return; }

	UNiagaraComponent* Shield = Owner->FindComponentByTag<UNiagaraComponent>(WaterPrisonShieldTag);
	if (!IsValid(Shield)) { return; }

	const FVector InitialScale = Shield->GetRelativeScale3D();
	const double StartTime = World->GetTimeSeconds();
	World->GetTimerManager().SetTimer(ShieldCollapseTimerHandle,
		FTimerDelegate::CreateWeakLambda(this, [this, WeakShield = TWeakObjectPtr<UNiagaraComponent>(Shield),
			InitialScale, StartTime]()
		{
			UWorld* CurrentWorld = GetWorld();
			if (!CurrentWorld) { return; }

			if (UNiagaraComponent* ClosingShield = WeakShield.Get())
			{
				const double ElapsedTime = CurrentWorld->GetTimeSeconds() - StartTime;
				if (ElapsedTime < ShieldCollapseDuration)
				{
					ClosingShield->SetRelativeScale3D(InitialScale * (1.0 - ElapsedTime / ShieldCollapseDuration));
					return;
				}
				ClosingShield->SetVisibility(false);
				ClosingShield->DeactivateImmediate();
			}
			CurrentWorld->GetTimerManager().ClearTimer(ShieldCollapseTimerHandle);
		}), 1.0f / 60.0f, FTimerManagerTimerParameters{.bLoop = true, .bMaxOncePerFrame = true});
}

void UNF_MonsterWaterPrisonComponent::OnRep_WaterPrisonHealth()
{
	if (auto* Monster = Cast<ANF_Monster>(GetOwner()))
	{
		Monster->RefreshLocalStatus();
	}
}

bool UNF_MonsterWaterPrisonComponent::TryGetActiveHealth(float& OutHealth, float& OutMaxHealth) const
{
	if (Phase != ENF_MonsterWaterPrisonPhase::Active || WaterPrisonHealth <= 0.0f) { return false; }

	OutHealth = WaterPrisonHealth;
	OutMaxHealth = WaterPrisonMaxHealth;
	return true;
}

bool UNF_MonsterWaterPrisonComponent::TryHandleDamage(float Damage, APlayerState* Attacker)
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
			Resolve(false);
		}
		else
		{
			if (IsValid(Attacker))
			{
				Monster->MulticastRevealStatusToAttacker(Attacker);
			}
			OnRep_WaterPrisonHealth();
		}
		return true;
	}

	return false;
}

bool UNF_MonsterWaterPrisonComponent::IsWaterPrisonCollision(const UPrimitiveComponent* Component) const
{
	return WaterPrisonCollision.Get() == Component;
}

bool UNF_MonsterWaterPrisonComponent::ShouldDeferCorpseRemoval() const
{
	return Phase != ENF_MonsterWaterPrisonPhase::Resolved
		&& FMath::IsFinite(WaterPrisonMaxHealth) && WaterPrisonMaxHealth > 0.0f
		&& FMath::IsFinite(WaterPrisonDuration) && WaterPrisonDuration > 0.0f
		&& FMath::IsFinite(WaterPrisonPreparationDuration);
}

void UNF_MonsterWaterPrisonComponent::StartAfterDeath()
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner());
	if (!IsValid(Monster) || !Monster->HasAuthority() || !Monster->IsDead()
		|| Phase != ENF_MonsterWaterPrisonPhase::Available
		|| !ShouldDeferCorpseRemoval() || !GetWorld()) { return; }

	Phase = ENF_MonsterWaterPrisonPhase::Preparing;
	OnRep_Phase();

	if (WaterPrisonPreparationDuration <= 0.0f)
	{
		ActivateWaterPrison();
		return;
	}

	GetWorld()->GetTimerManager().SetTimer(WaterPrisonTimerHandle, this,
		&ThisClass::ActivateWaterPrison, WaterPrisonPreparationDuration, false);
	Monster->ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("Water prison preparing | Monster=%s | Duration=%.1f"),
		*GetNameSafe(Monster), WaterPrisonPreparationDuration);
}

void UNF_MonsterWaterPrisonComponent::ActivateWaterPrison()
{
	if (Phase != ENF_MonsterWaterPrisonPhase::Preparing) { return; }

	WaterPrisonHealth = WaterPrisonMaxHealth;
	Phase = ENF_MonsterWaterPrisonPhase::Active;
	OnRep_Phase();

	UNF_SoundLibrary::PlaySoundForAll(GetOwner(), WaterPrisonGenerateSound.LoadSynchronous(),
		GetOwner()->GetActorLocation());

	GetWorld()->GetTimerManager().SetTimer(WaterPrisonTimerHandle, this,
		&ThisClass::HandleTimeout, WaterPrisonDuration, false);
	GetOwner()->ForceNetUpdate();
	UE_LOG(LogTemp, Log, TEXT("Water prison entered | Monster=%s | HP=%.1f | Duration=%.1f"),
		*GetNameSafe(GetOwner()), WaterPrisonHealth, WaterPrisonDuration);
}

void UNF_MonsterWaterPrisonComponent::HandleTimeout()
{
	Resolve(true);
}

bool UNF_MonsterWaterPrisonComponent::ConsumeExplosionRequest()
{
	if (!bExplosionRequested) { return false; }

	bExplosionRequested = false;
	return true;
}

void UNF_MonsterWaterPrisonComponent::Resolve(bool bTimedOut)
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
	if (IsValid(WaterPrisonCollision))
	{
		WaterPrisonCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}
	GetWorld()->GetTimerManager().ClearTimer(WaterPrisonTimerHandle);
	UE_LOG(LogTemp, Log, TEXT("Water prison resolved | Monster=%s | TimedOut=%d"),
		*GetNameSafe(GetOwner()), bTimedOut);

	UNF_SoundLibrary::PlaySoundForAll(GetOwner(), WaterPrisonExplodeSound.LoadSynchronous(),
		GetOwner()->GetActorLocation());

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

	OnRep_Phase();
	GetOwner()->ForceNetUpdate();
}

void UNF_MonsterWaterPrisonComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(WaterPrisonTimerHandle);
		World->GetTimerManager().ClearTimer(ShieldCollapseTimerHandle);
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
