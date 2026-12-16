#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Skill/Active/NFGA_ActiveSkillBase.h"
#include "NFGA_BossPatternBase.generated.h"

class ANF_BossBase;
class ANF_BossAreaProjectile;
class UGameplayEffect;
class UMaterialInterface;
class UNF_BossGEDataAsset;
class USoundBase;

/** Shared server-authoritative GAS helpers for boss pattern abilities. */
UCLASS(Abstract, Blueprintable)
class PROJECT_NF_API UNFGA_BossPatternBase : public UNFGA_ActiveSkillBase
{
	GENERATED_BODY()

public:
	UNFGA_BossPatternBase();
	bool WasLastExecutionCancelled() const { return bLastExecutionCancelled; }

	/** Every damage tag this pattern reads from the boss combat data row (used for missing-data warnings).
	 * Patterns with several damage sources override this and add their extra tags. */
	virtual void GetDamageDataTags(TArray<FGameplayTag>& OutTags) const;

protected:
	/** Key into the boss row's PatternDamage map. Native patterns set a default; BP children may change it
	 * (e.g. the same GA used by two bosses, or a variant with its own damage entry). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Boss|Damage", meta = (Categories = "Boss.Damage"))
	FGameplayTag DamageDataTag;

	/** Boss row damage for Tag; FallbackDamage (the GA's own value) when the row has no entry. */
	float GetConfiguredDamage(FGameplayTag Tag, float FallbackDamage) const;

	virtual void EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	ANF_BossBase* GetBoss() const;
	/** Target filter: true when Actor stands inside the boss arena box (or the boss has no arena limit). */
	bool IsInBossArena(const AActor* Actor) const;
	/** Returns Override when set; otherwise the GE registered in DA_NF_BossGE through the GE Manager.
	 * Logs an error when neither is available. Call at runtime only (the GE Manager needs a GameInstance). */
	TSubclassOf<UGameplayEffect> ResolveBossEffect(TSubclassOf<UGameplayEffect> Override,
		TSubclassOf<UGameplayEffect> UNF_BossGEDataAsset::* Member, const TCHAR* DebugName) const;
	/** Returns Override when set; otherwise CommonDamageEffectClass from DA_NF_DamageGE through the GE Manager.
	 * Logs an error when neither is available. Call at runtime only (the GE Manager needs a GameInstance). */
	TSubclassOf<UGameplayEffect> ResolveDamageEffect(TSubclassOf<UGameplayEffect> Override = nullptr) const;
	FGameplayEffectSpecHandle MakeBossEffectSpec(TSubclassOf<UGameplayEffect> EffectClass,
		FGameplayTag MagnitudeTag, float Magnitude) const;
	void ApplyEffectToActor(AActor* Target, const FGameplayEffectSpecHandle& Spec) const;
	void ApplyDamageAndStun(AActor* Target, TSubclassOf<UGameplayEffect> DamageEffect,
		FGameplayTag DamageMagnitudeTag, float Damage, TSubclassOf<UGameplayEffect> StunEffect) const;
	void ShowTelegraph(const FVector& Location, float Radius, float Duration, bool bHeadWarning = false,
		float DecalLifetimeOverride = 0.0f, UMaterialInterface* MaterialOverride = nullptr) const;
	bool FindGroundPoint(AActor* Target, FVector& OutGroundPoint, float TraceDistance = 5000.0f) const;
	/**
	 * 예측 조준용: Target의 수평 이동 속도로 LeadTime초 뒤 위치(최대 MaxLeadDistance)를 돌려준다.
	 * LeadTime/MaxLeadDistance가 0이거나 예측 위치가 보스 아레나 밖이면 현재 위치를 돌려준다.
	 */
	FVector PredictTargetLocation(const AActor* Target, float LeadTime, float MaxLeadDistance) const;
	/** PredictTargetLocation 지점 아래의 지면(위 500에서 아래로 TraceDistance까지, Target은 무시). */
	bool FindPredictedGroundPoint(AActor* Target, float LeadTime, float MaxLeadDistance, FVector& OutGroundPoint,
		float TraceDistance = 5000.0f) const;
	TArray<class ANF_Player*> FindPlayersInRange(const FVector& Center, float Radius) const;
	ANF_BossAreaProjectile* SpawnAreaProjectile(TSubclassOf<ANF_BossAreaProjectile> ProjectileClass,
		const FVector& TargetGroundPoint, float Radius, float Speed,
		const FGameplayEffectSpecHandle& DamageSpec, FGameplayTag ImpactCueTag) const;
	/** Same as SpawnAreaProjectile, but launched from Origin instead of the boss location (e.g. a bone in the air). */
	ANF_BossAreaProjectile* SpawnAreaProjectileFrom(TSubclassOf<ANF_BossAreaProjectile> ProjectileClass,
		const FVector& Origin, const FVector& TargetGroundPoint, float Radius, float Speed,
		const FGameplayEffectSpecHandle& DamageSpec, FGameplayTag ImpactCueTag) const;
	void StartAbilityTimer(FTimerHandle& TimerHandle, float Delay, TFunction<void()> Callback);
	/** Server only. Executes CueTag (a UNFGC_Sound child, e.g. GC_Boss_RadialSlam_Impact) on every client with Sound,
	 * packed like UNF_SoundLibrary::PlaySoundForAll. Sound may be empty when the GC Blueprint plays its own sound.
	 * Invalid CueTag falls back to PlaySoundForAll (GameplayCue.Sound). */
	void ExecuteBossSoundCue(const FGameplayTag& CueTag, USoundBase* Sound, const FVector& Location) const;

private:
	bool bLastExecutionCancelled = false;
};
