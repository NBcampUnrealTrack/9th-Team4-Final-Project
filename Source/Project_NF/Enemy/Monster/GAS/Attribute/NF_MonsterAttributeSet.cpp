#include "NF_MonsterAttributeSet.h"
#include "GamePlay/Weapons/Combat/NF_WeaponProjectile.h"
#include "GameplayEffectExtension.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "Enemy/Monster/Component/NF_MonsterWaterPrisonComponent.h"
#include "Net/UnrealNetwork.h"
#include "Player/Controller/NF_PlayerController.h"

UNF_MonsterAttributeSet::UNF_MonsterAttributeSet()
{
	// Default Attributes GE가 실패하거나 늦게 적용돼도
	// 몬스터가 0 HP로 생성되지 않게 하는 안전 초기값.
	InitMaxHealth(100.0f);
	InitHealth(100.0f);
	InitAttackPower(10.0f);
	InitMoveSpeed(300.0f);
	InitIncomingDamage(0.0f);
}

void UNF_MonsterAttributeSet::GetLifetimeReplicatedProps(
	TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(
		UNF_MonsterAttributeSet,
		Health,
		COND_None,
		REPNOTIFY_Always);

	DOREPLIFETIME_CONDITION_NOTIFY(
		UNF_MonsterAttributeSet,
		MaxHealth,
		COND_None,
		REPNOTIFY_Always);

	DOREPLIFETIME_CONDITION_NOTIFY(
		UNF_MonsterAttributeSet,
		AttackPower,
		COND_None,
		REPNOTIFY_Always);

	DOREPLIFETIME_CONDITION_NOTIFY(
		UNF_MonsterAttributeSet,
		MoveSpeed,
		COND_None,
		REPNOTIFY_Always);
}

void UNF_MonsterAttributeSet::OnRep_Health(
	const FGameplayAttributeData& OldHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(
		UNF_MonsterAttributeSet,
		Health,
		OldHealth);
}

void UNF_MonsterAttributeSet::OnRep_MaxHealth(
	const FGameplayAttributeData& OldMaxHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(
		UNF_MonsterAttributeSet,
		MaxHealth,
		OldMaxHealth);
}

void UNF_MonsterAttributeSet::OnRep_AttackPower(
	const FGameplayAttributeData& OldAttackPower)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(
		UNF_MonsterAttributeSet,
		AttackPower,
		OldAttackPower);
}

void UNF_MonsterAttributeSet::OnRep_MoveSpeed(
	const FGameplayAttributeData& OldMoveSpeed)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(
		UNF_MonsterAttributeSet,
		MoveSpeed,
		OldMoveSpeed);
}

void UNF_MonsterAttributeSet::PreAttributeChange(
	const FGameplayAttribute& Attribute,
	float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(
			NewValue,
			0.0f,
			GetMaxHealth());
	}
	else if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
	}
	else if (Attribute == GetAttackPowerAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
	else if (Attribute == GetMoveSpeedAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UNF_MonsterAttributeSet::PostGameplayEffectExecute(
	const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute != GetIncomingDamageAttribute()) { return;	}

	const float Damage = GetIncomingDamage();

	UE_LOG(
	LogTemp,
	Warning,
	TEXT("Monster Damage Trace | GE=%s | Instigator=%s | Causer=%s | Damage=%.1f | Health=%.1f | MaxHealth=%.1f"),
	*GetNameSafe(Data.EffectSpec.Def),
	*GetNameSafe(Data.EffectSpec.GetContext().GetOriginalInstigator()),
	*GetNameSafe(Data.EffectSpec.GetContext().GetEffectCauser()),
	Damage,
	GetHealth(),
	GetMaxHealth());
	
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Monster damage received: %.1f / Health before: %.1f"),
		Damage,
		GetHealth());

	SetIncomingDamage(0.0f);

	if (!FMath::IsFinite(Damage) || Damage <= 0.0f) { return; }

	AActor* Instigator = Data.EffectSpec.GetContext().GetOriginalInstigator();
	APlayerState* AttackerPlayerState = Cast<APlayerState>(Instigator);
	if (!IsValid(AttackerPlayerState))
	{
		if (const APawn* InstigatorPawn = Cast<APawn>(Instigator))
		{
			AttackerPlayerState = InstigatorPawn->GetPlayerState();
		}
	}

	// The corpse's water prison can still receive damage after monster death.
	AActor* TargetActor = Data.Target.GetAvatarActor();
	if (IsValid(TargetActor))
	{
		UNF_MonsterWaterPrisonComponent* WaterPrison =
			TargetActor->FindComponentByClass<UNF_MonsterWaterPrisonComponent>();
		if (IsValid(WaterPrison) && WaterPrison->TryHandleDamage(Damage, AttackerPlayerState)) { return; }
	}

	if (bIsOutOfHealth) { return; }

	const float HealthBefore = GetHealth();
	const float NewHealth = FMath::Clamp(HealthBefore - Damage, 0.0f, GetMaxHealth());

	ANF_Monster* Monster = Cast<ANF_Monster>(TargetActor);
	if (IsValid(AttackerPlayerState) && NewHealth < HealthBefore
		&& Monster && Monster->HasAuthority() && Monster->IsEliteMonster())
	{
		AssistDamageByPlayer.FindOrAdd(AttackerPlayerState) += HealthBefore - NewHealth;
	}

	const UObject* SourceObject = Data.EffectSpec.GetContext().GetSourceObject();
	if (NewHealth < HealthBefore && IsValid(AttackerPlayerState)
		&& Cast<ANF_WeaponProjectile>(SourceObject))
	{
		auto* AttackerPC = Cast<ANF_PlayerController>(AttackerPlayerState->GetOwner());
		if (IsValid(AttackerPC))
		{
			AttackerPC->NotifyWeaponHitConfirmed();
		}
	}

	if (NewHealth <= 0.0f)
	{
		ConfirmOutOfHealth(AttackerPlayerState);
		return;
	}

	const float HalfHealth = GetMaxHealth() * 0.5f;
	SetHealth(NewHealth);
	if (IsValid(Monster) && IsValid(AttackerPlayerState)
		&& HealthBefore > HalfHealth && NewHealth <= HalfHealth)
	{
		Monster->TryStartHalfHealthStagger();
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Monster Health after damage: %.1f"),
		NewHealth);
	
	AActor* DamageSource =
	Data.EffectSpec.GetContext().GetOriginalInstigator();

	if (!DamageSource)
	{
		DamageSource =
			Data.EffectSpec.GetContext().GetEffectCauser();
	}

	// Player ASCs are owned by PlayerState in this project. AI target selection
	// needs the possessed pawn, not the PlayerState actor from the effect context.
	if (const APlayerState* PlayerState = Cast<APlayerState>(DamageSource))
	{
		DamageSource = PlayerState->GetPawn();
	}

	OnMonsterDamaged.Broadcast(Damage, DamageSource);
}

void UNF_MonsterAttributeSet::ConfirmOutOfHealth(APlayerState* Killer)
{
	if (bIsOutOfHealth) { return; }

	bIsOutOfHealth = true;
	LethalDamageInstigatorPlayerState = Killer;
	SetHealth(0.0f);
	UE_LOG(LogTemp, Warning, TEXT("Monster out of health"));
	OnMonsterOutOfHealth.Broadcast();
}

APlayerState*
UNF_MonsterAttributeSet::GetLethalDamageInstigatorPlayerState() const
{
	return LethalDamageInstigatorPlayerState.Get();
}

APlayerState* UNF_MonsterAttributeSet::GetTopAssistPlayerState(const APlayerState* Killer) const
{
	APlayerState* TopAssist = nullptr;
	float TopDamage = 0.0f;
	for (const auto& Entry : AssistDamageByPlayer)
	{
		APlayerState* Contributor = Entry.Key.Get();
		if (!IsValid(Contributor) || Contributor == Killer || Entry.Value <= TopDamage)
		{
			continue;
		}

		TopAssist = Contributor;
		TopDamage = Entry.Value;
	}
	return TopAssist;
}
