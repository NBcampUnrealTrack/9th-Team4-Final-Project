#pragma once
#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "InputCoreTypes.h"
#include "NF_KeyBindingEntryViewModel.generated.h"

class UNF_OptionsViewModel;

/**
 * 키 바인딩 한 줄(동작 이름 | 키 버튼 | 초기화 버튼)용 ViewModel.
 * UNF_OptionsViewModel::KeyBindings 배열의 원소로 생성된다.
 */
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_KeyBindingEntryViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()
public:
	void Setup(UNF_OptionsViewModel* InOwner, FName InBindingId, const FText& InActionName);
	void Refresh(const FKey& InCurrentKey, bool bInIsDefault);
	void SetIsWaitingForKey(bool bWaiting);

	/** 키 버튼 클릭 시 호출: 다음에 누르는 키로 변경 대기 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|KeyBinding") void BeginRebind();
	/** 초기화 버튼 클릭 시 호출 */
	UFUNCTION(BlueprintCallable, Category="NF|Options|KeyBinding") void ResetToDefault();

	UFUNCTION(BlueprintPure, Category="NF|Options|KeyBinding") FName GetBindingId() const { return BindingId; }

	/** 동작 이름 (예: 앞으로 이동) */
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText ActionName;
	/** 키 버튼에 표시할 텍스트 (예: W). 입력 대기 중에는 "> 키 입력 <" */
	UPROPERTY(BlueprintReadOnly, FieldNotify) FText KeyName;
	UPROPERTY(BlueprintReadOnly, FieldNotify) FKey CurrentKey;
	/** 키 입력 대기 중인지 (버튼 강조용) */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bIsWaitingForKey = false;
	/** 기본값과 다르면 true → 초기화 버튼 활성화에 바인딩 */
	UPROPERTY(BlueprintReadOnly, FieldNotify) bool bCanReset = false;

private:
	void UpdateKeyName();

	TWeakObjectPtr<UNF_OptionsViewModel> Owner;
	FName BindingId;
};
