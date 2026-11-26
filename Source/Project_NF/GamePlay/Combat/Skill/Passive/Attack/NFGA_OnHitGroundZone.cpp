#include "GamePlay/Combat/Skill/Passive/Attack/NFGA_OnHitGroundZone.h"

#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GamePlay/Combat/Damage/NF_DamageLibrary.h"
#include "GamePlay/Combat/Skill/Execution/NF_OnHitDamageZone.h"
#include "GamePlay/Combat/Skill/Execution/NF_TacticalTargeting.h"
#include "GAS/Tags/NFTag_Skill.h"
#include "Player/State/NF_PlayerState.h"
#include "Project_NF.h"

UNFGA_OnHitGroundZone::UNFGA_OnHitGroundZone()
{
	GetMutableSkillDefaults().SkillType = ENF_SkillType::Passive;
	GetMutableSkillDefaults().SkillCategory = ENF_SkillCategory::Attack;
	GetMutableSkillDefaults().SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
	GetMutablePassiveDefaults().bActivatePassiveOnGrant = false;
	GroundZoneClass = ANF_OnHitDamageZone::StaticClass();
}

void UNFGA_OnHitGroundZone::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	BindDamage();
}

void UNFGA_OnHitGroundZone::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	BindDamage();
}

void UNFGA_OnHitGroundZone::OnRemoveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	UnbindDamage();
	LogGroundZone(TEXT("Removed"), TEXT("Existing zones keep their own lifetime"));
	Super::OnRemoveAbility(ActorInfo, Spec);
}

void UNFGA_OnHitGroundZone::LogGroundZone(const TCHAR* Stage, const FString& Details) const
{
	if (bEnableDebugLogs)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[OnHitGroundZone] %s GA=%s Avatar=%s %s"),
			Stage, *GetName(), *GetNameSafe(GetAvatarActorFromActorInfo()), *Details);
	}
}

void UNFGA_OnHitGroundZone::UnbindDamage()
{
	UNF_DamageLibrary::OnDamageResolved().Remove(DamageResolvedHandle);
	DamageResolvedHandle.Reset();
}

void UNFGA_OnHitGroundZone::BindDamage()
{
	UnbindDamage();
	const auto* Info = GetCurrentActorInfo();
	auto* ASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Spec = ASC ? ASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	if (!Info || !Info->IsNetAuthority() || !Spec || Spec->GetPrimaryInstance() != this
		|| !GetPassiveData() || GetSkillType() != ENF_SkillType::Passive) { return; }
	DamageResolvedHandle = UNF_DamageLibrary::OnDamageResolved().AddUObject(this, &ThisClass::HandleDamageResolved);
	LogGroundZone(TEXT("Bound"), FString::Printf(TEXT("Chance=%.2f Cooldown=%.2f Class=%s"),
		TriggerChancePercent, Cooldown, *GetNameSafe(GroundZoneClass.Get())));
}

bool UNFGA_OnHitGroundZone::FindGround(AActor* Target, FVector& Location) const
{
	if (!GetWorld() || !IsValid(Target)) { return false; }
	const FVector Position = Target->GetActorLocation();
	FCollisionQueryParams Params(SCENE_QUERY_STAT(NFOnHitGroundZone), false);
	Params.AddIgnoredActor(Target);
	Params.AddIgnoredActor(GetAvatarActorFromActorInfo());
	TArray<AActor*> AttachedActors;
	Target->GetAttachedActors(AttachedActors, true, true);
	Params.AddIgnoredActors(AttachedActors);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Position + FVector(0, 0, 100), Position - FVector(0, 0, GroundTraceDistance), ECC_Visibility, Params)
		|| !Hit.bBlockingHit || Hit.ImpactNormal.Z < .2f || Cast<APawn>(Hit.GetActor())) { return false; }
	Location = Hit.ImpactPoint + Hit.ImpactNormal * 5.f;
	return !Location.ContainsNaN();
}

void UNFGA_OnHitGroundZone::HandleDamageResolved(AActor* Source, AActor* Target, float HealthDamage, float ShieldDamage,
	const FGameplayEffectSpec& DamageSpec)
{
	auto* Avatar = GetAvatarActorFromActorInfo();
	if (Source != Avatar || bSpawning) { return; }
	const auto* Info = GetCurrentActorInfo();
	auto* OwnASC = GetAbilitySystemComponentFromActorInfo();
	const auto* Spec = OwnASC ? OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle) : nullptr;
	const auto* PlayerTarget = Cast<APawn>(Target);
	if (!Info || !Info->IsNetAuthority() || !Spec || Spec->GetPrimaryInstance() != this || !GetWorld()
		|| !IsValid(Avatar) || Avatar->IsActorBeingDestroyed() || !IsValid(Target) || Target->IsActorBeingDestroyed()
		|| !PlayerTarget || !PlayerTarget->GetPlayerState<ANF_PlayerState>() || !NFIsTacticalEnemy(Avatar, Target)
		|| !FMath::IsFinite(HealthDamage) || !FMath::IsFinite(ShieldDamage) || HealthDamage + ShieldDamage <= 0.f
		|| !DamageSpec.Def || DamageSpec.Def->DurationPolicy != EGameplayEffectDurationType::Instant || DamageSpec.GetPeriod() > 0.f) { return; }
	FGameplayTagContainer Tags;
	DamageSpec.GetAllAssetTags(Tags);
	if (Tags.HasTag(NFTag_Skill::Damage_GroundZone) || Tags.HasTag(NFTag_Skill::Damage_Bleed) || Tags.HasTag(NFTag_Skill::Damage_Reflected)) { return; }
	if (!FMath::IsFinite(Cooldown) || Cooldown < 0.f || !FMath::IsFinite(TriggerChancePercent) || TriggerChancePercent <= 0.f
		|| !FMath::IsFinite(GroundTraceDistance) || GroundTraceDistance < 100.f || !GroundZoneClass
		|| GroundZoneClass->HasAnyClassFlags(CLASS_Abstract) || !GroundZoneClass->GetDefaultObject<AActor>()->GetIsReplicated())
	{
		LogGroundZone(TEXT("SpawnRejected"), TEXT("Reason=InvalidSettingsOrZoneClass"));
		return;
	}
	if (GetWorld()->GetTimeSeconds() < NextSpawnTime)
	{
		LogGroundZone(TEXT("HitIgnored"), TEXT("Reason=Cooldown"));
		return;
	}
	if (TriggerChancePercent < 100.f && FMath::FRand() * 100.f >= TriggerChancePercent)
	{
		LogGroundZone(TEXT("HitIgnored"), TEXT("Reason=ChanceRoll"));
		return;
	}
	FVector Location;
	if (!FindGround(Target, Location))
	{
		LogGroundZone(TEXT("SpawnRejected"), FString::Printf(TEXT("Target=%s Reason=NoGround"), *GetNameSafe(Target)));
		return;
	}
	TGuardValue<bool> SpawningGuard(bSpawning, true);
	const TWeakObjectPtr<UAbilitySystemComponent> OwnGuard = OwnASC;
	const TWeakObjectPtr<AActor> TargetGuard = Target;
	const double PreviousSpawnTime = NextSpawnTime;
	NextSpawnTime = GetWorld()->GetTimeSeconds() + Cooldown;
	const FTransform Transform(FRotator::ZeroRotator, Location);
	auto* Zone = GetWorld()->SpawnActorDeferred<ANF_OnHitDamageZone>(GroundZoneClass, Transform, Avatar,
		Cast<APawn>(Avatar), ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (IsValid(Zone))
	{
		auto* SourceASC = DamageSpec.GetContext().GetOriginalInstigatorAbilitySystemComponent();
		Zone->InitializeZone(Avatar, SourceASC ? SourceASC : OwnASC, GetAbilityLevel());
		Zone->FinishSpawning(Transform);
	}
	if (!IsValid(Zone) || Zone->IsActorBeingDestroyed())
	{
		NextSpawnTime = PreviousSpawnTime;
		LogGroundZone(TEXT("SpawnRejected"), TEXT("Reason=SpawnOrZoneInitializationFailed"));
		return;
	}
	LogGroundZone(TEXT("Spawned"), FString::Printf(TEXT("Target=%s Zone=%s Location=%s"), *GetNameSafe(TargetGuard.Get()), *GetNameSafe(Zone), *Location.ToString()));
	if (!OwnGuard.IsValid()) { return; }
	Spec = OwnASC->FindAbilitySpecFromHandle(CurrentSpecHandle);
	if (Spec && Spec->GetPrimaryInstance() == this) { GroundZoneSpawned(Zone, TargetGuard.Get()); }
}
