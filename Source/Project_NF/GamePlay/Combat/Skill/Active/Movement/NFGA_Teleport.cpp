#include "GamePlay/Combat/Skill/Active/Movement/NFGA_Teleport.h"
#include "GamePlay/Combat/Skill/Preview/NF_SkillViewPoint.h"

#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GamePlay/Combat/Components/NF_GroundTargetingComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_SkillExecutionActor.h"
#include "GamePlay/Combat/Skill/Preview/NF_TeleportPreviewActor.h"
#include "Project_NF.h"
#include "TimerManager.h"

UNFGA_Teleport::UNFGA_Teleport()
{
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Movement;
	GetMutableActiveDefaults().ExecutionMode = ENF_SkillExecutionMode::Instant;
	GetMutableActiveDefaults().bRequiresConfirmedTargetData = true;
	GetMutableActiveDefaults().PreviewActorClass = ANF_TeleportPreviewActor::StaticClass();
}

bool UNFGA_Teleport::HasValidTeleportSettings() const
{
	return !GetActiveSettings().ExecutionActorClass && GetActiveSettings().bRequiresConfirmedTargetData
		&& GetSkillExecutionMode() == ENF_SkillExecutionMode::Instant
		&& NetExecutionPolicy == EGameplayAbilityNetExecutionPolicy::ServerOnly
		&& FMath::IsFinite(GetCastTime()) && GetCastTime() >= 0.f
		&& FMath::IsFinite(TeleportRange) && TeleportRange >= 100.f
		&& FMath::IsFinite(GroundSearchDepth) && GroundSearchDepth >= 100.f
		&& FMath::IsFinite(FloorClearance) && FloorClearance >= 1.f
		&& FMath::IsFinite(PreviewRadius) && PreviewRadius > 0.f;
}

bool UNFGA_Teleport::CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	const auto* Character = ActorInfo ? Cast<ACharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return IsValid(Character) && Character->GetCapsuleComponent() && Character->GetCharacterMovement()
		&& HasValidTeleportSettings() && Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags);
}

bool UNFGA_Teleport::GetSkillPreviewData_Implementation(AActor* SourceAvatar, FNF_SkillPreviewData& OutData) const
{
	OutData = FNF_SkillPreviewData();
	OutData.TargetRange = TeleportRange;
	OutData.GroundSearchDepth = GroundSearchDepth;
	OutData.DisplayRadius = PreviewRadius;
	return IsValid(SourceAvatar) && HasValidTeleportSettings();
}

bool UNFGA_Teleport::ResolveArrival(ACharacter* Character, const FVector& Ground, FVector& Arrival) const
{
	Arrival = FVector::ZeroVector;
	if (!IsValid(Character) || !Character->GetWorld() || !HasValidTeleportSettings()
		|| !Character->GetCapsuleComponent() || !Character->GetCharacterMovement()
		|| !UNF_GroundTargetingComponent::ValidateGroundTarget(Character, Ground, TeleportRange, GroundSearchDepth)) { return false; }
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_TeleportArrival), false, Character);
	FHitResult Floor;
	if (!Character->GetWorld()->LineTraceSingleByChannel(Floor, Ground + FVector::UpVector * 30.f,
		Ground - FVector::UpVector * 30.f, ECC_Visibility, Params)
		|| !Character->GetCharacterMovement()->IsWalkable(Floor)) { return false; }
	const auto* Capsule = Character->GetCapsuleComponent();
	const float Radius = Capsule->GetScaledCapsuleRadius();
	const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
	if (Radius <= 0.f || HalfHeight < Radius || !FMath::IsFinite(HalfHeight)) { return false; }
	// 경사면에서도 캡슐 바닥이 지면에 파묻히지 않도록 구형 하단의 지지 높이를 계산한다.
	const float Height = HalfHeight - Radius + Radius / FMath::Max(Floor.ImpactNormal.Z, 0.01f) + FloorClearance;
	Arrival = Floor.ImpactPoint + FVector::UpVector * Height;
	return !Character->GetWorld()->OverlapBlockingTestByChannel(Arrival, Capsule->GetComponentQuat(),
		Capsule->GetCollisionObjectType(), FCollisionShape::MakeCapsule(Radius, HalfHeight), Params,
		FCollisionResponseParams(Capsule->GetCollisionResponseToChannels()));
}

bool UNFGA_Teleport::GetTeleportPreview(FVector& GroundLocation, FVector& ArrivalLocation) const
{
	GroundLocation = ArrivalLocation = FVector::ZeroVector;
	auto* Character = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	FHitResult Hit;
	FVector Direction;
	if (!HasValidTeleportSettings()
		|| !UNF_GroundTargetingComponent::CalculateGroundTarget(Character, TeleportRange, GroundSearchDepth, Hit, Direction)
		|| !ResolveArrival(Character, Hit.ImpactPoint, ArrivalLocation)) { return false; }
	GroundLocation = Hit.ImpactPoint;
	return true;
}

bool UNFGA_Teleport::BuildConfirmedTargetData_Implementation(FGameplayAbilityTargetDataHandle& OutData) const
{
	OutData.Clear();
	FVector Ground, Arrival;
	if (!GetTeleportPreview(Ground, Arrival)) { return false; }
	FVector Eyes;
	FRotator Aim;
	NFGetSkillViewPoint(GetAvatarActorFromActorInfo(), Eyes, Aim);
	OutData = MakeSkillTargetData(ENF_SkillTargetKind::GroundPoint, Ground, Aim.Vector());
	return true;
}

bool UNFGA_Teleport::ValidateConfirmedTargetData_Implementation(const FGameplayAbilityTargetDataHandle& Data) const
{
	const auto* Target = FNF_SkillTargetData::Get(Data);
	FVector Arrival;
	return UNFGA_ActiveSkillBase::ValidateConfirmedTargetData_Implementation(Data)
		&& Target && Target->Kind == ENF_SkillTargetKind::GroundPoint
		&& ResolveArrival(Cast<ACharacter>(GetAvatarActorFromActorInfo()), Target->Location, Arrival);
}

void UNFGA_Teleport::ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !GetWorld() || !CanContinueSkillExecution()
		|| !ValidateConfirmedTargetData_Implementation(GetConfirmedTargetData()) || !ValidateConfirmedTargetData(GetConfirmedTargetData()))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true); return;
	}
	CastingCharacter = Cast<ACharacter>(GetAvatarActorFromActorInfo());
	StartChargeVisual();
	if (GetCastTime() > 0.f) { GetWorld()->GetTimerManager().SetTimer(TeleportCastTimer, this, &ThisClass::ExecuteTeleport, GetCastTime(), false); }
	else { ExecuteTeleport(); }
}

void UNFGA_Teleport::ExecuteTeleport()
{
	if (DeferExecutionForCastMontage(FSimpleDelegate::CreateUObject(this, &ThisClass::ExecuteTeleport))) { return; }
	if (!IsActive()) { return; }
	auto* Character = CastingCharacter.Get();
	const FGameplayAbilityTargetDataHandle TargetData = GetConfirmedTargetData();
	const auto* Target = FNF_SkillTargetData::Get(TargetData);
	FVector Arrival;
	if (!IsValid(Character) || Character != GetAvatarActorFromActorInfo() || !Character->HasAuthority()
		|| !CanContinueSkillExecution() || !Target || !ValidateConfirmedTargetData(GetConfirmedTargetData())
		|| !ResolveArrival(Character, Target->Location, Arrival)
		|| !CommitAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo))
	{
		if (IsActive()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); }
		return;
	}
	if (!IsActive()) { return; }
	if (!IsValid(Character) || Character->IsActorBeingDestroyed() || Character != GetAvatarActorFromActorInfo()
		|| !CanContinueSkillExecution())
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true); return;
	}
	// 서버에서 목적지 캡슐을 검사했으므로 엔진의 자동 위치 보정 없이 확정 지점으로 이동한다.
	const bool bMoved = Character->TeleportTo(Arrival, Character->GetActorRotation(), false, true);
	if (bMoved && IsValid(Character) && !Character->IsActorBeingDestroyed() && Character->GetCharacterMovement())
	{
		Character->GetCharacterMovement()->StopMovementImmediately();
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		Character->ForceNetUpdate();
	}
	else { UE_LOG(LogProject_NF, Warning, TEXT("[Teleport] 서버 순간이동 실패: %s"), *GetNameSafe(Character)); }
	if (IsActive()) { EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, !bMoved); }
}

void UNFGA_Teleport::EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	if (!IsEndAbilityValid(Handle, ActorInfo)) { return; }
	if (ScopeLockCount > 0) { Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled); return; }
	if (GetWorld()) { GetWorld()->GetTimerManager().ClearTimer(TeleportCastTimer); }
	CastingCharacter.Reset();
	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
