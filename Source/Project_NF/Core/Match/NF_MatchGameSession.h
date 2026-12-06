#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameSession.h"
#include "Core/Match/NF_ServerDirectory.h"
#include "NF_MatchGameSession.generated.h"

/**
 * 데디 서버 한 프로세스가 한 매치 그룹만 받도록 접속을 승인한다.
 * 클라이언트는 접속 URL에 ?NFMatch=<스팀 로비 ID>를 붙인다. 처음 승인된 값으로 서버를 잠그고,
 * 다른 값·경기 진행 중·정원 초과 접속은 BusyErrorCode로 거절한다. 거절된 그룹은 다음 서버로 넘어간다.
 * 잠금은 따로 풀지 않는다. 매치가 끝나면 서버 프로세스가 종료되고 감시 스크립트가 새로 띄운다.
 *
 * Steam 서버 목록 등록: 데디 서버는 기동 시 Steam 게임 서버 API로 Steam 마스터 서버에 자기를 알린다.
 * 서버 목록에서 서버 측 필터가 되는 값은 맵 이름뿐이라(엔진의 커스텀 키 필터는 꺼져 있음),
 * 광고용 맵 이름 칸에 "nf-<큐>-r<룰 버전>-idle|busy" 태그를 넣는다. 매치에 잠기면 busy로 바꾼다.
 * 클라이언트 방장은 같은 큐의 idle 태그로 검색해 서버 주소를 고른다(UNF_MatchmakingSubsystem).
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

	/** Steam 서버 목록에 광고하는 맵 이름 태그. 서버와 클라이언트가 같은 함수로 만든다(최대 31자). */
	static FString MakeSteamServerTag(FName QueueId, int32 RulesVersion, bool bBusy);
	/** Steam 서버 목록의 gamedir. 클라이언트 검색 필터에도 쓴다. */
	static const char* SteamServerGameDir;
	/**
	 * 게임 접속이 Steam 릴레이(SteamSockets, Steam Datagram Relay)를 거치는지.
	 * DefaultEngine.ini의 GameNetDriver가 SteamSocketsNetDriver면 true.
	 * 이때 서버 주소는 "steam.<서버 SteamID>:<가상 포트>"이고, 서버·클라 모두 나가는 연결만 쓰므로 포트포워딩이 필요 없다.
	 * 게임 스레드에서 부른다.
	 */
	static bool UsesSteamRelay();

	virtual FString ApproveLogin(const FString& Options) override;
	virtual void RegisterServer() override;

protected:
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:
	/** 잠근 그룹이 모두 떠난 채 일정 시간이 지났으면 잠금을 푼다. 풀었으면 true. */
	bool ReleaseAbandonedLock();
	void TickAbandonedLock();
	/** 잠금 상태에 맞춰 Steam 광고 태그(idle/busy)를 갱신한다. */
	void UpdateSteamServerTag();
	/** Steam 로그온이 끝났으면 한 번 로그로 남긴다(서버 ID·공인 IP 확인용). */
	void LogSteamServerLogon();
	/**
	 * Steam 릴레이 서버: 게임 서버 로그온이 끝나면 SteamSockets에 알려 대기 중인 리슨 소켓을 연다.
	 * UE 5.7 Steam OSS는 로그온 성공 이벤트(OnSteamServerLoginCompleted(true))를 발생시키지 않아
	 * 그대로 두면 서버가 접속을 영영 받지 않는다.
	 */
	void TickSteamRelayLogon();
	/** 외부 서버 명부에 이 서버의 주소·상태를 쓴다(Steam 로그온 후에만). 하트비트 타이머와 상태 변경 시 부른다. */
	void PublishDirectoryEntry();

	FString LockedMatchToken;
	double LockedTime = 0.0;

	FTimerHandle AbandonedLockTimer;
	FString PublishedSteamTag;
	bool bSteamServerRegistered = false;
	bool bSteamLogonReported = false;

	FTimerHandle SteamRelayLogonTimer;
	double SteamRelayLogonStartTime = 0.0;
	bool bSteamRelayLogonWarned = false;

	FNFServerDirectoryEntry DirectoryEntry;
	FTimerHandle DirectoryHeartbeatTimer;
};
