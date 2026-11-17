#include "GamePlay/Combat/GameplayCue/NF_BossNiagaraBurst.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

ANF_BossNiagaraBurst::ANF_BossNiagaraBurst()
{
	bReplicates = true;
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ANF_BossNiagaraBurst* ANF_BossNiagaraBurst::SpawnBurst(AActor* AuthorityActor, UNiagaraSystem* System,
	FVector Location, FRotator Rotation, FVector Scale, float PlayRate)
{
	if (!IsValid(AuthorityActor) || !AuthorityActor->HasAuthority() || !System || !AuthorityActor->GetWorld()) return nullptr;
	const FTransform Transform(Rotation, Location);
	auto* Burst = AuthorityActor->GetWorld()->SpawnActorDeferred<ANF_BossNiagaraBurst>(StaticClass(), Transform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Burst) return nullptr;
	Burst->NiagaraSystem = System;
	Burst->EffectScale = Scale;
	Burst->EffectPlayRate = FMath::Max(PlayRate, 0.01f);
	Burst->FinishSpawning(Transform);
	return Burst;
}

void ANF_BossNiagaraBurst::BeginPlay()
{
	Super::BeginPlay();
	PlayBurst();
	// The independent world-space Niagara component auto-destroys on completion.
	if (HasAuthority()) SetLifeSpan(3.f);
}

void ANF_BossNiagaraBurst::OnRep_System()
{
	if (HasActorBegunPlay()) PlayBurst();
}

void ANF_BossNiagaraBurst::PlayBurst()
{
	if (bPlayed || !NiagaraSystem || GetNetMode() == NM_DedicatedServer) return;
	bPlayed = true;
	if (UNiagaraComponent* Component = UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, NiagaraSystem,
		GetActorLocation(), GetActorRotation(), EffectScale, true, true, ENCPoolMethod::AutoRelease))
	{
		// Always set it: pooled components are reused by other bursts and would keep an old dilation.
		Component->SetCustomTimeDilation(FMath::Max(EffectPlayRate, 0.01f));
	}
}

void ANF_BossNiagaraBurst::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANF_BossNiagaraBurst, NiagaraSystem, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossNiagaraBurst, EffectScale, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossNiagaraBurst, EffectPlayRate, COND_InitialOnly);
}
