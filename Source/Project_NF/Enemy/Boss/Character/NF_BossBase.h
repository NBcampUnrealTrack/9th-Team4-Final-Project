#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/Actor.h"
#include "GameplayCueInterface.h"
#include "Enemy/Boss/Data/NF_BossCombatData.h"
#include "NF_BossBase.generated.h"

class UAbilitySystemComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class USceneComponent;
class UGameplayAbility;
class UStateTree;
class UStateTreeComponent;
class UNF_BossAttributeSet;
class ANF_Player;
class ANF_BossTelegraphMarker;
class UMaterialInterface;
class UNF_BossStateTreeAssetLibrary;
class UNF_BossRegistrySubsystem;
class UDataTable;
class ANF_PlayerState;
class UNF_ActiveSkillDataAsset;
class UAnimMontage;
class UNiagaraSystem;

/** One-shot boss presentation: a montage on the boss mesh plus a Niagara burst at a mesh socket.
 * Used for the spawn (BossSpawner) and death moments. Empty montage and Niagara = nothing plays. */
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BossPresentation
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Animation", meta = (ClampMin = "0.01"))
	float PlayRate = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	TObjectPtr<UNiagaraSystem> Niagara;

	/** Boss mesh socket (or bone) the Niagara plays at. None or missing = boss actor location. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	FName NiagaraSocket;

	/** Offset in the socket's space (actor space when no socket). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX", meta = (Units = "cm"))
	FVector NiagaraOffset = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX")
	FVector NiagaraScale = FVector::OneVector;

	/** Game seconds the Niagara stays before it is removed on every client (looping systems need this).
	 * 0 = until the montage ends (at least 1 s). The effect outlives the boss if the boss is destroyed first. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX", meta = (ClampMin = "0.0", Units = "s"))
	float NiagaraDuration = 0.0f;

	/** Game seconds after the montage starts before the Niagara plays. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "VFX", meta = (ClampMin = "0.0", Units = "s"))
	float NiagaraDelay = 0.0f;
};

/** Montage played when the boss changes from one animation stage to another (e.g. Stage1 -> Stage2). */
USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_BossStageTransition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage", meta = (ClampMin = "1"))
	int32 FromStage = 1;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage", meta = (ClampMin = "1"))
	int32 ToStage = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage")
	TObjectPtr<UAnimMontage> Montage;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stage", meta = (ClampMin = "0.01"))
	float PlayRate = 1.0f;
};

/** Stationary GAS-enabled boss base. Boss patterns are granted as GameplayAbilities. */
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_BossBase : public AActor, public IAbilitySystemInterface, public IGameplayCueInterface
{
	GENERATED_BODY()
	friend class UNF_BossStateTreeAssetLibrary;
	friend class FNF_BossSkillDefinitionTest;

public:
	TSubclassOf<UGameplayAbility> GetLineStrikeAbilityClass() const;
	TSubclassOf<UGameplayAbility> GetLastGaspAbilityClass() const { return LastGaspAbility; }

	/** True when Location (XY) is inside the boss arena box, or when the arena limit is off. */
	UFUNCTION(BlueprintPure, Category = "NF|Boss|Arena")
	bool IsInBossArena(const FVector& Location) const;

	/** World centre of the arena box: the boss's BeginPlay location + ArenaCenterOffset. */
	UFUNCTION(BlueprintPure, Category = "NF|Boss|Arena")
	FVector GetBossArenaCenter() const { return ArenaOrigin + FVector(ArenaCenterOffset.X, ArenaCenterOffset.Y, 0.0); }

	ANF_BossBase();
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	USkeletalMeshComponent* GetBossSkeletalMesh() const;

	/**
	 * Local, called by UANS_NF_BossRootReturn when a "walk back" montage starts on BossSkeletalMesh.
	 * Captures the current root bone position (e.g. where Attack1's lunge ended) and, while the montage plays,
	 * offsets the mesh so the walk starts there and ends at the origin. The offset follows the montage's blend
	 * weight, so blend-in, blend-out and interruptions stay continuous.
	 */
	void BeginMontageRootReturn(UAnimMontage* Montage);

	/**
	 * Server only. Plays a boss montage everywhere it matters and returns the replicated relay (null if refused):
	 *  - clients / listen host: through ANF_SkillCastVisual (synced to server time, late joiners start mid-way)
	 *  - dedicated server: also directly on BossSkeletalMesh, which the relay never does, so the server's bones,
	 *    sockets and physics bodies (player blocking, hit traces) follow the animation instead of the idle pose.
	 * bLoopUntilStopped loops from StartSection until the relay is destroyed (then the server copy blends out too).
	 */
	class ANF_SkillCastVisual* PlayCastMontage(UAnimMontage* Montage, float PlayRate, FName StartSection = NAME_None,
		bool bLoopUntilStopped = false);

	/**
	 * Server only. true = BossSkeletalMesh overlaps player capsules instead of blocking them (e.g. while a slam or
	 * leap animation sweeps through players, so they are not shoved onto the boss or flung off the terrain).
	 * Used by SpinLineStrike (per strike) and BurrowBomber (whole pattern). Replicated so predicting clients match.
	 * Hits/traces/projectiles are unaffected. Always set it back to false when the move ends.
	 */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Boss|Collision")
	void SetMeshIgnoresPlayers(bool bIgnore);
	UFUNCTION(BlueprintPure, Category = "NF|Boss|UI")
	FText GetBossDisplayName() const { return BossDisplayName; }

	UFUNCTION(BlueprintCallable, Category = "NF|Boss|AI")
	bool ActivateNextCombatPattern();

	/** Wakes the boss on the server. The StateTree then advances from Dormant to its first combat pattern. */
	UFUNCTION(BlueprintCallable, Category = "NF|Boss|AI")
	bool WakeBoss();

	UFUNCTION(BlueprintPure, Category = "NF|Boss|AI")
	bool IsAwake() const { return bIsAwake; }

	UFUNCTION(BlueprintPure, Category = "NF|Boss|AI")
	bool IsCombatPatternActive() const;
	bool ActivateAbilityClass(TSubclassOf<UGameplayAbility> AbilityClass, bool bAllowWhenDefeated = false);
	bool IsAbilityClassActive(TSubclassOf<UGameplayAbility> AbilityClass) const;
	bool WasPatternCancelled(TSubclassOf<UGameplayAbility> AbilityClass) const;

	UFUNCTION(BlueprintPure, Category = "NF|Boss")
	bool IsDefeated() const { return bIsDefeated; }

	/** Synchronous spawn contract: GAS and the configured AI path are ready. */
	bool IsReadyForEncounter() const;
	/** Diagnostic: lists every reason IsReadyForEncounter() fails. Empty when ready. */
	FString GetEncounterNotReadyReason() const;

	UFUNCTION(BlueprintPure, Category = "NF|Boss")
	ANF_Player* GetHighestDamageTarget(float MaxRange) const;
	/** Damage from this boss's combat data row for DamageTag; FallbackDamage when the row has no entry. */
	UFUNCTION(BlueprintPure, Category = "NF|Boss|Combat")
	float GetPatternDamage(FGameplayTag DamageTag, float FallbackDamage) const;
	bool ActivateLastGasp();
	bool IsLastGaspActive() const;

	void RecordDamage(ANF_PlayerState* PlayerState, float DamageAmount, bool bIsFatalDamage);
	/** 서버 전용: 보스가 살아 있는 동안 누적된 플레이어별 피해량. 처치 후에는 Core의 GetConfirmedResult()를 사용. */
	float GetRecordedDamageForPlayer(ANF_PlayerState* PlayerState) const;
	void HandleHealthUpdated(float NewHealth);
	void CompleteDeathSequence();

	/** Server: plays SpawnPresentation (called by ANF_BossSpawner right after a successful spawn).
	 * WakeBoss calls made before it ends are deferred until it ends, so the AI never attacks mid-spawn. */
	void StartSpawnPresentation();

	/** Server event for the spawn moment. Parent implementation plays SpawnPresentation's montage + Niagara. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Presentation")
	void PlaySpawnPresentation();
	virtual void PlaySpawnPresentation_Implementation();

	/** Server event when the boss is defeated (before LastGasp). Parent implementation plays DeathPresentation's
	 * montage + Niagara. The boss is destroyed only after the death montage has finished. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Presentation")
	void PlayDeathPresentation();
	virtual void PlayDeathPresentation_Implementation();

	void SetSubmerged(bool bNewSubmerged);
	void SetFlying(bool bNewFlying);

	UFUNCTION(BlueprintPure, Category = "NF|Boss|Animation")
	bool IsFlying() const { return bIsFlying; }

	/** Current animation stage (e.g. 1 = Stage1 idle, 2 = Stage2 idle). Replicated; read by the boss AnimInstance. */
	UFUNCTION(BlueprintPure, Category = "NF|Boss|Animation")
	int32 GetBossStage() const { return BossStage; }

	/** Server: if AbilityClass requires another stage (PatternBossStages), switches the stage, plays the matching
	 * transition montage and returns how long to wait before starting the pattern. Returns 0 when no change. */
	float BeginStageTransitionFor(TSubclassOf<UGameplayAbility> AbilityClass);

	virtual void HandleGameplayCue(UObject* Self, FGameplayTag GameplayCueTag,
		EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters) override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	/** Ticks only while a root-return montage is active (see BeginMontageRootReturn). */
	virtual void Tick(float DeltaSeconds) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|UI")
	FText BossDisplayName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Boss|Components")
	TObjectPtr<USceneComponent> SceneRoot;

	/** Hidden legacy placeholder kept so existing BP_TestBoss component overrides remain compatible. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Boss|Components|Legacy")
	TObjectPtr<UStaticMeshComponent> LegacyBossMesh;

	/** Assign the dragon skeletal mesh and its Animation Blueprint on this component in the child Blueprint. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Boss|Components")
	TObjectPtr<USkeletalMeshComponent> BossSkeletalMesh;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Boss|GAS")
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Boss|GAS")
	TObjectPtr<UNF_BossAttributeSet> BossAttributeSet;

	/** Server-side tuning table. Assign a row for this boss variant in its Blueprint defaults. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Data")
	TObjectPtr<UDataTable> BossCombatDataTable;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Data")
	FName BossCombatDataRowName = TEXT("DefaultBoss");

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Boss|AI")
	TObjectPtr<UStateTreeComponent> StateTreeComponent;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|AI")
	TObjectPtr<UStateTree> BossStateTree;

	/** Combat abilities chosen in order by the StateTree task. Keep the original fixed-point volley first. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|AI")
	TArray<TSubclassOf<UGameplayAbility>> CombatPatternAbilities;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|AI")
	TSubclassOf<UGameplayAbility> LastGaspAbility;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Abilities")
	TSubclassOf<UGameplayAbility> InitialPatternAbility;

	/** Optional definitions keyed by the exact GA class used by the StateTree/legacy slots.
	 * A mapped DA is the pattern's skill definition source (preferred). Unmapped patterns
	 * get a generated transient DA. Patterns keep their own runtime timers either way. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Abilities")
	TMap<TSubclassOf<UGameplayAbility>, TObjectPtr<UNF_ActiveSkillDataAsset>> PatternSkillData;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Abilities", meta = (DisplayName = "Activate Initial Pattern When Woken"))
	bool bActivateInitialPatternOnBeginPlay = true;

	/** Patterns only pick players standing inside the arena box (XY), so players outside the walls are ignored. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Arena")
	bool bLimitTargetsToArena = true;

	/** Arena box centre relative to where the boss starts (its BeginPlay location). MainLevel: spawner -> crater centre. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Arena", meta = (EditCondition = "bLimitTargetsToArena"))
	FVector2D ArenaCenterOffset = FVector2D(-139.0, -57.0);

	/** Half size of the arena box (inside of the four walls). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Arena", meta = (EditCondition = "bLimitTargetsToArena"))
	FVector2D ArenaHalfExtent = FVector2D(4900.0, 4900.0);

	/** Draw the arena box for a few seconds when the boss starts (debug). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Arena", meta = (EditCondition = "bLimitTargetsToArena"))
	bool bDrawArenaDebug = false;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Telegraph")
	TSubclassOf<ANF_BossTelegraphMarker> TelegraphMarkerClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Telegraph")
	TObjectPtr<UMaterialInterface> TelegraphDecalMaterial;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Telegraph")
	FName TelegraphProgressParameterName = TEXT("Progress");

	/** Total time the telegraph decal remains visible, independent of the attack warning duration. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Telegraph", meta = (ClampMin = "0.01", Units = "s"))
	float TelegraphDecalLifetime = 3.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Telegraph", meta = (ClampMin = "0.0", Units = "cm"))
	float TelegraphProjectionDepth = 100.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Telegraph", meta = (Units = "cm"))
	float TelegraphHeightOffset = 2.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Death")
	bool bDestroyWhenDeathSequenceCompletes = true;

	/** Played when the boss is spawned by ANF_BossSpawner. Empty = none (default for every boss). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Presentation")
	FNF_BossPresentation SpawnPresentation;

	/** Played when the boss is defeated. Disable Auto Blend Out on the montage to hold the last pose until
	 * the boss is destroyed. Empty = none (default for every boss). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Presentation")
	FNF_BossPresentation DeathPresentation;

	/** Extra seconds the defeated boss stays after the death montage ends before it is destroyed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Presentation", meta = (ClampMin = "0.0", Units = "s"))
	float DeathDestroyDelay = 0.5f;

	UPROPERTY(ReplicatedUsing = OnRep_IsDefeated, VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Boss|State")
	bool bIsDefeated = false;

	UPROPERTY(ReplicatedUsing = OnRep_IsSubmerged, VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Boss|State")
	bool bIsSubmerged = false;

	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Boss|State")
	bool bIsFlying = false;

	UPROPERTY(ReplicatedUsing = OnRep_MeshIgnoresPlayers, VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Boss|State")
	bool bMeshIgnoresPlayers = false;

	/** Stage the boss starts in. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Animation|Stage", meta = (ClampMin = "1"))
	int32 InitialBossStage = 1;

	/** Stage each pattern must run in. Patterns not listed run in any stage. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Animation|Stage")
	TMap<TSubclassOf<UGameplayAbility>, int32> PatternBossStages;

	/** Montage played when the stage changes between patterns. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Animation|Stage")
	TArray<FNF_BossStageTransition> StageTransitions;

	UPROPERTY(Replicated, VisibleInstanceOnly, BlueprintReadOnly, Category = "NF|Boss|State")
	int32 BossStage = 1;

	/** Server-side encounter gate. Combat starts only after WakeBoss is called. */
	UPROPERTY(Transient)
	bool bIsAwake = false;

private:
	/** Boss location at BeginPlay; the arena box follows the spawn point, not the boss's later movement. */
	FVector ArenaOrigin = FVector::ZeroVector;

	bool GrantPatternAbilities();
	void ValidatePatternDamageData() const;
	bool bPatternAbilitiesReady = false;
	UFUNCTION()
	void OnRep_IsDefeated();

	UFUNCTION()
	void OnRep_IsSubmerged();

	void ApplySubmergedPresentation();

	UFUNCTION()
	void OnRep_MeshIgnoresPlayers();
	void ApplyMeshPlayerCollision();
	void BeginDeathSequence();
	void NotifyCoreBossDefeated();

	TMap<TWeakObjectPtr<ANF_PlayerState>, float> DamageContribution;
	TWeakObjectPtr<ANF_PlayerState> LastHitPlayerState;
	FNF_BossCombatDataRow ActiveCombatData;
	bool bHasActiveCombatData = false;
	int32 NextCombatPatternIndex = 0;
	bool bDeathSequenceStarted = false;

	/** Returns the montage's game-time length (0 without a montage). */
	float PlayPresentation(const FNF_BossPresentation& Presentation, FTimerHandle& NiagaraTimer);
	void SpawnPresentationNiagara(FNF_BossPresentation Presentation);
	double SpawnPresentationEndTime = 0.0;
	double DeathPresentationEndTime = 0.0;
	FTimerHandle SpawnNiagaraTimer;
	FTimerHandle DeathNiagaraTimer;
	FTimerHandle DeferredWakeTimer;
	FTimerHandle DeathDestroyTimer;

	void UpdateRootReturnOffset();
	void ResetRootReturnOffset();
	TWeakObjectPtr<UAnimMontage> RootReturnMontage;
	int32 RootReturnInstanceID = INDEX_NONE;
	/** Component-space root bone position when the return montage started (where the walk begins). */
	FVector RootReturnStartRoot = FVector::ZeroVector;
	/** The return montage's own root bone position at its end (how far its root motion walks). */
	FVector RootReturnEndRoot = FVector::ZeroVector;
	FVector RootReturnBaseMeshLocation = FVector::ZeroVector;
	bool bRootReturnActive = false;

	/** Dedicated server only: mirror of PlayCastMontage on BossSkeletalMesh (no rendering, pose/collision only). */
	void PlayServerMontageMirror(class ANF_SkillCastVisual* Relay, UAnimMontage* Montage, float PlayRate,
		FName StartSection, bool bLoopUntilStopped);
	UFUNCTION()
	void HandleLoopRelayEndPlay(AActor* Relay, EEndPlayReason::Type EndPlayReason);
	struct FServerLoopMontage
	{
		TWeakObjectPtr<UAnimMontage> Montage;
		int32 InstanceID = INDEX_NONE;
	};
	TMap<TWeakObjectPtr<AActor>, FServerLoopMontage> ServerLoopMontages;
};
