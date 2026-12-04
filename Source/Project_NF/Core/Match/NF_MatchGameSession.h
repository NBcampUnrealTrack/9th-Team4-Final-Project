#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameSession.h"
#include "NF_MatchGameSession.generated.h"

/**
 * 데디 서버 한 프로세스가 한 매치 그룹만 받도록 접속을 승인한다.
 * 클라이언트는 접속 URL에 ?NFMatch=<스팀 로비 ID>를 붙인다. 처음 승인된 값으로 서버를 잠그고,
 * 다른 값·경기 진행 중·정원 초과 접속은 BusyErrorCode로 거절한다. 거절된 그룹은 다음 서버로 넘어간다.
 * 잠금은 따로 풀지 않는다. 매치가 끝나면 서버 프로세스가 종료되고 감시 스크립트가 새로 띄운다.
 */
UCLASS()
class PROJECT_NF_API ANF_MatchGameSession : public AGameSession
{
	GENERATED_BODY()

public:
	/** 클라이언트가 거절 사유에서 찾는 문자열. */
	static const TCHAR* BusyErrorCode;
	/** 접속 URL 옵션 이름. */
	static const TCHAR* MatchTokenOption;
	/** 로비에서 매칭된 큐 ID를 담는 접속 URL 옵션 이름. 서버 GameMode의 QueueId와 다르면 거절한다. */
	static const TCHAR* MatchQueueOption;

	virtual FString ApproveLogin(const FString& Options) override;

private:
	FString LockedMatchToken;
	double LockedTime = 0.0;
};
