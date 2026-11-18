#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AbilitySystemInterface.h"
#include "UI/Sonar/NF_SilhouetteView.h"
#include "NF_ReconDrone.generated.h"
class USphereComponent;
class UStaticMeshComponent;
class UNF_DeployableHealthComponent;
class ANF_SonarReveal;
class APlayerController;

UCLASS(Blueprintable)
class PROJECT_NF_API ANF_ReconDrone : public AActor, public IAbilitySystemInterface
{
 GENERATED_BODY()
public:
 ANF_ReconDrone();
 virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;
 bool InitializeDrone(AActor* Source, APlayerController* Recipient, float Duration);
 bool HasValidSettings() const;
 virtual float TakeDamage(float Damage, const FDamageEvent& Event, AController* EventInstigator, AActor* Causer) override;
protected:
 virtual void BeginPlay() override;
 virtual void EndPlay(EEndPlayReason::Type Reason) override;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<USphereComponent> Collision;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UStaticMeshComponent> VisualMesh;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UAbilitySystemComponent> AbilitySystem;
 UPROPERTY(VisibleAnywhere, BlueprintReadOnly) TObjectPtr<UNF_DeployableHealthComponent> Health;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone", meta=(ClampMin="1", Units="cm")) float DetectionRadius = 1500.f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone", meta=(ClampMin="1", Units="cm")) float DetectionDepth = 2000.f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone", meta=(ClampMin="0.05", Units="s")) float ScanInterval = 0.2f;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone") bool bDestructible = true;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone") bool bRequireLineOfSight = false;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone|Silhouette") TObjectPtr<UMaterialInterface> SilhouetteMaterial;
 UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Drone|Silhouette") FNF_SilhouetteStyle SilhouetteStyle;
private:
 friend class FNF_TacticalSkillTest;
 void Scan();
 UFUNCTION() void HandleDepleted();
 TWeakObjectPtr<AActor> SourceAvatar;
 UPROPERTY(Transient) TObjectPtr<ANF_SonarReveal> Reveal;
 FTimerHandle ScanTimer;
 double EndsAt = 0;
};
