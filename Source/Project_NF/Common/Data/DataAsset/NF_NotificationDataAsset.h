#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "Common/Data/Enum/NF_NotificationType.h"
#include "NF_NotificationDataAsset.generated.h"

USTRUCT(BlueprintType)
struct FNF_NotificationEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Notification", meta = (MultiLine = "true"))
	FText Message;

	// 0이면 DataAsset의 DefaultDuration을 사용한다.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Notification", meta = (ClampMin = "0.0", Units = "s"))
	float DisplayDuration = 0.0f;
};

// NotificationWidget에 띄우는 문구와 표시 시간을 한곳에서 관리한다. HUD BP에서 지정한다.
UCLASS(BlueprintType)
class PROJECT_NF_API UNF_NotificationDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	// 문구를 찾으면 true. 표시 시간은 항목 값이 0이면 DefaultDuration을 쓴다.
	bool FindNotification(const ENF_NotificationType Type, FText& OutMessage, float& OutDuration) const
	{
		const FNF_NotificationEntry* Entry = Notifications.Find(Type);
		if (Entry == nullptr || Entry->Message.IsEmpty()) return false;

		OutMessage = Entry->Message;
		OutDuration = DefaultDuration;
		if (Entry->DisplayDuration > 0.0f)
		{
			OutDuration = Entry->DisplayDuration;
		}
		return true;
	}

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Notification", meta = (ClampMin = "0.1", Units = "s"))
	float DefaultDuration = 3.0f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "NF|Notification")
	TMap<ENF_NotificationType, FNF_NotificationEntry> Notifications;
};
