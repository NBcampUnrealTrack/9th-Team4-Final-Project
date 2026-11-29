#include "GamePlay/Combat/Skill/Execution/NF_SkillCameraActor.h"

#include "Camera/PlayerCameraManager.h"
#include "Curves/CurveFloat.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillCameraModifier.h"
#include "Net/UnrealNetwork.h"

ANF_SkillCameraActor::ANF_SkillCameraActor()
{
	bReplicates = true;
	bOnlyRelevantToOwner = true;
	PrimaryActorTick.bCanEverTick = true;
	SetActorEnableCollision(false);
}

ANF_SkillCameraActor* ANF_SkillCameraActor::SpawnForSkill(AActor* Avatar, const FNF_SkillVisualSettings& InSettings,
	bool bCharge, float ChargeDuration)
{
	auto* Pawn = Cast<APawn>(Avatar);
	UCurveFloat* Curve = bCharge ? InSettings.ChargeFOVCurve.Get() : InSettings.CastFOVCurve.Get();
	if (!IsValid(Pawn) || !Pawn->HasAuthority() || !Pawn->GetWorld() || !IsValid(Curve)
		|| (bCharge && (!FMath::IsFinite(ChargeDuration) || ChargeDuration <= 0.f))) { return nullptr; }
	const FTransform Transform = Pawn->GetActorTransform();
	auto* Actor = Pawn->GetWorld()->SpawnActorDeferred<ANF_SkillCameraActor>(StaticClass(), Transform,
		Pawn, Pawn, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Actor) { return nullptr; }
	Actor->Settings = InSettings;
	Actor->CameraState.Avatar = Pawn;
	Actor->CameraState.ReturnDuration = FMath::IsFinite(InSettings.FOVReturnDuration) ? FMath::Max(0.f, InSettings.FOVReturnDuration) : 0.2f;
	if (bCharge) { Actor->SetPhase(Curve, ChargeDuration, 0); }
	else { Actor->StartCast(); }
	Actor->FinishSpawning(Transform);
	return Actor;
}

void ANF_SkillCameraActor::SetPhase(UCurveFloat* Curve, float Duration, uint8 Phase)
{
	if (!HasAuthority() || !GetWorld()) { return; }
	CameraState.Curve = Curve;
	CameraState.Duration = FMath::IsFinite(Duration) ? FMath::Max(0.f, Duration) : 0.f;
	CameraState.Phase = Phase;
	++CameraState.Revision;
	const auto* State = GetWorld()->GetGameState();
	CameraState.bSynchronizedTime = IsValid(State);
	CameraState.StartedAt = State ? State->GetServerWorldTimeSeconds() : GetWorld()->GetTimeSeconds();
	SetLifeSpan(CameraState.Duration + CameraState.ReturnDuration + 1.f);
	ForceNetUpdate();
	if (HasActorBegunPlay()) { ApplyLocalState(); }
}

void ANF_SkillCameraActor::StartCast()
{
	float MinTime = 0.f, MaxTime = 0.f;
	if (IsValid(Settings.CastFOVCurve) && Settings.CastFOVCurve->FloatCurve.GetNumKeys() > 0)
	{
		Settings.CastFOVCurve->GetTimeRange(MinTime, MaxTime);
		if (FMath::IsFinite(MaxTime)) { SetPhase(Settings.CastFOVCurve, FMath::Max(0.01f, MaxTime), 1); return; }
	}
	StopCamera();
}

void ANF_SkillCameraActor::StopCharge()
{
	if (CameraState.Phase == 0) { StopCamera(); }
}

void ANF_SkillCameraActor::StopCamera()
{
	if (CameraState.Phase != 2) { SetPhase(nullptr, 0.f, 2); }
}

void ANF_SkillCameraActor::BeginPlay()
{
	Super::BeginPlay();
	if (GetNetMode() == NM_DedicatedServer) { SetActorTickEnabled(false); }
	else { ApplyLocalState(); }
}

void ANF_SkillCameraActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ApplyLocalState();
}

void ANF_SkillCameraActor::ApplyLocalState()
{
	if (!HasActorBegunPlay() || GetNetMode() == NM_DedicatedServer || !GetWorld()) { return; }
	auto* Pawn = CameraState.Avatar.Get();
	auto* Controller = IsValid(Pawn) && Pawn->IsLocallyControlled() ? Cast<APlayerController>(Pawn->GetController()) : nullptr;
	auto* Camera = Controller ? Controller->PlayerCameraManager.Get() : nullptr;
	if (!IsValid(Camera) || (LocalCamera.IsValid() && LocalCamera.Get() != Camera))
	{
		ReleaseModifier();
		AppliedRevision = 0;
		if (!IsValid(Camera)) { return; }
	}
	if (AppliedRevision == CameraState.Revision) { return; }
	if (CameraState.Phase == 2)
	{
		if (Modifier) { Modifier->ReturnToBase(CameraState.ReturnDuration); }
		AppliedRevision = CameraState.Revision;
		return;
	}
	if (!IsValid(CameraState.Curve)) { return; } // 커브 참조의 복제를 기다린다.
	const auto* State = GetWorld()->GetGameState();
	const float Age = CameraState.bSynchronizedTime && State
		? static_cast<float>(FMath::Max(0., State->GetServerWorldTimeSeconds() - CameraState.StartedAt)) : 0.f;
	if (Age >= CameraState.Duration)
	{
		// 이미 끝난 시전 커브가 늦게 도착하면 재시작하지 않고 현재 차징 시야에서 복귀한다.
		if (Modifier) { Modifier->ReturnToBase(CameraState.ReturnDuration); }
		AppliedRevision = CameraState.Revision;
		return;
	}
	if (!Modifier)
	{
		Modifier = Cast<UNF_SkillCameraModifier>(Camera->AddNewCameraModifier(UNF_SkillCameraModifier::StaticClass()));
		LocalCamera = Camera;
	}
	if (Modifier)
	{
		Modifier->PlayCurve(Pawn, CameraState.Curve, Age, CameraState.Duration, CameraState.ReturnDuration, CameraState.Phase == 0);
		AppliedRevision = CameraState.Revision;
	}
}

void ANF_SkillCameraActor::ReleaseModifier()
{
	if (IsValid(Modifier)) { Modifier->ReturnAndRemove(CameraState.ReturnDuration); }
	Modifier = nullptr;
	LocalCamera.Reset();
}

void ANF_SkillCameraActor::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseModifier();
	Super::EndPlay(Reason);
}

void ANF_SkillCameraActor::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_SkillCameraActor, CameraState);
}
