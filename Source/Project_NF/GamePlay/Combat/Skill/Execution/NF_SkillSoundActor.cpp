#include "GamePlay/Combat/Skill/Execution/NF_SkillSoundActor.h"

#include "Components/AudioComponent.h"
#include "Core/Audio/NF_AudioSubsystem.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "Net/UnrealNetwork.h"
#include "Project_NF.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundAttenuation.h"
#include "TimerManager.h"

ANF_SkillSoundActor::ANF_SkillSoundActor()
{
	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	PrimaryActorTick.bCanEverTick = false;
	SetActorEnableCollision(false);
}

ANF_SkillSoundActor* ANF_SkillSoundActor::SpawnForSkill(AActor* Avatar,
	const FNF_SkillSoundSettings& InSettings, float ChargeDuration, bool bRepeatUntilStopped)
{
	if (!IsValid(Avatar) || !Avatar->HasAuthority() || !Avatar->GetWorld()
		|| !IsValid(InSettings.Sound) || !InSettings.HasValidMultipliers()
		|| !FMath::IsFinite(ChargeDuration) || ChargeDuration < 0.f) { return nullptr; }
	const bool bIsCharge = ChargeDuration > 0.f || bRepeatUntilStopped;
	// 발동음 전달 액터만 짧게 유지한다. MetaSound GetDuration은 실제 길이가 아닐 수 있다.
	// 발동음 자체는 AudioSubsystem의 독립 재생으로 끝까지 유지된다.
	const float PlaybackDuration = bIsCharge ? ChargeDuration : 2.f;
	if (!FMath::IsFinite(PlaybackDuration) || (!bRepeatUntilStopped && PlaybackDuration <= 0.f)
		|| (!bIsCharge && InSettings.Sound->IsLooping()))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[SkillAudio] Invalid duration or looping activation sound: %s"), *GetNameSafe(InSettings.Sound));
		return nullptr;
	}
	const FTransform Transform = Avatar->GetActorTransform();
	auto* Actor = Avatar->GetWorld()->SpawnActorDeferred<ANF_SkillSoundActor>(StaticClass(), Transform,
		Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Actor) { return nullptr; }
	Actor->SourceAvatar = Avatar;
	Actor->Settings = InSettings;
	Actor->SoundLocation = Avatar->GetActorLocation();
	Actor->Duration = PlaybackDuration;
	Actor->bCharge = bIsCharge;
	Actor->bRepeat = bRepeatUntilStopped;
	const auto* State = Avatar->GetWorld()->GetGameState();
	Actor->bSynchronizedTime = IsValid(State);
	Actor->ServerStartTime = State ? State->GetServerWorldTimeSeconds() : Avatar->GetWorld()->GetTimeSeconds();
	if (PlaybackDuration > 0.f) { Actor->SetLifeSpan(PlaybackDuration + 0.5f); }
	Actor->FinishSpawning(Transform);
	return Actor;
}

void ANF_SkillSoundActor::BeginPlay()
{
	Super::BeginPlay();
	TryPlay();
}

void ANF_SkillSoundActor::TryPlay()
{
	if (!HasActorBegunPlay() || bPlayed || GetNetMode() == NM_DedicatedServer || !GetWorld()) { return; }
	auto* Audio = UNF_AudioSubsystem::Get(this);
	if (!IsValid(SourceAvatar) || !Settings.Sound || !Audio || (bCharge && !SourceAvatar->GetRootComponent()))
	{
		if (++RetryCount <= 40) { GetWorldTimerManager().SetTimer(RetryTimer, this, &ThisClass::TryPlay, 0.05f, false); }
		return;
	}
	GetWorldTimerManager().ClearTimer(RetryTimer);
	const auto* State = GetWorld()->GetGameState();
	const float Elapsed = bSynchronizedTime && State
		? FMath::Max(0.f, static_cast<float>(State->GetServerWorldTimeSeconds() - ServerStartTime)) : 0.f;
	bPlayed = true;
	if (Duration > 0.f && Elapsed >= Duration) { return; }
	// 발동음은 수신 시 한 번 처음부터 재생한다. 동적 MetaSound에 길이/탐색을 강제하지 않는다.
	float StartTime = bCharge ? Elapsed * Settings.PitchMultiplier : 0.f;
	if (bRepeat || (bCharge && Settings.Sound->IsLooping()))
	{
		// 루프 주기는 에셋 내부에 맡긴다. 무한 재생 길이 상수를 주기로 사용하지 않는다.
		StartTime = 0.f;
	}
	if (bCharge)
	{
		ChargeAudio = UGameplayStatics::SpawnSoundAttached(Settings.Sound, SourceAvatar->GetRootComponent(),
			NAME_None, FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset,
			true, Settings.VolumeMultiplier * Audio->GetMasterVolume() * Audio->GetSFXVolume(),
			Settings.PitchMultiplier, StartTime, Settings.Attenuation, nullptr, !bRepeat);
		if (bRepeat && IsValid(ChargeAudio))
		{
			ChargeAudio->OnAudioFinished.AddDynamic(this, &ThisClass::HandleSoundFinished);
		}
		if (Duration > 0.f)
		{
			GetWorldTimerManager().SetTimer(StopTimer, this, &ThisClass::StopChargeSound, Duration - Elapsed, false);
		}
	}
	else
	{
		// 독립적인 일회 재생이므로 GA/전달 액터의 종료로 발동음을 끊지 않는다.
		Audio->PlaySFXAtLocation(Settings.Sound, SoundLocation, FRotator::ZeroRotator,
			Settings.VolumeMultiplier, Settings.PitchMultiplier, StartTime, Settings.Attenuation);
	}
}

void ANF_SkillSoundActor::StopChargeSound()
{
	bPlaybackStopped = true;
	GetWorldTimerManager().ClearTimer(RepeatTimer);
	if (IsValid(ChargeAudio))
	{
		ChargeAudio->OnAudioFinished.RemoveDynamic(this, &ThisClass::HandleSoundFinished);
		ChargeAudio->bAutoDestroy = true;
		if (ChargeAudio->IsPlaying()) { ChargeAudio->FadeOut(0.05f, 0.f); }
		else { ChargeAudio->DestroyComponent(); }
	}
	ChargeAudio = nullptr;
}

void ANF_SkillSoundActor::HandleSoundFinished()
{
	if (!bRepeat || bPlaybackStopped) { return; }
	// 완료 콜백 내부에서 즉시 Play하면 AudioComponent의 완료 정리와 충돌할 수 있다.
	RepeatTimer = GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::RestartSound);
}

void ANF_SkillSoundActor::RestartSound()
{
	if (!bPlaybackStopped && IsValid(ChargeAudio) && IsValid(SourceAvatar)) { ChargeAudio->Play(0.f); }
}

void ANF_SkillSoundActor::EndPlay(const EEndPlayReason::Type Reason)
{
	GetWorldTimerManager().ClearTimer(RetryTimer);
	GetWorldTimerManager().ClearTimer(StopTimer);
	StopChargeSound();
	Super::EndPlay(Reason);
}

void ANF_SkillSoundActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_SkillSoundActor, SourceAvatar);
	DOREPLIFETIME(ANF_SkillSoundActor, Settings);
	DOREPLIFETIME(ANF_SkillSoundActor, SoundLocation);
	DOREPLIFETIME(ANF_SkillSoundActor, Duration);
	DOREPLIFETIME(ANF_SkillSoundActor, bCharge);
	DOREPLIFETIME(ANF_SkillSoundActor, bRepeat);
	DOREPLIFETIME(ANF_SkillSoundActor, ServerStartTime);
	DOREPLIFETIME(ANF_SkillSoundActor, bSynchronizedTime);
}
