#pragma once

#include "CoreMinimal.h"
#include "MVVMViewModelBase.h"
#include "Components/SlateWrapperTypes.h"
#include "Styling/SlateColor.h"
#include "Data/Struct/NF_KillFeedEntry.h"
#include "NF_KillFeedEntryViewModel.generated.h"

// 목록 ViewModel이 생성하고 보관하는 킬로그 한 줄의 표시 데이터.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_KillFeedEntryViewModel : public UMVVMViewModelBase
{
	GENERATED_BODY()

public:
	// LocalPlayerId: 이 화면의 플레이어 PlayerId. 킬러면 파란색, 희생자면 빨간색으로 이름을 강조한다.
	void InitializeEntry(const FNF_KillFeedEntry& Entry, double InExpireTime, int32 LocalPlayerId = INDEX_NONE);

	double GetExpireTime() const {return ExpireTime;}

private:
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText KillerTeamText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText KillerNameText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FSlateColor KillerNameColor = FSlateColor(FLinearColor::White);

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText VictimTeamText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText VictimNameText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FSlateColor VictimNameColor = FSlateColor(FLinearColor::White);
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed", meta = (AllowPrivateAccess = "true"))
	FText AssistTeamText;
	
	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed",meta = (AllowPrivateAccess = "true"))
	FText AssistNameText;

	UPROPERTY(BlueprintReadOnly, FieldNotify, Category = "NF|UI|KillFeed",meta = (AllowPrivateAccess = "true"))
	ESlateVisibility AssistVisibility = ESlateVisibility::Collapsed;
	
	double ExpireTime = 0.0;
};
