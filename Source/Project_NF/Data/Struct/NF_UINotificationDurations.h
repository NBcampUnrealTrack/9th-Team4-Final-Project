#pragma once

#include "CoreMinimal.h"
#include "NF_UINotificationDurations.generated.h"

USTRUCT()
struct PROJECT_NF_API FNF_UINotificationDurations
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "NF|UI", meta = (ClampMin = "0.1", Units = "s"))
	float KillFeed = 5.0f;

	UPROPERTY(EditAnywhere, Category = "NF|UI", meta = (ClampMin = "0.1", Units = "s"))
	float PhaseNotification = 3.0f;

	UPROPERTY(EditAnywhere, Category = "NF|UI", meta = (ClampMin = "0.1", Units = "s"))
	float EscapeAnnouncement = 3.0f;
};
