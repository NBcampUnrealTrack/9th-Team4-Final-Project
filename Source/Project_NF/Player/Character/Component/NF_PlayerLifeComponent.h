#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "TimerManager.h"
#include "Common/Data/Interface/NF_InteractionInterface.h"
#include "GameplayEffectTypes.h"
#include "NF_PlayerLifeComponent.generated.h"

class UAbilitySystemComponent;
class UNF_PlayerLifeComponent;
class APawn;
class UNF_PlayerLifeDataAsset;
struct FOnAttributeChangeData;
class ANF_GameState;
//민웅 추가
class APlayerState;
//민웅 추가 끝


// 플레이어의 생존 상태
UENUM(BlueprintType)
enum class ENFPlayerLifeState : uint8
{
	Alive UMETA(DisplayName = "Alive"),
	Downed UMETA(DisplayName = "Downed"),
	Dead UMETA(DisplayName = "Dead"),
};

DECLARE_MULTICAST_DELEGATE_TwoParams(
	FNF_OnServerPlayerLifeStateChanged,
	UNF_PlayerLifeComponent*,
	ENFPlayerLifeState);

enum class ENFTeammateCheckResult : uint8
{
	Unknown,		// 팀원 정보를 확인할 수가 없어서 판정 불가
	AliveTeammate,  // 살아 있는 동료o
	NoAliveTeammate // 살아 있는 동료x
};

// 생존 상태가 변경됐을 때 알림
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(
	FOnPlayerLifeStateChanged,
	UNF_PlayerLifeComponent*, SourceLifeComponent,
	ENFPlayerLifeState, NewState);

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnHealthReachedZero);

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_PlayerLifeComponent : public UActorComponent, public INF_InteractionInterface
{
	GENERATED_BODY()

public:
	UNF_PlayerLifeComponent();
	
	virtual void NF_Interaction(const APlayerController* InteractedController) override;
	
	// 현재 상태 가져오기
	UFUNCTION(BlueprintPure, Category = "Life")
	ENFPlayerLifeState GetLifeState() const;
	
	// Alive에서 Downed로 변경
	UFUNCTION(BlueprintCallable, Category = "Life")
	bool EnterDowned();
	
	// Alive 또는 Downed에서 Dead로 변경
	UFUNCTION(BlueprintCallable, Category = "Life")
	bool EnterDead();
	
	// Health 회복 후 Downed에서 Alive로 변경
	UFUNCTION(BlueprintCallable, Category = "Life")
	bool Revive();
	
	float GetMaxReviveDistance() const;
	
	// 소생 GA에서 호출할 구조자 조건 검증 함수
	bool CanReviveFrom(APawn* ReviverPawn) const;
	
	bool PauseDownedHealthDrain(APawn* ReviverPawn);

	void ResumeDownedHealthDrain(APawn* ReviverPawn);
	
	// ASC가 준비된 후 현재 생존 상태에 맞게 태그
	UFUNCTION(BlueprintCallable, Category = "Life")
	bool SyncLifeStateTags();
	
	// ASc가 준비된 뒤 Health 변화 감지
	UFUNCTION(BlueprintCallable, Category = "Life|Health")
	bool StartHealthZeroDetection();
	
	// 서버에서 팀 ID 배정이 끝난 걸 LifeComp에 알림
	UFUNCTION(BlueprintCallable, Category = "Life|Team")
	bool ConfirmTeamAssignment();
	
	void NotifyInitialTeammateReady();
	
	// 팀원 정보가 준비되면 보류 중인 체력 0 판정 다시함
	UFUNCTION(BlueprintCallable, Category = "Life|Health")
	bool RetryPendingHealthZeroCheck();
	
	// Health가 0이 됐을 때 살아 있는 팀원이 있는지 확인하고 생존 상태 결정
	bool HandleHealthReachedZero();
	
	// 팀원이 살아 있는지 확인
	ENFTeammateCheckResult CheckAliveTeammate() const;
	
	// 팀원 정보를 몰라서 체력 0 판정을 기다리도록
	bool MarkHealthZeroCheckPending();
	
	// 생존 상태 변경 알림
	UPROPERTY(BlueprintAssignable, Category = "Life")
	FOnPlayerLifeStateChanged OnLifeStateChanged;
	
	FNF_OnServerPlayerLifeStateChanged OnServerPlayerLifeStateChanged;
	
	// 체력 0 되면 알림
	UPROPERTY(BlueprintAssignable, Category = "Life|Health")
	FOnHealthReachedZero OnHealthReachedZero;
	
	virtual void GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	
	// 컴포넌트가 종료될 때 기절 타이머 정리
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Life|Config")
	TObjectPtr<UNF_PlayerLifeDataAsset> LifeDataAsset;
	
	// 현재 생존 상태 (서버에서 변경, 클라에서 복제)
	UPROPERTY(ReplicatedUsing = OnRep_LifeState,
		BlueprintReadOnly, Category = "Life")
	ENFPlayerLifeState LifeState = ENFPlayerLifeState::Alive;
	
	// 클라에서 상태가 변경됐을 때 호출
	UFUNCTION()
	void OnRep_LifeState();
	
private:
	//민웅 추가
	void HandlePlayerDeathStats();
	//민웅 추가 끝
	// 서버에서만 생존 상태를 변경하는 내부 함수
	bool ChangeLifeState(ENFPlayerLifeState NewState);
	
	void CheckDownedTeammateOnTeamWipe();
	
	FActiveGameplayEffectHandle PausedDownedDrainHandle;
	
	TWeakObjectPtr<APawn> DownedDrainReviver;
	
	// 팀 ID 배정 완료를 알림 받았는지 저장
	bool bTeamAssignmentConfirmed = false;
	
	// 팀원 정보를 몰라서 체력 0 판정을 기다리고 있는지 저장
	bool bPendingHealthZeroCheck = false;
	
	void HandleTeamRosterChanged();
	
	TWeakObjectPtr<ANF_GameState> ObservedGameState;
	
	FDelegateHandle TeamRosterChangedHandle;
	
	// Health 변경 감지를 등록한 ASC 기억
	TWeakObjectPtr<UAbilitySystemComponent> ObserverASC;
	
	// Health 변경을 감지하도록 등록한 연결 정보
	FDelegateHandle HealthChangedHandle;
	
	FDelegateHandle DownedHealthChangedHandle;
	
	// Health 값 변경될 때 호출
	void OnHealthChanged(const FOnAttributeChangeData& Data);
	
	void OnDownedHealthChanged(const FOnAttributeChangeData& Data);
	
	void CheckDownedHealthDepletion();
	
	bool bDownedDeathCheckQueued = false;
	
	// 이전 Health 감지 연결 해제
	void StopHealthZeroDetection();
	
	bool bLifeBuildLockApplied = false;
	
	// Bulid 잠금을 적용한 ASC 추적
	TWeakObjectPtr<UAbilitySystemComponent> BuildLockASC;
	
};
