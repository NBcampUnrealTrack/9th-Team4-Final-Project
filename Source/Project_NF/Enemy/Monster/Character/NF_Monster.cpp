#include "NF_Monster.h"
#include "GameplayEffect.h"
#include "Common/GAS/Foundation/NF_AbilitySystemComponent.h"
#include "Abilities/GameplayAbility.h"
#include "Animation/AnimInstance.h"
#include "GameplayAbilitySpec.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "AbilitySystemInterface.h"
#include "AbilitySystemComponent.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "AIController.h"
#include "BrainComponent.h"
#include "Components/AudioComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/SphereComponent.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "CollisionQueryParams.h"
#include "Engine/OverlapResult.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "Enemy/Monster/Combat/Rewards/NF_MonsterItemDrop.h"
#include "Enemy/Monster/Combat/NF_MonsterSpawner.h"
#include "Enemy/Monster/Component/NF_MonsterWaterPrisonComponent.h"
#include "Components/WidgetComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "Net/UnrealNetwork.h"
#include "UI/Widget/Status/NF_MonsterStatusWidget.h"
#include "Enemy/Monster/Component/NF_FadeWidgetComponent.h"
#include "Player/State/NF_PlayerState.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Player/GAS/Attribute/NF_PlayerLevelAttribute.h"
#include "Common/GAS/Tags/NFTag_BossCombat.h"
#include "GamePlay/ConsumableItems/NF_ConsumablePickup.h"
#include "GamePlay/ConsumableItems/Data/NF_ConsumableItemDataAsset.h"
#include "Common/GAS/GEManager/Data/NF_MonsterGEDataAsset.h"
#include "Common/GAS/GEManager/Data/NF_RewardGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Common/GAS/Tags/NFTag_AttackType.h"
#include "GamePlay/Weapons/Combat/NF_WeaponDamageLibrary.h"
#include "Enemy/Monster/GAS/GameplayEffect/NFGE_EliteKillMaxLevelBuff.h"
#include "Enemy/Monster/Combat/Rewards/NF_EliteAuraTransfer.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Sound/SoundBase.h"

namespace
{
	constexpr float WheelAudioUpdateInterval = 0.1f;
	constexpr float WheelAudioStartSpeed = 12.0f;
	constexpr float WheelAudioStopSpeed = 5.0f;
	constexpr float WheelAudioFadeDuration = 0.15f;

	bool IsAtMaxLevel(const UAbilitySystemComponent* ASC)
	{
		if (!IsValid(ASC)) { return false; }

		const UNF_PlayerLevelAttribute* Level = ASC->GetSet<UNF_PlayerLevelAttribute>();
		return IsValid(Level) && Level->GetMaxLevel() > 0.0f
			&& Level->GetCurrentLevel() >= Level->GetMaxLevel();
	}
}

ANF_Monster::ANF_Monster()
{
	MonsterDisplayName = NSLOCTEXT("NF_Monster", "DefaultMonsterDisplayName", "Monster");
	EliteMaxLevelAuraSystem = TSoftObjectPtr<UNiagaraSystem>(FSoftObjectPath(TEXT(
		"/Game/ProjectNF/Dev/Resource/VFX/VFX_Trail/Niagara/Basic/NS_AuraFX_Basic.NS_AuraFX_Basic")));
	EliteKillMaxLevelBuffEffectClass = TSoftClassPtr<UGameplayEffect>(FSoftObjectPath(TEXT(
		"/Game/ProjectNF/Dev/Monster/GAS/GE/GE_NF_EliteKillMaxLevelBuff.GE_NF_EliteKillMaxLevelBuff_C")));
	WheelMovementSound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT(
		"/Game/ProjectNF/Dev/Resource/Sound/Monster/MonsterCommon/WheelMove_Loop.WheelMove_Loop")));
	bReplicates = true;
	SetReplicateMovement(true);
	
	//2026-10-23 데디환경 스폰
	bAlwaysRelevant = true;

	SetNetUpdateFrequency(30.0f);
	SetMinNetUpdateFrequency(10.0f);

	// 2026-10-22 몬스터 Mesh 의 콜리전 설정 수정 요청
	GetMesh()->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	GetMesh()->SetCollisionObjectType(ECC_Pawn); //카메라간섭이슈해결
	GetMesh()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	
	MonsterASC =
	CreateDefaultSubobject<UNF_AbilitySystemComponent>(
		TEXT("MonsterASC"));

	MonsterASC->SetIsReplicated(true);
	MonsterASC->SetReplicationMode(
		EGameplayEffectReplicationMode::Minimal);

	MonsterAttributeSet =
		CreateDefaultSubobject<UNF_MonsterAttributeSet>(
			TEXT("MonsterAttributeSet"));

	MonsterStatusWidgetComponent = CreateDefaultSubobject<UNF_FadeWidgetComponent>(TEXT("MonsterStatusWidget"));
	MonsterStatusWidgetComponent->SetupAttachment(GetRootComponent());
	MonsterStatusWidgetComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 130.0f));
	MonsterStatusWidgetComponent->SetWidgetSpace(EWidgetSpace::Screen);
	MonsterStatusWidgetComponent->SetDrawSize(FVector2D(220.0f, 55.0f));
	MonsterStatusWidgetComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	MonsterStatusWidgetComponent->SetIsReplicated(false);
}

void ANF_Monster::GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	Super::GetActorEyesViewPoint(OutLocation, OutRotation);
	// 이동 목표가 바뀌어도 시야는 회전 중인 몸의 방향을 따라감
	OutRotation.Yaw = GetActorRotation().Yaw;
}

UAbilitySystemComponent* ANF_Monster::GetAbilitySystemComponent() const
{
	return MonsterASC.Get();
}

TSubclassOf<UUserWidget> ANF_Monster::GetMonsterStatusWidgetClass() const
{
	if (MonsterStatusWidgetClass)
	{
		return MonsterStatusWidgetClass.Get();
	}
	if (MonsterStatusWidgetComponent->GetWidgetClass())
	{
		return MonsterStatusWidgetComponent->GetWidgetClass();
	}
	return UNF_MonsterStatusWidget::StaticClass();
}

void ANF_Monster::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() != NM_DedicatedServer)
	{
		MonsterStatusWidgetComponent->SetWidgetClass(GetMonsterStatusWidgetClass());
		MonsterStatusWidgetComponent->InitWidget();
		if (UNF_MonsterStatusWidget* StatusWidget = Cast<UNF_MonsterStatusWidget>(MonsterStatusWidgetComponent->GetUserWidgetObject()))
		{
			StatusWidget->ObserveMonster(this);
		}
		MonsterStatusWidgetComponent->SetVisibility(false);
		GetWorldTimerManager().SetTimer(StatusVisibilityTimerHandle, this,
			&ThisClass::RefreshLocalStatus, 0.2f, true);

		if (AttributeProfile == ENF_MonsterAttributeProfile::WheelDrone && !bIsDead)
		{
			if (USoundBase* Sound = WheelMovementSound.LoadSynchronous())
			{
				WheelMovementAudio = NewObject<UAudioComponent>(this);
				WheelMovementAudio->bAutoActivate = false;
				WheelMovementAudio->SetupAttachment(GetRootComponent());
				WheelMovementAudio->SetSound(Sound);
				WheelMovementAudio->RegisterComponent();
				GetWorldTimerManager().SetTimer(WheelMovementAudioTimerHandle, this,
					&ThisClass::UpdateLocalWheelMovementAudio, WheelAudioUpdateInterval, true);
			}
		}
	}
	
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("[WorldCheck] Map=%s | NetMode=%d | Monster=%s"),
		*GetWorld()->GetMapName(),
		static_cast<int32>(GetNetMode()),
		*GetName());
	
	MonsterASC->InitAbilityActorInfo(this, this);
	
	//Attribute 변경 감지 연결
	MonsterASC->GetGameplayAttributeValueChangeDelegate(
	UNF_MonsterAttributeSet::GetMoveSpeedAttribute())
	.AddUObject(
		this,
		&ANF_Monster::HandleMoveSpeedChanged);
	
	MonsterAttributeSet->OnMonsterDamaged.AddUniqueDynamic(
		this,
		&ThisClass::HandleMonsterDamaged);
	
	MonsterAttributeSet->OnMonsterOutOfHealth.AddUniqueDynamic(
	this,
	&ThisClass::HandleMonsterOutOfHealth);

	TSubclassOf<UGameplayEffect> InitialAttributesEffect;
	if (HasAuthority())
	{
		InitialAttributesEffect = FindDefaultAttributesEffect();

		if (!InitialAttributesEffect)
		{
			UE_LOG(LogTemp, Warning,
				TEXT("Monster initial GE lookup failed | Monster=%s | Profile=%d"),
				*GetName(),
				static_cast<int32>(AttributeProfile));
		}
	}
	if (InitialAttributesEffect)
	{
		FGameplayEffectContextHandle EffectContext =
			MonsterASC->MakeEffectContext();

		EffectContext.AddSourceObject(this);

		const FGameplayEffectSpecHandle EffectSpecHandle =
			MonsterASC->MakeOutgoingSpec(
				InitialAttributesEffect,
				1.0f,
				EffectContext);

		if (EffectSpecHandle.IsValid())
		{
			MonsterASC->ApplyGameplayEffectSpecToSelf(
				*EffectSpecHandle.Data.Get());
			
			const float MaxHealth = MonsterAttributeSet->GetMaxHealth();
			if (MaxHealth > 0.0f && MonsterAttributeSet->GetHealth() <= 0.0f)
			{
				MonsterAttributeSet->SetHealth(MaxHealth);
			}
			
			UE_LOG(
	LogTemp,
	Warning,
	TEXT("Monster Initial Stats | Monster=%s | DefaultGE=%s | Health=%.1f | MaxHealth=%.1f"),
	*GetName(),
	*GetNameSafe(InitialAttributesEffect.Get()),
	MonsterAttributeSet->GetHealth(),
	MonsterAttributeSet->GetMaxHealth());
			
		}
	}
	
	SetMonsterMoveSpeed(MonsterAttributeSet->GetMoveSpeed());
	
	if (HasAuthority())
	{
		for (const TSubclassOf<UGameplayAbility>& AbilityClass
			: StartupAbilities)
		{
			if (AbilityClass)
			{
				MonsterASC->GiveAbility(
					FGameplayAbilitySpec(
						AbilityClass,
						1,
						INDEX_NONE,
						this));
				/*
				UE_LOG(
				LogTemp,
				Display,
				TEXT("[%s] Startup Ability Granted: %s"),
				*GetName(),
				*GetNameSafe(AbilityClass));
				*/
			}
		}
	}
	
	if (GetNetMode() == NM_Client)
	{
		USkeletalMeshComponent* MonsterMesh = GetMesh();
		if (IsValid(MonsterMesh))
		{
			MonsterMesh->SetVisibility(true, true);
			MonsterMesh->SetHiddenInGame(false, true);
			MonsterMesh->SetOwnerNoSee(false);
			MonsterMesh->SetOnlyOwnerSee(false);

			// Bounds/LOD 또는 Main Pass 설정 문제인지 분리하기 위한 임시 강제값
			MonsterMesh->SetRenderInMainPass(true);
			MonsterMesh->SetBoundsScale(10.0f);
			MonsterMesh->SetForcedLOD(1);
			MonsterMesh->MarkRenderStateDirty();

			UE_LOG(
				LogTemp,
				Warning,
				TEXT("[MonsterVisual] Registered=%d RenderMainPass=%d Bounds=%s"),
				MonsterMesh->IsRegistered(),
				MonsterMesh->bRenderInMainPass,
				*MonsterMesh->Bounds.GetBox().ToString());
		}
	}
	
	HomeLocation = GetActorLocation();
}

void ANF_Monster::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_Monster, MonsterDisplayName);
	DOREPLIFETIME(ANF_Monster, bIsDead);
}

void ANF_Monster::OnRep_MonsterDisplayName()
{
	if (IsValid(MonsterStatusWidgetComponent))
	{
		if (UNF_MonsterStatusWidget* StatusWidget = Cast<UNF_MonsterStatusWidget>(MonsterStatusWidgetComponent->GetUserWidgetObject()))
		{
			StatusWidget->RefreshMonsterName();
		}
	}
}

void ANF_Monster::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(StatusVisibilityTimerHandle);
	GetWorldTimerManager().ClearTimer(HalfHealthStaggerTimerHandle);
	GetWorldTimerManager().ClearTimer(WheelMovementAudioTimerHandle);
	if (IsValid(WheelMovementAudio))
	{
		WheelMovementAudio->Stop();
	}
	RemoveLocalEliteAura();
	if (IsValid(MonsterStatusWidgetComponent))
	{
		if (UNF_MonsterStatusWidget* StatusWidget = Cast<UNF_MonsterStatusWidget>(MonsterStatusWidgetComponent->GetUserWidgetObject()))
		{
			StatusWidget->ObserveMonster(nullptr);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ANF_Monster::UpdateLocalWheelMovementAudio()
{
	const UNF_AudioSubsystem* Audio = UNF_AudioSubsystem::Get(this);
	if (!IsValid(WheelMovementAudio) || !IsValid(Audio) || bIsDead) { return; }

	float MovementThreshold = WheelAudioStartSpeed;
	if (bWheelMovementAudioActive)
	{
		MovementThreshold = WheelAudioStopSpeed;
	}

	const bool bMoving = GetCharacterMovement()->IsMovingOnGround()
		&& GetVelocity().SizeSquared2D() > FMath::Square(MovementThreshold);
	const float Volume = Audio->GetMasterVolume() * Audio->GetSFXVolume();
	WheelMovementAudio->SetVolumeMultiplier(Volume);
	if (bMoving && (!bWheelMovementAudioActive || !WheelMovementAudio->IsPlaying()) && Volume > 0.0f)
	{
		WheelMovementAudio->FadeIn(WheelAudioFadeDuration);
	}
	else if (!bMoving && bWheelMovementAudioActive)
	{
		WheelMovementAudio->FadeOut(WheelAudioFadeDuration, 0.0f);
	}
	bWheelMovementAudioActive = bMoving;
}

bool ANF_Monster::TryGetStatusOverride(FText& OutName, float& OutHealth, float& OutMaxHealth) const
{
	if (!bIsDead) { return false; }

	const auto* WaterPrison = FindComponentByClass<UNF_MonsterWaterPrisonComponent>();
	if (!WaterPrison || !WaterPrison->TryGetActiveHealth(OutHealth, OutMaxHealth)) { return false; }

	OutName = NSLOCTEXT("NF_Monster", "WaterPrisonStatusName", "물감옥");
	return true;
}

void ANF_Monster::RefreshLocalStatus()
{
	const UWorld* World = GetWorld();
	if (!World || GetNetMode() == NM_DedicatedServer) { return; }

	RefreshLocalEliteAura();
	if (!IsValid(MonsterStatusWidgetComponent)) { return; }

	FText StatusName;
	float StatusHealth = 0.0f;
	float StatusMaxHealth = 0.0f;
	const bool bHasStatusOverride = TryGetStatusOverride(StatusName, StatusHealth, StatusMaxHealth);
	if (bHasStatusOverride)
	{
		if (auto* Widget = Cast<UNF_MonsterStatusWidget>(MonsterStatusWidgetComponent->GetUserWidgetObject()))
		{
			Widget->SetStatusSnapshot(StatusName, StatusHealth, StatusMaxHealth);
		}
	}

	const APlayerController* LocalController = World->GetFirstPlayerController();
	const APawn* LocalPawn = IsValid(LocalController) && LocalController->IsLocalController()
		? LocalController->GetPawn() : nullptr;
	const bool bNearPlayer = IsValid(LocalPawn) &&
		FVector::DistSquared(LocalPawn->GetActorLocation(), GetActorLocation()) <= FMath::Square(StatusVisibleDistance);
	const bool bRecentlyAttacked = World->GetTimeSeconds() < StatusRevealedUntil;
	const bool bAlive = !bIsDead && IsValid(MonsterAttributeSet) && MonsterAttributeSet->GetHealth() > 0.0f;
	UNF_FadeWidgetComponent::SetComponentVisibleWithFade(
		MonsterStatusWidgetComponent, (bAlive || bHasStatusOverride) && (bNearPlayer || bRecentlyAttacked));
}

void ANF_Monster::RefreshLocalEliteAura()
{
	if (!IsEliteMonster() || bIsDead || bLocalEliteAuraTransferred || EliteMaxLevelAuraSystem.IsNull())
	{
		RemoveLocalEliteAura();
		return;
	}

	const APlayerController* LocalController = GetWorld()->GetFirstPlayerController();
	if (!IsValid(LocalController) || !LocalController->IsLocalController())
	{
		RemoveLocalEliteAura();
		return;
	}

	const ANF_PlayerState* LocalPlayerState = LocalController->GetPlayerState<ANF_PlayerState>();
	if (!IsValid(LocalPlayerState) || !IsAtMaxLevel(LocalPlayerState->GetAbilitySystemComponent()))
	{
		RemoveLocalEliteAura();
		return;
	}

	if (IsValid(LocalEliteAuraComponent)) { return; }

	if (UNiagaraSystem* AuraSystem = EliteMaxLevelAuraSystem.LoadSynchronous())
	{
		LocalEliteAuraComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(
			AuraSystem, GetMesh(), NAME_None, FVector::ZeroVector, FRotator::ZeroRotator,
			EAttachLocation::KeepRelativeOffset, false, true, ENCPoolMethod::None, false);
	}
}

void ANF_Monster::RemoveLocalEliteAura()
{
	if (IsValid(LocalEliteAuraComponent))
	{
		LocalEliteAuraComponent->DestroyComponent();
	}
	LocalEliteAuraComponent = nullptr;
}

void ANF_Monster::MulticastPlayEliteAuraTransfer_Implementation(APlayerState* Recipient,
	FVector_NetQuantize SourceLocation)
{
	UWorld* World = GetWorld();
	if (!World || GetNetMode() == NM_DedicatedServer || !IsValid(Recipient) || bLocalEliteAuraTransferred) { return; }

	const APlayerController* LocalController = World->GetFirstPlayerController();
	if (!IsValid(LocalController) || !LocalController->IsLocalController() || LocalController->PlayerState != Recipient) { return; }

	FVector StartLocation = SourceLocation;
	if (IsValid(LocalEliteAuraComponent))
	{
		StartLocation = LocalEliteAuraComponent->GetComponentLocation();
	}
	bLocalEliteAuraTransferred = true;
	RemoveLocalEliteAura();

	APawn* Target = LocalController->GetPawn();
	if (!IsValid(Target)) { return; }

	UNiagaraSystem* System = EliteAuraTransferSystem.LoadSynchronous();
	if (!IsValid(System))
	{
		System = EliteMaxLevelAuraSystem.LoadSynchronous();
	}
	if (!IsValid(System)) { return; }

	if (ANF_EliteAuraTransfer* Transfer = World->SpawnActor<ANF_EliteAuraTransfer>(StartLocation, FRotator::ZeroRotator))
	{
		Transfer->StartTransfer(*Target, *System);
	}
}

void ANF_Monster::MulticastRevealStatusToAttacker_Implementation(APlayerState* Attacker)
{
	if (GetNetMode() == NM_DedicatedServer || !IsValid(Attacker)) { return; }
	APlayerController* LocalController = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	if (!IsValid(LocalController) || !LocalController->IsLocalController() || LocalController->PlayerState != Attacker) { return; }
	StatusRevealedUntil = GetWorld()->GetTimeSeconds() + StatusDamageVisibleDuration;
	RefreshLocalStatus();
}

void ANF_Monster::ApplyBasicAttackHit(float DamageOverride)
{
	if (!HasAuthority())
	{
		UE_LOG(LogTemp, Warning, TEXT("Attack failed: Not Authority"));
		return;
	}

	if (!MonsterASC)
	{
		UE_LOG(LogTemp, Warning, TEXT("Attack failed: MonsterASC is null"));
		return;
	}

	if (!MonsterAttributeSet)
	{
		UE_LOG(LogTemp, Warning, TEXT("Attack failed: MonsterAttributeSet is null"));
		return;
	}

	const TSubclassOf<UGameplayEffect> DamageGEClass = FindDamageToPlayerEffect();
	if (!DamageGEClass)
	{
		UE_LOG(LogTemp, Warning, TEXT("Monster attack failed: damage GE lookup failed."));
		return;
	}

	UE_LOG(LogTemp, Warning, TEXT("Attack: Server validation passed"));

    ANF_MonsterAIController* MonsterAIController =
        Cast<ANF_MonsterAIController>(GetController());

    if (!MonsterAIController)
    {
		UE_LOG(LogTemp, Warning, TEXT("Attack failed: MonsterAIController is null"));
        return;
    }

    AActor* TargetActor = MonsterAIController->GetCurrentTargetActor();

    if (!IsValid(TargetActor) || TargetActor == this)
    {
		UE_LOG(LogTemp, Warning, TEXT("Attack failed: TargetActor is invalid"));
        return;
    }

    const FVector TargetLocation = TargetActor->GetActorLocation();
    const float DistanceSquared = FVector::DistSquared(
        GetActorLocation(),
        TargetLocation);

    if (DistanceSquared > FMath::Square(BasicAttackHitRange))
    {
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Attack failed: Target out of range. Distance: %.1f / Range: %.1f"),
			FMath::Sqrt(DistanceSquared),
			BasicAttackHitRange);
        return;
    }

    const FVector DirectionToTarget =
        (TargetLocation - GetActorLocation()).GetSafeNormal();

    const float ForwardDot =
        FVector::DotProduct(GetActorForwardVector(), DirectionToTarget);
	
    if (ForwardDot < 0.3f)
    {
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Attack failed: Target is outside forward angle. Dot: %.2f"),
			ForwardDot);
        return;
    }
    

    IAbilitySystemInterface* TargetAbilitySystemInterface =
        Cast<IAbilitySystemInterface>(TargetActor);

    if (!TargetAbilitySystemInterface)
    {
        UE_LOG(LogTemp, Warning,
            TEXT("Monster attack failed: Target has no AbilitySystemComponent."));

        return;
    }

    UAbilitySystemComponent* TargetASC =
        TargetAbilitySystemInterface->GetAbilitySystemComponent();

    if (!TargetASC)
    {
		UE_LOG(LogTemp, Warning, TEXT("Attack failed: Target ASC is null"));
        return;
    }

    FGameplayEffectContextHandle EffectContext =
        MonsterASC->MakeEffectContext();

    EffectContext.AddSourceObject(this);

    FGameplayEffectSpecHandle EffectSpecHandle =
        MonsterASC->MakeOutgoingSpec(
            DamageGEClass,
            1.0f,
            EffectContext);

    if (!EffectSpecHandle.IsValid())
    {
		UE_LOG(LogTemp, Warning, TEXT("Attack failed: Damage EffectSpec is invalid"));
        return;
    }

	float Damage = MonsterAttributeSet->GetAttackPower();
	if (DamageOverride >= 0.0f)
	{
		Damage = DamageOverride;
	}

	EffectSpecHandle.Data->SetSetByCallerMagnitude(
		NFTag_BossCombat::Data_Damage,
		FMath::Max(Damage, 0.0f));
	
	if (AttributeProfile != ENF_MonsterAttributeProfile::WheelDrone)
	{
		EffectSpecHandle.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
	}
	
	const float TargetHealthBefore =
		TargetASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute());
	const float TargetShieldBefore =
		TargetASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetShieldAttribute());

    MonsterASC->ApplyGameplayEffectSpecToTarget(
        *EffectSpecHandle.Data.Get(),
        TargetASC);
	
	const float TargetHealthAfter =
		TargetASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetHealthAttribute());
	const float TargetShieldAfter =
		TargetASC->GetNumericAttribute(UNF_PlayerStatusAttribute::GetShieldAttribute());

	if (TargetHealthAfter < TargetHealthBefore || TargetShieldAfter < TargetShieldBefore)
	{
		FGameplayCueParameters CueParameters;
		CueParameters.Location = TargetLocation;
		CueParameters.Normal = DirectionToTarget;
		CueParameters.bReplicateLocationWhenUsingMinimalRepProxy = true;
		MonsterASC->ExecuteGameplayCue(NFGameplayCueTags::GameplayCue_Monster_Attack_Impact, CueParameters);
	}

	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Player Health: %.1f -> %.1f"),
		TargetHealthBefore,
		TargetHealthAfter);
}

void ANF_Monster::HandleMonsterDamaged(float Damage, AActor* DamageSource)
{
	if (bIsDead) { return; }

	if (HasAuthority())
	{
		const APawn* SourcePawn = Cast<APawn>(DamageSource);
		if (IsValid(SourcePawn) && SourcePawn->IsPlayerControlled())
		{
			MulticastRevealStatusToAttacker(SourcePawn->GetPlayerState());
		}
	}
	UE_LOG(
		LogTemp,
		Warning,
		TEXT("Monster damage callback: Monster=%s / Source=%s / Controller=%s"),
		*GetNameSafe(this),
		*GetNameSafe(DamageSource),
		*GetNameSafe(GetController()));

	ANF_MonsterSpawner* MonsterSpawner = GuardSpawner.Get();
	if (!IsValid(MonsterSpawner))
	{
		MonsterSpawner = Cast<ANF_MonsterSpawner>(GetOwner());
	}

	if (!IsValid(MonsterSpawner))
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Monster guard group skipped: Monster=%s has no assigned guard spawner. Owner=%s"),
			*GetNameSafe(this),
			*GetNameSafe(GetOwner()));
	}

	const bool bGroupAggroHandled = MonsterSpawner
		&& MonsterSpawner->TryAlertGuardGroup(DamageSource);

	if (!bGroupAggroHandled)
	{
		if (ANF_MonsterAIController* MonsterAIController =
			Cast<ANF_MonsterAIController>(GetController()))
		{
			MonsterAIController->ApplyDamageAggro(DamageSource);
		}
		else
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("Monster damage aggro skipped: %s has no ANF_MonsterAIController."),
				*GetNameSafe(this));
		}
	}
	
	if (!HasAuthority() || !IsValid(MonsterASC) || !IsValid(HitReactMontage)
		|| MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Attacking)
		|| MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Stunned))
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < NextHitReactTime) { return; }

	double HitReactInterval = 0.6;
	if (IsEliteMonster())
	{
		HitReactInterval = 1.0;
	}
	NextHitReactTime = Now + HitReactInterval;
	MulticastPlayHitReact(false);
}

void ANF_Monster::TryStartHalfHealthStagger()
{
	if (!HasAuthority() || bIsDead || bHasConsumedHalfHealthStagger
		|| !IsValid(MonsterASC))
	{
		return;
	}

	// 공격 중에 50%를 지나도 이 기회는 소모한다.
	bHasConsumedHalfHealthStagger = true;
	if (MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Attacking))
	{
		return;
	}

	bHalfHealthStaggerActive = true;
	SetMonsterMoveSpeed(0.0f);
	if (UCharacterMovementComponent* MovementComponent = GetCharacterMovement())
	{
		if (MovementComponent->IsMovingOnGround())
		{
			MovementComponent->StopMovementImmediately();
		}
	}

	GetWorldTimerManager().SetTimer(HalfHealthStaggerTimerHandle, this,
		&ThisClass::FinishHalfHealthStagger, FMath::Max(0.01f, HalfHealthStaggerDuration), false);
	MonsterASC->AddLooseGameplayTag(NFTag_Monster::State_Monster_Stunned);

	if (!bIsDead && IsValid(HitReactMontage))
	{
		MulticastPlayHitReact(true);
	}
}

void ANF_Monster::FinishHalfHealthStagger()
{
	if (!bHalfHealthStaggerActive) { return; }

	bHalfHealthStaggerActive = false;
	if (IsValid(MonsterASC))
	{
		MonsterASC->RemoveLooseGameplayTag(NFTag_Monster::State_Monster_Stunned);
	}
	if (!bIsDead && IsValid(MonsterAttributeSet))
	{
		SetMonsterMoveSpeed(MonsterAttributeSet->GetMoveSpeed());
	}
}

void ANF_Monster::MulticastPlayHitReact_Implementation(bool bRestartMontage)
{
	if (bIsDead || GetNetMode() == NM_DedicatedServer || !IsValid(HitReactMontage)) { return; }

	UAnimInstance* AnimInstance = GetMesh()->GetAnimInstance();
	if (!AnimInstance || (!bRestartMontage && AnimInstance->Montage_IsPlaying(HitReactMontage))) { return; }

	PlayAnimMontage(HitReactMontage);
}

void ANF_Monster::HandleMonsterOutOfHealth()
{
	UE_LOG(
	LogTemp,
	Warning,
	TEXT("HandleMonsterOutOfHealth executed: %s"),
	*GetName());
	
	if (!HasAuthority() || bIsDead || !MonsterASC) { return; }

	bIsDead = true;
	GetWorldTimerManager().ClearTimer(HalfHealthStaggerTimerHandle);
	FinishHalfHealthStagger();
	GrantDeathRewards();
	SpawnMonsterDrops();
	
	OnMonsterDied.Broadcast(this);

	MonsterASC->RemoveLooseGameplayTag(
		NFTag_Monster::State_Monster_HitReact);

	MonsterASC->AddLooseGameplayTag(
		NFTag_Monster::State_Monster_Dead);

	MonsterASC->CancelAllAbilities();

	if (ANF_MonsterAIController* MonsterAIController =
		Cast<ANF_MonsterAIController>(GetController()))
	{
		MonsterAIController->ClearCurrentTargetActor(true);
	}

	if (AAIController* MonsterAIController =
		Cast<AAIController>(GetController()))
	{
		MonsterAIController->StopMovement();
		// ClearCurrentTargetActor가 가드 주시점을 복원하는 경우까지 제거한다.
		MonsterAIController->ClearFocus(EAIFocusPriority::Gameplay);

		if (UBrainComponent* BrainComponent =
			MonsterAIController->GetBrainComponent())
		{
			BrainComponent->StopLogic(TEXT("MonsterDead"));
		}
	}

	// 서버의 AI 소유를 해제해 시체가 새 타깃을 따라 회전하지 않도록 한다.
	DetachFromControllerPendingDestroy();

	// 서버에서는 RepNotify가 자동 실행되지 않으므로 공통 사망 처리를 직접 적용한다.
	OnRep_IsDead();
	ForceNetUpdate();

	if (UNF_MonsterWaterPrisonComponent* WaterPrison =
		FindComponentByClass<UNF_MonsterWaterPrisonComponent>())
	{
		if (WaterPrison->ShouldDeferCorpseRemoval())
		{
			// Rewards and death notifications have already been processed.
			WaterPrison->StartAfterDeath();
			return;
		}
	}
	BeginCorpseRemoval();
}

void ANF_Monster::OnRep_IsDead()
{
	if (!bIsDead) { return; }

	if (IsValid(WheelMovementAudio))
	{
		GetWorldTimerManager().ClearTimer(WheelMovementAudioTimerHandle);
		WheelMovementAudio->FadeOut(WheelAudioFadeDuration, 0.0f);
	}

	StatusRevealedUntil = 0.0f;
	RefreshLocalStatus();

	bUseControllerRotationYaw = false;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	if (UCharacterMovementComponent* MovementComponent = GetCharacterMovement())
	{
		MovementComponent->StopMovementImmediately();
		MovementComponent->bUseControllerDesiredRotation = false;
		MovementComponent->bOrientRotationToMovement = false;
		MovementComponent->DisableMovement();
	}

	const UNF_MonsterWaterPrisonComponent* WaterPrison =
		FindComponentByClass<UNF_MonsterWaterPrisonComponent>();
	TInlineComponentArray<UPrimitiveComponent*> CollisionComponents(this);
	for (UPrimitiveComponent* Component : CollisionComponents)
	{
		if (!WaterPrison || !WaterPrison->IsWaterPrisonCollision(Component))
		{
			Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}

	// 사망 상태를 수신한 각 클라이언트에서 연출을 재생
	if (GetNetMode() != NM_DedicatedServer && DeathMontage)
	{
		const float MontageDuration = PlayAnimMontage(DeathMontage);
		if (MontageDuration <= 0.0f)
		{
			UE_LOG(LogTemp, Warning, TEXT("Monster death montage failed: Monster=%s / Montage=%s"),
				*GetNameSafe(this), *GetNameSafe(DeathMontage));
		}
		
	}

	if (WaterPrison && WaterPrison->ShouldDeferCorpseRemoval()) { return; }
	BeginCorpseRemoval();
}

void ANF_Monster::BeginCorpseRemoval()
{
	if (!bIsDead || bCorpseRemovalStarted) { return; }

	bCorpseRemovalStarted = true;
	GetWorldTimerManager().ClearTimer(StatusVisibilityTimerHandle);
	if (HasAuthority())
	{
		SetLifeSpan(CorpseLifeSpan);
	}
	if (GetNetMode() != NM_DedicatedServer)
	{
		StartCorpseRemovalVfx(CorpseLifeSpan);
	}
}

void ANF_Monster::HandleMoveSpeedChanged(
	const FOnAttributeChangeData& Data)
{
	SetMonsterMoveSpeed(Data.NewValue);
}

void ANF_Monster::SetMonsterMoveSpeed(float NewMoveSpeed)
{
	UCharacterMovementComponent* MonsterMovementComponent =
		GetCharacterMovement();

	if (!MonsterMovementComponent)
	{ return; }

	if (bHalfHealthStaggerActive)
	{
		MonsterMovementComponent->MaxWalkSpeed = 0.0f;
		return;
	}

	MonsterMovementComponent->MaxWalkSpeed = NewMoveSpeed * ReturnMovementSpeedMultiplier;
}

FVector ANF_Monster::GetHomeLocation() const
{
	return HomeLocation;
}

void ANF_Monster::SetSpawnPatrolArea(const FVector& Center, float Radius)
{
	SpawnPatrolCenter = Center;
	SpawnPatrolRadius = FMath::Max(0.0f, Radius);
}

bool ANF_Monster::IsOutsideSpawnPatrolArea() const
{
	FVector Center = HomeLocation;
	float Radius = PatrolRadius;
	if (SpawnPatrolCenter.IsSet())
	{
		Center = SpawnPatrolCenter.GetValue();
		Radius = SpawnPatrolRadius;
	}

	return FVector::DistSquared2D(GetActorLocation(), Center) > FMath::Square(Radius);
}

void ANF_Monster::SetReturnMovementSpeedMultiplier(float Multiplier)
{
	ReturnMovementSpeedMultiplier = Multiplier;
	if (MonsterAttributeSet)
	{
		SetMonsterMoveSpeed(MonsterAttributeSet->GetMoveSpeed());
	}
}

void ANF_Monster::ApplyGroupDamageAggro(AActor* TargetActor)
{
	ANF_MonsterAIController* MonsterAIController =
		Cast<ANF_MonsterAIController>(GetController());

	if (!MonsterAIController) { return; }

	MonsterAIController->ApplyDamageAggro(TargetActor);
}

void ANF_Monster::SetGuardFocusActor(AActor* InGuardFocusActor)
{
	GuardFocusActor = InGuardFocusActor;

	ANF_MonsterAIController* MonsterAIController =
		Cast<ANF_MonsterAIController>(GetController());

	if (!MonsterAIController) { return; }

	MonsterAIController->SetGuardFocusActor(GuardFocusActor.Get());
}

void ANF_Monster::SetGuardSpawner(ANF_MonsterSpawner* InGuardSpawner)
{
	GuardSpawner = InGuardSpawner;
}

void ANF_Monster::SpawnMonsterDrops()
{
	UWorld* World = GetWorld();
	if (!World)	{ return; }

	for (const FNF_MonsterDropEntry& DropEntry : DropEntries)
	{
		const float DropChance = FMath::Clamp(DropEntry.DropChance, 0.0f, 1.0f);
		if (!DropEntry.DropActorClass || FMath::FRand() > DropChance)
		{
			continue;
		}

		float SurfaceClearance = 5.f;
		// 픽업 원점을 바닥 바로 위에 놓으면 Sphere가 바닥에 묻혀 스폰 자체가 거절된다.
		// BP에서 설정한 반경/스케일도 반영하되, 다른 종류 드롭의 기존 배치는 유지한다.
		if (DropEntry.DropActorClass->IsChildOf(ANF_ConsumablePickup::StaticClass()))
		{
			const auto* Defaults = DropEntry.DropActorClass->GetDefaultObject<AActor>();
			const auto* Sphere = Defaults ? Cast<USphereComponent>(Defaults->GetRootComponent()) : nullptr;
			if (Sphere) { SurfaceClearance += Sphere->GetScaledSphereRadius(); }
		}
		FVector DropLocation;
		if (!FindMonsterDropLocation(DropLocation, SurfaceClearance))
		{
			UE_LOG(LogTemp, Warning,
				TEXT("Monster drop skipped because no ground was found. Monster=%s"),
				*GetNameSafe(this));
			continue;
		}

		const int32 MinimumQuantity = FMath::Max(DropEntry.MinQuantity, 1);
		const int32 MaximumQuantity = FMath::Max(
			DropEntry.MaxQuantity,
			MinimumQuantity);
		const int32 Quantity = FMath::RandRange(
			MinimumQuantity,
			MaximumQuantity);

		FActorSpawnParameters SpawnParameters;
		SpawnParameters.Owner = this;
		SpawnParameters.Instigator = this;
		SpawnParameters.SpawnCollisionHandlingOverride =
			ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButDontSpawnIfColliding;

		AActor* SpawnedDrop = World->SpawnActor<AActor>(
	DropEntry.DropActorClass,
	DropLocation,
	FRotator::ZeroRotator,
	SpawnParameters);

		if (!IsValid(SpawnedDrop)) { continue; }

		if (ANF_ConsumablePickup* Pickup =
			Cast<ANF_ConsumablePickup>(SpawnedDrop))
		{
			const bool bInitialized = Pickup->InitializePickup(
				Pickup->GetItemData(),
				Quantity);

			if (!bInitialized)
			{
				UE_LOG(
					LogTemp,
					Warning,
					TEXT("Monster pickup initialization failed: Monster=%s / Pickup=%s / ItemData=%s / Quantity=%d"),
					*GetNameSafe(this),
					*GetNameSafe(Pickup),
					*GetNameSafe(Pickup->GetItemData()),
					Quantity);

				Pickup->Destroy();
			}

			continue;
		}

		if (ANF_MonsterItemDrop* MonsterDrop =
			Cast<ANF_MonsterItemDrop>(SpawnedDrop))
		{
			MonsterDrop->InitializeDrop(Quantity);
			continue;
		}

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Monster drop has unsupported class: %s"),
			*GetNameSafe(SpawnedDrop));

		SpawnedDrop->Destroy();
	}
}

bool ANF_Monster::FindMonsterDropLocation(FVector& OutDropLocation, float SurfaceClearance) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}

	const float RandomAngle = FMath::FRandRange(0.0f, 2.0f * PI);
	const float RandomDistance = FMath::Sqrt(FMath::FRand()) * DropScatterRadius;
	const FVector CandidateLocation = GetActorLocation() + FVector(
		FMath::Cos(RandomAngle) * RandomDistance,
		FMath::Sin(RandomAngle) * RandomDistance,
		0.0f);

	FCollisionObjectQueryParams ObjectQueryParams;
	ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldStatic);
	ObjectQueryParams.AddObjectTypesToQuery(ECC_WorldDynamic);

	FCollisionQueryParams QueryParams(
		SCENE_QUERY_STAT(MonsterItemDropGroundTrace),
		false,
		this);

	FHitResult GroundHit;
	const FVector TraceStart = CandidateLocation + FVector(0.0f, 0.0f, 500.0f);
	const FVector TraceEnd = CandidateLocation - FVector(0.0f, 0.0f, 2000.0f);

	if (!World->LineTraceSingleByObjectType(
		GroundHit,
		TraceStart,
		TraceEnd,
		ObjectQueryParams,
		QueryParams))
	{
		return false;
	}

	OutDropLocation = GroundHit.ImpactPoint + GroundHit.ImpactNormal * FMath::Max(5.f, SurfaceClearance);
	return true;
}

void ANF_Monster::ApplyLandingDamage(
	const FVector& LandingLocation,
	float DamageRadius,
	float DamageMultiplier,
	bool bIsMelee)
{
	if (!HasAuthority()) { return; }

	const TSubclassOf<UGameplayEffect> DamageGEClass = FindDamageToPlayerEffect();
	if (!MonsterASC
		|| !MonsterAttributeSet
		|| !DamageGEClass)
	{
		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Monster leap damage failed: Damage setup is invalid."));

		return;
	}

	UWorld* World = GetWorld();

	if (!World)	{ return; }

	const float SafeRadius = FMath::Max(DamageRadius, 0.0f);

	if (SafeRadius <= 0.0f)	{ return; }

	FCollisionObjectQueryParams ObjectQueryParams;

	ObjectQueryParams.AddObjectTypesToQuery(ECC_Pawn);

	FCollisionQueryParams QueryParams(
		SCENE_QUERY_STAT(MonsterLeapDamage),
		false,
		this);

	TArray<FOverlapResult> OverlapResults;

	const bool bFoundOverlap = World->OverlapMultiByObjectType(
		OverlapResults,
		LandingLocation,
		FQuat::Identity,
		ObjectQueryParams,
		FCollisionShape::MakeSphere(SafeRadius),
		QueryParams);

	if (!bFoundOverlap)
	{
		UE_LOG(
			LogTemp,
			Log,
			TEXT("Monster leap damage: No targets in range."));

		return;
	}

	const float DamageAmount =
	FMath::Max(MonsterAttributeSet->GetAttackPower(), 0.0f)
	* FMath::Max(DamageMultiplier, 0.0f);

	TSet<UAbilitySystemComponent*> DamagedTargetASCs;

	for (const FOverlapResult& OverlapResult : OverlapResults)
	{
		AActor* TargetActor = OverlapResult.GetActor();
		if (!ANF_MonsterAIController::IsValidPlayerTarget(TargetActor)) { continue; }

		IAbilitySystemInterface* TargetAbilitySystemInterface =
			Cast<IAbilitySystemInterface>(TargetActor);

		if (!TargetAbilitySystemInterface)	{ continue;	}

		UAbilitySystemComponent* TargetASC =
			TargetAbilitySystemInterface->GetAbilitySystemComponent();

		// 하나의 Player ASC에는 도약 1회당 피해를 한 번만 줌
		if (!TargetASC
			|| DamagedTargetASCs.Contains(TargetASC)) {	continue; }

		FGameplayEffectContextHandle EffectContext =
			MonsterASC->MakeEffectContext();

		EffectContext.AddSourceObject(this);

		FGameplayEffectSpecHandle EffectSpecHandle =
			MonsterASC->MakeOutgoingSpec(
				DamageGEClass,
				1.0f,
				EffectContext);

		if (!EffectSpecHandle.IsValid())
		{
			UE_LOG(
				LogTemp,
				Warning,
				TEXT("Monster leap damage failed: EffectSpec is invalid."));

			continue;
		}

		EffectSpecHandle.Data->SetSetByCallerMagnitude(
	NFTag_BossCombat::Data_Damage,
	DamageAmount);

		if (bIsMelee)
		{
			EffectSpecHandle.Data->AddDynamicAssetTag(NFTag_AttackType::Attack_Type_Melee);
		}
		
		MonsterASC->ApplyGameplayEffectSpecToTarget(
			*EffectSpecHandle.Data.Get(),
			TargetASC);

		DamagedTargetASCs.Add(TargetASC);

		UE_LOG(
			LogTemp,
			Warning,
			TEXT("Monster leap hit: %s / Damage: %.1f"),
			*GetNameSafe(TargetActor),
			-DamageAmount);
	}
}

void ANF_Monster::GrantDeathRewards()
{
	if (!HasAuthority() || !IsValid(MonsterAttributeSet)) { return; }

	APlayerState* Killer = MonsterAttributeSet->GetLethalDamageInstigatorPlayerState();
	bool bKillerGetsBuff = false;
	if (IsEliteMonster())
	{
		if (const ANF_PlayerState* KillerPlayerState = Cast<ANF_PlayerState>(Killer))
		{
			UAbilitySystemComponent* KillerASC = KillerPlayerState->GetAbilitySystemComponent();
			if (IsAtMaxLevel(KillerASC))
			{
				bKillerGetsBuff = true;
				GrantEliteKillMaxLevelBuff(*KillerASC);
			}
		}
	}

	if (!ExperienceRewardMagnitudeTag.IsValid()
		|| !FMath::IsFinite(ExperienceReward)
		|| ExperienceReward <= 0.0f) { return; }

	const TSubclassOf<UGameplayEffect> RewardGEClass = UNF_GEManagerSubsystem::FindEffect(
		this, &UNF_RewardGEDataAsset::MonsterExperienceRewardEffectClass);
	if (!RewardGEClass) { return; }

	if (!bKillerGetsBuff)
	{
		GrantExperienceToPlayer(Killer, RewardGEClass, ExperienceReward);
	}

	if (!IsEliteMonster()) { return; }

	const ANF_PlayerState* Assist = Cast<ANF_PlayerState>(MonsterAttributeSet->GetTopAssistPlayerState(Killer));
	if (!IsValid(Assist) || !IsValid(Assist->NF_PlayerDataAsset)) { return; }

	const float AssistExperience = ExperienceReward * Assist->NF_PlayerDataAsset->AssistExpPercent / 100.0f;
	GrantExperienceToPlayer(Assist, RewardGEClass, AssistExperience);
}

void ANF_Monster::GrantEliteKillMaxLevelBuff(UAbilitySystemComponent& RecipientASC)
{
	float AttackBonus = 0.0f;
	float DefenceBonus = 0.0f;
	switch (AttributeProfile)
	{
	case ENF_MonsterAttributeProfile::Beast:
		AttackBonus = 3.0f;
		break;
	case ENF_MonsterAttributeProfile::Lobster:
		DefenceBonus = 10.0f;
		break;
	default:
		return;
	}

	if (!RecipientASC.GetSet<UNF_PlayerStatusAttribute>()
		|| !UNF_WeaponDamageLibrary::EnsureOffenseAttributes(&RecipientASC)) { return; }

	TSubclassOf<UGameplayEffect> BuffClass = EliteKillMaxLevelBuffEffectClass.LoadSynchronous();
	if (!BuffClass)
	{
		BuffClass = UNFGE_EliteKillMaxLevelBuff::StaticClass();
	}

	FGameplayEffectContextHandle Context = RecipientASC.MakeEffectContext();
	Context.AddSourceObject(this);
	const FGameplayEffectSpecHandle Spec = RecipientASC.MakeOutgoingSpec(BuffClass, 1.0f, Context);
	if (!Spec.IsValid()) { return; }

	const TMap<FGameplayTag, float> Rewards = {
		{NFTag_Monster::Data_Monster_EliteKillAttackBonus, AttackBonus},
		{NFTag_Monster::Data_Monster_EliteKillDefenceBonus, DefenceBonus}
	};
	for (const TPair<FGameplayTag, float>& Reward : Rewards)
	{
		Spec.Data->SetSetByCallerMagnitude(Reward.Key, Reward.Value);
	}
	const FActiveGameplayEffectHandle ActiveBuff = RecipientASC.ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
	if (ActiveBuff.IsValid())
	{
		// UE 5.7은 스택 수가 그대로면 재적용만으로 기존 Modifier를 갱신하지 않는다.
		RecipientASC.UpdateActiveGameplayEffectSetByCallerMagnitudes(ActiveBuff, Rewards);
		if ((!EliteMaxLevelAuraSystem.IsNull() || !EliteAuraTransferSystem.IsNull()) && GetMesh())
		{
			MulticastPlayEliteAuraTransfer(Cast<APlayerState>(RecipientASC.GetOwnerActor()), GetMesh()->GetComponentLocation());
		}
	}
}

void ANF_Monster::GrantExperienceToPlayer(const APlayerState* Recipient,
	TSubclassOf<UGameplayEffect> RewardGEClass, float Amount) const
{
	const ANF_PlayerState* RecipientPlayerState = Cast<ANF_PlayerState>(Recipient);
	if (!IsValid(RecipientPlayerState) || !FMath::IsFinite(Amount) || Amount <= 0.0f) { return; }

	UAbilitySystemComponent* RecipientASC = RecipientPlayerState->GetAbilitySystemComponent();
	if (!IsValid(RecipientASC) || !RecipientASC->GetSet<UNF_PlayerLevelAttribute>()) { return; }

	FGameplayEffectContextHandle Context = RecipientASC->MakeEffectContext();
	Context.AddSourceObject(this);

	FGameplayEffectSpecHandle Spec = RecipientASC->MakeOutgoingSpec(
		RewardGEClass,
		1.0f,
		Context);

	if (!Spec.IsValid()) { return; }

	Spec.Data->SetSetByCallerMagnitude(
		ExperienceRewardMagnitudeTag,
		Amount);

	RecipientASC->ApplyGameplayEffectSpecToSelf(*Spec.Data.Get());
}

TSubclassOf<UGameplayEffect> ANF_Monster::FindDamageToPlayerEffect() const
{
	return UNF_GEManagerSubsystem::FindEffect(
		this, &UNF_MonsterGEDataAsset::MonsterDamageToPlayerEffectClass);
}

TSubclassOf<UGameplayEffect> ANF_Monster::FindDefaultAttributesEffect() const
{
	using FEffectMember =
		TSubclassOf<UGameplayEffect> UNF_MonsterGEDataAsset::*;

	FEffectMember EffectMember =
		&UNF_MonsterGEDataAsset::DefaultAttributesEffectClass;

	switch (AttributeProfile)
	{
	case ENF_MonsterAttributeProfile::WheelDrone:
		EffectMember = &UNF_MonsterGEDataAsset::WheelDroneDefaultAttributesEffectClass;
		break;
		
	case ENF_MonsterAttributeProfile::Guard:
		EffectMember = &UNF_MonsterGEDataAsset::GuardDefaultAttributesEffectClass;
		break;

	case ENF_MonsterAttributeProfile::Beast:
		EffectMember = &UNF_MonsterGEDataAsset::BeastDefaultAttributesEffectClass;
		break;
		
	case ENF_MonsterAttributeProfile::Lobster:
		EffectMember = &UNF_MonsterGEDataAsset::LobsterDefaultAttributesEffectClass;
		break;

	case ENF_MonsterAttributeProfile::Range:
		EffectMember = &UNF_MonsterGEDataAsset::RangeDefaultAttributesEffectClass;
		break;

	case ENF_MonsterAttributeProfile::Default:
		break;
	}

	return UNF_GEManagerSubsystem::FindEffect(this, EffectMember);
}
