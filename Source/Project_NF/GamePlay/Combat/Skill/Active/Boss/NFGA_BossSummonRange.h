#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/Boss/NFGA_BossPatternBase.h"
#include "NFGA_BossSummonRange.generated.h"

class ANF_BossLinearProjectile;
class ANF_Monster;
class ANF_Player;
class UAnimMontage;
class UGameplayEffect;
class UNiagaraSystem;
class USoundBase;

/**
 * Summon pattern (HandWalker last pattern, Attack1).
 *   1) play SummonMontage; at SummonTime a Niagara plays at the boss's front/back/left/right (SummonDistance away)
 *   2) MonsterSpawnDelay later one MonsterClass (BP_NF_Monster_Range) spawns at each point and immediately
 *      targets the player nearest to it (its own AI attacks from then on)
 *   3) for PatternDuration (from the summon) the boss fires a ProjectileClass shot every FireInterval
 *      at a random living player within TargetRange
 *   4) when PatternDuration ends the summoned monsters that are still alive are removed and the pattern ends;
 *      the StateTree then goes back to the first pattern. Cancel / boss death also removes them.
 * Damage key: Boss.Damage.SummonRange.Projectile (boss combat data row), Damage is the fallback.
 */
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_BossSummonRange : public UNFGA_BossPatternBase
{
	GENERATED_BODY()

public:
	UNFGA_BossSummonRange();

protected:
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;

	/** Server event at activation. Parent implementation plays SummonMontage on relevant clients. */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Summon Range|Presentation")
	void PlaySummonMontage();
	virtual void PlaySummonMontage_Implementation();

	/** Server event once per shot, before the projectile spawns. Parent implementation plays FireMontage (if set). */
	UFUNCTION(BlueprintNativeEvent, Category = "NF|Boss|Summon Range|Presentation")
	void PlayFireMontage(int32 FireShotIndex);
	virtual void PlayFireMontage_Implementation(int32 FireShotIndex);

	/** Server event after the monsters have spawned. */
	UFUNCTION(BlueprintImplementableEvent, Category = "NF|Boss|Summon Range")
	void OnMonstersSummoned(const TArray<ANF_Monster*>& Monsters);

	// ---- Summon
	/** Attack1 montage (DefaultSlot). Empty = no animation, SummonTime still applies. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon")
	TObjectPtr<UAnimMontage> SummonMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon", meta = (ClampMin = "0.01"))
	float SummonMontagePlayRate = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon")
	FName SummonMontageStartSection;

	/** Montage seconds (at play rate 1) from SummonMontage start to the summon Niagara. Scaled by the play rate. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon", meta = (ClampMin = "0.0", Units = "s"))
	float SummonTime = 1.2f;

	/** Game seconds from the summon Niagara to the monsters appearing. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon", meta = (ClampMin = "0.0", Units = "s"))
	float MonsterSpawnDelay = 0.3f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon")
	TSubclassOf<ANF_Monster> MonsterClass;

	/** Distance (cm) from the boss to each summon point. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon", meta = (ClampMin = "0.0", Units = "cm"))
	float SummonDistance = 600.0f;

	/** Yaw offsets from the mesh front, one monster each. Default: front, right, back, left. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon")
	TArray<float> SummonAngles = { 0.0f, 90.0f, 180.0f, -90.0f };

	/** The mesh's front in mesh (component) space (HandWalker faces +Y). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon")
	FVector MeshForwardAxis = FVector(0.0f, 1.0f, 0.0f);

	/** Summon around the players instead of around the boss: monster i goes to living arena player (i % players),
	 * PlayerSummonDistance away at SummonAngles[i] from that player's direction to the boss, snapped to the navmesh.
	 * Falls back to the boss-relative point (SummonDistance) when there is no player or no navmesh there.
	 * (HandWalker sits at the bottom of a crater, so boss-relative points left the monsters stuck in the pit.) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon")
	bool bSummonNearPlayers = true;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon", meta = (ClampMin = "0.0", Units = "cm", EditCondition = "bSummonNearPlayers"))
	float PlayerSummonDistance = 700.0f;

	/** Patrol area (centered on the boss) given to the summoned monsters. Without it their home is the summon point
	 * and they walk back to it as soon as their aggro expires. 0 = keep the monster's own PatrolRadius. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon", meta = (ClampMin = "0.0", Units = "cm"))
	float SummonedPatrolRadius = 6000.0f;

	/** Seconds between re-applying aggro to the summoned monsters, so the monster AI's damage aggro (6 s) does not
	 * expire while the pattern runs. 0 = only once at spawn. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon", meta = (ClampMin = "0.0", Units = "s"))
	float AggroRefreshInterval = 1.5f;

	/** Summoned monsters still alive when the pattern ends are removed. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon")
	bool bRemoveMonstersOnEnd = true;

	/** Niagara played on the ground at each summon point. Looping systems need SummonNiagaraDuration. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon VFX")
	TObjectPtr<UNiagaraSystem> SummonNiagara;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon VFX")
	FVector SummonNiagaraScale = FVector::OneVector;

	/** Game seconds before the summon effect is stopped (spawning stops, live particles get ~1 s, then it is cut).
	 * Required for looping systems such as NS_Portal_1. 0 = until the system completes by itself. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon VFX", meta = (ClampMin = "0.0", Units = "s"))
	float SummonNiagaraDuration = 0.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Summon VFX", meta = (Units = "cm"))
	float SummonNiagaraZOffset = 0.0f;

	// ---- Boss fire
	/** Seconds from the summon until the pattern ends (boss stops firing, monsters removed). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "0.1", Units = "s"))
	float PatternDuration = 10.0f;

	/** Delay from the summon to the first boss shot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "0.0", Units = "s"))
	float FirstShotDelay = 1.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "0.05", Units = "s"))
	float FireInterval = 1.0f;

	/** Random living player within this 2D range (cm) per shot. No player in range = no shot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "1.0", Units = "cm"))
	float TargetRange = 3000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire")
	TSubclassOf<ANF_BossLinearProjectile> ProjectileClass;

	/** Bone or socket on the boss mesh the shots start from (HandWalker: FireSocket). None or missing = MuzzleMeshOffset. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire")
	FName MuzzleSocket;

	/** Shot origin in mesh space when MuzzleSocket is not used. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire")
	FVector MuzzleMeshOffset = FVector(0.0f, 250.0f, 200.0f);

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "1.0"))
	float ProjectileSpeed = 1800.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileMaxDistance = 4000.0f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "1.0", Units = "cm"))
	float ProjectileHitRadius = 60.0f;

	/** Optional montage replayed on every shot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire")
	TObjectPtr<UAnimMontage> FireMontage;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire", meta = (ClampMin = "0.01"))
	float FireMontagePlayRate = 1.0f;

	/** Optional non-looping Niagara at the muzzle on every shot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire")
	TObjectPtr<UNiagaraSystem> FireNiagara;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Fire")
	FVector FireNiagaraScale = FVector::OneVector;

	// ---- Sound
	/** Executed on every client once at the boss when the summon Niagara plays.
	 * GC_Boss_SummonRange_Summon plays SummonSound via UNF_AudioSubsystem::PlaySFXAtLocation. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag SummonCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Sound")
	TObjectPtr<USoundBase> SummonSound;

	/** Executed on every client at the muzzle on each boss shot; GC_Boss_SummonRange_Fire plays FireSound via
	 * PlaySFXAtLocation. Empty tag = no cue. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Sound", meta = (Categories = "GameplayCue"))
	FGameplayTag FireCueTag;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Summon Range|Sound")
	TObjectPtr<USoundBase> FireSound;

	// ---- Damage
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	float Damage = 20.0f;

	/** Optional override. Empty uses CommonDamageEffectClass from DA_NF_DamageGE (GE Manager). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	TSubclassOf<UGameplayEffect> DamageEffectClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage")
	FGameplayTag DamageMagnitudeTag;

private:
	static bool IsLivingPlayer(const ANF_Player* Player);
	bool CheckBossAlive();
	FVector GetMeshForward2D() const;
	FVector ProjectToGround(const FVector& Location) const;
	FVector GetMuzzleLocation() const;
	ANF_Player* FindNearestLivingPlayer(const FVector& Origin) const;
	ANF_Player* PickRandomTargetInRange() const;
	TArray<ANF_Player*> GetLivingArenaPlayers() const;
	bool FindPlayerSummonPoint(const ANF_Player* Player, float Angle, FVector& OutPoint) const;
	void RefreshMonsterAggro();

	void Summon();
	void SpawnMonsters();
	void FireShot();
	void FinishPattern();
	void RemoveMonsters();

	TArray<FVector> SummonPoints;
	TArray<TWeakObjectPtr<ANF_Monster>> SummonedMonsters;
	TArray<TWeakObjectPtr<ANF_BossLinearProjectile>> Projectiles;
	int32 ShotIndex = 0;
	FTimerHandle SummonTimer;
	FTimerHandle SpawnTimer;
	FTimerHandle FireTimer;
	FTimerHandle EndTimer;
	FTimerHandle AggroTimer;
};
