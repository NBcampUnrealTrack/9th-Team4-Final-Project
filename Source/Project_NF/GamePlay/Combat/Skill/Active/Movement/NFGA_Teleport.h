#pragma once

#include "CoreMinimal.h"
#include "GamePlay/Combat/Skill/Active/NFGA_ActiveSkillBase.h"
#include "NFGA_Teleport.generated.h"

class ACharacter;

// DA가 지정한 마우스 확정 또는 즉시 실행 → 선택적 시전 대기 → 서버 순간이동.
UCLASS(Blueprintable)
class PROJECT_NF_API UNFGA_Teleport : public UNFGA_ActiveSkillBase
{
	GENERATED_BODY()
public:
	UNFGA_Teleport();
	virtual bool ShouldActivateOnSecondPress() const override { return false; }
	virtual bool ShouldActivateOnInputRelease() const override { return false; }
	virtual bool ShouldEndOnInputRelease() const override { return false; }
	virtual bool CanActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		const FGameplayTagContainer* SourceTags = nullptr, const FGameplayTagContainer* TargetTags = nullptr,
		FGameplayTagContainer* OptionalRelevantTags = nullptr) const override;
	virtual bool GetSkillPreviewData_Implementation(AActor* SourceAvatar, FNF_SkillPreviewData& OutData) const override;
	virtual bool BuildConfirmedTargetData_Implementation(FGameplayAbilityTargetDataHandle& OutData) const override;
	virtual bool ValidateConfirmedTargetData_Implementation(const FGameplayAbilityTargetDataHandle& Data) const override;
	// 로컬 미리보기와 서버 판정이 같은 도착 공간 검사를 사용한다.
	UFUNCTION(BlueprintPure, Category = "NF|Teleport")
	bool GetTeleportPreview(FVector& GroundLocation, FVector& ArrivalLocation) const;
protected:
	virtual void ActivateAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual void EndAbility(FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo,
		FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled) override;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Teleport", meta = (ClampMin = "100.0", Units = "cm"))
	float TeleportRange = 1500.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Teleport", meta = (ClampMin = "100.0", Units = "cm"))
	float GroundSearchDepth = 3000.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Teleport", meta = (ClampMin = "1.0", Units = "cm"))
	float FloorClearance = 3.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Teleport", meta = (ClampMin = "1.0", Units = "cm"))
	float PreviewRadius = 50.f;
private:
	friend class FNF_TeleportTest;
	bool HasValidTeleportSettings() const;
	bool ResolveArrival(ACharacter* Character, const FVector& Ground, FVector& Arrival) const;
	void ExecuteTeleport();
	FTimerHandle TeleportCastTimer;
	TWeakObjectPtr<ACharacter> CastingCharacter;
};
