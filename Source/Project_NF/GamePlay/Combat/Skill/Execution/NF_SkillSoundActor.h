#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillSoundSettings.h"
#include "NF_SkillSoundActor.generated.h"

class UAudioComponent;

// 서버는 재생 정보/수명만 복제한다. 실제 소리는 각 클라이언트에서 재생한다.
UCLASS(NotBlueprintable, Transient)
class PROJECT_NF_API ANF_SkillSoundActor : public AActor
{
	GENERATED_BODY()
public:
	ANF_SkillSoundActor();
	// Duration > 0: 캐릭터 추종/시간 만료 시 중단. 반복 모드의 0은 GA 종료까지 유지.
	// Duration == 0 && !bRepeatUntilStopped: 발동 위치에서 일회 재생.
	static ANF_SkillSoundActor* SpawnForSkill(AActor* Avatar, const FNF_SkillSoundSettings& Settings,
		float ChargeDuration = 0.f, bool bRepeatUntilStopped = false);
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;
protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type Reason) override;
private:
	UFUNCTION()
	void TryPlay();
	void StopChargeSound();
	UFUNCTION()
	void HandleSoundFinished();
	void RestartSound();
	UPROPERTY(ReplicatedUsing = TryPlay)
	TObjectPtr<AActor> SourceAvatar;
	UPROPERTY(Replicated)
	FNF_SkillSoundSettings Settings;
	UPROPERTY(Replicated)
	FVector SoundLocation = FVector::ZeroVector;
	UPROPERTY(Replicated)
	float Duration = 0.f;
	UPROPERTY(Replicated)
	bool bCharge = false;
	UPROPERTY(Replicated)
	bool bRepeat = false;
	UPROPERTY(Replicated)
	double ServerStartTime = 0.0;
	UPROPERTY(Replicated)
	bool bSynchronizedTime = false;
	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> ChargeAudio;
	FTimerHandle RetryTimer;
	FTimerHandle StopTimer;
	FTimerHandle RepeatTimer;
	bool bPlaybackStopped = false;
	bool bPlayed = false;
	int32 RetryCount = 0;
};
