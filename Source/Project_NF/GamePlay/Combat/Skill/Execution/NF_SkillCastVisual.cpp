#include "GamePlay/Combat/Skill/Execution/NF_SkillCastVisual.h"

#include "Animation/AnimInstance.h"
#include "Animation/AnimMontage.h"
#include "Curves/CurveFloat.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "Net/UnrealNetwork.h"
#include "Project_NF.h"
#include "TimerManager.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

ANF_SkillCastVisual::ANF_SkillCastVisual()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bNetUseOwnerRelevancy = true;
	SetReplicateMovement(false);
	SetActorEnableCollision(false);
}

ANF_SkillCastVisual* ANF_SkillCastVisual::SpawnForCast(AActor* Avatar, FName InMeshName,
	UAnimMontage* InMontage, float InPlayRate, FName StartSection, FName InAnimInstanceTag, bool bInLoopUntilStopped, bool bInStopOnEnd,
	UCurveFloat* InPlayRateCurve)
{
	if (!IsValid(Avatar) || !Avatar->HasAuthority() || !Avatar->GetWorld() || !IsValid(InMontage)) { return nullptr; }
	const int32 SectionIndex = StartSection.IsNone() ? INDEX_NONE : InMontage->GetSectionIndex(StartSection);
	if (!FMath::IsFinite(InPlayRate) || InPlayRate <= 0.f || InMontage->HasRootMotion()
		|| (!StartSection.IsNone() && SectionIndex == INDEX_NONE)
		|| !FMath::IsFinite(InMontage->GetPlayLength()) || InMontage->GetPlayLength() <= 0.f)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[SkillAnimation] 시전 모션 생략: 속도/섹션/길이 또는 루트 모션 설정 확인. 몽타주=%s"), *GetNameSafe(InMontage));
		return nullptr;
	}
	const FTransform Transform = Avatar->GetActorTransform();
	auto* Visual = Avatar->GetWorld()->SpawnActorDeferred<ANF_SkillCastVisual>(StaticClass(), Transform,
		Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Visual) { return nullptr; }
	Visual->Montage = InMontage;
	Visual->MeshName = InMeshName;
	Visual->AnimInstanceTag = InAnimInstanceTag;
	Visual->PlayRate = InPlayRate;
	Visual->PlayRateCurve = InPlayRateCurve;
	Visual->bLoopUntilStopped = bInLoopUntilStopped;
	Visual->bStopMontageOnEnd = bInLoopUntilStopped || bInStopOnEnd;
	if (SectionIndex != INDEX_NONE)
	{
		float SectionEndTime = 0.f;
		InMontage->GetSectionStartAndEndTime(SectionIndex, Visual->StartPosition, SectionEndTime);
	}
	const auto* GameState = Avatar->GetWorld()->GetGameState();
	Visual->bHasSynchronizedTime = IsValid(GameState);
	Visual->ServerStartTime = GameState ? GameState->GetServerWorldTimeSeconds() : Avatar->GetWorld()->GetTimeSeconds();
	if (!bInLoopUntilStopped)
	{
		float DurationBound = (InMontage->GetPlayLength() - Visual->StartPosition) / InPlayRate;
		if (InPlayRateCurve)
		{
			float MinTime, MaxTime;
			InPlayRateCurve->GetTimeRange(MinTime, MaxTime);
			// After the final key speed stays constant. This bound cannot cut slow curves short.
			DurationBound = FMath::Max(0.f, MaxTime)
				+ (InMontage->GetPlayLength() - Visual->StartPosition) / Visual->EvaluatePlayRate(MaxTime);
		}
		Visual->SetLifeSpan(FMath::Max(2.f, DurationBound + 1.f));
	}
	Visual->FinishSpawning(Transform);
	return Visual;
}

void ANF_SkillCastVisual::BeginPlay()
{
	Super::BeginPlay();
	if (bChargeVisual) { TryPlayCharge(); }
	else { TryPlay(); }
}

ANF_SkillCastVisual* ANF_SkillCastVisual::SpawnForCharge(AActor* Avatar,
	const FNF_SkillChargeVisualSettings& Settings, float Duration)
{
	if (!IsValid(Avatar) || !Avatar->HasAuthority() || !Avatar->GetWorld() || !IsValid(Settings.NiagaraSystem)
		|| !FMath::IsFinite(Duration) || Duration <= 0.f || Settings.LocationOffset.ContainsNaN()
		|| Settings.RotationOffset.ContainsNaN() || Settings.Scale.ContainsNaN() || Settings.Scale.GetMin() <= 0.f) { return nullptr; }
	const FTransform Transform = Avatar->GetActorTransform();
	auto* Visual = Avatar->GetWorld()->SpawnActorDeferred<ANF_SkillCastVisual>(StaticClass(), Transform,
		Avatar, Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Visual) { return nullptr; }
	Visual->bChargeVisual = true;
	Visual->ChargeSettings = Settings;
	Visual->ChargeDuration = Duration;
	const auto* GameState = Avatar->GetWorld()->GetGameState();
	Visual->bHasSynchronizedTime = IsValid(GameState);
	Visual->ServerStartTime = GameState ? GameState->GetServerWorldTimeSeconds() : Avatar->GetWorld()->GetTimeSeconds();
	// GA에서도 완료/취소 시 제거한다. GA 종료 경로가 누락돼도 무한 유지하지 않는다.
	Visual->SetLifeSpan(Duration + 0.5f);
	Visual->FinishSpawning(Transform);
	return Visual;
}

void ANF_SkillCastVisual::TryPlayCharge()
{
	if (bPlayed || GetNetMode() == NM_DedicatedServer || !GetWorld()) { return; }
	const auto* GameState = GetWorld()->GetGameState();
	const double Elapsed = bHasSynchronizedTime && GameState
		? FMath::Max(0.0, GameState->GetServerWorldTimeSeconds() - ServerStartTime) : 0.0;
	const float Remaining = ChargeDuration - static_cast<float>(Elapsed);
	if (Remaining <= 0.f) { bPlayed = true; return; }
	AActor* Avatar = GetOwner();
	USceneComponent* Parent = IsValid(Avatar) ? Avatar->GetRootComponent() : nullptr;
	if (IsValid(Avatar) && !ChargeSettings.MeshName.IsNone())
	{
		Parent = nullptr;
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Avatar);
		for (auto* Candidate : Meshes)
		{
			if (IsValid(Candidate) && Candidate->GetFName() == ChargeSettings.MeshName) { Parent = Candidate; break; }
		}
	}
	if (!Parent || !IsValid(ChargeSettings.NiagaraSystem))
	{
		if (++RetryCount <= 10) { GetWorld()->GetTimerManager().SetTimer(RetryTimer, this, &ThisClass::TryPlayCharge, 0.05f, false); }
		else { UE_LOG(LogProject_NF, Warning, TEXT("[SkillCharge] 차징 연출 부착 실패: 캐릭터=%s 메시=%s"), *GetNameSafe(Avatar), *ChargeSettings.MeshName.ToString()); }
		return;
	}
	bPlayed = true;
	if (!ChargeSettings.SocketName.IsNone() && !Parent->DoesSocketExist(ChargeSettings.SocketName))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[SkillCharge] 소켓 없음: 메시=%s 소켓=%s"), *GetNameSafe(Parent), *ChargeSettings.SocketName.ToString());
		return;
	}
	// Niagara 컴포넌트는 각 클라이언트에서 로컬 생성한다. 서버는 연출 설정과 수명만 복제한다.
	ChargeComponent = NewObject<UNiagaraComponent>(this);
	ChargeComponent->SetAutoActivate(false);
	ChargeComponent->SetAutoDestroy(false);
	ChargeComponent->SetAsset(ChargeSettings.NiagaraSystem);
	ChargeComponent->SetupAttachment(Parent, ChargeSettings.SocketName);
	ChargeComponent->SetRelativeTransform(FTransform(ChargeSettings.RotationOffset, ChargeSettings.LocationOffset, ChargeSettings.Scale));
	ChargeComponent->RegisterComponent();
	ChargeComponent->Activate(true);
	GetWorld()->GetTimerManager().SetTimer(ChargeEndTimer, this, &ThisClass::StopCharge, Remaining, false);
}

void ANF_SkillCastVisual::StopCharge()
{
	if (IsValid(ChargeComponent)) { ChargeComponent->DestroyComponent(); }
	ChargeComponent = nullptr;
}

void ANF_SkillCastVisual::TryPlay()
{
	if (bPlayed || GetNetMode() == NM_DedicatedServer || !GetWorld()) { return; }
	AActor* Avatar = GetOwner();
	USkeletalMeshComponent* Mesh = nullptr;
	if (IsValid(Avatar))
	{
		TInlineComponentArray<USkeletalMeshComponent*> Meshes(Avatar);
		for (auto* Candidate : Meshes)
		{
			if (IsValid(Candidate) && Candidate->GetFName() == MeshName) { Mesh = Candidate; break; }
		}
	}
	UAnimInstance* AnimInstance = Mesh ? Mesh->GetAnimInstance() : nullptr;
	if (AnimInstance && !AnimInstanceTag.IsNone())
	{
		AnimInstance = AnimInstance->GetLinkedAnimGraphInstanceByTag(AnimInstanceTag);
	}
	if (!IsValid(Avatar) || !IsValid(Montage) || !IsValid(AnimInstance))
	{
		if (++RetryCount <= 10)
		{
			GetWorld()->GetTimerManager().SetTimer(RetryTimer, this, &ThisClass::TryPlay, 0.05f, false);
		}
		else
		{
			UE_LOG(LogProject_NF, Warning, TEXT("[SkillAnimation] 시전 모션 재생 실패: 대상/메시/AnimInstance 확인. 캐릭터=%s | 메시=%s"),
				*GetNameSafe(Avatar), *MeshName.ToString());
		}
		return;
	}
	bPlayed = true;
	const auto* GameState = GetWorld()->GetGameState();
	const double Elapsed = bHasSynchronizedTime && GameState
		? FMath::Max(0.0, GameState->GetServerWorldTimeSeconds() - ServerStartTime) : 0.0;
	const float LoopLength = Montage->GetPlayLength() - StartPosition;
	float Travel = static_cast<float>(Elapsed) * PlayRate;
	if (PlayRateCurve && Elapsed > 0.0)
	{
		// Integrate speed over elapsed server time so delayed clients start at the matching pose.
		Travel = 0.f;
		const int32 Steps = FMath::Clamp(FMath::CeilToInt(Elapsed * 120.0), 1, 4096);
		const float Step = static_cast<float>(Elapsed) / Steps;
		for (int32 Index = 0; Index < Steps; ++Index) { Travel += EvaluatePlayRate((Index + 0.5f) * Step) * Step; }
	}
	Travel *= Montage->RateScale;
	const float Position = StartPosition + (bLoopUntilStopped && LoopLength > 0.f ? FMath::Fmod(Travel, LoopLength) : Travel);
	const float InitialRate = EvaluatePlayRate(static_cast<float>(Elapsed));
	// An old cast becoming relevant must not restart from its first frame.
	if (Position >= Montage->GetPlayLength())
	{
		UE_LOG(LogProject_NF, Display, TEXT("[SkillAnimation] Skipped expired montage Avatar=%s Montage=%s Position=%.2f"),
			*GetNameSafe(Avatar), *GetNameSafe(Montage), Position);
		return;
	}
	if (AnimInstance->Montage_Play(Montage, InitialRate, EMontagePlayReturnType::MontageLength, Position) <= 0.f)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[SkillAnimation] 몽타주 재생 실패: 스켈레톤/슬롯 설정 확인. 캐릭터=%s | 몽타주=%s"),
			*GetNameSafe(Avatar), *GetNameSafe(Montage));
	}
	else
	{
		if (bLoopUntilStopped)
		{
			// Runtime links leave the shared montage asset unchanged. Repeat from the requested section.
			const int32 FirstSection = Montage->GetSectionIndexFromPosition(StartPosition);
			for (int32 Index = FirstSection; FirstSection != INDEX_NONE && Index < Montage->CompositeSections.Num(); ++Index)
			{
				const int32 Next = Index + 1 < Montage->CompositeSections.Num() ? Index + 1 : FirstSection;
				AnimInstance->Montage_SetNextSection(Montage->GetSectionName(Index), Montage->GetSectionName(Next), Montage);
			}
		}
		// Remember our exact playback so completion/cancellation cannot affect a newer montage instance.
		{
			PlayingAnimInstance = AnimInstance;
			if (const auto* Instance = AnimInstance->GetActiveInstanceForMontage(Montage))
			{
				PlayingMontageInstanceID = Instance->GetInstanceID();
			}
		}
		if (CompletionCallback.IsBound() || bTrackCompletion)
		{
			FOnMontageEnded EndDelegate;
			EndDelegate.BindUObject(this, &ThisClass::HandleMontageEnded);
			AnimInstance->Montage_SetEndDelegate(EndDelegate, Montage);
		}
		if (PlayRateCurve)
		{
			InitialPlaybackElapsed = static_cast<float>(Elapsed);
			LocalPlaybackStartTime = GetWorld()->GetTimeSeconds();
			GetWorld()->GetTimerManager().SetTimer(PlayRateTimer, this, &ThisClass::UpdateMontagePlayRate, 1.f / 60.f, true);
		}
		UE_LOG(LogProject_NF, Display, TEXT("[SkillAnimation] Montage_Play succeeded Avatar=%s Montage=%s Mesh=%s NetMode=%d Position=%.2f Rate=%.2f"),
			*GetNameSafe(Avatar), *GetNameSafe(Montage), *GetNameSafe(Mesh), static_cast<int32>(GetNetMode()), Position, InitialRate);
	}
}

float ANF_SkillCastVisual::EvaluatePlayRate(float Elapsed) const
{
	if (!PlayRateCurve) { return PlayRate; }
	float MinTime, MaxTime;
	PlayRateCurve->GetTimeRange(MinTime, MaxTime);
	const float Rate = PlayRateCurve->GetFloatValue(FMath::Clamp(Elapsed, MinTime, MaxTime));
	return FMath::IsFinite(Rate) ? FMath::Clamp(Rate, 0.01f, 100.f) : PlayRate;
}

void ANF_SkillCastVisual::BeginCompletionTracking(FNF_SkillMontageFinished Callback)
{
	if (!HasAuthority() || !GetWorld() || !Montage || bLoopUntilStopped) { Callback.ExecuteIfBound(true); return; }
	CompletionCallback = MoveTemp(Callback);
	bTrackCompletion = true;
	CompletionStartedAt = GetWorld()->GetTimeSeconds();
	CompletionElapsed = 0.0;
	CompletionTravel = 0.0;
	if (UAnimInstance* Instance = PlayingAnimInstance.Get())
	{
		const auto* Playback = Instance->GetActiveInstanceForMontage(Montage);
		if (Playback && Playback->GetInstanceID() == PlayingMontageInstanceID)
		{
			FOnMontageEnded EndDelegate;
			EndDelegate.BindUObject(this, &ThisClass::HandleMontageEnded);
			Instance->Montage_SetEndDelegate(EndDelegate, Montage);
		}
	}
	// Bound also covers a rate curve that becomes constant after its final key.
	float LastCurveTime = 0.f;
	if (PlayRateCurve)
	{
		float FirstCurveTime;
		PlayRateCurve->GetTimeRange(FirstCurveTime, LastCurveTime);
	}
	const float Remaining = Montage->GetPlayLength() - StartPosition;
	const float Bound = FMath::Max(0.f, LastCurveTime) + Remaining / (EvaluatePlayRate(LastCurveTime) * Montage->RateScale);
	SetLifeSpan(FMath::Max(2.f, Bound + 1.f));
	GetWorld()->GetTimerManager().SetTimer(CompletionTimer, this, &ThisClass::PollCompletion, 1.f / 60.f, true);
}

void ANF_SkillCastVisual::PollCompletion()
{
	if (!CompletionCallback.IsBound()) { return; }
	if (!IsValid(GetOwner()) || GetOwner()->IsActorBeingDestroyed() || !IsValid(Montage)) { ReportCompletion(true); return; }
	if (GetNetMode() != NM_DedicatedServer)
	{
		// 실제 재생 위치를 사용해 정지/속도 변경 중에도 투척 시점이 앞서지 않게 한다.
		if (const auto* Instance = PlayingAnimInstance.Get())
		{
			const auto* Playback = Instance->GetActiveInstanceForMontage(Montage);
			if (Playback && Playback->GetInstanceID() == PlayingMontageInstanceID)
			{
				DispatchExecutionNotify(Playback->GetPosition());
			}
		}
		// Rendering servers use the real completion/interruption delegate, including blend-out.
		if ((!bPlayed && RetryCount > 10) || (bPlayed && PlayingMontageInstanceID == INDEX_NONE)) { ReportCompletion(true); }
		return;
	}
	if (AdvanceCompletionClock(GetWorld()->GetTimeSeconds() - CompletionStartedAt)) { ReportCompletion(false); }
}

bool ANF_SkillCastVisual::AdvanceCompletionClock(double Elapsed)
{
	Elapsed = FMath::Max(CompletionElapsed, Elapsed);
	const double Delta = Elapsed - CompletionElapsed;
	const int32 Steps = FMath::Clamp(FMath::CeilToInt(Delta * 120.0), 1, 4096);
	const double Step = Delta / Steps;
	for (int32 Index = 0; Index < Steps; ++Index)
	{
		CompletionTravel += EvaluatePlayRate(static_cast<float>(CompletionElapsed + (Index + .5) * Step)) * Montage->RateScale * Step;
	}
	CompletionElapsed = Elapsed;
	DispatchExecutionNotify(StartPosition + CompletionTravel);
	return CompletionTravel >= Montage->GetPlayLength() - StartPosition;
}

void ANF_SkillCastVisual::TrackExecutionNotify(float Position, FSimpleDelegate Callback)
{
	if (!HasAuthority()) { return; }
	ExecutionNotifyPosition = Position;
	ExecutionNotifyCallback = MoveTemp(Callback);
}

void ANF_SkillCastVisual::DispatchExecutionNotify(double Position)
{
	if (!ExecutionNotifyCallback.IsBound() || Position < ExecutionNotifyPosition) { return; }
	FSimpleDelegate Callback = MoveTemp(ExecutionNotifyCallback);
	ExecutionNotifyCallback.Unbind(); // 중복 Notify 및 재진입으로 두 번 생성하지 않는다.
	Callback.ExecuteIfBound();
}

void ANF_SkillCastVisual::HandleMontageEnded(UAnimMontage* EndedMontage, bool bInterrupted)
{
	if (EndedMontage != Montage) { return; }
	if (HasAuthority())
	{
		if (!bInterrupted && Montage) { DispatchExecutionNotify(Montage->GetPlayLength()); }
		ReportCompletion(bInterrupted);
	}
	else if (bTrackCompletion && bInterrupted)
	{
		const auto* Pawn = Cast<APawn>(GetOwner());
		if (Pawn && Pawn->IsLocallyControlled()) { ServerNotifyMontageInterrupted(); }
	}
}

void ANF_SkillCastVisual::ServerNotifyMontageInterrupted_Implementation()
{
	const auto* Pawn = Cast<APawn>(GetOwner());
	if (Pawn && Pawn->IsPlayerControlled() && CompletionCallback.IsBound()) { ReportCompletion(true); }
}

void ANF_SkillCastVisual::ReportCompletion(bool bInterrupted)
{
	FNF_SkillMontageFinished Callback = MoveTemp(CompletionCallback);
	CancelCompletionTracking();
	Callback.ExecuteIfBound(bInterrupted);
}

void ANF_SkillCastVisual::CancelCompletionTracking()
{
	ExecutionNotifyCallback.Unbind();
	ExecutionNotifyPosition = -1.f;
	CompletionCallback.Unbind();
	bTrackCompletion = false;
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(CompletionTimer); }
}

void ANF_SkillCastVisual::UpdateMontagePlayRate()
{
	UAnimInstance* AnimInstance = PlayingAnimInstance.Get();
	const auto* Instance = AnimInstance ? AnimInstance->GetActiveInstanceForMontage(Montage) : nullptr;
	if (!Instance || Instance->GetInstanceID() != PlayingMontageInstanceID)
	{
		GetWorld()->GetTimerManager().ClearTimer(PlayRateTimer);
		return;
	}
	const auto* GameState = GetWorld()->GetGameState();
	const float Elapsed = bHasSynchronizedTime && GameState
		? static_cast<float>(FMath::Max(0.0, GameState->GetServerWorldTimeSeconds() - ServerStartTime))
		: InitialPlaybackElapsed + static_cast<float>(GetWorld()->GetTimeSeconds() - LocalPlaybackStartTime);
	AnimInstance->Montage_SetPlayRate(Montage, EvaluatePlayRate(Elapsed));
}

void ANF_SkillCastVisual::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// Unexpected relay removal must never execute the pending gameplay effect.
	ReportCompletion(true);
	if (GetWorld())
	{
		GetWorld()->GetTimerManager().ClearTimer(RetryTimer);
		GetWorld()->GetTimerManager().ClearTimer(PlayRateTimer);
		GetWorld()->GetTimerManager().ClearTimer(ChargeEndTimer);
	}
	StopCharge();
	if (bStopMontageOnEnd && PlayingAnimInstance.IsValid())
	{
		const auto* Instance = PlayingAnimInstance->GetActiveInstanceForMontage(Montage);
		// Never stop a newer playback, even if it uses the same montage asset.
		if (Instance && Instance->GetInstanceID() == PlayingMontageInstanceID)
		{
			PlayingAnimInstance->Montage_Stop(0.15f, Montage);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ANF_SkillCastVisual::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, bChargeVisual, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, ChargeSettings, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, ChargeDuration, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, Montage, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, bTrackCompletion, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, bLoopUntilStopped, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, bStopMontageOnEnd, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, MeshName, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, AnimInstanceTag, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, PlayRate, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, PlayRateCurve, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, StartPosition, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, ServerStartTime, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_SkillCastVisual, bHasSynchronizedTime, COND_InitialOnly);
}
