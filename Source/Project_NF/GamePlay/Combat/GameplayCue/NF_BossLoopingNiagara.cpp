#include "GamePlay/Combat/GameplayCue/NF_BossLoopingNiagara.h"

#include "Components/SceneComponent.h"
#include "Engine/World.h"
#include "Net/UnrealNetwork.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"

ANF_BossLoopingNiagara::ANF_BossLoopingNiagara()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
}

ANF_BossLoopingNiagara* ANF_BossLoopingNiagara::SpawnEffect(AActor* AuthorityActor, UNiagaraSystem* System,
	const FVector Location, const FRotator Rotation, const FVector Scale, const FName RadiusParameterName,
	const float Radius, const float PlayRate)
{
	if (!IsValid(AuthorityActor) || !AuthorityActor->HasAuthority() || !System || !AuthorityActor->GetWorld())
	{
		return nullptr;
	}
	const FTransform Transform(Rotation, Location);
	auto* Effect = AuthorityActor->GetWorld()->SpawnActorDeferred<ANF_BossLoopingNiagara>(StaticClass(), Transform,
		nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Effect) return nullptr;
	Effect->NiagaraSystem = System;
	Effect->EffectScale = Scale;
	Effect->RadiusParameter = RadiusParameterName;
	Effect->EffectRadius = Radius;
	Effect->EffectPlayRate = FMath::Max(PlayRate, 0.01f);
	Effect->FinishSpawning(Transform);
	return Effect;
}

void ANF_BossLoopingNiagara::StopEffect()
{
	if (HasAuthority()) Destroy();
}

void ANF_BossLoopingNiagara::BeginPlay()
{
	Super::BeginPlay();
	StartEffect();
}

void ANF_BossLoopingNiagara::OnRep_System()
{
	if (HasActorBegunPlay()) StartEffect();
}

void ANF_BossLoopingNiagara::StartEffect()
{
	if (SpawnedComponent || !NiagaraSystem || GetNetMode() == NM_DedicatedServer) return;
	// Attached and not auto-destroyed: the component lives exactly as long as this actor.
	SpawnedComponent = UNiagaraFunctionLibrary::SpawnSystemAttached(NiagaraSystem, GetRootComponent(), NAME_None,
		FVector::ZeroVector, FRotator::ZeroRotator, EAttachLocation::KeepRelativeOffset, false, false,
		ENCPoolMethod::None);
	if (!SpawnedComponent) return;
	SpawnedComponent->SetRelativeScale3D(EffectScale);
	SpawnedComponent->SetCustomTimeDilation(FMath::Max(EffectPlayRate, 0.01f));
	if (!RadiusParameter.IsNone())
	{
		SpawnedComponent->SetVariableFloat(RadiusParameter, EffectRadius);
	}
	SpawnedComponent->Activate(true);
}

void ANF_BossLoopingNiagara::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (SpawnedComponent)
	{
		SpawnedComponent->DestroyComponent();
		SpawnedComponent = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

void ANF_BossLoopingNiagara::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME_CONDITION(ANF_BossLoopingNiagara, NiagaraSystem, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLoopingNiagara, EffectScale, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLoopingNiagara, RadiusParameter, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLoopingNiagara, EffectRadius, COND_InitialOnly);
	DOREPLIFETIME_CONDITION(ANF_BossLoopingNiagara, EffectPlayRate, COND_InitialOnly);
}
