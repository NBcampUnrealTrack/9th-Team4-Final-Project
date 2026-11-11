#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "StateTreeConditionBase.h"
#include "StateTreeTaskBase.h"
#include "NF_BossStateTreeTask.generated.h"

USTRUCT()
struct FNF_BossAbilityTaskInstanceData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Ability")
	TSubclassOf<UGameplayAbility> AbilityClass;

	/** Enable this for the terminal last-gasp state, which runs after the boss is defeated. */
	UPROPERTY(EditAnywhere, Category = "Ability")
	bool bAllowWhenBossDefeated = false;

	/** Compatibility for saved trees without a separate LineStrike state. Disable when adding that state. */
	UPROPERTY(EditAnywhere, Category = "Ability")
	bool bAppendLineStrikeAfterGroundZone = true;

	UPROPERTY(Transient)
	TSubclassOf<UGameplayAbility> RunningAbilityClass;

	UPROPERTY(Transient)
	bool bStartedLineStrike = false;

	/** Seconds left of the stage transition montage before the pattern GA is started. */
	UPROPERTY(Transient)
	float StageTransitionRemaining = 0.0f;
};

/** StateTree task that starts one server-authoritative GAS pattern and waits for it to end. */
USTRUCT(meta = (DisplayName = "NF Activate Boss Gameplay Ability"))
struct PROJECT_NF_API FNF_BossAbilityTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FNF_BossAbilityTaskInstanceData;

	FNF_BossAbilityTask();
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
	virtual void ExitState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
};

/** Keeps the encounter idle until the server calls ANF_BossBase::WakeBoss(). */
USTRUCT()
struct FNF_BossDormantTaskInstanceData
{
	GENERATED_BODY()
};

USTRUCT(meta = (DisplayName = "NF Wait For Boss Wake"))
struct PROJECT_NF_API FNF_BossDormantTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FNF_BossDormantTaskInstanceData;

	FNF_BossDormantTask();
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, float DeltaTime) const override;
};

/** Terminal death state for bosses without a LastGasp pattern: finishes the death sequence immediately. */
USTRUCT()
struct FNF_BossCompleteDeathTaskInstanceData
{
	GENERATED_BODY()
};

USTRUCT(meta = (DisplayName = "NF Complete Boss Death"))
struct PROJECT_NF_API FNF_BossCompleteDeathTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FNF_BossCompleteDeathTaskInstanceData;

	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }
	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context,
		const FStateTreeTransitionResult& Transition) const override;
};

USTRUCT()
struct FNF_BossDefeatedConditionInstanceData
{
	GENERATED_BODY()
};

/** Transition condition used to move from any combat state into the terminal death state. */
USTRUCT(meta = (DisplayName = "NF Boss Is Defeated"))
struct PROJECT_NF_API FNF_BossDefeatedCondition : public FStateTreeConditionCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FNF_BossDefeatedConditionInstanceData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual bool TestCondition(FStateTreeExecutionContext& Context) const override;
};
