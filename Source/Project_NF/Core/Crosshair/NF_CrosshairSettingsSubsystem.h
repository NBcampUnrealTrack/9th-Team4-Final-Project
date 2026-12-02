#pragma once

#include "CoreMinimal.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "NF_CrosshairSettingsSubsystem.generated.h"

class UUserWidget;

/** 옵션창에서 고를 수 있는 크로스헤어 하나. */
USTRUCT(BlueprintType)
struct FNF_CrosshairPreset
{
	GENERATED_BODY()

	/** 저장 파일에 기록되는 이름. 한 번 정하면 바꾸지 않는다. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Crosshair")
	FName Id;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Crosshair")
	FText DisplayName;

	/** HUD의 크로스헤어 패널에 띄울 WBP */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Crosshair")
	TSoftClassPtr<UUserWidget> WidgetClass;
};

DECLARE_MULTICAST_DELEGATE(FNF_OnCrosshairPresetChanged);

/**
 * 크로스헤어 모양 선택 저장/불러오기.
 *
 * - 고를 수 있는 목록(Presets)은 생성자 기본값을 쓰고, DefaultGame.ini의
 *   [/Script/Project_NF.NF_CrosshairSettingsSubsystem] 섹션에서 덮어쓸 수 있다.
 * - 사용자가 고른 값은 GameUserSettings.ini의 [NF.Crosshair] 섹션에 Id로 저장한다.
 * - 로컬 플레이어 서브시스템이라 맵을 옮겨도 유지된다. HUD 크로스헤어 패널은
 *   GetSelectedCrosshairClass()로 현재 값을 읽고 OnCrosshairPresetChanged로 바뀐 것을 받는다.
 */
UCLASS(Config = Game)
class PROJECT_NF_API UNF_CrosshairSettingsSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	UNF_CrosshairSettingsSubsystem();

	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	UFUNCTION(BlueprintPure, Category = "NF|Crosshair", meta = (WorldContext = "WorldContextObject"))
	static UNF_CrosshairSettingsSubsystem* Get(const UObject* WorldContextObject);

	UFUNCTION(BlueprintPure, Category = "NF|Crosshair")
	TArray<FNF_CrosshairPreset> GetPresets() const { return Presets; }

	UFUNCTION(BlueprintPure, Category = "NF|Crosshair")
	FName GetSelectedPresetId() const { return SelectedPresetId; }

	/** 목록에서 현재 선택된 위치. 목록이 비어 있으면 INDEX_NONE */
	UFUNCTION(BlueprintPure, Category = "NF|Crosshair")
	int32 GetSelectedPresetIndex() const;

	/** 선택하고 저장한다. 목록에 없는 Id거나 이미 선택된 값이면 false */
	UFUNCTION(BlueprintCallable, Category = "NF|Crosshair")
	bool SelectPreset(FName PresetId);

	UFUNCTION(BlueprintCallable, Category = "NF|Crosshair")
	bool SelectPresetByIndex(int32 Index);

	/** 기본 크로스헤어(DefaultPresetId)로 되돌린다. */
	UFUNCTION(BlueprintCallable, Category = "NF|Crosshair")
	void ResetToDefault();

	/** 현재 선택된 크로스헤어 WBP. 못 찾으면 nullptr (패널은 자기 기본값을 그대로 쓰면 된다) */
	UFUNCTION(BlueprintPure, Category = "NF|Crosshair")
	TSubclassOf<UUserWidget> GetSelectedCrosshairClass() const;

	/** 옵션창 미리보기용. 프리셋의 WBP를 불러온다. */
	UFUNCTION(BlueprintPure, Category = "NF|Crosshair")
	static TSubclassOf<UUserWidget> LoadPresetClass(const FNF_CrosshairPreset& Preset);

	/** 선택이 바뀌면 호출 (HUD 크로스헤어 패널, 옵션 ViewModel이 받는다) */
	FNF_OnCrosshairPresetChanged OnCrosshairPresetChanged;

protected:
	UPROPERTY(Config, EditAnywhere, Category = "NF|Crosshair")
	TArray<FNF_CrosshairPreset> Presets;

	/** 저장된 값이 없거나 잘못됐을 때 쓰는 프리셋 */
	UPROPERTY(Config, EditAnywhere, Category = "NF|Crosshair")
	FName DefaultPresetId = TEXT("Default");

private:
	const FNF_CrosshairPreset* FindPreset(FName PresetId) const;
	FName GetFallbackPresetId() const;
	void LoadSettings();
	void SaveSettings() const;

	FName SelectedPresetId;
};
