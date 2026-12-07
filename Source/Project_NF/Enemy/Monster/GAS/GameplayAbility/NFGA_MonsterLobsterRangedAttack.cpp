#include "NFGA_MonsterLobsterRangedAttack.h"

#include "Abilities/Tasks/AbilityTask_PlayMontageAndWait.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystemComponent.h"
#include "Animation/AnimMontage.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Enemy/Monster/GAS/Attribute/NF_MonsterAttributeSet.h"
#include "Common/GAS/Tags/NFTag_Monster.h"
#include "GameplayEffect.h"
#include "Enemy/Monster/AI/NF_MonsterAIController.h"
#include "Enemy/Monster/Character/NF_Monster.h"
#include "Enemy/Monster/Combat/NF_MonsterProjectile.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"

UNFGA_MonsterLobsterRangedAttack::UNFGA_MonsterLobsterRangedAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;

	FGameplayTagContainer AssetTags = GetAssetTags();
	AssetTags.AddTag(NFTag_Monster::Ability_Monster_RangedAttack);
	SetAssetTags(AssetTags);

	ActivationOwnedTags.AddTag(NFTag_Monster::State_Monster_Attacking);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_Dead);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_Stunned);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_HitReact);
	ActivationBlockedTags.AddTag(NFTag_Monster::State_Monster_Attacking);
}

AActor* UNFGA_MonsterLobsterRangedAttack::FindAttackTarget(const ANF_Monster& Monster) const
{
	const ANF_MonsterAIController* Controller = Cast<ANF_MonsterAIController>(Monster.GetController());
	if (!IsValid(Controller))
	{
		return nullptr;
	}

	AActor* Target = Controller->GetCurrentTargetActor();
	if (!IsValid(Target) || Target->IsActorBeingDestroyed()
		|| FVector::DistSquared(Monster.GetActorLocation(), Target->GetActorLocation())
			> FMath::Square(MaxAttackRange))
	{
		return nullptr;
	}

	return Target;
}

FName UNFGA_MonsterLobsterRangedAttack::ResolveProjectileSpawnPoint(const ANF_Monster& Monster) const
{
	const USkeletalMeshComponent* Mesh = Monster.GetMesh();
	if (!IsValid(Mesh)) { return NAME_None; }

	if (!ProjectileSpawnSocketName.IsNone() && Mesh->DoesSocketExist(ProjectileSpawnSocketName))
	{
		return ProjectileSpawnSocketName;
	}

	static const FName HeadBone(TEXT("head"));
	if (Mesh->GetBoneIndex(HeadBone) != INDEX_NONE)
	{
		return HeadBone;
	}

	return NAME_None;
}

bool UNFGA_MonsterLobsterRangedAttack::CanActivateAbility(
	FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	const FGameplayTagContainer* SourceTags,
	const FGameplayTagContainer* TargetTags,
	FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !AttackMontage || !ProjectileClass
		|| !FMath::IsFinite(MaxAttackRange) || MaxAttackRange <= 0.0f
		|| !Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	const ANF_Monster* Monster = Cast<ANF_Monster>(ActorInfo->AvatarActor.Get());
	if (!IsValid(Monster) || !Monster->FindDamageToPlayerEffect()
		|| ResolveProjectileSpawnPoint(*Monster).IsNone())
	{
		return false;
	}

	return FindAttackTarget(*Monster) != nullptr;
}

void UNFGA_MonsterLobsterRangedAttack::ActivateAbility(
	FGameplayAbilitySpecHandle Handle,
	const FGameplayAbilityActorInfo* ActorInfo,
	FGameplayAbilityActivationInfo ActivationInfo,
	const FGameplayEventData* TriggerEventData)
{
	Super::ActivateAbility(Handle, ActorInfo, ActivationInfo, TriggerEventData);
	bHasFired = false;
	AttackTarget.Reset();

	if (!ActorInfo || !ActorInfo->IsNetAuthority())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	ANF_Monster* Monster = Cast<ANF_Monster>(ActorInfo->AvatarActor.Get());
	if (IsValid(Monster))
	{
		AttackTarget = FindAttackTarget(*Monster);
	}

	if (!AttackTarget.IsValid() || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	if (AAIController* Controller = Cast<AAIController>(Monster->GetController()))
	{
		Controller->StopMovement();
	}
	Monster->GetCharacterMovement()->StopMovementImmediately();

	UAbilityTask_WaitGameplayEvent* FireTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(
		this, NFTag_Monster::Event_Monster_RangedAttack_Fire, nullptr, true, true);
	FireTask->EventReceived.AddDynamic(this, &ThisClass::HandleFireEvent);
	FireTask->ReadyForActivation();

	UAbilityTask_PlayMontageAndWait* MontageTask =
		UAbilityTask_PlayMontageAndWait::CreatePlayMontageAndWaitProxy(this, NAME_None, AttackMontage);
	MontageTask->OnCompleted.AddDynamic(this, &ThisClass::HandleMontageCompleted);
	MontageTask->OnInterrupted.AddDynamic(this, &ThisClass::HandleMontageCancelled);
	MontageTask->OnCancelled.AddDynamic(this, &ThisClass::HandleMontageCancelled);
	MontageTask->ReadyForActivation();
}

void UNFGA_MonsterLobsterRangedAttack::HandleFireEvent(FGameplayEventData Payload)
{
	if (bHasFired || !IsActive() || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return;
	}

	ANF_Monster* Monster = Cast<ANF_Monster>(CurrentActorInfo->AvatarActor.Get());
	UAbilitySystemComponent* MonsterASC = CurrentActorInfo->AbilitySystemComponent.Get();
	AActor* Target = AttackTarget.Get();
	if (!IsValid(Monster) || !IsValid(MonsterASC) || !IsValid(Target)
		|| FindAttackTarget(*Monster) != Target
		|| MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Dead)
		|| MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_Stunned)
		|| MonsterASC->HasMatchingGameplayTag(NFTag_Monster::State_Monster_HitReact))
	{
		return;
	}

	const USkeletalMeshComponent* Mesh = Monster->GetMesh();
	const FName SpawnPoint = ResolveProjectileSpawnPoint(*Monster);
	const UNF_MonsterAttributeSet* Attributes = MonsterASC->GetSet<UNF_MonsterAttributeSet>();
	UWorld* World = Monster->GetWorld();
	const TSubclassOf<UGameplayEffect> DamageGEClass = Monster->FindDamageToPlayerEffect();
	if (SpawnPoint.IsNone() || !Attributes || !World || !DamageGEClass)
	{
		return;
	}

	const FVector SpawnLocation = Mesh->GetSocketLocation(SpawnPoint);
	const FRotator SpawnRotation = (Target->GetActorLocation() - SpawnLocation).Rotation();
	const FTransform SpawnTransform(SpawnRotation, SpawnLocation);
	ANF_MonsterProjectile* Projectile = World->SpawnActorDeferred<ANF_MonsterProjectile>(
		ProjectileClass, SpawnTransform, Monster, Monster,
		ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (IsValid(Projectile))
	{
		bHasFired = true;
		const float ProjectileDamage = Attributes->GetAttackPower() * RangedDamageMultiplier;
		Projectile->InitializeProjectile(ProjectileDamage, DamageGEClass);
		Projectile->FinishSpawning(SpawnTransform);
		
		// 원거리 muzzle Cue 호출
		FGameplayCueParameters CueParameters;
		CueParameters.Location = SpawnLocation;
		CueParameters.Normal = SpawnRotation.Vector();
		CueParameters.bReplicateLocationWhenUsingMinimalRepProxy = true;

		MonsterASC->ExecuteGameplayCue(
			NFGameplayCueTags::GameplayCue_Monster_Attack_Muzzle,
			CueParameters);
	}
}

void UNFGA_MonsterLobsterRangedAttack::HandleMontageCompleted()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UNFGA_MonsterLobsterRangedAttack::HandleMontageCancelled()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
}
