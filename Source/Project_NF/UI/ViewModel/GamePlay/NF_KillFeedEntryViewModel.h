#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "Components/SlateWrapperTypes.h"
#include "Data/Struct/NF_KillFeedEntry.h"
#include "NF_KillFeedEntryViewModel.generated.h"

// 목록 ViewModel이 생성하고 보관하는 킬로그 한 줄의 표시 데이터.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_KillFeedEntryViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	void InitializeEntry(const FNF_KillFeedEntry& Entry, double InExpireTime);

	double GetExpireTime() const {return ExpireTime;}

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText KillerTeamText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText KillerNameText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText VictimTeamText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText VictimNameText;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText AssistTeamText;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed",meta = (AllowPrivateAccess = "true"))
	FText AssistNameText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed",meta = (AllowPrivateAccess = "true"))
	ESlateVisibility AssistVisibility = ESlateVisibility::Collapsed;
	
	double ExpireTime = 0.0;
};
