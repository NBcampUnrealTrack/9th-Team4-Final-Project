#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "GameplayEffectTypes.h"
#include "NF_BuildGEComponent.generated.h"

class UAbilitySystemComponent;
class UGameplayEffect;

struct FNF_BuildGEApplyRecord
{
	TWeakObjectPtr<UAbilitySystemComponent> AppliedASC;
	TArray<FActiveGameplayEffectHandle> EffectHandles;
};

UCLASS(ClassGroup=(Custom), meta=(BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_BuildGEComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_BuildGEComponent();
	
	static bool ValidateEquippedEffects(const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses,
		int32 AbilityLevel, FString& OutError);
	
	bool ApplyEquippedEffects(UAbilitySystemComponent* TargetASC, 
		const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses, int32 AbilityLevel,
		UObject* SourceObject, FGuid& OutApplyId, FString& OutError);
	
	bool RemoveEquippedEffects(const FGuid& ApplyId);

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	
private:
	static bool ValidateTargetAttributes(
	   const UAbilitySystemComponent* TargetASC,
	   const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses,
	   FString& OutError);
	
	static bool RemoveEffectHandles(UAbilitySystemComponent* TargetASC,
		TArray<FActiveGameplayEffectHandle>& EffectHandles);
	
	TMap<FGuid, FNF_BuildGEApplyRecord> AppliedEffects;
};
