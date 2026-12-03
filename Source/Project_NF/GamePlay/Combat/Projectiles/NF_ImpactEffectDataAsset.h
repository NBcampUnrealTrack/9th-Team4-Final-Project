#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Engine/EngineTypes.h"
#include "NF_ImpactEffectDataAsset.generated.h"

USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_ImpactEffectData
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<class UParticleSystem> Particle = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<class USoundBase> Sound = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector ParticleScale = FVector::OneVector;

	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<class UMaterialInterface> DecalMaterial = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01"))
	FVector DecalSize = FVector(5.f, 10.f, 10.f);

	UPROPERTY(EditAnywhere, BlueprintReadOnly, meta=(ClampMin="0.01", Units="s"))
	float DecalLifeSpan = 10.f;
};

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ImpactEffectDataAsset : public UDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Impact")
	FNF_ImpactEffectData DefaultEffect;

	// 등록된 표면은 항목 전체를 사용한다. 비어 있는 개별 효과는 재생하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="Impact")
	TMap<TEnumAsByte<EPhysicalSurface>, FNF_ImpactEffectData> SurfaceEffects;

	const FNF_ImpactEffectData& GetEffect(EPhysicalSurface SurfaceType) const
	{
		if (const FNF_ImpactEffectData* Effect = SurfaceEffects.Find(SurfaceType))
		{
			return *Effect;
		}
		return DefaultEffect;
	}
};
