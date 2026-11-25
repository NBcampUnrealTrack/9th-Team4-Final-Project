#include "GamePlay/Combat/Skill/Execution/NF_GravityField.h"
#include "Components/SceneComponent.h"
#include "GamePlay/Combat/Components/NF_GravityFieldComponent.h"
#include "NiagaraComponent.h"
#include "Project_NF.h"

ANF_GravityField::ANF_GravityField()
{
	bReplicates = true;
	bAlwaysRelevant = true;
	SetReplicateMovement(false);
	SetCanBeDamaged(false);
	SetActorEnableCollision(false);
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("FieldRoot")));
	GravityField = CreateDefaultSubobject<UNF_GravityFieldComponent>(TEXT("GravityField"));
	Niagara = CreateDefaultSubobject<UNiagaraComponent>(TEXT("Niagara"));
	Niagara->SetupAttachment(GetRootComponent());
	Niagara->SetAutoActivate(false);
	Niagara->SetAutoDestroy(false);
}

void ANF_GravityField::BeginPlay()
{
	Super::BeginPlay();
	GravityField->OnFieldStarted.AddDynamic(this, &ThisClass::HandleStarted);
	GravityField->OnFieldStopped.AddDynamic(this, &ThisClass::HandleStopped);
	if (HasAuthority() && !GravityField->IsFieldActive() && !GravityField->StartField(GetOwner()))
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[GravityField] Start failed Actor=%s Source=%s"), *GetName(), *GetNameSafe(GetOwner()));
		SetLifeSpan(.1f);
	}

	if (GravityField->IsFieldActive())
	{
		HandleStarted();
	}
}

void ANF_GravityField::HandleStarted()
{
	if (bVisualStarted)
	{
		return;
	}

	bVisualStarted = true;
	if (GetNetMode() != NM_DedicatedServer)
	{
		if (Niagara->GetAsset())
		{
			Niagara->Activate(true);
		}

		FieldVisualStarted();
	}
}

void ANF_GravityField::HandleStopped()
{
	if (bVisualStopped)
	{
		return;
	}

	bVisualStopped = true;
	if (GetNetMode() != NM_DedicatedServer)
	{
		Niagara->Deactivate();
		FieldVisualStopped();
	}

	if (HasAuthority() && !IsActorBeingDestroyed())
	{
		SetLifeSpan(FMath::IsFinite(CleanupDelay) ? FMath::Max(.1f, CleanupDelay) : .5f);
	}
}
