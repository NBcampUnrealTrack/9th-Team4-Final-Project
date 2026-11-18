#pragma once

#include "CoreMinimal.h"
#include "UI/ViewModel/Base/NF_GASViewModelBase.h"
#include "NF_EnemyStatusViewModel.generated.h"

// 대상 ASC의 수치와 컴포넌트가 결정한 표시 정보를 Widget에 제공한다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_EnemyStatusViewModel : public UNF_GASViewModelBase
{
	GENERATED_BODY()

public:
	void SetDisplayAllowed(bool bNewDisplayAllowed);

protected:
	virtual void BindAbilitySystemDelegates() override;
	virtual void RefreshFromAbilitySystem() override;

private:
	void HandleVitalsChanged(const FOnAttributeChangeData& Data);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "EnemyStatus", meta = (AllowPrivateAccess = "true"))
	float HealthPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "EnemyStatus", meta = (AllowPrivateAccess = "true"))
	float ShieldPercent = 0.0f;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "EnemyStatus", meta = (AllowPrivateAccess = "true"))
	bool bDisplayAllowed = false;
};
