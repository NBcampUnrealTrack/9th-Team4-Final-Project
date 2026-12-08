#pragma once

#include "CoreMinimal.h"
#include "Interfaces/IHttpRequest.h"

/**
 * 외부 "서버 명부"(Firebase Realtime Database REST).
 *
 * 데디 서버는 켜지면 자기 접속 주소와 상태를 명부에 쓰고, 주기적으로 갱신한다(하트비트).
 * 방장 클라는 명부를 읽어 같은 큐·같은 룰 버전의 idle 서버 주소를 고른다.
 * 서버와 클라 모두 HTTPS로 나가는 연결만 쓰므로 포트포워딩이 필요 없다.
 *
 * 저장 위치: <ServerDirectoryUrl>/nf_servers/<큐 ID>/<서버 SteamID>.json
 *   { "address": "steam.<SteamID>:<포트>", "rules": <룰 버전>, "state": "idle"|"busy", "updated": <서버 시각 ms> }
 *
 * 설정([NF.Matchmaking], DefaultGame.ini)
 *   ServerDirectoryUrl = https://<프로젝트>-default-rtdb.<지역>.firebasedatabase.app  (비우면 명부를 쓰지 않음)
 * 쓰기 비밀 키(서버만, 클라 패키지에는 넣지 않는다): -NFDirectorySecret=<키> 또는 환경 변수 NF_DIRECTORY_SECRET
 */
namespace NF_ServerDirectory
{
	/** 명부 주소. 끝의 '/'는 뗀다. 비어 있으면 명부를 쓰지 않는다. */
	FString GetDirectoryUrl();
	/** 서버가 이 간격(초)으로 항목을 갱신한다. */
	constexpr float HeartbeatSeconds = 10.0f;
	/** 이 시간(초)보다 오래 갱신되지 않은 항목은 꺼진 서버로 보고 무시한다. */
	constexpr double StaleSeconds = 35.0;
}

/** 데디 서버 쪽: 자기 항목을 쓰고 지운다. 게임 스레드에서만 쓴다. */
class FNFServerDirectoryEntry
{
public:
	/** 항목을 쓴다(처음 쓰기·상태 변경·하트비트 모두 이 함수). 명부를 쓰지 않거나 정보가 부족하면 아무것도 안 한다. */
	void Publish(FName QueueId, uint64 ServerSteamId, const FString& Address, int32 RulesVersion, bool bBusy);
	/** 항목을 지운다(서버 종료 시). 전송이 끝나기 전에 프로세스가 끝나도 StaleSeconds 뒤에는 무시된다. */
	void Remove();
	bool IsPublished() const { return !EntryUrl.IsEmpty(); }

private:
	FString EntryUrl;
	bool bWarnedNoSecret = false;
	bool bLoggedFirstPublish = false;
};

/** 방장 클라 쪽: 명부에서 idle 서버 주소를 읽는다. 게임 스레드에서만 쓴다. */
class FNFServerDirectoryQuery : public TSharedFromThis<FNFServerDirectoryQuery>
{
public:
	~FNFServerDirectoryQuery();

	/** 이 큐·룰 버전의 서버 검색을 시작한다. 명부 주소가 없으면 false. */
	bool Start(FName QueueId, int32 RulesVersion);
	void Cancel();
	bool IsComplete() const { return bComplete; }
	/** 조회 자체가 실패했다(네트워크·HTTP 오류). 빈 서버가 0개인 정상 응답과 구분한다. */
	bool HasFailed() const { return bFailed; }
	/** 최근에 갱신된 idle 서버부터. */
	const TArray<FString>& GetResults() const { return Results; }

private:
	void HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, bool bSucceeded);

	TSharedPtr<IHttpRequest, ESPMode::ThreadSafe> ActiveRequest;
	FName ExpectedQueue;
	int32 ExpectedRules = 0;
	TArray<FString> Results;
	bool bComplete = false;
	bool bFailed = false;
};
