#include "GamePlay/Combat/Boss/NF_BossSpawner.h"

#include "Components/SceneComponent.h"
#include "Core/Loading/NF_AssetManager.h"
#include "Core/NF_GameState.h"
#include "Data/DataAsset/NF_PhaseAssetSetDataAsset.h"
#include "Engine/World.h"
#include "GamePlay/Combat/Boss/NF_BossBase.h"
#include "GamePlay/Combat/Boss/NF_BossRegistrySubsystem.h"

ANF_BossSpawner::ANF_BossSpawner()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("SpawnRoot")));
}

void ANF_BossSpawner::BeginPlay()
{
	Super::BeginPlay();
	if (!HasAuthority() || GetNetMode() == NM_Client) return;

	Registry = GetWorld()->GetSubsystem<UNF_BossRegistrySubsystem>();
	if (!Registry.IsValid() ||
		!Registry->RegisterBossSpawnHandler(FNF_RequestBossSpawn::CreateUObject(this, &ThisClass::SpawnBoss)))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossSpawn] 스폰 핸들러 등록 실패. Spawner=%s"), *GetName());
	}
}

TSubclassOf<ANF_BossBase> ANF_BossSpawner::PickBossClass() const
{
	const UNF_PhaseAssetSetDataAsset* AssetSet =
		UNF_AssetManager::Get().GetLoadedPhaseAssetSetDataAsset(ENF_MatchPhase::Boss);
	if (!IsValid(AssetSet)) { return nullptr; }

	TArray<TSubclassOf<ANF_BossBase>> Candidates;
	for (const TSoftClassPtr<AActor>& ActorClass : AssetSet->RequiredServerActorClasses)
	{
		UClass* LoadedClass = ActorClass.Get();
		if (IsValid(LoadedClass) && LoadedClass->IsChildOf(ANF_BossBase::StaticClass()))
		{
			Candidates.Add(LoadedClass);
		}
	}

	if (Candidates.IsEmpty()) { return nullptr; }

	const int32 Index = FMath::RandRange(0, Candidates.Num() - 1);
	return Candidates[Index];
}

void ANF_BossSpawner::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Registry.IsValid())
	{
		Registry->UnregisterBossSpawnHandler(this);
	}
	Registry.Reset();
	Super::EndPlay(EndPlayReason);
}

ANF_BossBase* ANF_BossSpawner::SpawnBoss()
{
	UWorld* World = GetWorld();
	if (!HasAuthority() || GetNetMode() == NM_Client || !World || !World->HasBegunPlay() ||
		IsActorBeingDestroyed() || bSpawnRequested || !Registry.IsValid()) return nullptr;

	// Set before SpawnActor: construction and BeginPlay can invoke external callbacks.
	bSpawnRequested = true;
	if (IsValid(Registry->GetActiveBoss()))
	{
		UE_LOG(LogTemp, Error, TEXT("[BossSpawn] A boss already exists; refusing to create a second encounter boss."));
		return nullptr;
	}

	const TSubclassOf<ANF_BossBase> SelectedClass = PickBossClass();
	if (!SelectedClass)
	{
		UE_LOG(LogTemp, Error, TEXT("[BossSpawn] Boss 페이즈 DA에서 로드된 보스 후보를 찾지 못했습니다."));
		return nullptr;
	}
	UE_LOG(LogTemp, Display, TEXT("[BossSpawn] Spawner=%s Boss=%s"), *GetName(), *GetNameSafe(SelectedClass.Get()));

	FActorSpawnParameters Parameters;
	// The boss root has no collision shape, so adjusting is impossible; a large mesh touching level
	// geometry must not block the encounter boss from spawning.
	Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ANF_BossBase* Boss = World->SpawnActor<ANF_BossBase>(SelectedClass, GetActorTransform(), Parameters);
	const ANF_GameState* GameState = World->GetGameState<ANF_GameState>();
	// SpawnActor completes construction and BeginPlay synchronously in a running world.
	if (!IsValid(Boss) || IsActorBeingDestroyed() || !Boss->IsReadyForEncounter() ||
		!IsValid(GameState) || GameState->GetMatchPhase() != ENF_MatchPhase::Farming ||
		!Registry.IsValid() || Registry->GetActiveBoss() != Boss)
	{
		TArray<FString> Reasons;
		if (!IsValid(Boss))
		{
			Reasons.Add(FString::Printf(TEXT("SpawnActorFailed(BossClass=%s, blocked by collision or class failed to load)"),
				*GetPathNameSafe(SelectedClass.Get())));
		}
		else if (!Boss->IsReadyForEncounter())
		{
			Reasons.Add(FString::Printf(TEXT("BossNotReady[%s]"), *Boss->GetEncounterNotReadyReason()));
		}
		if (IsActorBeingDestroyed()) Reasons.Add(TEXT("SpawnerBeingDestroyed"));
		if (!IsValid(GameState))
		{
			Reasons.Add(TEXT("NoNF_GameState"));
		}
		else if (GameState->GetMatchPhase() != ENF_MatchPhase::Farming)
		{
			Reasons.Add(FString::Printf(TEXT("MatchPhaseNotFarming(%s)"),
				*UEnum::GetValueAsString(GameState->GetMatchPhase())));
		}
		if (!Registry.IsValid())
		{
			Reasons.Add(TEXT("RegistryInvalid"));
		}
		else if (IsValid(Boss) && Registry->GetActiveBoss() != Boss)
		{
			Reasons.Add(FString::Printf(TEXT("RegistryActiveBossMismatch(Active=%s)"), *GetNameSafe(Registry->GetActiveBoss())));
		}
		UE_LOG(LogTemp, Error, TEXT("[BossSpawn] Spawn or GAS/AI initialization failed for %s. BossClass=%s Reasons: %s"),
			*GetName(), *GetPathNameSafe(SelectedClass.Get()), *FString::Join(Reasons, TEXT(" | ")));
		if (IsValid(Boss)) Boss->Destroy();
		return nullptr;
	}

	// Spawn animation + Niagara (configured per boss Blueprint; empty for bosses without one).
	Boss->StartSpawnPresentation();
	return Boss;
}
