#include "GamePlay/Combat/Skill/Execution/NF_ReconDrone.h"
#include "Project_NF.h"
#include "AbilitySystemComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "GAS/Attributes/NF_DeployableHealthAttribute.h"
#include "GamePlay/Combat/Components/NF_DeployableHealthComponent.h"
#include "GamePlay/Combat/Components/NF_TargetQueryComponent.h"
#include "GamePlay/Combat/Skill/Execution/NF_SonarReveal.h"
#include "GamePlay/Combat/Skill/Execution/NF_TacticalTargeting.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/State/NF_PlayerState.h"
#include "UI/Minimap/NF_MinimapRevealRegistry.h"

ANF_ReconDrone::ANF_ReconDrone()
{
 bReplicates = true; SetReplicateMovement(true);
 Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision")); SetRootComponent(Collision);
 Collision->InitSphereRadius(35.f); Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
 Collision->SetCollisionObjectType(ECC_WorldDynamic); Collision->SetCollisionResponseToAllChannels(ECR_Block);
 Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
 VisualMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("VisualMesh")); VisualMesh->SetupAttachment(Collision);
 VisualMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
 AbilitySystem = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystem"));
 AbilitySystem->SetIsReplicated(true); AbilitySystem->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);
 Health = CreateDefaultSubobject<UNF_DeployableHealthComponent>(TEXT("Health"));
}
UAbilitySystemComponent* ANF_ReconDrone::GetAbilitySystemComponent() const { return AbilitySystem; }
void ANF_ReconDrone::BeginPlay()
{
 Super::BeginPlay(); AbilitySystem->InitAbilityActorInfo(this, this);
 Health->OnHealthDepleted.AddDynamic(this, &ThisClass::HandleDepleted);
}
bool ANF_ReconDrone::HasValidSettings() const
{
 const bool bValid = FMath::IsFinite(DetectionRadius) && DetectionRadius > 0 && FMath::IsFinite(DetectionDepth) && DetectionDepth > 0
  && FMath::IsFinite(ScanInterval) && ScanInterval >= .05f && SilhouetteMaterial && SilhouetteMaterial->GetMaterial()
  && SilhouetteMaterial->GetMaterial()->MaterialDomain == MD_PostProcess && SilhouetteStyle.IsValid();
 if (!bValid)
 {
  const UMaterial* Material = SilhouetteMaterial ? SilhouetteMaterial->GetMaterial() : nullptr;
  UE_LOG(LogProject_NF, Warning, TEXT("[DroneSettings] Invalid Class=%s Radius=%.2f (>0) Depth=%.2f (>0) ScanInterval=%.3f (>=0.05) Material=%s Domain=%d (PostProcess=%d) StyleValid=%d Fill=%.2f Outline=%.2f Width=%.2f Bias=%.2f"),
   *GetClass()->GetPathName(), DetectionRadius, DetectionDepth, ScanInterval, *GetPathNameSafe(SilhouetteMaterial.Get()),
   Material ? static_cast<int32>(Material->MaterialDomain) : -1, static_cast<int32>(MD_PostProcess),
   SilhouetteStyle.IsValid(), SilhouetteStyle.FillOpacity, SilhouetteStyle.OutlineOpacity, SilhouetteStyle.OutlineWidth, SilhouetteStyle.DepthBias);
 }
 return bValid;
}
bool ANF_ReconDrone::InitializeDrone(AActor* Source, APlayerController* Recipient, float Duration)
{
 if (!HasAuthority() || !IsValid(Source) || !IsValid(Recipient) || !HasValidSettings()
  || !FMath::IsFinite(Duration) || Duration <= 0 || Reveal) return false;
 SourceAvatar = Source; SetOwner(Recipient); SetInstigator(Cast<APawn>(Source));
 FActorSpawnParameters Params; Params.Owner = Recipient;
 Reveal = GetWorld()->SpawnActor<ANF_SonarReveal>(Params);
 TArray<TObjectPtr<ACharacter>> Empty;
 if (!Reveal || !Reveal->Initialize(Recipient, Empty, Duration, SilhouetteMaterial, SilhouetteStyle)) return false;
 EndsAt = GetWorld()->GetTimeSeconds() + Duration;
 MinimapRevealSourceId = FGuid::NewGuid();
 SetLifeSpan(Duration); Scan();
 GetWorld()->GetTimerManager().SetTimer(ScanTimer, this, &ThisClass::Scan, ScanInterval, true);
 return true;
}
void ANF_ReconDrone::Scan()
{
 if (!HasAuthority()) return;
 if (!SourceAvatar.IsValid() || SourceAvatar->IsActorBeingDestroyed() || !IsValid(Reveal) || GetWorld()->GetTimeSeconds() >= EndsAt)
 { Destroy(); return; }
 FNF_TargetQuerySettings Settings;
 Settings.Shape.Shape = ENF_AreaDamageShape::Box;
 Settings.Shape.BoxHalfExtent = FVector(DetectionRadius, DetectionRadius, DetectionDepth * .5f);
 Settings.ObjectChannels = {ECC_Pawn}; Settings.bRequireLineOfSight = false;
 const FVector Center = GetActorLocation() - FVector(0, 0, DetectionDepth * .5f);
 TArray<FNF_TargetQueryResult> Results;
 UNF_TargetQueryComponent::Query(GetWorld(), this, SourceAvatar.Get(), FTransform(Center), Settings, FNF_AreaDamageTargetFilter(), Results);
 TArray<TObjectPtr<ACharacter>> Targets;
 for (const auto& Result : Results)
 {
  auto* Target = Cast<ACharacter>(Result.Target);
  if (Target && NFIsTacticalEnemy(SourceAvatar.Get(), Target)
   && FVector::DistSquaredXY(Target->GetActorLocation(), GetActorLocation()) <= FMath::Square(DetectionRadius)
   && Target->GetActorLocation().Z <= GetActorLocation().Z
   && Target->GetActorLocation().Z >= GetActorLocation().Z - DetectionDepth)
  {
   if (bRequireLineOfSight)
   {
    FHitResult Obstacle; FCollisionQueryParams Params(SCENE_QUERY_STAT(NF_DroneScan), false, this);
    Params.AddIgnoredActor(SourceAvatar.Get());
    if (GetWorld()->LineTraceSingleByChannel(Obstacle, GetActorLocation(), Target->GetActorLocation(), ECC_Visibility, Params)
     && Obstacle.GetActor() != Target) continue;
   }
   Targets.AddUnique(Target);
  }
 }
 Reveal->UpdateTargets(Targets);
 UpdateMinimapTargets(Targets);
}

void ANF_ReconDrone::UpdateMinimapTargets(const TArray<TObjectPtr<ACharacter>>& Targets)
{
 if (!HasAuthority() || !GetWorld()) return;
 const auto* SourcePawn = Cast<APawn>(SourceAvatar.Get());
 const auto* SourceState = SourcePawn ? SourcePawn->GetPlayerState<ANF_PlayerState>() : nullptr;
 const float Remaining = static_cast<float>(EndsAt - GetWorld()->GetTimeSeconds());
 if (!IsValid(SourceState) || SourceState->NF_TeamID < 1 || !MinimapRevealSourceId.IsValid() || Remaining <= 0.f)
 {
  ClearMinimapTargets(); return;
 }
 TArray<AActor*> PlayerTargets;
 for (ACharacter* Target : Targets)
 {
  const auto* State = IsValid(Target) ? Target->GetPlayerState<ANF_PlayerState>() : nullptr;
  if (IsValid(State) && State->NF_TeamID >= 1 && State->NF_TeamID != SourceState->NF_TeamID)
  {
   PlayerTargets.AddUnique(Target);
  }
 }
 TArray<TWeakObjectPtr<UNF_MinimapRevealRegistry>> CurrentRecipients;
 const float Lifetime = FMath::Min(Remaining, FMath::Max(ScanInterval * 3.f, 0.6f));
 // Reuse owner-only minimap snapshots. Enemy controllers never receive drone positions.
 for (auto It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
 {
  auto* Controller = Cast<ANF_PlayerController>(It->Get());
  if (!IsValid(Controller)) continue;
  const auto* State = Controller->GetPlayerState<ANF_PlayerState>();
  if (!State)
  {
   APawn* Pawn = Controller->GetPawn();
   State = IsValid(Pawn) ? Pawn->GetPlayerState<ANF_PlayerState>() : nullptr;
  }
  if (!IsValid(State) || State->NF_TeamID != SourceState->NF_TeamID) continue;
  auto* Registry = Controller->GetMinimapRevealRegistry();
  if (!IsValid(Registry)) continue;
  Registry->UpdateRevealSource(MinimapRevealSourceId, PlayerTargets, ENF_MinimapRevealKind::Drone, Lifetime);
  CurrentRecipients.Add(Registry);
 }
 // Also handles recipients changing teams or a player switching controllers.
 for (const auto& Previous : MinimapRecipients)
 {
  if (Previous.IsValid() && !CurrentRecipients.Contains(Previous))
  {
   Previous->RemoveRevealSource(MinimapRevealSourceId);
  }
 }
 MinimapRecipients = MoveTemp(CurrentRecipients);
}

void ANF_ReconDrone::ClearMinimapTargets()
{
 if (!HasAuthority()) return;
 for (const auto& Registry : MinimapRecipients)
 {
  if (Registry.IsValid()) Registry->RemoveRevealSource(MinimapRevealSourceId);
 }
 MinimapRecipients.Reset();
}
float ANF_ReconDrone::TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer)
{
 AActor* Attacker = EventInstigator ? EventInstigator->GetPawn() : Causer;
 if (!HasAuthority() || !bDestructible || !FMath::IsFinite(Damage) || Damage <= 0
  || !SourceAvatar.IsValid() || !NFIsTacticalEnemy(SourceAvatar.Get(), Attacker)) return 0.f;
 const float Applied = FMath::Min(Damage, Health->GetHealth());
 AbilitySystem->SetNumericAttributeBase(UNF_DeployableHealthAttribute::GetHealthAttribute(), Health->GetHealth() - Applied);
 return Applied;
}
void ANF_ReconDrone::HandleDepleted() { if (HasAuthority() && bDestructible) Destroy(); }
void ANF_ReconDrone::EndPlay(EEndPlayReason::Type Reason)
{
 GetWorld()->GetTimerManager().ClearTimer(ScanTimer);
 ClearMinimapTargets();
 if (HasAuthority() && IsValid(Reveal)) Reveal->StopReveal();
 Super::EndPlay(Reason);
}
