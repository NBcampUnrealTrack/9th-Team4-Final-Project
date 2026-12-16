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

	/** Editor helper: 상태 계층·태스크(보스 GA 클래스)·전환을 사람이 읽을 수 있는 문자열로 돌려준다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Boss|Editor", meta = (DevelopmentOnly))
	static FString DescribeStateTree(UStateTree* StateTree);

	/**
	 * Editor helper: TemplateAbility를 실행하는 패턴 상태를 복제해(태스크·진입 조건·전환 포함, ID는 새로 발급)
	 * 바로 뒤 형제로 넣고, 복제본의 보스 GA만 NewAbility로 바꾼다. 템플릿이 완료 시 형제 상태로 GotoState하는
	 * 순환 구조라면 템플릿 → 새 상태 → (템플릿이 가던 곳)으로 이어 붙인다. 컴파일 후 저장한다.
	 * NewAbility가 이미 트리에 있으면 아무것도 하지 않는다.
	 */
	UFUNCTION(BlueprintCallable, Category = "NF|Boss|Editor", meta = (DevelopmentOnly))
	static bool AddPatternStateAfter(UStateTree* StateTree, TSubclassOf<UGameplayAbility> TemplateAbility,
		TSubclassOf<UGameplayAbility> NewAbility, FString& OutReport);

	UFUNCTION(BlueprintCallable, Category = "NF|Boss|Editor", meta = (DevelopmentOnly))
	static UStateTree* CreateBossStateTree(const FString& PackagePath,
		const TArray<TSubclassOf<UGameplayAbility>>& Patterns, TSubclassOf<UGameplayAbility> LastGaspAbility);
};
