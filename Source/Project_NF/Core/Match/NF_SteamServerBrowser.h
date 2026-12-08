#pragma once

#include "CoreMinimal.h"
#include "HAL/CriticalSection.h"

THIRD_PARTY_INCLUDES_START
#include "steam/steam_api.h"
#include "steam/isteammatchmaking.h"
THIRD_PARTY_INCLUDES_END

/**
 * Steam 서버 목록에서 우리 데디 서버를 찾는다(ANF_MatchGameSession이 등록한 서버).
 * 서버는 광고 맵 이름에 "nf-<큐>-r<룰 버전>-idle|busy" 태그를 넣으므로, 맵 이름 필터 하나로
 * 같은 큐·같은 룰 버전의 빈 서버만 받는다. Steam 서버 목록은 늦게 갱신될 수 있어, 서버가 직접 응답한
 * 현재 맵 이름(=상태)도 다시 확인한다.
 *
 * Steam 콜백은 온라인 서브시스템의 스레드에서 올 수 있으므로 결과는 잠금으로 보호하고 게임 스레드에서 읽는다.
 * 요청 하나가 끝나기 전에 Start를 다시 부르면 이전 요청은 취소된다.
 */
class FNFSteamServerBrowser : public ISteamMatchmakingServerListResponse
{
public:
	struct FFoundServer
	{
		/** ip:게임포트, Steam 릴레이면 steam.<서버 SteamID>:<게임포트> */
		FString Address;
		int32 PingMs = 0;
		/** 조회 포트에 응답해 현재 idle 상태가 확인된 서버. false면 마스터 서버 목록에만 있는 후순위 후보. */
		bool bResponded = true;
	};

	virtual ~FNFSteamServerBrowser();

	/** 이 태그(맵 이름)로 인터넷 서버 목록 검색을 시작한다. Steam을 쓸 수 없으면 false. */
	bool Start(const FString& ServerTag);
	void Cancel();
	bool IsComplete() const;
	/** 응답한 서버(핑 순) 다음에 목록에만 있는 무응답 서버를 붙여 돌려준다. */
	TArray<FFoundServer> GetResults() const;

	// ISteamMatchmakingServerListResponse
	virtual void ServerResponded(HServerListRequest Request, int ServerIndex) override;
	virtual void ServerFailedToRespond(HServerListRequest Request, int ServerIndex) override;
	virtual void RefreshComplete(HServerListRequest Request, EMatchMakingServerResponse Response) override;

private:
	// Steam API는 내부 잠금을 잡은 채 콜백을 부르므로, 우리 잠금을 쥔 채로 Steam API를 부르지 않는다(교착 방지).
	mutable FCriticalSection Lock;
	bool AcceptsRequestLocked(HServerListRequest Request);
	/** 접속 주소: 일반은 "ip:게임포트", Steam 릴레이는 "steam.<서버 SteamID>:<게임포트>". 만들 수 없으면 빈 문자열. */
	static FString MakeServerAddress(const gameserveritem_t& Details, bool bRelay);
	HServerListRequest ActiveRequest = nullptr;
	/** 검색 시작 시(게임 스레드) 정해 두고 Steam 콜백 스레드에서 읽는다. */
	bool bRelayAddresses = false;
	bool bAwaitingRequest = false;
	FString ExpectedTag;
	TArray<FFoundServer> Results;
	bool bComplete = false;
};
