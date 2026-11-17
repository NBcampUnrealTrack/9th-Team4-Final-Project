#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "NF_EnemyStatusDisplayComponent.generated.h"

class APawn;
class UAbilitySystemComponent;
class UNF_EnemyStatusDisplayDataAsset;
class UNF_EnemyStatusViewModel;
class UNF_EnemyStatusWidgetComponent;

USTRUCT()
struct FNF_EnemyStatusEntry
{
	GENERATED_BODY()

	UPROPERTY(Transient)
	TWeakObjectPtr<APawn> TargetPawn;

	UPROPERTY(Transient)
	TWeakObjectPtr<UAbilitySystemComponent> BoundASC;

	UPROPERTY(Transient)
	TObjectPtr<UNF_EnemyStatusViewModel> ViewModel;

	UPROPERTY(Transient)
	TWeakObjectPtr<UNF_EnemyStatusWidgetComponent> StatusWidgetComponent;

	double LastHitServerTime = 0.0;
	int32 ObserverTeamID = INDEX_NONE;
};

// 민웅 주석
//특정 로컬 플레이어에게 적 체력바를 보여줄 것인가를 판단하는 로직이기 때문에 PlayerController에 붙는 컴포넌트로 구현했습니다.
//별개의 SubSystem으로 빼기엔 딱 컴포넌트 수준의 기능 같네요 
//사실 PlayerController에게 직접 구현을 요청할 수도 있지만 괜히 길잖아요..ㅎㅎ
UCLASS(ClassGroup = (UI), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_EnemyStatusDisplayComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_EnemyStatusDisplayComponent();
	
	// HitServerTime - GameState의 서버 월드 시간 기준
	void NotifyTeamHit(APawn* TargetPawn, double HitServerTime);

	void ClearTargets();

protected:
	virtual void TickComponent(float DeltaTime, ELevelTick TickType,FActorComponentTickFunction* ThisTickFunction) override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	bool EnsurePresentation(FNF_EnemyStatusEntry& Entry);
	bool EvaluateDisplay(FNF_EnemyStatusEntry& Entry, APawn* ObserverPawn);
	void ApplyDisplay(FNF_EnemyStatusEntry& Entry, bool bDisplayAllowed);
	void RemoveEntryAt(int32 Index);

	UPROPERTY(EditDefaultsOnly, Category = "EnemyStatus")
	TObjectPtr<UNF_EnemyStatusDisplayDataAsset> DisplayPolicy;

	UPROPERTY(Transient)
	TArray<FNF_EnemyStatusEntry> Entries;
};
