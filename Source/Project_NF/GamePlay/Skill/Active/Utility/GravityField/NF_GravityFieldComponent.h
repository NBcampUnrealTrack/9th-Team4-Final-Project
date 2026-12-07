#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GamePlay/Skill/Execution/Targeting/NF_TargetQueryTypes.h"
#include "NF_GravityFieldComponent.generated.h"

class ACharacter;
class UCurveFloat;

USTRUCT()
struct FNF_GravityFieldFrame
{
	GENERATED_BODY()

	// 시작 여부와 현재 활성 상태.
	UPROPERTY() bool bStarted = false;
	UPROPERTY() bool bActive = false;

	// 서버가 확정한 중력장 중심.
	UPROPERTY() FVector Center = FVector::ZeroVector;

	// 서버·클라이언트의 당김 시작 시간을 맞춘다.
	UPROPERTY() double StartServerTime = 0.0;

	// 다른 중력장의 이동 효과와 구분하는 고유 이름.
	UPROPERTY() FName MotionName;

	// 시작 시 확정한 반경·세기·수명·중심 감쇠 범위.
	UPROPERTY() float Radius = 800.f;
	UPROPERTY() float Strength = 900.f;
	UPROPERTY() float Duration = 3.f;
	UPROPERTY() float DeadZoneRatio = .15f;

	// 켜면 위아래로 당기지 않는다.
	UPROPERTY() bool bHorizontalOnly = true;

	// 서버에서 판정한 당김 대상 목록.
	UPROPERTY() TArray<TObjectPtr<ACharacter>> Targets;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNF_GravityFieldEvent);

// 서버가 대상을 판정하고, 서버와 대상의 소유 클라이언트가 같은 당김을 적용한다.
UCLASS(ClassGroup=(NF), BlueprintType, meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_GravityFieldComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_GravityFieldComponent();

	// 시작 전에 반경·세기·지속시간 설정을 검사한다.
	bool HasValidSettings() const;
	virtual void Deactivate() override;

	// 현재 위치에 중력장을 시작한다. 한 컴포넌트는 한 번만 시작할 수 있다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="NF|Gravity Field")
	bool StartField(AActor* SourceAvatar);

	// 이 중력장이 적용한 당김만 제거한다.
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category="NF|Gravity Field")
	void StopField();

	UFUNCTION(BlueprintPure, Category="NF|Gravity Field")
	bool IsFieldActive() const { return Frame.bActive; }

	UFUNCTION(BlueprintPure, Category="NF|Gravity Field")
	float GetFieldDuration() const { return Duration; }

	// 필드 동작 설정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Gravity Field", meta=(ClampMin="1", Units="cm"))
	float Radius = 800.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Gravity Field", meta=(ClampMin="0.01", Units="cm/s"))
	float PullStrength = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Gravity Field", meta=(ClampMin="0.05", Units="s"))
	float Duration = 3.f;
	// 반경 대비 중심 감쇠 구간. 중심 근처에서 흔들리는 현상을 줄인다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Gravity Field", meta=(ClampMin="0", ClampMax="0.9"))
	float CenterDeadZoneRatio = .15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Gravity Field")
	bool bHorizontalOnly = true;

	// 대상 판정 설정
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Gravity Field|Targeting")
	FNF_TargetFilterSettings TargetFilter;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="NF|Gravity Field|Targeting")
	bool bRequireLineOfSight = false;

	// 상태 알림
	UPROPERTY(BlueprintAssignable, Category="NF|Gravity Field")
	FNF_GravityFieldEvent OnFieldStarted;
	UPROPERTY(BlueprintAssignable, Category="NF|Gravity Field")
	FNF_GravityFieldEvent OnFieldStopped;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;

private:
	friend class FNF_GravityFieldTest;

	// 복제된 상태에 맞춰 연출과 이동 효과를 갱신한다.
	UFUNCTION() void OnRep_Frame();

	// 서버에서 범위·팀·태그 조건으로 대상 목록을 갱신한다.
	void RefreshTargets();

	// 현재 목록에 맞춰 당김을 추가하거나 제거한다.
	void ReconcileMotion();

	// 팀 관계와 캐릭터의 생존·이동 가능 상태를 검사한다.
	bool PassesTeamFilter(ACharacter* Target) const;
	bool CanAffect(ACharacter* Target) const;

	// 캐릭터 이동에 이 중력장 소유의 효과를 적용·해제한다.
	void ApplyTo(ACharacter* Target, float Elapsed);
	void RemoveFrom(ACharacter* Target) const;
	void RemoveAll();

	// 서버 시간 기준으로 시작 후 경과 시간을 구한다.
	float GetElapsed() const;

	// 네트워크로 공유하는 실행 상태.
	UPROPERTY(ReplicatedUsing=OnRep_Frame) FNF_GravityFieldFrame Frame;

	// 중심 근처에서 당기는 세기를 줄이는 커브.
	UPROPERTY() TObjectPtr<UCurveFloat> FalloffCurve;

	// 팀 판정에 사용할 시전자.
	TWeakObjectPtr<AActor> Source;

	// 이 머신에서 실제 이동 효과를 적용한 대상.
	TArray<TWeakObjectPtr<ACharacter>> AppliedTargets;

	// 시전자가 제거된 뒤에도 팀 판정을 유지하기 위한 저장값.
	int32 SourceTeamID = INDEX_NONE;

	// 시작·종료 이벤트 중복 호출 방지.
	bool bLocalStarted = false;
	bool bLocalStopped = false;

	// 감쇠 커브 중복 생성 방지.
	bool bFalloffBuilt = false;
};
