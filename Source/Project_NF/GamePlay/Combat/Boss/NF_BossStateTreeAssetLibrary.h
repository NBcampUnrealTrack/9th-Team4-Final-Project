#pragma once

#include "CoreMinimal.h"
#include "Kismet/BlueprintFunctionLibrary.h"
#include "NF_BossStateTreeAssetLibrary.generated.h"

class UStateTree;
class UGameplayAbility;
class UBlueprint;
class UAnimSequenceBase;

/** Editor helper for creating the minimal StateTree asset used by ANF_BossBase. */
UCLASS()
class PROJECT_NF_API UNF_BossStateTreeAssetLibrary : public UBlueprintFunctionLibrary
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintCallable, Category = "NF|Boss|Editor", meta = (DevelopmentOnly))
	static UStateTree* CreateBossPatternCycleStateTree();

	static bool AssignBossPatternCycleToTestBoss(UStateTree* StateTree);

	/**
	 * Editor helper for any boss: creates (or rebuilds) a StateTree at PackagePath (e.g. /Game/Boss2/ST_Boss2)
	 * with Dormant -> Patterns[0..N-1] -> loop back to Patterns[0], plus a defeated transition from every state.
	 * The death state runs LastGaspAbility when set; otherwise it completes the boss death immediately.
	 * Assign the returned tree to the boss Blueprint's BossStateTree.
	 */
	/**
	 * Editor helper: rebuilds AnimBlueprint's AnimGraph (parent must be UNF_BossAnimInstance) as
	 *   Root <- BlendByBool(bIsDefeated: True = DeathAnim once, False = Slot(SlotName) <- BlendByBool(bIsStage2:
	 *   True = Stage2Idle loop, False = Stage1Idle loop)).
	 * Every other AnimGraph node is removed. Compiles and saves the Blueprint.
	 */
	UFUNCTION(BlueprintCallable, Category = "NF|Boss|Editor", meta = (DevelopmentOnly))
	static bool BuildBossStageAnimGraph(UBlueprint* AnimBlueprint, UAnimSequenceBase* Stage1Idle,
		UAnimSequenceBase* Stage2Idle, UAnimSequenceBase* DeathAnim, FName SlotName = TEXT("DefaultSlot"));

	UFUNCTION(BlueprintCallable, Category = "NF|Boss|Editor", meta = (DevelopmentOnly))
	static UStateTree* CreateBossStateTree(const FString& PackagePath,
		const TArray<TSubclassOf<UGameplayAbility>>& Patterns, TSubclassOf<UGameplayAbility> LastGaspAbility);
};
