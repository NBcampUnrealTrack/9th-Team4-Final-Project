#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GamePlay/BuildSystem/Data/NF_BuildItemSourceDataAsset.h"
#include "GamePlay/Combat/Skill/NF_SkillTypes.h"
#include "GamePlay/Combat/Skill/Preview/NF_SkillPreviewData.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillVisualSettings.h"
#include "GamePlay/Combat/Skill/Data/NF_SkillSoundSettings.h"
#include "GameplayAbilitySpec.h"
#include "NF_SkillDataAsset.generated.h"

class UNFGA_SkillBase;
class UTexture2D;
class UAbilitySystemComponent;
class ANF_SkillPreviewActor;
class ANF_SkillExecutionActor;
class UGameplayEffect;
class UNiagaraSystem;

USTRUCT(BlueprintType)
struct PROJECT_NF_API FNF_SkillChargeVisualSettings
{
	GENERATED_BODY()
	// Niagara와 별도로 실행할 차징 BP. SkillVisualActor를 부모로 사용한다.
	// InstantDuration 대신 실제 CastTime을 사용하며 차징 취소/종료는 GA가 관리한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FNF_SkillVisualSettings ActorVisualSettings;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	TObjectPtr<UNiagaraSystem> NiagaraSystem = nullptr;
	// 비우면 ASC의 애니메이션 메시, 없으면 액터 루트에 부착한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName MeshName = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FName SocketName = NAME_None;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector LocationOffset = FVector::ZeroVector;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FRotator RotationOffset = FRotator::ZeroRotator;
	UPROPERTY(EditAnywhere, BlueprintReadOnly)
	FVector Scale = FVector::OneVector;
};

// @Owner: 이정준 (구현: Codex) | 2026-10-26
// 공통 설정의 유일한 원본. GA는 이 정의를 직접 조회한다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_SkillDataAsset : public UNF_BuildItemSourceDataAsset
{
	GENERATED_BODY()
public:
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NF|Skill|Definition")
	ENF_SkillType SkillType = ENF_SkillType::Active;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Definition")
	ENF_SkillActivationMethod SkillActivationMethod = ENF_SkillActivationMethod::Input;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Source", meta = (ToolTip = "이 항목으로 장착할 스킬 GA입니다. 타입, 코스트와 실행 설정은 이 정의가 소유합니다."))
	TSubclassOf<UNFGA_SkillBase> AbilityClass;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Source", meta = (ClampMin = "1", ToolTip = "빌드에서 스킬 GA를 부여할 때 사용할 어빌리티 레벨입니다."))
	int32 AbilityLevel = 1;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Display", meta = (ToolTip = "이 스킬 항목의 원본 아이콘입니다. 미지정(None)을 허용하며 대체 이미지나 숨김 처리는 UI에서 담당합니다."))
	TObjectPtr<UTexture2D> Icon = nullptr;

	UFUNCTION(BlueprintPure, Category = "NF|Skill|Display")
	UTexture2D* GetSkillIcon() const { return Icon.Get(); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Display", meta = (MultiLine = true))
	FText Description;

	virtual FText GetBuildItemDescription() const override { return Description; }
	virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const override;
	virtual UTexture2D* GetBuildItemIcon() const override { return Icon.Get(); }

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Definition")
	ENF_SkillCategory SkillCategory = ENF_SkillCategory::Utility;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Definition", meta = (ClampMin = "0"))
	int32 BuildCost = 0;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|State Restrictions")
	TArray<FNF_SkillStateRule> StateRules;
	// 기존 DA는 꺼진 상태를 유지해 구형 GA의 CooldownGameplayEffectClass와 호환한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Cooldown")
	bool bUseSharedCooldown = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Cooldown", meta = (ClampMin = "0.0", Units = "s", EditCondition = "bUseSharedCooldown"))
	float CooldownDuration = 0.f;
	// Cooldown.Skill 자체가 아닌, 스킬을 구분하는 하위 태그를 지정한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Cooldown", meta = (Categories = "Cooldown.Skill", EditCondition = "bUseSharedCooldown"))
	FGameplayTag CooldownTag;
	bool HasValidCooldownSettings() const;
	// 기존 GA의 고정 시간/단일 스킬 태그를 복사하고 공용 방식을 켠다. 에셋 저장은 별도다.
	UFUNCTION(BlueprintCallable, CallInEditor, Category = "NF|Skill|Cooldown")
	void ImportLegacyCooldown();

	UFUNCTION(BlueprintPure, Category = "NF|Skill|Definition")
	bool HasValidSettings() const;
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "NF|Skill|Definition")
	FGameplayAbilitySpecHandle GrantTo(UAbilitySystemComponent* ASC, int32 InputID = -1) const;

	virtual bool GetBuildItemData_Implementation(FNF_BuildItemData& OutData) const override;
};

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_ActiveSkillDataAsset : public UNF_SkillDataAsset
{
	GENERATED_BODY()
public:
	UNF_ActiveSkillDataAsset();
	// 기존 보스 호출부의 컴파일 호환용. 설정 적용 여부에는 사용하지 않으며 항상 false로 유지.
	UPROPERTY(meta = (DeprecatedProperty, DeprecationMessage = "설정은 항상 DA에서 조회합니다. 보스의 구형 guard 제거 후 이 필드를 삭제하세요."))
	bool bOverrideActiveSettings = false;
	// Keep the serialized name so existing DA checkbox values survive the input-mode change.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active", meta = (DisplayName = "Confirm on Mouse Click", ToolTip = "ON: skill key starts aiming, left click confirms, right click cancels. OFF: execute immediately. Key release does not confirm."))
	bool bActivateOnInputRelease = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active")
	TSubclassOf<ANF_SkillPreviewActor> PreviewActorClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active")
	FNF_SkillPreviewData PreviewData;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active")
	TSubclassOf<ANF_SkillExecutionActor> ExecutionActorClass;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active")
	ENF_SkillExecutionMode ExecutionMode = ENF_SkillExecutionMode::Instant;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active", meta = (ClampMin = "0"))
	float CastTime = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active", meta = (ClampMin = "0"))
	float ExecutionDuration = 0.f;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active")
	bool bRequiresConfirmedTargetData = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage")
	TObjectPtr<class UAnimMontage> CastMontage;
	// Keep the ability active, but defer its gameplay execution until the cast montage finishes.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage", meta = (DisplayName = "Execute After Cast Montage Completes", ToolTip = "After Cast Time, play Cast Montage and wait before applying gameplay effects. Requires a non-looping montage with automatic blend-out. Interruption cancels execution."))
	bool bExecuteAfterCastMontage = false;
	// 이름 있는 몽타주 Notify에서 실행하고, 남은 모션이 끝날 때 GA를 종료한다. Instant 스킬용.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage", meta = (DisplayName = "Execute On Cast Montage Notify"))
	bool bExecuteOnCastMontageNotify = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage", meta = (EditCondition = "bExecuteOnCastMontageNotify"))
	FName CastMontageExecutionNotify = TEXT("SkillExecute");
	bool GetCastExecutionNotifyTime(float& OutTime) const;
	bool HasValidMontageCompletionSettings() const;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage", meta = (ClampMin = "0.01"))
	float CastMontagePlayRate = 1.f;
	// X: montage 시작 후 경과 초, Y: 재생속도(배율). None이면 고정 Play Rate 사용.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage")
	TObjectPtr<class UCurveFloat> CastMontagePlayRateCurve;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage")
	FName CastMontageStartSection = NAME_None;
	// ON: execution mode와 무관하게 스킬 실행 종료/취소까지 반복한다. None이면 생략한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Montage", meta = (DisplayName = "Loop Cast Montage"))
	bool bLoopCastMontage = false;
	// Cast Time 동안 재생한다. None이면 생략하며 ChargeVisual과 독립적으로 사용한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Charge")
	TObjectPtr<class UAnimMontage> ChargeMontage;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Charge", meta = (ClampMin = "0.01"))
	float ChargeMontagePlayRate = 1.f;
	// X: 차징 몽타주 시작 후 경과 초, Y: 재생속도(배율). None이면 고정 Play Rate 사용.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Charge")
	TObjectPtr<class UCurveFloat> ChargeMontagePlayRateCurve;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Charge")
	FName ChargeMontageStartSection = NAME_None;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Charge", meta = (DisplayName = "Loop Charge Montage"))
	bool bLoopChargeMontage = false;
	// Cast Time 동안만 재생한다. None이면 추가 연출을 생성하지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Charge")
	FNF_SkillChargeVisualSettings ChargeVisual;
	// 차징 시작 시 캐릭터에 부착 재생. 차징 완료/취소/GA 종료 시 중단한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Audio")
	FNF_SkillSoundSettings ChargeSound;
	// 실제 Commit 시 재생. 아래 반복 옵션을 끄면 위치에서 일회 재생한다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Audio")
	FNF_SkillSoundSettings ActivationSound;
	// Timed/Continuous 스킬은 종료/취소까지 재생을 유지한다. Instant는 기존 일회 재생.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Audio",
		meta = (DisplayName = "Loop Activation Sound While Active"))
	bool bLoopActivationSound = false;
	// 실제 스킬 Commit 시 생성하는 추가 연출. 피해/충돌용 ExecutionActor와 별개다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Active|Visual")
	FNF_SkillVisualSettings VisualSettings;
};

UCLASS(BlueprintType)
class PROJECT_NF_API UNF_PassiveSkillDataAsset : public UNF_SkillDataAsset
{
	GENERATED_BODY()
public:
	UNF_PassiveSkillDataAsset();
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Passive")
	TArray<TSubclassOf<UGameplayEffect>> PassiveEffects;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Passive")
	FGameplayTagContainer PassiveEventTags;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Passive")
	bool bActivatePassiveOnGrant = false;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Passive", meta = (Categories = "GameplayCue"))
	FGameplayTag ActivationCueTag;
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "NF|Skill|Passive", meta = (Categories = "GameplayCue"))
	FGameplayTag ActiveCueTag;
};
