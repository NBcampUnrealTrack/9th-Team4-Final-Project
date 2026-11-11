#include "GamePlay/Combat/GameplayCue/NF_BossLineExplosionChain.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "TimerManager.h"

ANF_BossLineExplosionChain::ANF_BossLineExplosionChain()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ANF_BossLineExplosionChain* ANF_BossLineExplosionChain::SpawnChain(AActor* AuthorityActor,
	const FNF_BossLineChainParams& Params)
{
	if (!IsValid(AuthorityActor) || !AuthorityActor->HasAuthority() || !Params.System || !AuthorityActor->GetWorld())
	{
		return nullptr;
	}
	const FTransform Transform(FRotator::ZeroRotator, Params.Start);
	auto* Chain = AuthorityActor->GetWorld()->SpawnActorDeferred<ANF_BossLineExplosionChain>(StaticClass(), Transform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Chain) return nullptr;
	Chain->ChainParams = Params;
	Chain->FinishSpawning(Transform);
	return Chain;
}

int32 ANF_BossLineExplosionChain::GetPointCount() const
{
	const float Length = FVector::Dist2D(ChainParams.Start, ChainParams.End);
	return FMath::Clamp(FMath::FloorToInt(Length / FMath::Max(ChainParams.Spacing, 10.0f)) + 1, 1, 200);
}

void ANF_BossLineExplosionChain::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		// Keep the relay alive long enough for clients to receive it and finish the chain.
		SetLifeSpan(GetPointCount() * FMath::Max(ChainParams.Interval, 0.0f) + 3.0f);
	}
	StartChain();
}

void ANF_BossLineExplosionChain::OnRep_ChainParams()
{
	if (HasActorBegunPlay()) StartChain();
}

void ANF_BossLineExplosionChain::StartChain()
{
	if (bStarted || !ChainParams.System || GetNetMode() == NM_DedicatedServer || !GetWorld()) return;
	bStarted = true;
	NextIndex = 0;
	PointCount = GetPointCount();
	PlayNext();
}

void ANF_BossLineExplosionChain::PlayNext()
{
	UWorld* World = GetWorld();
	if (!World || NextIndex >= PointCount) return;

	const float Alpha = PointCount > 1 ? static_cast<float>(NextIndex) / (PointCount - 1) : 0.0f;
	FVector Location = FMath::Lerp(FVector(ChainParams.Start), FVector(ChainParams.End), Alpha);
	if (ChainParams.bSnapToGround)
	{
		FHitResult Hit;
		FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(NFBossLineChainGround), false, this);
		if (World->LineTraceSingleByObjectType(Hit, Location + FVector(0.0f, 0.0f, 300.0f),
			Location - FVector(0.0f, 0.0f, 1000.0f), FCollisionObjectQueryParams(ECC_WorldStatic), QueryParams))
		{
			Location = Hit.ImpactPoint;
		}
	}
	Location.Z += ChainParams.ZOffset;
	const FRotator Facing(0.0f, (FVector(ChainParams.End) - FVector(ChainParams.Start)).Rotation().Yaw, 0.0f);
	UNiagaraFunctionLibrary::SpawnSystemAtLocation(this, ChainParams.System, Location, Facing,
		ChainParams.Scale, true, true, ENCPoolMethod::AutoRelease);

	++NextIndex;
	if (NextIndex >= PointCount) return;
	if (ChainParams.Interval <= 0.0f)
	{
		PlayNext();
		return;
	}
	World->GetTimerManager().SetTimer(ChainTimer, this, &ANF_BossLineExplosionChain::PlayNext,
		ChainParams.Interval, false);
}

void ANF_BossLineExplosionChain::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UWorld* World = GetWorld()) World->GetTimerManager().ClearTimer(ChainTimer);
	Super::EndPlay(EndPlayReason);
}

void ANF_BossLineExplosionChain::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANF_BossLineExplosionChain, ChainParams, COND_InitialOnly);
}
