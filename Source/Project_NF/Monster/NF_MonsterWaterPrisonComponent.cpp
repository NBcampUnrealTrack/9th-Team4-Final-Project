#include "Monster/NF_MonsterWaterPrisonComponent.h"

#include "AbilitySystemComponent.h"
#include "Blueprint/UserWidget.h"
#include "Components/CapsuleComponent.h"
#include "Components/ProgressBar.h"
#include "Components/SphereComponent.h"
#include "Components/TextBlock.h"
#include "Components/WidgetComponent.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Armor/NF_ArmorTypes.h"
#include "GAS/Abilities/Monster/NFGA_MonsterWaterPrison.h"
#include "Monster/NF_Monster.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"

namespace
{
	const FName WaterPrisonShieldTag(TEXT("WaterPrisonShield"));
	constexpr float ShieldCollapseDuration = 0.5f;
}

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
	RefreshStatusWidget();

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

void UNF_MonsterWaterPrisonComponent::RefreshStatusWidget()
{
	ANF_Monster* Monster = Cast<ANF_Monster>(GetOwner());
	if (!IsValid(Monster) || Monster->GetNetMode() == NM_DedicatedServer) { return; }

	if (Phase != ENF_MonsterWaterPrisonPhase::Active)
	{
		if (IsValid(WaterPrisonStatusWidget))
		{
			WaterPrisonStatusWidget->SetVisibility(false);
		}
		return;
	}

	if (!IsValid(WaterPrisonStatusWidget))
	{
		const UWidgetComponent* StatusTemplate = Monster->GetMonsterStatusWidgetComponent();
		WaterPrisonStatusWidget = NewObject<UWidgetComponent>(Monster, TEXT("WaterPrisonStatusWidget"));
		WaterPrisonStatusWidget->SetupAttachment(StatusTemplate->GetAttachParent(), StatusTemplate->GetAttachSocketName());
		WaterPrisonStatusWidget->SetRelativeTransform(StatusTemplate->GetRelativeTransform());
		WaterPrisonStatusWidget->SetWidgetSpace(StatusTemplate->GetWidgetSpace());
		WaterPrisonStatusWidget->SetDrawSize(StatusTemplate->GetDrawSize());
		WaterPrisonStatusWidget->SetPivot(StatusTemplate->GetPivot());
		WaterPrisonStatusWidget->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		WaterPrisonStatusWidget->SetVisibility(false);
		WaterPrisonStatusWidget->SetWidgetClass(Monster->GetMonsterStatusWidgetClass());
		WaterPrisonStatusWidget->RegisterComponent();
	}

	WaterPrisonStatusWidget->InitWidget();
	UUserWidget* Widget = WaterPrisonStatusWidget->GetUserWidgetObject();
	if (!IsValid(Widget)) { return; }

	// Build the same native or Blueprint layout without observing the dead monster's ASC.
	Widget->TakeWidget();
	if (UTextBlock* Name = Cast<UTextBlock>(Widget->GetWidgetFromName(TEXT("TXT_MonsterName"))))
	{
		Name->SetText(NSLOCTEXT("NF_Monster", "WaterPrisonStatusName", "물감옥"));
	}
	if (UProgressBar* HealthBar = Cast<UProgressBar>(Widget->GetWidgetFromName(TEXT("PB_Health"))))
	{
		HealthBar->SetPercent(FMath::Clamp(WaterPrisonHealth / WaterPrisonMaxHealth, 0.0f, 1.0f));
		WaterPrisonStatusWidget->SetVisibility(true);
	}
}

bool UNF_MonsterWaterPrisonComponent::TryHandleDamage(float Damage)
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
			RefreshStatusWidget();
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
	if (IsValid(WaterPrisonStatusWidget))
	{
		WaterPrisonStatusWidget->DestroyComponent();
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
