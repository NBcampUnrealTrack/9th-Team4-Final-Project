#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "NF_SensitivitySettingsSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE(FNF_OnSensitivityChanged);

/**
 * 마우스 감도 / 줌(스나이퍼 줌) 감도 저장·불러오기.
 *
 * - 사용자가 바꾼 값은 GameUserSettings.ini의 [NF.Sensitivity] 섹션에 저장한다.
 * - 저장된 값이 없으면 Get...Sensitivity(Fallback)은 Fallback을 그대로 돌려준다.
 *   플레이어 컨트롤러는 데이터 에셋 값을 Fallback으로 넘겨, 옵션을 건드리지 않은 사람은 지금과 같은 감도를 쓴다.
 * - 슬라이더 범위와 옵션창 기본값은 DefaultGame.ini의
 *   [/Script/Project_NF.NF_SensitivitySettingsSubsystem] 섹션에서 덮어쓸 수 있다.
 */
UCLASS(Config = Game)
class PROJECT_NF_API UNF_SensitivitySettingsSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "NF|Sensitivity", meta = (WorldContext = "WorldContextObject"))
	static UNF_SensitivitySettingsSubsystem* Get(const UObject* WorldContextObject);

	/** 저장된 마우스 감도. 저장된 값이 없으면 Fallback */
	UFUNCTION(BlueprintPure, Category = "NF|Sensitivity")
	float GetMouseSensitivity(float Fallback) const { return bHasMouseSensitivity ? MouseSensitivity : Fallback; }

	/** 저장된 줌 감도. 저장된 값이 없으면 Fallback */
	UFUNCTION(BlueprintPure, Category = "NF|Sensitivity")
	float GetZoomSensitivity(float Fallback) const { return bHasZoomSensitivity ? ZoomSensitivity : Fallback; }

	/** 옵션창 표시용: 저장된 값, 없으면 DefaultMouseSensitivity */
	UFUNCTION(BlueprintPure, Category = "NF|Sensitivity")
	float GetDisplayedMouseSensitivity() const { return GetMouseSensitivity(DefaultMouseSensitivity); }

	UFUNCTION(BlueprintPure, Category = "NF|Sensitivity")
	float GetDisplayedZoomSensitivity() const { return GetZoomSensitivity(DefaultZoomSensitivity); }

	/** 값을 범위 안으로 맞춰 바로 적용한다. bSave면 ini에도 바로 쓴다(슬라이더 드래그 중에는 false로 두고 SaveIfDirty). */
	UFUNCTION(BlueprintCallable, Category = "NF|Sensitivity")
	void SetMouseSensitivity(float Value, bool bSave = true);

	UFUNCTION(BlueprintCallable, Category = "NF|Sensitivity")
	void SetZoomSensitivity(float Value, bool bSave = true);

	/** 저장된 값을 지우고 기본값(데이터 에셋 값)으로 돌아간다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Sensitivity")
	void ResetToDefault();

	/** Set...(bSave = false)로 바꾼 값이 있으면 ini에 쓴다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Sensitivity")
	void SaveIfDirty();

	float GetMinMouseSensitivity() const { return MinMouseSensitivity; }
	float GetMaxMouseSensitivity() const { return MaxMouseSensitivity; }
	float GetMinZoomSensitivity() const { return MinZoomSensitivity; }
	float GetMaxZoomSensitivity() const { return MaxZoomSensitivity; }

	/** 값이 바뀌면 호출 (옵션창이 받는다) */
	FNF_OnSensitivityChanged OnSensitivityChanged;

protected:
	/** 슬라이더 범위. NF_PlayerController의 Clamp(마우스 0.1~10, 줌 0.1~1) 안에 있어야 한다. */
	UPROPERTY(Config, EditAnywhere, Category = "NF|Sensitivity") float MinMouseSensitivity = 0.1f;
	UPROPERTY(Config, EditAnywhere, Category = "NF|Sensitivity") float MaxMouseSensitivity = 5.0f;
	UPROPERTY(Config, EditAnywhere, Category = "NF|Sensitivity") float MinZoomSensitivity = 0.1f;
	UPROPERTY(Config, EditAnywhere, Category = "NF|Sensitivity") float MaxZoomSensitivity = 1.0f;

	/**
	 * 저장된 값이 없을 때 옵션창 슬라이더가 보여 줄 값.
	 * 실제 게임 감도의 기본값은 NF_PlayerControllerDataAsset(MouseSensitive / SR_ZoomSensitive)이므로 같은 값으로 맞춰 둔다.
	 */
	UPROPERTY(Config, EditAnywhere, Category = "NF|Sensitivity") float DefaultMouseSensitivity = 1.0f;
	UPROPERTY(Config, EditAnywhere, Category = "NF|Sensitivity") float DefaultZoomSensitivity = 0.2f;

private:
	void LoadSettings();
	void SaveSettings();

	float MouseSensitivity = 1.0f;
	float ZoomSensitivity = 0.2f;
	bool bHasMouseSensitivity = false;
	bool bHasZoomSensitivity = false;
	bool bDirty = false;
};
