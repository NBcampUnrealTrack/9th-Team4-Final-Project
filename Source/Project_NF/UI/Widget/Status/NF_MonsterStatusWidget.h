#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "FieldNotificationId.h"
#include "NF_MonsterStatusWidget.generated.h"

class ANF_Monster;
class UProgressBar;
class UTextBlock;
class UNF_MonsterStatusViewModel;

/** A world-space monster label. Each instance observes exactly one monster. */
UCLASS(Blueprintable)
class PROJECT_NF_API UNF_MonsterStatusWidget : public UUserWidget
{
	GENERATED_BODY()

public:
	void ObserveMonster(ANF_Monster* Monster);
	void RefreshMonsterName();
	void SetStatusSnapshot(const FText& Name, float Health, float MaxHealth);

protected:
	virtual TSharedRef<SWidget> RebuildWidget() override;
	virtual void NativeConstruct() override;
	virtual void NativeDestruct() override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	/** Optional Blueprint widgets. A native name/bar layout is created when absent. */
	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UTextBlock> TXT_MonsterName;

	UPROPERTY(meta = (BindWidgetOptional))
	TObjectPtr<UProgressBar> PB_Health;

	/** Screen-space bars keep a constant pixel size, so shrink them as the monster gets farther from the camera. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|MonsterStatus|DistanceScale", meta = (ClampMin = "0.0", Units = "cm"))
	float FullScaleDistance = 1000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|MonsterStatus|DistanceScale", meta = (ClampMin = "0.0", Units = "cm"))
	float MinScaleDistance = 4000.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|MonsterStatus|DistanceScale", meta = (ClampMin = "0.05", ClampMax = "1.0"))
	float MinScale = 0.5f;

private:
	void BindObservedMonster();
	void EnsureNativeLayout();
	void RefreshDisplay();
	void HandleViewModelChanged(UObject* Object, UE::FieldNotification::FFieldId FieldId);
	void UnbindViewModel();
	void UpdateDistanceScale();
	void ApplyDistanceScale(float NewScale);

	float CurrentDistanceScale = 1.0f;

	UPROPERTY(Transient)
	TObjectPtr<UNF_MonsterStatusViewModel> ViewModel;

	TWeakObjectPtr<ANF_Monster> ObservedMonster;

	UE::FieldNotification::FFieldId HealthFieldId;
	UE::FieldNotification::FFieldId NameFieldId;
	FDelegateHandle HealthChangedHandle;
	FDelegateHandle NameChangedHandle;
};
