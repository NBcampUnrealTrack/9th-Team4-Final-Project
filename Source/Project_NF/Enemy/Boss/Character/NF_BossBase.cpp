#include "NF_BossBase.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossLineStrike.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossGroundDamageZone.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossHomingVolley.h"

#include "AbilitySystemComponent.h"
#include "DrawDebugHelpers.h"
#include "Abilities/GameplayAbility.h"
#include "GamePlay/Skill/Data/NF_SkillDataAsset.h"
#include "Enemy/Boss/GAS/GameplayAbility/NFGA_BossPatternBase.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Enemy/Boss/GAS/Attribute/NF_BossAttributeSet.h"
#include "Enemy/Boss/System/NF_BossRegistrySubsystem.h"
#include "Core/Gamemodes/NF_GameMode.h"
#include "Common/Data/Struct/NF_BossDefeatResult.h"
#include "Engine/DataTable.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossWarningMarker.h"
#include "Common/GAS/Tags/NFGameplayCueTags.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossTelegraphMarker.h"
#include "GamePlay/Skill/Presentation/NF_SkillCastVisual.h"
#include "Enemy/Boss/GAS/GameplayCue/NF_BossLoopingNiagara.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"
#include "Animation/AnimMontage.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "Materials/MaterialInterface.h"
#include "Components/StateTreeComponent.h"
#include "Engine/World.h"
#include "StateTree.h"
#include "Net/UnrealNetwork.h"
#include "Player/Character/NF_Player.h"
#include "Player/State/NF_PlayerState.h"
#include "Project_NF.h"

namespace
{
	/** Root bone translation (bone space of the source animation) of Montage's first slot at montage Position. */
	bool SampleMontageRoot(const UAnimMontage* Montage, float Position, FVector& OutRoot)
	{
		if (!Montage || Montage->SlotAnimTracks.IsEmpty()) return false;
		const FAnimTrack& Track = Montage->SlotAnimTracks[0].AnimTrack;
		if (Track.AnimSegments.IsEmpty()) return false;
		const FAnimSegment* Segment = Track.GetSegmentAtTime(Position);
		if (!Segment)
		{
			Segment = Position <= Track.AnimSegments[0].StartPos ? &Track.AnimSegments[0] : &Track.AnimSegments.Last();
		}
		const UAnimSequence* Sequence = Cast<UAnimSequence>(Segment->GetAnimReference().Get());
		if (!Sequence) return false;
		const float TrackPosition = FMath::Clamp(Position, Segment->StartPos, Segment->StartPos + Segment->GetLength());
		FTransform Root;
		Sequence->GetBoneTransform(Root, FSkeletonPoseBoneIndex(0),
			FAnimExtractContext(static_cast<double>(Segment->ConvertTrackPosToAnimPos(TrackPosition))), false);
		OutRoot = Root.GetLocation();
		return true;
	}
}

ANF_BossBase::ANF_BossBase()
{
	BossDisplayName = NSLOCTEXT("NF_BossBase", "DefaultBossDisplayName", "Boss");
	// Ticks only while a root-return montage offsets the mesh (BeginMontageRootReturn).
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	bReplicates = true;
	// Without this a client beyond the net cull distance (~150 m) loses the boss actor: EndPlay unregisters it
	// from UNF_BossRegistrySubsystem, so the boss HP bar and minimap marker vanish. Bosses are few, so the cost is small.
	bAlwaysRelevant = true;
	SetReplicateMovement(true);

	SceneRoot = CreateDefaultSubobject<USceneComponent>(TEXT("SceneRoot"));
	SetRootComponent(SceneRoot);

	LegacyBossMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BossMesh"));
	LegacyBossMesh->SetupAttachment(SceneRoot);
	LegacyBossMesh->SetCollisionProfileName(TEXT("Pawn"));
	LegacyBossMesh->SetVisibility(false, true);
	LegacyBossMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BossSkeletalMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("BossSkeletalMesh"));
	BossSkeletalMesh->SetupAttachment(SceneRoot);
	BossSkeletalMesh->SetCollisionProfileName(TEXT("Pawn"));
	BossSkeletalMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	BossSkeletalMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	BossAttributeSet = CreateDefaultSubobject<UNF_BossAttributeSet>(TEXT("BossAttributeSet"));
	AbilitySystemComponent->AddAttributeSetSubobject(BossAttributeSet.Get());

	StateTreeComponent = CreateDefaultSubobject<UStateTreeComponent>(TEXT("BossStateTreeComponent"));
	StateTreeComponent->SetStartLogicAutomatically(false);

	TelegraphMarkerClass = ANF_BossTelegraphMarker::StaticClass();
}

UAbilitySystemComponent* ANF_BossBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

USkeletalMeshComponent* ANF_BossBase::GetBossSkeletalMesh() const
{
	return BossSkeletalMesh;
}

void ANF_BossBase::BeginMontageRootReturn(UAnimMontage* Montage)
{
	if (!IsValid(Montage) || !IsValid(BossSkeletalMesh)) return;
	UAnimInstance* AnimInstance = BossSkeletalMesh->GetAnimInstance();
	const FAnimMontageInstance* Instance = AnimInstance ? AnimInstance->GetActiveInstanceForMontage(Montage) : nullptr;
	FVector EndRoot;
	if (!Instance || !SampleMontageRoot(Montage, Montage->GetPlayLength(), EndRoot) || EndRoot.IsNearlyZero())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[BossRootReturn] %s: montage %s is not playing or has no root travel."),
			*GetNameSafe(this), *GetNameSafe(Montage));
		return;
	}
	if (!bRootReturnActive)
	{
		RootReturnBaseMeshLocation = BossSkeletalMesh->GetRelativeLocation();
	}
	// Last evaluated pose: still the previous montage (e.g. Attack1 ending ~193 forward). Bone space is unaffected
	// by our mesh offset, which moves the component instead.
	RootReturnStartRoot = BossSkeletalMesh->GetBoneTransform(0, FTransform::Identity).GetLocation();
	RootReturnEndRoot = EndRoot;
	RootReturnMontage = Montage;
	RootReturnInstanceID = Instance->GetInstanceID();
	bRootReturnActive = true;
	SetActorTickEnabled(true);
	UpdateRootReturnOffset();
}

ANF_SkillCastVisual* ANF_BossBase::PlayCastMontage(UAnimMontage* Montage, const float PlayRate, const FName StartSection,
	const bool bLoopUntilStopped)
{
	if (!HasAuthority() || !IsValid(Montage) || !IsValid(BossSkeletalMesh)) return nullptr;
	ANF_SkillCastVisual* Relay = ANF_SkillCastVisual::SpawnForCast(this, BossSkeletalMesh->GetFName(), Montage, PlayRate,
		StartSection, NAME_None, bLoopUntilStopped);
	// The relay validated rate/section/root motion; mirror only what clients will actually play.
	if (Relay && GetNetMode() == NM_DedicatedServer)
	{
		PlayServerMontageMirror(Relay, Montage, PlayRate, StartSection, bLoopUntilStopped);
	}
	return Relay;
}

void ANF_BossBase::PlayServerMontageMirror(ANF_SkillCastVisual* Relay, UAnimMontage* Montage, const float PlayRate,
	const FName StartSection, const bool bLoopUntilStopped)
{
	UAnimInstance* AnimInstance = BossSkeletalMesh->GetAnimInstance();
	if (!AnimInstance)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[BossServerMontage] %s: no AnimInstance, server pose stays idle for %s."),
			*GetName(), *GetNameSafe(Montage));
		return;
	}
	float StartPosition = 0.0f;
	if (const int32 SectionIndex = StartSection.IsNone() ? INDEX_NONE : Montage->GetSectionIndex(StartSection);
		SectionIndex != INDEX_NONE)
	{
		float SectionEnd = 0.0f;
		Montage->GetSectionStartAndEndTime(SectionIndex, StartPosition, SectionEnd);
	}
	if (AnimInstance->Montage_Play(Montage, PlayRate, EMontagePlayReturnType::MontageLength, StartPosition) <= 0.0f)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[BossServerMontage] %s: Montage_Play failed for %s (check slot/skeleton)."),
			*GetName(), *GetNameSafe(Montage));
		return;
	}
	if (!bLoopUntilStopped) return;

	// Same section links as the relay's client playback; stopped when the relay goes away.
	const int32 FirstSection = Montage->GetSectionIndexFromPosition(StartPosition);
	for (int32 Index = FirstSection; FirstSection != INDEX_NONE && Index < Montage->CompositeSections.Num(); ++Index)
	{
		const int32 Next = Index + 1 < Montage->CompositeSections.Num() ? Index + 1 : FirstSection;
		AnimInstance->Montage_SetNextSection(Montage->GetSectionName(Index), Montage->GetSectionName(Next), Montage);
	}
	if (const FAnimMontageInstance* Instance = AnimInstance->GetActiveInstanceForMontage(Montage))
	{
		ServerLoopMontages.Add(Relay, FServerLoopMontage{ Montage, Instance->GetInstanceID() });
		Relay->OnEndPlay.AddDynamic(this, &ThisClass::HandleLoopRelayEndPlay);
	}
}

void ANF_BossBase::HandleLoopRelayEndPlay(AActor* Relay, EEndPlayReason::Type EndPlayReason)
{
	FServerLoopMontage Entry;
	if (!ServerLoopMontages.RemoveAndCopyValue(Relay, Entry)) return;
	UAnimInstance* AnimInstance = IsValid(BossSkeletalMesh) ? BossSkeletalMesh->GetAnimInstance() : nullptr;
	UAnimMontage* Montage = Entry.Montage.Get();
	const FAnimMontageInstance* Instance = AnimInstance && Montage ? AnimInstance->GetActiveInstanceForMontage(Montage) : nullptr;
	// Never stop a newer playback of the same asset (matches the relay's own EndPlay rule).
	if (Instance && Instance->GetInstanceID() == Entry.InstanceID)
	{
		AnimInstance->Montage_Stop(0.15f, Montage);
	}
}

void ANF_BossBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (bRootReturnActive)
	{
		UpdateRootReturnOffset();
	}
	else
	{
		SetActorTickEnabled(false);
	}
}

void ANF_BossBase::UpdateRootReturnOffset()
{
	UAnimInstance* AnimInstance = IsValid(BossSkeletalMesh) ? BossSkeletalMesh->GetAnimInstance() : nullptr;
	const FAnimMontageInstance* Instance = nullptr;
	if (AnimInstance)
	{
		for (const FAnimMontageInstance* Candidate : AnimInstance->MontageInstances)
		{
			if (Candidate && Candidate->GetInstanceID() == RootReturnInstanceID)
			{
				Instance = Candidate;
				break;
			}
		}
	}
	const UAnimMontage* Montage = RootReturnMontage.Get();
	FVector AnimRoot;
	if (!Instance || Instance->Montage != Montage || (Instance->IsStopped() && Instance->GetWeight() <= KINDA_SMALL_NUMBER)
		|| !SampleMontageRoot(Montage, Instance->GetPosition(), AnimRoot))
	{
		ResetRootReturnOffset();
		return;
	}
	// Progress of the montage's own root motion (0 at start, 1 at its end). The visible root moves linearly from
	// the captured start position to the origin along that progress, so the walk lands exactly on the origin.
	const double EndLengthSquared = RootReturnEndRoot.SizeSquared();
	const float Progress = EndLengthSquared > UE_SMALL_NUMBER
		? FMath::Clamp(static_cast<float>(FVector::DotProduct(AnimRoot, RootReturnEndRoot) / EndLengthSquared), 0.f, 1.f)
		: 1.f;
	const FVector TargetRoot = RootReturnStartRoot * (1.f - Progress);
	// Scaled by the montage weight: the pose blends (1-w)*previous + w*this montage, so this keeps the visible
	// root continuous through blend-in, blend-out and interruptions.
	const FVector ComponentOffset = (TargetRoot - AnimRoot) * Instance->GetWeight();
	BossSkeletalMesh->SetRelativeLocation(RootReturnBaseMeshLocation
		+ BossSkeletalMesh->GetRelativeRotation().RotateVector(ComponentOffset * BossSkeletalMesh->GetRelativeScale3D()));
}

void ANF_BossBase::ResetRootReturnOffset()
{
	if (bRootReturnActive && IsValid(BossSkeletalMesh))
	{
		BossSkeletalMesh->SetRelativeLocation(RootReturnBaseMeshLocation);
	}
	bRootReturnActive = false;
	RootReturnMontage.Reset();
	RootReturnInstanceID = INDEX_NONE;
	SetActorTickEnabled(false);
}

void ANF_BossBase::HandleGameplayCue(UObject* Self, const FGameplayTag GameplayCueTag,
	const EGameplayCueEvent::Type EventType, const FGameplayCueParameters& Parameters)
{
	if (GameplayCueTag == NFGameplayCueTags::GameplayCue_Boss_Telegraph
		&& EventType == EGameplayCueEvent::Executed)
	{
		UMaterialInterface* MaterialOverride = Cast<UMaterialInterface>(
			const_cast<UObject*>(Parameters.SourceObject.Get()));
		UMaterialInterface* MarkerMaterial = IsValid(MaterialOverride) ? MaterialOverride : TelegraphDecalMaterial.Get();
		if (GetNetMode() != NM_DedicatedServer && TelegraphMarkerClass && IsValid(MarkerMaterial))
		{
			ANF_BossTelegraphMarker* Marker = GetWorld()->SpawnActorDeferred<ANF_BossTelegraphMarker>(
				TelegraphMarkerClass, FTransform::Identity, this, nullptr,
				ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
			if (Marker)
			{
				// A pattern-provided lifetime is the exact time until the attack lands, so the warning
				// also fills over that time. AbilityLevel is an integer and is only the fallback.
				const bool bHasPatternLifetime = Parameters.NormalizedMagnitude > 0.0f;
				const float MarkerLifetime = bHasPatternLifetime ? Parameters.NormalizedMagnitude : TelegraphDecalLifetime;
				const float TelegraphDuration = bHasPatternLifetime
					? MarkerLifetime : static_cast<float>(FMath::Max(Parameters.AbilityLevel, 1));
				Marker->InitializeMarker(Parameters.Location, Parameters.RawMagnitude,
					TelegraphDuration, MarkerLifetime, MarkerMaterial,
					TelegraphProgressParameterName, TelegraphProjectionDepth, TelegraphHeightOffset);
				Marker->FinishSpawning(FTransform::Identity);
			}
		}
		return;
	}
	if (GameplayCueTag == NFGameplayCueTags::GameplayCue_Boss_TargetWarning
		&& EventType == EGameplayCueEvent::Executed)
	{
		if (GetNetMode() != NM_DedicatedServer)
		{
			const float Lifetime = FMath::Max(static_cast<float>(Parameters.AbilityLevel), 0.25f);
			if (ANF_BossWarningMarker* Marker = GetWorld()->SpawnActor<ANF_BossWarningMarker>(
				ANF_BossWarningMarker::StaticClass(), Parameters.Location, FRotator::ZeroRotator))
			{
				Marker->SetLifeSpan(Lifetime);
			}
		}
		return;
	}

	IGameplayCueInterface::HandleGameplayCue(Self, GameplayCueTag, EventType, Parameters);
}

bool ANF_BossBase::IsInBossArena(const FVector& Location) const
{
	if (!bLimitTargetsToArena) return true;
	const FVector Center = GetBossArenaCenter();
	return FMath::Abs(Location.X - Center.X) <= FMath::Max(ArenaHalfExtent.X, 0.0)
		&& FMath::Abs(Location.Y - Center.Y) <= FMath::Max(ArenaHalfExtent.Y, 0.0);
}

void ANF_BossBase::BeginPlay()
{
	Super::BeginPlay();
	ArenaOrigin = GetActorLocation();
	// Pattern telegraph decals (circle / line) must only show on the ground, never on the boss body.
	TArray<USkeletalMeshComponent*> SkeletalMeshes;
	GetComponents<USkeletalMeshComponent>(SkeletalMeshes);
	for (USkeletalMeshComponent* SkeletalMesh : SkeletalMeshes)
	{
		if (SkeletalMesh) SkeletalMesh->SetReceivesDecals(false);
	}
	if (bLimitTargetsToArena && bDrawArenaDebug && GetWorld())
	{
		DrawDebugBox(GetWorld(), GetBossArenaCenter(), FVector(ArenaHalfExtent.X, ArenaHalfExtent.Y, 500.0),
			FColor::Orange, false, 15.0f, 0, 20.0f);
	}

	const UWorld* World = GetWorld();
	UE_LOG(LogTemp, Warning,
		TEXT("[BossDiag] BeginPlay Actor=%s Map=%s Authority=%d NetMode=%d Replicates=%d LocalRole=%d"),
		*GetPathName(),
		World ? *World->GetMapName() : TEXT("<NoWorld>"),
		HasAuthority() ? 1 : 0,
		World ? static_cast<int32>(World->GetNetMode()) : INDEX_NONE,
		GetIsReplicated() ? 1 : 0,
		static_cast<int32>(GetLocalRole()));

	// The server must refresh skeletal bones to resolve animated socket transforms
	// (such as FirePoint) even though a dedicated server never renders the mesh.
	if (HasAuthority() && GetNetMode() == NM_DedicatedServer && IsValid(BossSkeletalMesh))
	{
		BossSkeletalMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	}
	// The root-return offset reads this frame's montage position, so tick after the mesh's animation update.
	if (IsValid(BossSkeletalMesh))
	{
		AddTickPrerequisiteComponent(BossSkeletalMesh);
	}

	AbilitySystemComponent->InitAbilityActorInfo(this, this);
	if (UWorld* MutableWorld = GetWorld())
	{
		if (UNF_BossRegistrySubsystem* BossRegistry = MutableWorld->GetSubsystem<UNF_BossRegistrySubsystem>())
		{
			BossRegistry->RegisterBoss(this);
		}
	}

	if (!HasAuthority())
	{
		return;
	}
	BossStage = FMath::Max(InitialBossStage, 1);

	float ConfiguredMaxHealth = 10000.0f;
	bHasActiveCombatData = false;
	if (!BossCombatDataTable)
	{
		BossCombatDataTable = LoadObject<UDataTable>(nullptr,
			TEXT("/Game/ProjectNF/Dev/Data/Boss/DT_BossCombat.DT_BossCombat"));
	}
	if (BossCombatDataTable)
	{
		static const FString ContextString(TEXT("ANF_BossBase::BeginPlay"));
		if (const FNF_BossCombatDataRow* CombatRow = BossCombatDataTable->FindRow<FNF_BossCombatDataRow>(
			BossCombatDataRowName, ContextString, false))
		{
			ActiveCombatData = *CombatRow;
			bHasActiveCombatData = true;
			ConfiguredMaxHealth = ActiveCombatData.MaxHealth;
			UE_LOG(LogTemp, Display,
				TEXT("[BossData] Loaded table=%s row=%s MaxHealth=%.1f PatternDamageEntries=%d"),
				*GetNameSafe(BossCombatDataTable), *BossCombatDataRowName.ToString(), ActiveCombatData.MaxHealth,
				ActiveCombatData.PatternDamage.Num());
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[BossData] Row '%s' was not found in DataTable '%s'; using C++ defaults."),
				*BossCombatDataRowName.ToString(), *GetNameSafe(BossCombatDataTable));
		}
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossData] No combat DataTable assigned to %s; using C++ defaults."), *GetName());
	}
	if (BossAttributeSet)
	{
		BossAttributeSet->InitializeForBoss(ConfiguredMaxHealth);
	}

	if (InitialPatternAbility && !CombatPatternAbilities.Contains(InitialPatternAbility))
	{
		CombatPatternAbilities.Insert(InitialPatternAbility, 0);
	}
	// Upgrade old boss defaults while preserving any configured LineStrike subclass.
	if (!GetLineStrikeAbilityClass())
	{
		const int32 GroundIndex = CombatPatternAbilities.IndexOfByPredicate([](const auto& Class)
		{
			return Class && Class->IsChildOf(UNFGA_BossGroundDamageZone::StaticClass());
		});
		if (GroundIndex != INDEX_NONE)
			CombatPatternAbilities.Insert(UNFGA_BossLineStrike::StaticClass(), GroundIndex + 1);
	}
	bPatternAbilitiesReady = GrantPatternAbilities();
	if (!bPatternAbilitiesReady)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossDiag] Pattern ability grant failed on %s; StateTree will not start."), *GetName());
		return;
	}
	ValidatePatternDamageData();

	if (!BossStateTree)
	{
		BossStateTree = LoadObject<UStateTree>(nullptr,
			TEXT("/Game/ProjectNF/Dev/GamePlay/Boss/ST_BossPatternCycle.ST_BossPatternCycle"));
	}

	UE_LOG(LogTemp, Display,
		TEXT("[BossStateTreeDiag] Setup Boss=%s Tree=%s PatternAbilityCount=%d Awake=%d ASC=%s"),
		*GetName(), *GetPathNameSafe(BossStateTree), CombatPatternAbilities.Num(), bIsAwake ? 1 : 0,
		*GetNameSafe(AbilitySystemComponent));
	for (int32 AbilityIndex = 0; AbilityIndex < CombatPatternAbilities.Num(); ++AbilityIndex)
	{
		const TSubclassOf<UGameplayAbility> AbilityClass = CombatPatternAbilities[AbilityIndex];
		const bool bGranted = AbilityClass && AbilitySystemComponent
			&& AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass) != nullptr;
		UE_LOG(LogTemp, Display,
			TEXT("[BossStateTreeDiag] ConfiguredPattern[%d]=%s Granted=%d"),
			AbilityIndex, *GetNameSafe(AbilityClass), bGranted ? 1 : 0);
	}

	if (BossStateTree && StateTreeComponent)
	{
		UE_LOG(LogTemp, Display, TEXT("[BossStateTreeDiag] Assigning and starting tree %s on %s"),
			*GetPathNameSafe(BossStateTree), *GetName());
		if (!BossStateTree->IsReadyToRun())
		{
			UE_LOG(LogTemp, Error, TEXT("[BossStateTreeDiag] Tree %s is not ready to run (compile error or missing referenced asset)."),
				*GetPathNameSafe(BossStateTree));
		}
		StateTreeComponent->SetStateTree(BossStateTree);
		StateTreeComponent->StartLogic();
		const bool bRunning = StateTreeComponent->IsRunning();
		UE_LOG(LogTemp, Display, TEXT("[BossStateTreeDiag] StartLogic returned; Running=%d Boss=%s"),
			bRunning ? 1 : 0, *GetName());
		if (!bRunning)
		{
			UE_LOG(LogTemp, Error, TEXT("[BossStateTreeDiag] StateTree did not start on %s. Check LogStateTree above."), *GetName());
		}
	}
	else
	{
		UE_LOG(LogTemp, Error,
			TEXT("[BossStateTreeDiag] Cannot start patterns: Tree=%s ComponentValid=%d Boss=%s"),
			*GetPathNameSafe(BossStateTree), IsValid(StateTreeComponent) ? 1 : 0, *GetName());
	}
}

namespace
{
	bool IsSupportedBossPatternClass(const UClass* AbilityClass)
	{
		// All supported boss patterns, including AreaVolley and BP children, share this base.
		return AbilityClass && !AbilityClass->HasAnyClassFlags(CLASS_Abstract)
			&& AbilityClass->IsChildOf(UNFGA_BossPatternBase::StaticClass());
	}
}

bool ANF_BossBase::GrantPatternAbilities()
{
	if (!HasAuthority() || !AbilitySystemComponent) return false;
	// Diagnostics: a None entry usually means the GA Blueprint asset failed to load (missing/ignored file).
	for (int32 Index = 0; Index < CombatPatternAbilities.Num(); ++Index)
	{
		if (!CombatPatternAbilities[Index])
		{
			UE_LOG(LogTemp, Error, TEXT("[BossSkillData] CombatPatternAbilities[%d] is None on %s (GA asset missing or failed to load)."),
				Index, *GetName());
		}
	}
	UE_LOG(LogTemp, Display, TEXT("[BossSkillData] Grant start Boss=%s Class=%s Patterns=%d Initial=%s LastGasp=%s SkillData=%d"),
		*GetName(), *GetPathNameSafe(GetClass()), CombatPatternAbilities.Num(),
		*GetPathNameSafe(InitialPatternAbility.Get()), *GetPathNameSafe(LastGaspAbility.Get()), PatternSkillData.Num());
	for (const auto& Entry : PatternSkillData)
	{
		if (!Entry.Key || !IsValid(Entry.Value))
		{
			UE_LOG(LogTemp, Error, TEXT("[BossSkillData] PatternSkillData entry has None key or value on %s: GA=%s DA=%s"),
				*GetName(), *GetPathNameSafe(Entry.Key.Get()), *GetPathNameSafe(Entry.Value.Get()));
		}
	}
	TArray<TSubclassOf<UGameplayAbility>> Classes = CombatPatternAbilities;
	if (InitialPatternAbility) Classes.AddUnique(InitialPatternAbility);
	if (LastGaspAbility) Classes.AddUnique(LastGaspAbility);

	// Saved bosses may still grant Relocate (now a HomingVolley subclass), while
	// the updated StateTree requests the exact native HomingVolley class.
	// Grant that class too without adding a second entry to the fallback pattern cycle.
	const bool bHasHomingPattern = Classes.ContainsByPredicate([](const auto& Class)
	{
		return Class && Class->IsChildOf(UNFGA_BossHomingVolley::StaticClass());
	});
	if (bHasHomingPattern && !Classes.Contains(UNFGA_BossHomingVolley::StaticClass()))
	{
		Classes.Add(UNFGA_BossHomingVolley::StaticClass());
		UE_LOG(LogTemp, Display, TEXT("[BossSkillData] Adding native HomingVolley grant for StateTree compatibility on %s."),
			*GetName());
	}

	// Validate all authored definitions before granting anything. Classes are the
	// StateTree contract: a definition cannot silently substitute another GA.
	for (const auto& Entry : PatternSkillData)
	{
		const UNF_ActiveSkillDataAsset* Data = Entry.Value;
		if (!Entry.Key || !Classes.Contains(Entry.Key) || !IsValid(Data) ||
			!Data->HasValidSettings() || Data->AbilityClass.Get() != Entry.Key.Get() ||
			!IsSupportedBossPatternClass(Entry.Key.Get()))
		{
			UE_LOG(LogTemp, Error, TEXT("[BossSkillData] Invalid definition for %s on %s. The DA must be a valid active skill DA whose AbilityClass is the exact configured boss GA."),
				*GetNameSafe(Entry.Key.Get()), *GetName());
			return false;
		}
	}
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : Classes)
	{
		if (!AbilityClass) continue;
		if (!IsSupportedBossPatternClass(AbilityClass.Get()))
		{
			UE_LOG(LogTemp, Error, TEXT("[BossSkillData] %s is not a concrete boss pattern."), *GetNameSafe(AbilityClass.Get()));
			return false;
		}
	}
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : Classes)
	{
		if (!AbilityClass) continue;
		UNF_ActiveSkillDataAsset* Data = PatternSkillData.FindRef(AbilityClass);
		if (!Data)
		{
			// Existing BPs need no asset migration to keep working. Hold the generated
			// definition in the reflected map because Spec.SourceObject is weak.
			// The generated DA becomes the skill's definition source (it outranks the GA's
			// native preset), so it carries the boss pattern classification itself.
			// Authored DAs in PatternSkillData are preferred and used as-is.
			Data = NewObject<UNF_ActiveSkillDataAsset>(this, NAME_None, RF_Transient);
			Data->AbilityClass = AbilityClass.Get();
			Data->SkillCategory = ENF_SkillCategory::Attack;
			Data->SkillActivationMethod = ENF_SkillActivationMethod::OnGranted;
			Data->ExecutionMode = ENF_SkillExecutionMode::Timed;
			PatternSkillData.Add(AbilityClass, Data);
		}
		if (const FGameplayAbilitySpec* Existing = AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass))
		{
			if (Existing->SourceObject.Get() == Data && Existing->Level == Data->AbilityLevel) continue;
			UE_LOG(LogTemp, Error, TEXT("[BossSkillData] Conflicting grant for %s on %s."), *GetNameSafe(AbilityClass.Get()), *GetName());
			return false;
		}
		if (!Data->GrantTo(AbilitySystemComponent).IsValid())
		{
			UE_LOG(LogTemp, Error, TEXT("[BossSkillData] Grant failed Boss=%s GA=%s DA=%s"),
				*GetName(), *GetPathNameSafe(AbilityClass.Get()), *GetPathNameSafe(Data));
			return false;
		}
	}
	return true;
}

bool ANF_BossBase::IsReadyForEncounter() const
{
	if (!HasAuthority() || !HasActorBegunPlay() || IsActorBeingDestroyed() || IsDefeated() ||
		!IsValid(AbilitySystemComponent) || AbilitySystemComponent->GetAvatarActor() != this ||
		AbilitySystemComponent->GetOwnerActor() != this || !IsValid(BossAttributeSet) ||
		BossAttributeSet->GetHealth() <= 0.0f || !bPatternAbilitiesReady)
	{
		return false;
	}

	if (BossStateTree)
	{
		return IsValid(StateTreeComponent) && StateTreeComponent->IsRunning();
	}

	return bActivateInitialPatternOnBeginPlay && InitialPatternAbility &&
		AbilitySystemComponent->FindAbilitySpecFromClass(InitialPatternAbility) != nullptr;
}

FString ANF_BossBase::GetEncounterNotReadyReason() const
{
	TArray<FString> Reasons;
	if (!HasAuthority()) Reasons.Add(TEXT("NoAuthority"));
	if (!HasActorBegunPlay()) Reasons.Add(TEXT("BeginPlayNotRun"));
	if (IsActorBeingDestroyed()) Reasons.Add(TEXT("BeingDestroyed"));
	if (IsDefeated()) Reasons.Add(TEXT("Defeated"));
	if (!IsValid(AbilitySystemComponent))
	{
		Reasons.Add(TEXT("ASCInvalid"));
	}
	else if (AbilitySystemComponent->GetAvatarActor() != this || AbilitySystemComponent->GetOwnerActor() != this)
	{
		Reasons.Add(FString::Printf(TEXT("ASCActorInfoMismatch(Owner=%s Avatar=%s)"),
			*GetNameSafe(AbilitySystemComponent->GetOwnerActor()), *GetNameSafe(AbilitySystemComponent->GetAvatarActor())));
	}
	if (!IsValid(BossAttributeSet))
	{
		Reasons.Add(TEXT("AttributeSetInvalid"));
	}
	else if (BossAttributeSet->GetHealth() <= 0.0f)
	{
		Reasons.Add(FString::Printf(TEXT("Health<=0(%.1f)"), BossAttributeSet->GetHealth()));
	}
	if (!bPatternAbilitiesReady)
	{
		Reasons.Add(TEXT("PatternAbilitiesNotReady(see [BossSkillData] logs)"));
	}
	if (BossStateTree)
	{
		if (!IsValid(StateTreeComponent))
		{
			Reasons.Add(TEXT("StateTreeComponentInvalid"));
		}
		else if (!StateTreeComponent->IsRunning())
		{
			Reasons.Add(FString::Printf(TEXT("StateTreeNotRunning(Tree=%s ReadyToRun=%d)"),
				*GetPathNameSafe(BossStateTree), BossStateTree->IsReadyToRun() ? 1 : 0));
		}
	}
	else if (!bActivateInitialPatternOnBeginPlay || !InitialPatternAbility || !IsValid(AbilitySystemComponent) ||
		!AbilitySystemComponent->FindAbilitySpecFromClass(InitialPatternAbility))
	{
		Reasons.Add(FString::Printf(TEXT("NoStateTreeAndNoInitialPattern(ActivateOnBeginPlay=%d Initial=%s)"),
			bActivateInitialPatternOnBeginPlay ? 1 : 0, *GetNameSafe(InitialPatternAbility.Get())));
	}
	return FString::Join(Reasons, TEXT(", "));
}

float ANF_BossBase::PlayPresentation(const FNF_BossPresentation& Presentation, FTimerHandle& NiagaraTimer)
{
	float MontageLength = 0.0f;
	if (Presentation.Montage && IsValid(BossSkeletalMesh))
	{
		const float Rate = FMath::Max(Presentation.PlayRate, 0.01f);
		// Replicated relay: plays on every relevant client, synced to server time (late joiners start mid-way).
		PlayCastMontage(Presentation.Montage, Rate);
		MontageLength = Presentation.Montage->GetPlayLength() / Rate;
	}
	if (Presentation.Niagara)
	{
		GetWorldTimerManager().ClearTimer(NiagaraTimer);
		if (Presentation.NiagaraDelay > 0.0f)
		{
			GetWorldTimerManager().SetTimer(NiagaraTimer,
				FTimerDelegate::CreateUObject(this, &ThisClass::SpawnPresentationNiagara, Presentation),
				Presentation.NiagaraDelay, false);
		}
		else SpawnPresentationNiagara(Presentation);
	}
	return MontageLength;
}

void ANF_BossBase::SpawnPresentationNiagara(const FNF_BossPresentation Presentation)
{
	if (!HasAuthority() || !Presentation.Niagara) return;
	FTransform Transform = GetActorTransform();
	if (IsValid(BossSkeletalMesh) && !Presentation.NiagaraSocket.IsNone())
	{
		if (BossSkeletalMesh->DoesSocketExist(Presentation.NiagaraSocket))
		{
			Transform = BossSkeletalMesh->GetSocketTransform(Presentation.NiagaraSocket);
		}
		else
		{
			UE_LOG(LogTemp, Warning, TEXT("[BossPresentation] Socket '%s' not found on %s; using the actor location."),
				*Presentation.NiagaraSocket.ToString(), *GetName());
		}
	}
	Transform.SetScale3D(FVector::OneVector);
	// Server-controlled lifetime: portal/explosion systems may loop forever, so the relay actor is destroyed
	// after the duration, which removes the effect on every client.
	ANF_BossLoopingNiagara* Effect = ANF_BossLoopingNiagara::SpawnEffect(this, Presentation.Niagara,
		Transform.TransformPosition(Presentation.NiagaraOffset), Transform.Rotator(), Presentation.NiagaraScale,
		NAME_None, 0.0f);
	if (!IsValid(Effect)) return;
	float Duration = Presentation.NiagaraDuration;
	if (Duration <= 0.0f)
	{
		const float MontageLength = Presentation.Montage
			? Presentation.Montage->GetPlayLength() / FMath::Max(Presentation.PlayRate, 0.01f) : 0.0f;
		Duration = FMath::Max(MontageLength - Presentation.NiagaraDelay, 1.0f);
	}
	Effect->SetLifeSpan(Duration);
}

void ANF_BossBase::StartSpawnPresentation()
{
	if (!HasAuthority() || bIsDefeated) return;
	PlaySpawnPresentation();
}

void ANF_BossBase::PlaySpawnPresentation_Implementation()
{
	if (!HasAuthority() || bIsDefeated) return;
	const float Length = PlayPresentation(SpawnPresentation, SpawnNiagaraTimer);
	SpawnPresentationEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Length : 0.0;
	UE_LOG(LogTemp, Display, TEXT("[BossPresentation] Spawn Boss=%s Montage=%s Niagara=%s Length=%.2f"),
		*GetName(), *GetNameSafe(SpawnPresentation.Montage.Get()), *GetNameSafe(SpawnPresentation.Niagara.Get()), Length);
}

void ANF_BossBase::PlayDeathPresentation_Implementation()
{
	if (!HasAuthority()) return;
	GetWorldTimerManager().ClearTimer(SpawnNiagaraTimer);
	const float Length = PlayPresentation(DeathPresentation, DeathNiagaraTimer);
	DeathPresentationEndTime = GetWorld() ? GetWorld()->GetTimeSeconds() + Length : 0.0;
	UE_LOG(LogTemp, Display, TEXT("[BossPresentation] Death Boss=%s Montage=%s Niagara=%s Length=%.2f"),
		*GetName(), *GetNameSafe(DeathPresentation.Montage.Get()), *GetNameSafe(DeathPresentation.Niagara.Get()), Length);
}

void ANF_BossBase::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	GetWorldTimerManager().ClearTimer(SpawnNiagaraTimer);
	GetWorldTimerManager().ClearTimer(DeathNiagaraTimer);
	GetWorldTimerManager().ClearTimer(DeferredWakeTimer);
	GetWorldTimerManager().ClearTimer(DeathDestroyTimer);
	ResetRootReturnOffset();
	if (UWorld* World = GetWorld())
	{
		if (UNF_BossRegistrySubsystem* BossRegistry = World->GetSubsystem<UNF_BossRegistrySubsystem>())
		{
			BossRegistry->UnregisterBoss(this);
		}
	}

	Super::EndPlay(EndPlayReason);
}

bool ANF_BossBase::ActivateNextCombatPattern()
{
	if (!HasAuthority() || bIsDefeated || CombatPatternAbilities.IsEmpty() || !AbilitySystemComponent)
	{
		return false;
	}

	for (int32 Attempts = 0; Attempts < CombatPatternAbilities.Num(); ++Attempts)
	{
		const int32 Index = NextCombatPatternIndex++ % CombatPatternAbilities.Num();
		const TSubclassOf<UGameplayAbility> AbilityClass = CombatPatternAbilities[Index];
		if (!AbilityClass)
		{
			continue;
		}
		if (ActivateAbilityClass(AbilityClass))
		{
			UE_LOG(LogTemp, Display, TEXT("[BossStateTree] Started pattern %s on %s"),
				*GetNameSafe(AbilityClass), *GetName());
			return true;
		}
	}
	UE_LOG(LogTemp, Warning, TEXT("[BossStateTree] No configured combat pattern could activate on %s"), *GetName());
	return false;
}

bool ANF_BossBase::WakeBoss()
{
	if (!HasAuthority() || bIsDefeated || bIsAwake)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[BossStateTreeDiag] WakeBoss rejected Boss=%s Authority=%d Defeated=%d AlreadyAwake=%d Tree=%s"),
			*GetName(), HasAuthority() ? 1 : 0, bIsDefeated ? 1 : 0, bIsAwake ? 1 : 0,
			*GetPathNameSafe(BossStateTree));
		return false;
	}
	// Still playing the spawn animation: wake (and start attacking) only once it has finished.
	if (const UWorld* World = GetWorld(); World && World->GetTimeSeconds() < SpawnPresentationEndTime)
	{
		if (!GetWorldTimerManager().IsTimerActive(DeferredWakeTimer))
		{
			const float Remaining = static_cast<float>(SpawnPresentationEndTime - World->GetTimeSeconds());
			GetWorldTimerManager().SetTimer(DeferredWakeTimer,
				FTimerDelegate::CreateWeakLambda(this, [this]() { WakeBoss(); }), FMath::Max(Remaining, 0.01f), false);
			UE_LOG(LogTemp, Display, TEXT("[BossPresentation] WakeBoss deferred %.2fs until the spawn animation ends Boss=%s"),
				Remaining, *GetName());
		}
		return true;
	}

	bIsAwake = true;
	UE_LOG(LogTemp, Display,
		TEXT("[BossStateTreeDiag] WakeBoss succeeded Boss=%s TreeAssignedAtCall=%d Tree=%s StateTreeRunning=%d PatternAbilityCount=%d"),
		*GetName(), BossStateTree ? 1 : 0, *GetPathNameSafe(BossStateTree),
		StateTreeComponent && StateTreeComponent->IsRunning() ? 1 : 0, CombatPatternAbilities.Num());

	// Without an assigned StateTree, retain the initial-ability fallback but start it only on wake.
	if (!BossStateTree && bActivateInitialPatternOnBeginPlay && InitialPatternAbility && AbilitySystemComponent)
	{
		UE_LOG(LogTemp, Display,
			TEXT("[BossStateTreeDiag] No tree assigned during WakeBoss; trying initial GA fallback Ability=%s"),
			*GetNameSafe(InitialPatternAbility.Get()));
		ActivateAbilityClass(InitialPatternAbility);
	}

	return true;
}

bool ANF_BossBase::IsCombatPatternActive() const
{
	if (!AbilitySystemComponent)
	{
		return false;
	}
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : CombatPatternAbilities)
	{
		const FGameplayAbilitySpec* Spec = AbilityClass ? AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass) : nullptr;
		if (Spec && Spec->IsActive())
		{
			return true;
		}
	}
	return false;
}

bool ANF_BossBase::ActivateAbilityClass(const TSubclassOf<UGameplayAbility> AbilityClass,
	const bool bAllowWhenDefeated)
{
	const UClass* AbilityUClass = AbilityClass.Get();
	const FGameplayAbilitySpec* AbilitySpec = AbilityUClass && AbilitySystemComponent
		? AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass)
		: nullptr;

	if (!HasAuthority() || !bPatternAbilitiesReady || (bIsDefeated && !bAllowWhenDefeated) || !AbilityUClass || !AbilitySystemComponent)
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[BossGADiag] Activation blocked Boss=%s Ability=%s Authority=%d Defeated=%d AllowWhenDefeated=%d ASC=%s"),
			*GetName(), *GetNameSafe(AbilityUClass), HasAuthority() ? 1 : 0, bIsDefeated ? 1 : 0,
			bAllowWhenDefeated ? 1 : 0, *GetNameSafe(AbilitySystemComponent));
		return false;
	}

	if (!AbilitySpec)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[BossGADiag] Activation failed: ability is not granted. Boss=%s Ability=%s"),
			*GetName(), *GetNameSafe(AbilityUClass));
		return false;
	}
	const UNF_ActiveSkillDataAsset* Data = PatternSkillData.FindRef(AbilityClass);
	if (!Data || AbilitySpec->SourceObject.Get() != Data || Data->AbilityClass.Get() != AbilityUClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossSkillData] StateTree/definition mismatch for %s on %s."), *GetNameSafe(AbilityUClass), *GetName());
		return false;
	}

	const bool bActivated = AbilitySystemComponent->TryActivateAbilityByClass(AbilityClass);
	if (bActivated)
	{
		UE_LOG(LogTemp, Display,
			TEXT("[BossGADiag] TryActivateAbilityByClass succeeded Boss=%s Ability=%s Active=%d"),
			*GetName(), *GetNameSafe(AbilityUClass), AbilitySpec->IsActive() ? 1 : 0);
	}
	else
	{
		UE_LOG(LogTemp, Warning,
			TEXT("[BossGADiag] TryActivateAbilityByClass failed Boss=%s Ability=%s; check ability tags, costs, and activation requirements"),
			*GetName(), *GetNameSafe(AbilityUClass));
	}
	return bActivated;
}

bool ANF_BossBase::IsAbilityClassActive(const TSubclassOf<UGameplayAbility> AbilityClass) const
{
	if (!AbilityClass || !AbilitySystemComponent)
	{
		return false;
	}
	const FGameplayAbilitySpec* Spec = AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass);
	return Spec && Spec->IsActive();
}

bool ANF_BossBase::WasPatternCancelled(const TSubclassOf<UGameplayAbility> AbilityClass) const
{
	const FGameplayAbilitySpec* Spec = AbilitySystemComponent && AbilityClass
		? AbilitySystemComponent->FindAbilitySpecFromClass(AbilityClass) : nullptr;
	const UGameplayAbility* Instance = Spec ? Spec->GetPrimaryInstance() : nullptr;
	if (const auto* Pattern = Cast<UNFGA_BossPatternBase>(Instance))
	{
		return Pattern->WasLastExecutionCancelled();
	}
	return false;
}

ANF_Player* ANF_BossBase::GetHighestDamageTarget(const float MaxRange) const
{
	ANF_Player* BestPlayer = nullptr;
	float BestDamage = -1.0f;
	const float MaxRangeSquared = FMath::Square(FMath::Max(MaxRange, 0.0f));
	for (const TPair<TWeakObjectPtr<ANF_PlayerState>, float>& Entry : DamageContribution)
	{
		ANF_PlayerState* PlayerState = Entry.Key.Get();
		ANF_Player* Player = IsValid(PlayerState) ? Cast<ANF_Player>(PlayerState->GetPawn()) : nullptr;
		if (!IsValid(Player) || FVector::DistSquared(GetActorLocation(), Player->GetActorLocation()) > MaxRangeSquared)
		{
			continue;
		}
		if (Entry.Value > BestDamage)
		{
			BestDamage = Entry.Value;
			BestPlayer = Player;
		}
	}
	return BestPlayer;
}

float ANF_BossBase::GetRecordedDamageForPlayer(ANF_PlayerState* PlayerState) const
{
	if (!IsValid(PlayerState))
	{
		return 0.0f;
	}
	return DamageContribution.FindRef(TWeakObjectPtr<ANF_PlayerState>(PlayerState));
}

float ANF_BossBase::GetPatternDamage(const FGameplayTag DamageTag, const float FallbackDamage) const
{
	if (!bHasActiveCombatData || !DamageTag.IsValid())
	{
		return FMath::Max(FallbackDamage, 0.0f);
	}
	if (const float* Configured = ActiveCombatData.PatternDamage.Find(DamageTag))
	{
		return FMath::Max(*Configured, 0.0f);
	}
	return FMath::Max(FallbackDamage, 0.0f);
}

void ANF_BossBase::ValidatePatternDamageData() const
{
	if (!AbilitySystemComponent) return;
	for (const FGameplayAbilitySpec& Spec : AbilitySystemComponent->GetActivatableAbilities())
	{
		const UNFGA_BossPatternBase* Pattern = Cast<UNFGA_BossPatternBase>(Spec.Ability);
		if (!Pattern) continue;
		TArray<FGameplayTag> DamageTags;
		Pattern->GetDamageDataTags(DamageTags);
		for (const FGameplayTag& Tag : DamageTags)
		{
			if (!Tag.IsValid() || (bHasActiveCombatData && ActiveCombatData.PatternDamage.Contains(Tag))) continue;
			UE_LOG(LogTemp, Warning, TEXT("[BossData] %s row '%s' has no damage for %s (%s); the GA's own Damage value is used."),
				*GetName(), *BossCombatDataRowName.ToString(), *Tag.ToString(), *GetNameSafe(Pattern->GetClass()));
		}
	}
}

bool ANF_BossBase::ActivateLastGasp()
{
	return bIsDefeated && ActivateAbilityClass(LastGaspAbility, true);
}

bool ANF_BossBase::IsLastGaspActive() const
{
	return IsAbilityClassActive(LastGaspAbility);
}

void ANF_BossBase::RecordDamage(ANF_PlayerState* PlayerState, const float DamageAmount,
	const bool bIsFatalDamage)
{
	if (!HasAuthority() || DamageAmount <= 0.0f)
	{
		return;
	}

	if (IsValid(PlayerState))
	{
		DamageContribution.FindOrAdd(PlayerState) += DamageAmount;
	}
	if (bIsFatalDamage)
	{
		LastHitPlayerState = PlayerState;
	}
}

void ANF_BossBase::HandleHealthUpdated(const float NewHealth)
{
	if (HasAuthority() && NewHealth <= 0.0f && !bDeathSequenceStarted)
	{
		BeginDeathSequence();
	}
}

void ANF_BossBase::BeginDeathSequence()
{
	if (!HasAuthority() || bDeathSequenceStarted)
	{
		return;
	}
	bDeathSequenceStarted = true;
	bIsDefeated = true;
	OnRep_IsDefeated();
	NotifyCoreBossDefeated();
	GetWorldTimerManager().ClearTimer(DeferredWakeTimer);
	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->CancelAllAbilities();
	}
	// After cancelling patterns so the death montage is the last one started on the mesh.
	PlayDeathPresentation();
	if (BossStateTree && StateTreeComponent && StateTreeComponent->IsRunning())
	{
		// The StateTree task observes bIsDefeated and runs the last-gasp ability.
		return;
	}
	if (ActivateLastGasp())
	{
		return;
	}
	CompleteDeathSequence();
}

void ANF_BossBase::NotifyCoreBossDefeated()
{
	if (!HasAuthority())
	{
		return;
	}

	UWorld* World = GetWorld();
	ANF_GameMode* GameMode = IsValid(World) ? World->GetAuthGameMode<ANF_GameMode>() : nullptr;
	if (!IsValid(GameMode))
	{
		UE_LOG(LogTemp, Error,
			TEXT("[BossDefeat] Could not notify Core: authoritative ANF_GameMode is unavailable. Boss=%s"),
			*GetNameSafe(this));
		return;
	}

	FNF_BossDefeatResult DefeatResult;
	DefeatResult.DefeatedBoss = this;
	DefeatResult.LastHitPlayerState = LastHitPlayerState.Get();
	for (const TPair<TWeakObjectPtr<ANF_PlayerState>, float>& Entry : DamageContribution)
	{
		ANF_PlayerState* PlayerState = Entry.Key.Get();
		if (!IsValid(PlayerState) || Entry.Value <= 0.0f)
		{
			continue;
		}

		FNF_BossDamageContribution& Contribution = DefeatResult.Contributions.AddDefaulted_GetRef();
		Contribution.PlayerState = PlayerState;
		Contribution.EffectiveDamage = Entry.Value;
	}

	const bool bAccepted = GameMode->NotifyBossDefeated(DefeatResult);
	if (!bAccepted)
	{
		UE_LOG(LogTemp, Error,
			TEXT("[BossDefeat] Core rejected defeat result; boss death continues without retry. Boss=%s LastHit=%s ContributionCount=%d"),
			*GetNameSafe(this), *GetNameSafe(DefeatResult.LastHitPlayerState.Get()),
			DefeatResult.Contributions.Num());
	}
	else
	{
		UE_LOG(LogTemp, Display,
			TEXT("[BossDefeat] Core accepted defeat result. Boss=%s LastHit=%s ContributionCount=%d"),
			*GetNameSafe(this), *GetNameSafe(DefeatResult.LastHitPlayerState.Get()),
			DefeatResult.Contributions.Num());
	}
}

void ANF_BossBase::CompleteDeathSequence()
{
	if (!HasAuthority())
	{
		return;
	}
	if (bDestroyWhenDeathSequenceCompletes)
	{
		// Let the death montage (and DeathDestroyDelay) finish before removing the boss.
		const UWorld* World = GetWorld();
		const float Remaining = DeathPresentation.Montage && World
			? static_cast<float>(DeathPresentationEndTime - World->GetTimeSeconds()) + DeathDestroyDelay : 0.0f;
		if (Remaining > 0.0f)
		{
			if (!GetWorldTimerManager().IsTimerActive(DeathDestroyTimer))
			{
				GetWorldTimerManager().SetTimer(DeathDestroyTimer,
					FTimerDelegate::CreateWeakLambda(this, [this]() { if (!IsActorBeingDestroyed()) Destroy(); }),
					Remaining, false);
			}
			return;
		}
		Destroy();
	}
}

void ANF_BossBase::SetMeshIgnoresPlayers(const bool bIgnore)
{
	if (!HasAuthority() || bMeshIgnoresPlayers == bIgnore)
	{
		return;
	}
	bMeshIgnoresPlayers = bIgnore;
	ApplyMeshPlayerCollision();
}

void ANF_BossBase::OnRep_MeshIgnoresPlayers()
{
	ApplyMeshPlayerCollision();
}

void ANF_BossBase::ApplyMeshPlayerCollision()
{
	if (BossSkeletalMesh)
	{
		// Only the Pawn response changes; the mesh's object type stays Pawn so hits and projectiles still land.
		// 패턴 중에는 Block 대신 Overlap: 움직이는 몸통이 플레이어를 밀어내지 않게 한다(지형 밖으로 밀려나는 문제).
		BossSkeletalMesh->SetCollisionResponseToChannel(ECC_Pawn, bMeshIgnoresPlayers ? ECR_Overlap : ECR_Block);
	}
}

void ANF_BossBase::SetSubmerged(const bool bNewSubmerged)
{
	if (!HasAuthority())
	{
		return;
	}
	bIsSubmerged = bNewSubmerged;
	ApplySubmergedPresentation();
}

float ANF_BossBase::BeginStageTransitionFor(const TSubclassOf<UGameplayAbility> AbilityClass)
{
	if (!HasAuthority() || !AbilityClass || bIsDefeated) return 0.0f;
	const int32* RequiredStage = PatternBossStages.Find(AbilityClass);
	if (!RequiredStage || *RequiredStage <= 0 || *RequiredStage == BossStage) return 0.0f;

	const int32 FromStage = BossStage;
	// Switch first: the idle underneath changes while the transition montage covers it.
	BossStage = *RequiredStage;
	const FNF_BossStageTransition* Transition = StageTransitions.FindByPredicate(
		[FromStage, this](const FNF_BossStageTransition& Entry)
		{
			return Entry.FromStage == FromStage && Entry.ToStage == BossStage;
		});
	if (!Transition || !Transition->Montage || !BossSkeletalMesh)
	{
		UE_LOG(LogTemp, Warning, TEXT("[BossStage] %s stage %d -> %d without a transition montage (%s)."),
			*GetName(), FromStage, BossStage, *GetNameSafe(AbilityClass.Get()));
		return 0.0f;
	}
	const float PlayRate = FMath::Max(Transition->PlayRate, 0.01f);
	PlayCastMontage(Transition->Montage, PlayRate);
	const float Duration = Transition->Montage->GetPlayLength() / PlayRate;
	UE_LOG(LogTemp, Display, TEXT("[BossStage] %s stage %d -> %d, montage %s (%.2fs) before %s"),
		*GetName(), FromStage, BossStage, *GetNameSafe(Transition->Montage.Get()), Duration, *GetNameSafe(AbilityClass.Get()));
	return Duration;
}

void ANF_BossBase::SetFlying(const bool bNewFlying)
{
	if (HasAuthority())
	{
		bIsFlying = bNewFlying;
	}
}

void ANF_BossBase::OnRep_IsDefeated()
{
	if (bIsDefeated)
	{
		SetActorEnableCollision(false);
	}
}

void ANF_BossBase::OnRep_IsSubmerged()
{
	ApplySubmergedPresentation();
}

void ANF_BossBase::ApplySubmergedPresentation()
{
	if (BossSkeletalMesh)
	{
		BossSkeletalMesh->SetVisibility(!bIsSubmerged, true);
		BossSkeletalMesh->SetCollisionEnabled(bIsSubmerged ? ECollisionEnabled::NoCollision : ECollisionEnabled::QueryOnly);
	}
}

void ANF_BossBase::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_BossBase, bIsDefeated);
	DOREPLIFETIME(ANF_BossBase, bIsSubmerged);
	DOREPLIFETIME(ANF_BossBase, bIsFlying);
	DOREPLIFETIME(ANF_BossBase, bMeshIgnoresPlayers);
	DOREPLIFETIME(ANF_BossBase, BossStage);
}

TSubclassOf<UGameplayAbility> ANF_BossBase::GetLineStrikeAbilityClass() const
{
	for (const auto& Class : CombatPatternAbilities)
		if (Class && Class->IsChildOf(UNFGA_BossLineStrike::StaticClass())) return Class;
	return nullptr;
}
