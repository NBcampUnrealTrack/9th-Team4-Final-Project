#pragma once

#include "CoreMinimal.h"
#include "UI/Data/Enum/NF_BuffStatusTypes.h"
#include "UI/ViewModel/Base/NF_ViewModelBase.h"
#include "NF_BuffDebuffViewModel.generated.h"

class UNF_BuffStatusComponent;
class UWorld;

// 소유 Pawn의 NF_BuffStatusComponent 상태 목록을 버프창에 전달한다.
// 어떤 상태를 표시할지·아이콘은 NF_BuffDebuffWidget의 IconData(DA_NF_BuffIcons)가 정한다.
UCLASS(BlueprintType, Blueprintable)
class PROJECT_NF_API UNF_BuffDebuffViewModel : public UNF_ViewModelBase
{
	GENERATED_BODY()

public:
	const TArray<FNF_BuffStatusEntry>& GetStatuses() const { return Statuses; }

	// 무기한 항목은 0을 반환한다.
	UFUNCTION(BlueprintPure, Category = "BuffDebuff")
	float GetRemainingTime(const FNF_BuffStatusEntry& Status) const;

protected:
	virtual void OnInitializeViewModel() override;
	virtual void OnViewModelContextChanged() override;
	virtual void OnDeinitializeViewModel() override;

private:
	void RebindStatusComponent();
	void UnbindStatusComponent();
	void ClearFindTimer();
	void RefreshStatuses();
	void SetStatuses(const TArray<FNF_BuffStatusEntry>& NewStatuses);

	UFUNCTION()
	void HandleBuffStatusesChanged();

	// 활성 항목만 담는다. 표시 순서는 위젯이 정한다.
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "BuffDebuff", meta = (AllowPrivateAccess = "true"))
	TArray<FNF_BuffStatusEntry> Statuses;

	TWeakObjectPtr<UNF_BuffStatusComponent> StatusComponent;
	TWeakObjectPtr<UWorld> TimerWorld;
	FTimerHandle FindComponentTimer;
};
