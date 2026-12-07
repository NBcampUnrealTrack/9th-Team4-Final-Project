#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UI/Data/Enum/NF_BuffStatusTypes.h"
#include "NF_BuffStatusComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FNF_BuffStatusesChanged);

// 서버가 상태를 수집하고 소유 클라이언트에 전달한다. UI는 GA/GE를 직접 읽지 않는다.
UCLASS(ClassGroup = (NF), meta = (BlueprintSpawnableComponent))
class PROJECT_NF_API UNF_BuffStatusComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UNF_BuffStatusComponent();
	static UNF_BuffStatusComponent* EnsureForActor(AActor* Actor);

	UFUNCTION(BlueprintPure, Category = "NF|Buff Status")
	static UNF_BuffStatusComponent* FindBuffStatusComponent(AActor* Actor);
	UFUNCTION(BlueprintPure, Category = "NF|Buff Status")
	TArray<FNF_BuffStatusEntry> GetBuffStatuses() const;
	UFUNCTION(BlueprintPure, Category = "NF|Buff Status")
	bool GetBuffStatus(FGameplayTag EffectTag, FNF_BuffStatusEntry& Status) const;
	UFUNCTION(BlueprintPure, Category = "NF|Buff Status")
	float GetRemainingTime(const FNF_BuffStatusEntry& Status) const;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Buff Status")
	void RefreshStatuses();
	UPROPERTY(BlueprintAssignable, Category = "NF|Buff Status")
	FNF_BuffStatusesChanged OnBuffStatusesChanged;

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

protected:
	virtual void BeginPlay() override;
	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* TickFunction) override;

private:
	friend class FNF_BuffStatusTest;
	double GetServerTime() const;
	static void MergeStatus(TArray<FNF_BuffStatusEntry>& Entries, const FNF_BuffStatusEntry& Entry);
	UFUNCTION() void OnRep_Statuses();

	UPROPERTY(ReplicatedUsing = OnRep_Statuses) TArray<FNF_BuffStatusEntry> Statuses;
};
