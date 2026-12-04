#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Character.h"
#include "GameplayTagContainer.h"
#include "NF_Monster.generated.h"

class UNF_AbilitySystemComponent;
class UNF_MonsterAttributeSet;
class UGameplayEffect;
class UGameplayAbility;
class UAnimMontage;
struct FOnAttributeChangeData;
class ANF_Monster;
class AActor;
class ANF_MonsterItemDrop;
class ANF_MonsterSpawner;
class UUserWidget;
class UWidgetComponent;
class APlayerState;
class UNF_MonsterStatusWidget;
class UNiagaraSystem;
class UNiagaraComponent;
class UAudioComponent;
class USoundBase;

//사망 알림 deligate
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(
	FNFOnMonsterDied,
	ANF_Monster*,
	DeadMonster);

USTRUCT(BlueprintType)
struct FNF_MonsterDropEntry
{
	GENERATED_BODY()

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Drop")
	TSubclassOf<AActor> DropActorClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Drop",
		meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropChance = 0.5f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Drop",
		meta = (ClampMin = "1"))
	int32 MinQuantity = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Drop",
		meta = (ClampMin = "1"))
	int32 MaxQuantity = 1;
};

UENUM(BlueprintType)
enum class ENF_MonsterAttributeProfile : uint8
{
	Default,
	WheelDrone,
	Guard,
	Range,
	Beast,
	Lobster
};

UCLASS()
class PROJECT_NF_API ANF_Monster : public ACharacter , public IAbilitySystemInterface
{
	GENERATED_BODY()

public:
	ANF_Monster();
	
	bool IsEliteMonster() const { return bIsEliteMonster; }

	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	virtual void GetActorEyesViewPoint(FVector& OutLocation, FRotator& OutRotation) const override;
	
	float GetBasicAttackHitRange() const { return BasicAttackHitRange; }
	float GetBasicAttackStartRange() const
	{
		return FMath::Max(BasicAttackHitRange - BasicAttackStartRangeMargin, 0.0f);
	}
	
	void ApplyBasicAttackHit(float DamageOverride = -1.0f);
	void TryStartHalfHealthStagger();
	
	TSubclassOf<UGameplayEffect> FindDamageToPlayerEffect() const;

	void ApplyLandingDamage(
	const FVector& LandingLocation,
	float DamageRadius,
	float DamageMultiplier,
	bool bIsMelee);
	
	UPROPERTY(BlueprintAssignable, Category = "NF|Monster|Death")
	FNFOnMonsterDied OnMonsterDied;
	
	FVector GetHomeLocation() const;
	void SetSpawnPatrolArea(const FVector& Center, float Radius);
	bool IsOutsideSpawnPatrolArea() const;
	void SetReturnMovementSpeedMultiplier(float Multiplier);

	void ApplyGroupDamageAggro(AActor* TargetActor);

	void SetGuardFocusActor(AActor* InGuardFocusActor);

	void SetGuardSpawner(ANF_MonsterSpawner* InGuardSpawner);

	AActor* GetGuardFocusActor() const { return GuardFocusActor.Get(); }

	bool RequiresDamageToAggro() const { return bRequiresDamageToAggro; }

	UFUNCTION(BlueprintPure, Category = "NF|Monster|Death")
	bool IsDead() const { return bIsDead; }

	void BeginCorpseRemoval();
	
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Monster|Death")
	void StartCorpseRemovalVfx(float CorpseDuration);

	UFUNCTION(BlueprintPure, Category = "NF|Monster|UI")
	FText GetMonsterDisplayName() const { return MonsterDisplayName; }

	const UWidgetComponent* GetMonsterStatusWidgetComponent() const { return MonsterStatusWidgetComponent.Get(); }
	TSubclassOf<UUserWidget> GetMonsterStatusWidgetClass() const;
	bool TryGetStatusOverride(FText& OutName, float& OutHealth, float& OutMaxHealth) const;
	void RefreshLocalStatus();

	UFUNCTION(NetMulticast, Reliable)
	void MulticastRevealStatusToAttacker(APlayerState* Attacker);
	
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UFUNCTION()
	void OnRep_MonsterDisplayName();

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, ReplicatedUsing = OnRep_MonsterDisplayName, Category = "NF|Monster|UI")
	FText MonsterDisplayName;

	/** Assign a Widget Blueprint derived from NF_MonsterStatusWidget. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|UI")
	TSubclassOf<UNF_MonsterStatusWidget> MonsterStatusWidgetClass;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Monster|UI")
	TObjectPtr<UWidgetComponent> MonsterStatusWidgetComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster")
	bool bIsEliteMonster = false;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|VFX")
	TSoftObjectPtr<UNiagaraSystem> EliteMaxLevelAuraSystem;

	/** Optional Niagara override for the elite kill reward animation. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|VFX")
	TSoftObjectPtr<UNiagaraSystem> EliteAuraTransferSystem;
	
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|UI", meta = (ClampMin = "0.0", Units = "cm"))
	float StatusVisibleDistance = 1000.0f;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|UI", meta = (ClampMin = "0.0", Units = "s"))
	float StatusDamageVisibleDuration = 4.0f;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Monster|GAS")
	TObjectPtr<UNF_AbilitySystemComponent> MonsterASC;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Monster|GAS")
	TObjectPtr<UNF_MonsterAttributeSet> MonsterAttributeSet;	
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|GAS")
	TArray<TSubclassOf<UGameplayAbility>> StartupAbilities;
	
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Combat",
		meta = (ClampMin = "0.0"))
	float BasicAttackHitRange = 250.0f;

	/** Distance kept in reserve between attack activation and the hit notify. */
	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Combat",
		meta = (ClampMin = "0.0", Units = "cm"))
	float BasicAttackStartRangeMargin = 50.0f;
	
	//hit
	UFUNCTION()
	void HandleMonsterDamaged(float Damage,	AActor* DamageSource);

	UFUNCTION(NetMulticast, Unreliable)
	void MulticastPlayHitReact(bool bRestartMontage);

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Combat")
	TObjectPtr<UAnimMontage> HitReactMontage;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Combat",
		meta = (ClampMin = "0.01", Units = "s"))
	float HalfHealthStaggerDuration = 0.3f;

	double NextHitReactTime = 0.0;
	
	//death
	UFUNCTION()
	void HandleMonsterOutOfHealth();

	UFUNCTION()
	void OnRep_IsDead();

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Combat")
	TObjectPtr<UAnimMontage> DeathMontage;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Combat",
		meta = (ClampMin = "0.0"))
	float CorpseLifeSpan = 5.0f;

	// 몬스터 종류별로 BP에서 설정할 경험치 보상
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Reward", meta = (ClampMin = "0.0"))
	float ExperienceReward = 40.0f;

	// 경험치 GE의 SetByCaller Data Tag와 동일하게 설정
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Reward")
	FGameplayTag ExperienceRewardMagnitudeTag;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Reward")
	TSoftClassPtr<UGameplayEffect> EliteKillMaxLevelBuffEffectClass;
	
	UPROPERTY(ReplicatedUsing = OnRep_IsDead)
	bool bIsDead = false;
	
	//몬스터 종류별 MoveSpeed
	void HandleMoveSpeedChanged(
	const FOnAttributeChangeData& Data);

	void SetMonsterMoveSpeed(float NewMoveSpeed);
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|AI",
		meta = (ClampMin = "0.0"))
	float PatrolRadius = 500.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Guard")
	bool bRequiresDamageToAggro = false;

	UPROPERTY(Transient)
	TObjectPtr<AActor> GuardFocusActor;

	TWeakObjectPtr<ANF_MonsterSpawner> GuardSpawner;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
	Category = "NF|Monster|Drop")
	TArray<FNF_MonsterDropEntry> DropEntries;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly,
		Category = "NF|Monster|Drop",
		meta = (ClampMin = "0.0", Units = "cm"))
	float DropScatterRadius = 80.0f;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Monster|GAS")
	ENF_MonsterAttributeProfile AttributeProfile =
		ENF_MonsterAttributeProfile::Default;

	UPROPERTY(EditDefaultsOnly, Category = "NF|Monster|Audio")
	TSoftObjectPtr<USoundBase> WheelMovementSound;
	
private:
	void FinishHalfHealthStagger();
	void UpdateLocalWheelMovementAudio();

	bool bHasConsumedHalfHealthStagger = false;
	bool bHalfHealthStaggerActive = false;
	FTimerHandle HalfHealthStaggerTimerHandle;

	bool bCorpseRemovalStarted = false;
	FVector HomeLocation;
	TOptional<FVector> SpawnPatrolCenter;
	float SpawnPatrolRadius = 0.0f;
	float ReturnMovementSpeedMultiplier = 1.0f;
	FTimerHandle StatusVisibilityTimerHandle;
	float StatusRevealedUntil = 0.0f;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> WheelMovementAudio;
	FTimerHandle WheelMovementAudioTimerHandle;
	bool bWheelMovementAudioActive = false;
	
	UPROPERTY(Transient)
	TObjectPtr<UNiagaraComponent> LocalEliteAuraComponent;
	bool bLocalEliteAuraTransferred = false;

	void RefreshLocalEliteAura();
	void RemoveLocalEliteAura();
	UFUNCTION(NetMulticast, Reliable)
	void MulticastPlayEliteAuraTransfer(APlayerState* Recipient, FVector_NetQuantize SourceLocation);
	void GrantDeathRewards();
	void GrantEliteKillMaxLevelBuff(UAbilitySystemComponent& RecipientASC);
	void GrantExperienceToPlayer(const APlayerState* Recipient,
		TSubclassOf<UGameplayEffect> RewardGEClass, float Amount) const;
	void SpawnMonsterDrops();
	bool FindMonsterDropLocation(FVector& OutDropLocation, float SurfaceClearance = 5.f) const;
	
	TSubclassOf<UGameplayEffect> FindDefaultAttributesEffect() const;
};
