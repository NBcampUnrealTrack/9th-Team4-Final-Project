#include "Monster/NF_EliteAuraTransfer.h"

#include "Components/SceneComponent.h"
#include "GameFramework/Pawn.h"
#include "NiagaraComponent.h"
#include "NiagaraSystem.h"

namespace
{
	constexpr float GatherDuration = 0.12f;
	constexpr float TravelDuration = 0.45f;
	constexpr float FadeDuration = 0.20f;
	constexpr float CoreScale = 0.28f;
	const FName FadeParameterName(TEXT("User.Fade"));
	const FName BrightnessParameterName(TEXT("User.Brightness"));
}

ANF_EliteAuraTransfer::ANF_EliteAuraTransfer()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	PrimaryActorTick.TickGroup = TG_PostPhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("AuraTransferRoot")));
	NiagaraComponent = CreateDefaultSubobject<UNiagaraComponent>(TEXT("AuraTransferVfx"));
	NiagaraComponent->SetupAttachment(GetRootComponent());
	NiagaraComponent->SetAutoActivate(false);
}

void ANF_EliteAuraTransfer::StartTransfer(APawn& Target, UNiagaraSystem& System)
{
	TargetPawn = &Target;
	StartLocation = GetActorLocation();
	NiagaraComponent->SetAsset(&System);
	for (const FName Name : { FadeParameterName, BrightnessParameterName })
	{
		const FNiagaraVariableBase Parameter(FNiagaraTypeDefinition::GetFloatDef(), Name);
		const TOptional<float> DefaultValue = System.GetExposedParameters().GetParameterOptionalValue<float>(Parameter);
		if (DefaultValue.IsSet())
		{
			FadeParameter = Name;
			InitialFadeValue = DefaultValue.GetValue();
			break;
		}
	}

	NiagaraComponent->Activate(true);
	SetActorTickEnabled(true);
}

void ANF_EliteAuraTransfer::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	ElapsedSeconds += DeltaSeconds;
	const APawn* Target = TargetPawn.Get();
	constexpr float ArrivalTime = GatherDuration + TravelDuration;
	if (!IsValid(Target) || ElapsedSeconds >= ArrivalTime + FadeDuration)
	{
		Destroy();
		return;
	}

	const float GatherAlpha = FMath::SmoothStep(0.0f, GatherDuration, ElapsedSeconds);
	const float TravelAlpha = FMath::SmoothStep(GatherDuration, ArrivalTime, ElapsedSeconds);
	const float Visibility = 1.0f - FMath::SmoothStep(ArrivalTime, ArrivalTime + FadeDuration, ElapsedSeconds);
	if (TravelAlpha > 0.0f)
	{
		SetActorLocation(FMath::Lerp(StartLocation, Target->GetActorLocation(), TravelAlpha));
	}
	SetActorScale3D(FVector(FMath::Lerp(1.0f, CoreScale, GatherAlpha) * Visibility));
	if (!FadeParameter.IsNone() && ElapsedSeconds >= ArrivalTime)
	{
		NiagaraComponent->SetVariableFloat(FadeParameter, InitialFadeValue * Visibility);
	}
}
