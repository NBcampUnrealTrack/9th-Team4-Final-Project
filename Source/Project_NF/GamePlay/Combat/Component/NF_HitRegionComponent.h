#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/HitResult.h"
#include "GameplayTagContainer.h"
#include "NF_HitRegionComponent.generated.h"

class UNF_HitRegionDataAsset;
class USkeletalMeshComponent;
struct FGameplayEffectSpec;

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_HitRegionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_HitRegionComponent();

	// 미지정 시 기존 Armor Config의 본/메시 설정과 기본 배율(머리 2배)을 사용한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Hit Region")
	TObjectPtr<UNF_HitRegionDataAsset> HitRegionData;

	UFUNCTION(BlueprintPure, Category = "Hit Region")
	FGameplayTag ResolveHitRegion(const FHitResult& Hit) const;

	float GetDamageMultiplier(const FGameplayEffectSpec& Spec) const;
	void ConfigureProjectileCollision();

protected:
	virtual void BeginPlay() override;

private:
	USkeletalMeshComponent* GetHitMesh() const;
};
