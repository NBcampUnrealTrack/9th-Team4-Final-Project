#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillVisualSettings.h"
#include "NF_SkillVisualActor.generated.h"

// 연출 전용 BP 부모. 서버는 생성/종료 상태만 복제하고 VFX는 각 클라이언트에서 재생한다.
UCLASS(Blueprintable)
class PROJECT_NF_API ANF_SkillVisualActor : public AActor
{
	GENERATED_BODY()
public:
	ANF_SkillVisualActor();
	// Deferred Spawn 후 FinishSpawning 전에 서버에서 호출한다.
	bool InitializeVisual(AActor* Avatar, const FNF_SkillVisualSettings& InSettings, bool bInstant);
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill Visual")
	void StopVisual();
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "NF|Skill Visual")
	void VisualStarted();
	// 자식 액터/커스텀 연출이 있다면 이 이벤트에서 생성 중단 처리를 연결한다.
	UFUNCTION(BlueprintImplementableEvent, BlueprintCosmetic, Category = "NF|Skill Visual")
	void VisualStopped();
	UPROPERTY(BlueprintReadOnly, Replicated, Category = "NF|Skill Visual")
	TObjectPtr<AActor> SourceAvatar;
private:
	friend class FNF_SkillVisualActorTest;
	UFUNCTION()
	void OnRep_Stopped();
	UFUNCTION()
	void HandleSourceDestroyed(AActor* DestroyedActor);
	void StopLocalVisual();
	UPROPERTY(Replicated)
	FNF_SkillVisualSettings Settings;
	UPROPERTY(ReplicatedUsing = OnRep_Stopped)
	bool bStopped = false;
	bool bLocalStopped = false;
	bool bInstantVisual = false;
	FTimerHandle InstantTimer;
};
