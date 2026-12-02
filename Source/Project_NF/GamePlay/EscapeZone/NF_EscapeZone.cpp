#include "GamePlay/EscapeZone/NF_EscapeZone.h"

#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Core/NF_GameMode.h"
#include "Data/DataAsset/NF_GameModeDataAsset.h"
#if WITH_EDITOR
#include "GameFramework/WorldSettings.h"
#include "GameMapsSettings.h"
#include "UObject/UObjectGlobals.h"
#include "UObject/UnrealType.h"
#endif
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Net/UnrealNetwork.h"
#include "Player/State/NF_PlayerState.h"

ANF_EscapeZone::ANF_EscapeZone()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	
	TObjectPtr<USceneComponent> Scene = CreateDefaultSubobject<USceneComponent>(TEXT("RootScene"));
	SetRootComponent(Scene);
	
	EscapeRange = CreateDefaultSubobject<USphereComponent>(TEXT("EscapeRange"));
	EscapeRange->SetupAttachment(Scene);
	EscapeRange->InitSphereRadius(ZoneRadius);
	EscapeRange->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	EscapeRange->SetCollisionResponseToAllChannels(ECR_Ignore);
	EscapeRange->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	EscapeRange->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
	EscapeRange->SetGenerateOverlapEvents(true);
	EscapeRange->OnComponentEndOverlap.AddDynamic(this, &ThisClass::HandleRangeEndOverlap);

	RangeIndicator = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("RangeIndicator"));
	RangeIndicator->SetupAttachment(EscapeRange);
	RangeIndicator->SetRelativeLocation(FVector(0.0f, 0.0f, 1.0f));
	RangeIndicator->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	RangeIndicator->SetGenerateOverlapEvents(false);
	RangeIndicator->SetCanEverAffectNavigation(false);
	RangeIndicator->SetCastShadow(false);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> Cylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	if (Cylinder.Succeeded())
	{
		RangeIndicator->SetStaticMesh(Cylinder.Object);
	}
	// 엔진 실린더의 원본 지름과 높이는 각각 100cm다.
	RangeIndicator->SetRelativeScale3D(FVector(ZoneRadius / 50.0f, ZoneRadius / 50.0f, 0.01f));
	
	NF_InteractionPopUpComponent = CreateDefaultSubobject<UNF_InteractionPopUpComponent>(TEXT("NF_InteractionPopUpComponent"));
	NF_InteractionPopUpComponent->SetupAttachment(Scene);
}

void ANF_EscapeZone::BeginPlay()
{
	if (HasAuthority())
	{
		const ANF_GameMode* Mode = GetWorld()->GetAuthGameMode<ANF_GameMode>();
		if (Mode && IsValid(Mode->GetGameModeDataAsset()))
		{
			ZoneRadius = FMath::Max(1.0f, Mode->GetGameModeDataAsset()->EscapeZoneRadius);
		}
	}
	ApplyZoneRadius(ZoneRadius);
	Super::BeginPlay();
}

#if WITH_EDITOR
void ANF_EscapeZone::PostRegisterAllComponents()
{
	Super::PostRegisterAllComponents();
	if (!GetWorld() || GetWorld()->WorldType != EWorldType::Editor || IsTemplate()) return;

	if (!FCoreUObjectDelegates::OnObjectPropertyChanged.IsBoundToObject(this))
	{
		FCoreUObjectDelegates::OnObjectPropertyChanged.AddUObject(this, &ThisClass::HandleEditorPropertyChanged);
	}
	RefreshEditorRadius();
}

void ANF_EscapeZone::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	RefreshEditorRadius();
}

void ANF_EscapeZone::RefreshEditorRadius()
{
	UWorld* World = GetWorld();
	if (!World || World->WorldType != EWorldType::Editor || !World->GetWorldSettings()) return;

	UClass* ModeClass = World->GetWorldSettings()->DefaultGameMode.Get();
	if (!ModeClass)
	{
		ModeClass = FSoftClassPath(UGameMapsSettings::GetGlobalDefaultGameMode()).TryLoadClass<AGameModeBase>();
	}
	PreviewSettings.Reset();
	if (!ModeClass) return;
	const ANF_GameMode* Mode = Cast<ANF_GameMode>(ModeClass->GetDefaultObject());
	if (!Mode) return;
	PreviewSettings = Mode->GetGameModeDataAsset();
	if (PreviewSettings.IsValid())
	{
		ApplyZoneRadius(FMath::Max(1.0f, PreviewSettings->EscapeZoneRadius));
	}
}

void ANF_EscapeZone::HandleEditorPropertyChanged(UObject* Object, FPropertyChangedEvent& Event)
{
	if (Object == PreviewSettings.Get() && Object &&
		Event.GetPropertyName() == GET_MEMBER_NAME_CHECKED(UNF_GameModeDataAsset, EscapeZoneRadius))
	{
		ApplyZoneRadius(FMath::Max(1.0f, PreviewSettings->EscapeZoneRadius));
	}
}
#endif

void ANF_EscapeZone::AuthoritySetZoneRadius(float NewRadius)
{
	if (!HasAuthority() || !FMath::IsFinite(NewRadius)) return;
	ZoneRadius = FMath::Max(1.0f, NewRadius);
	ApplyZoneRadius(ZoneRadius);
}

void ANF_EscapeZone::OnRep_ZoneRadius()
{
	ApplyZoneRadius(ZoneRadius);
}

void ANF_EscapeZone::ApplyZoneRadius(float Radius)
{
	EscapeRange->SetWorldScale3D(FVector::OneVector);
	EscapeRange->SetSphereRadius(Radius);
	const UStaticMesh* Mesh = RangeIndicator->GetStaticMesh();
	if (!Mesh) return;
	const FVector Extent = Mesh->GetBounds().BoxExtent;
	if (Extent.X <= UE_SMALL_NUMBER || Extent.Y <= UE_SMALL_NUMBER) return;
	double HeightScale = Radius / Extent.X;
	if (Mesh == GetDefault<ANF_EscapeZone>()->RangeIndicator->GetStaticMesh())
	{
		HeightScale = 0.01;
	}
	RangeIndicator->SetWorldScale3D(FVector(Radius / Extent.X, Radius / Extent.Y, HeightScale));
}

void ANF_EscapeZone::NF_Interaction(const APlayerController* InteractedController)
{
	UE_LOG(LogTemp, Warning, TEXT("[Escape] Interaction Zone=%s Controller=%s Authority=%d"),
		*GetNameSafe(this), *GetNameSafe(InteractedController), HasAuthority());
	if (!HasAuthority() || !IsValid(InteractedController) || InteractedController->GetWorld() != GetWorld())
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] Rejected: InvalidAuthorityOrControllerWorld"));
		return;
	}

	ANF_GameMode* GameMode = GetWorld()->GetAuthGameMode<ANF_GameMode>();
	ANF_PlayerState* Requester = InteractedController->GetPlayerState<ANF_PlayerState>();

	if (IsValid(GameMode) && IsValid(Requester))
	{
		const bool bStarted = GameMode->RequestEscape(this, Requester);
		UE_LOG(LogTemp, Warning, TEXT("[Escape] RequestResult Started=%d Requester=%s"), bStarted, *GetNameSafe(Requester));
	}
	else
	{
		UE_LOG(LogTemp, Warning, TEXT("[Escape] Rejected: MissingGameModeOrPlayerState GameMode=%s Requester=%s"),
			*GetNameSafe(GameMode), *GetNameSafe(Requester));
	}
}

bool ANF_EscapeZone::ContainsPawn(const APawn* Pawn) const
{
	if (!IsValid(Pawn) || Pawn->GetWorld() != GetWorld()) return false;

	const float Radius = EscapeRange->GetScaledSphereRadius();
	return FVector::DistSquared(EscapeRange->GetComponentLocation(), Pawn->GetActorLocation()) <= FMath::Square(Radius);
}

float ANF_EscapeZone::GetTeamEscapeDuration() const
{
	if (!FMath::IsFinite(TeamEscapeDuration)) return 10.0f;
	return FMath::Max(0.1f, TeamEscapeDuration);
}

float ANF_EscapeZone::GetSoloEscapeDuration() const
{
	if (!FMath::IsFinite(SoloEscapeDuration)) return 20.0f;
	return FMath::Max(0.1f, SoloEscapeDuration);
}

FNF_EscapeProgress ANF_EscapeZone::GetEscapeProgress() const
{
	return EscapeProgress;
}

void ANF_EscapeZone::AuthoritySetProgress(const FNF_EscapeProgress& NewProgress)
{
	if (!HasAuthority()) return;

	EscapeProgress = NewProgress;
	ForceNetUpdate();
}

void ANF_EscapeZone::OnRep_EscapeProgress()
{
	OnEscapeProgressChanged(EscapeProgress);
}

void ANF_EscapeZone::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ANF_EscapeZone, EscapeProgress);
	DOREPLIFETIME(ANF_EscapeZone, ZoneRadius);
}

void ANF_EscapeZone::HandleRangeEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (!HasAuthority()) return;

	APawn* Pawn = Cast<APawn>(OtherActor);
	if (!IsValid(Pawn) || ContainsPawn(Pawn)) return;

	if (ANF_GameMode* GameMode = GetWorld()->GetAuthGameMode<ANF_GameMode>())
	{
		GameMode->NotifyEscapeRangeExited(this, Pawn->GetPlayerState<ANF_PlayerState>());
	}
}
