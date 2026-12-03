#pragma once

#include "CoreMinimal.h"
#include "NF_NotificationType.generated.h"

// NotificationWidget(화면 중앙 일반 알림)에 띄울 알림 종류.
// 서버는 이 값만 보내고, 문구와 표시 시간은 클라이언트가 UNF_NotificationDataAsset에서 찾는다.
UENUM(BlueprintType)
enum class ENF_NotificationType : uint8
{
	None                    UMETA(DisplayName = "None"),
	BossDefeated            UMETA(DisplayName = "보스 처치"),
	KeyDropped              UMETA(DisplayName = "열쇠 떨어짐"),
	KeyAcquiredOurTeam      UMETA(DisplayName = "우리 팀 열쇠 획득"),
	KeyAcquiredOtherTeam    UMETA(DisplayName = "다른 팀 열쇠 획득"),
	EscapeKeyRequired       UMETA(DisplayName = "열쇠 미소지 탈출 시도")
};
