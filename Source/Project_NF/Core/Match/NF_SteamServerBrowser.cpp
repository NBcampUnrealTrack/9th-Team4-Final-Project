#include "Core/Match/NF_SteamServerBrowser.h"

#include "Project_NF.h"
#include "Core/Match/NF_MatchGameSession.h"
#include "Misc/ScopeLock.h"

FString FNFSteamServerBrowser::MakeServerAddress(const gameserveritem_t& Details, const bool bRelay)
{
	if (!bRelay)
	{
		return UTF8_TO_TCHAR(Details.m_NetAdr.GetConnectionAddressString());
	}
	// Steam 릴레이: 서버 SteamID로 접속하고, 게임 포트는 SteamSockets 가상 포트로 쓴다(서버 -port= 와 같은 값).
	if (!Details.m_steamID.IsValid() || !Details.m_steamID.BGameServerAccount())
	{
		return FString();
	}
	return FString::Printf(TEXT("steam.%llu:%u"), Details.m_steamID.ConvertToUint64(), static_cast<uint32>(Details.m_NetAdr.GetConnectionPort()));
}

FNFSteamServerBrowser::~FNFSteamServerBrowser()
{
	Cancel();
}

bool FNFSteamServerBrowser::Start(const FString& ServerTag)
{
	Cancel();

	ISteamMatchmakingServers* Servers = SteamMatchmakingServers();
	ISteamUtils* Utils = SteamUtils();
	if (!Servers || !Utils || ServerTag.IsEmpty())
	{
		return false;
	}

	{
		FScopeLock ScopeLock(&Lock);
		ExpectedTag = ServerTag;
		bRelayAddresses = ANF_MatchGameSession::UsesSteamRelay();
		Results.Reset();
		bComplete = false;
		bAwaitingRequest = true;
	}

	// 마스터 서버에서 거는 필터: 우리 게임(gamedir) + 큐·룰·상태 태그(map). 앱 ID는 요청 자체에 들어간다.
	MatchMakingKeyValuePair_t Filters[2];
	FCStringAnsi::Strncpy(Filters[0].m_szKey, "gamedir", sizeof(Filters[0].m_szKey));
	FCStringAnsi::Strncpy(Filters[0].m_szValue, ANF_MatchGameSession::SteamServerGameDir, sizeof(Filters[0].m_szValue));
	FCStringAnsi::Strncpy(Filters[1].m_szKey, "map", sizeof(Filters[1].m_szKey));
	FCStringAnsi::Strncpy(Filters[1].m_szValue, TCHAR_TO_UTF8(*ServerTag), sizeof(Filters[1].m_szValue));
	MatchMakingKeyValuePair_t* FilterPtr = Filters;

	const HServerListRequest Request = Servers->RequestInternetServerList(Utils->GetAppID(), &FilterPtr, UE_ARRAY_COUNT(Filters), this);
	{
		FScopeLock ScopeLock(&Lock);
		bAwaitingRequest = false;
		if (!Request)
		{
			return false;
		}
		// 콜백이 이 줄보다 먼저 와서 요청을 이미 채택했을 수도 있다.
		ActiveRequest = Request;
	}
	UE_LOG(LogProject_NF, Display, TEXT("[ServerBrowser] Searching Steam server list for %s (app %u)."), *ServerTag, Utils->GetAppID());
	return true;
}

void FNFSteamServerBrowser::Cancel()
{
	HServerListRequest Request = nullptr;
	{
		FScopeLock ScopeLock(&Lock);
		Request = ActiveRequest;
		ActiveRequest = nullptr;
	}
	if (Request)
	{
		if (ISteamMatchmakingServers* Servers = SteamMatchmakingServers())
		{
			// 진행 중인 조회를 취소하고 요청을 해제한다. 이후 이 요청의 콜백은 오지 않는다.
			Servers->ReleaseRequest(Request);
		}
	}
}

bool FNFSteamServerBrowser::AcceptsRequestLocked(HServerListRequest Request)
{
	// RequestInternetServerList가 반환되기 전에 다른 스레드에서 콜백이 먼저 올 수 있다. 그때는 그 요청을 채택한다.
	if (bAwaitingRequest && !ActiveRequest)
	{
		ActiveRequest = Request;
	}
	return Request && Request == ActiveRequest;
}

bool FNFSteamServerBrowser::IsComplete() const
{
	FScopeLock ScopeLock(&Lock);
	return bComplete;
}

TArray<FNFSteamServerBrowser::FFoundServer> FNFSteamServerBrowser::GetResults() const
{
	TArray<FFoundServer> Copy;
	{
		FScopeLock ScopeLock(&Lock);
		Copy = Results;
	}
	// 응답이 확인된 서버(핑 순)를 먼저, 목록에만 있고 응답하지 않은 서버를 뒤에 둔다.
	Copy.Sort([](const FFoundServer& A, const FFoundServer& B)
	{
		if (A.bResponded != B.bResponded) return A.bResponded;
		return A.PingMs < B.PingMs;
	});
	return Copy;
}

void FNFSteamServerBrowser::ServerResponded(HServerListRequest Request, int ServerIndex)
{
	ISteamMatchmakingServers* Servers = SteamMatchmakingServers();
	gameserveritem_t* Details = Servers ? Servers->GetServerDetails(Request, ServerIndex) : nullptr;
	if (!Details)
	{
		return;
	}
	const FString Map = UTF8_TO_TCHAR(Details->m_szMap);
	const gameserveritem_t DetailsCopy = *Details;
	const int32 Ping = Details->m_nPing;
	const uint32 AppId = Details->m_nAppID;
	const uint32 MyAppId = SteamUtils() ? SteamUtils()->GetAppID() : 0;

	FScopeLock ScopeLock(&Lock);
	if (!AcceptsRequestLocked(Request))
	{
		return;
	}
	const FString Address = MakeServerAddress(DetailsCopy, bRelayAddresses);
	if (Address.IsEmpty())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ServerBrowser] Skipped %s: no game server SteamID for a Steam relay connection."),
			UTF8_TO_TCHAR(DetailsCopy.m_NetAdr.GetConnectionAddressString()));
		return;
	}
	// 마스터 서버 목록은 늦게 갱신되므로, 서버가 지금 응답한 맵 이름(=idle 상태)인지 다시 확인한다.
	if (AppId != MyAppId || !Map.Equals(ExpectedTag, ESearchCase::IgnoreCase))
	{
		UE_LOG(LogProject_NF, Verbose, TEXT("[ServerBrowser] Skipped %s (map %s)."), *Address, *Map);
		return;
	}
	for (FFoundServer& Existing : Results)
	{
		if (Existing.Address == Address)
		{
			Existing.bResponded = true;
			Existing.PingMs = Ping;
			return;
		}
	}
	Results.Add({ Address, Ping, true });
	UE_LOG(LogProject_NF, Display, TEXT("[ServerBrowser] Found %s (%d ms)."), *Address, Ping);
}

void FNFSteamServerBrowser::ServerFailedToRespond(HServerListRequest Request, int ServerIndex)
{
	// 목록에는 있지만 조회 포트(UDP 27015~)에 응답하지 않은 서버.
	// 조회 포트를 열지 않았거나, 서버와 같은 공유기 안이라 공인 IP로 되돌아오는 접속이 막힌 경우다.
	// 게임 포트로는 접속될 수 있으므로 후순위 후보로 둔다. 상태(idle/busy)는 확인하지 못했으니
	// 이미 잡힌 서버면 접속 시 NF_SERVER_BUSY로 거절되어 다음 후보로 넘어간다.
	ISteamMatchmakingServers* Servers = SteamMatchmakingServers();
	gameserveritem_t* Details = Servers ? Servers->GetServerDetails(Request, ServerIndex) : nullptr;
	if (!Details)
	{
		return;
	}
	const gameserveritem_t DetailsCopy = *Details;

	FScopeLock ScopeLock(&Lock);
	if (!AcceptsRequestLocked(Request))
	{
		return;
	}
	// Steam 릴레이에서는 조회 포트 응답이 없어도 정상이다(포트를 열지 않으므로). 마스터 서버 목록의 SteamID로 접속한다.
	const FString Address = MakeServerAddress(DetailsCopy, bRelayAddresses);
	if (Address.IsEmpty())
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ServerBrowser] %s is listed without a game server SteamID; cannot reach it through the Steam relay."),
			UTF8_TO_TCHAR(DetailsCopy.m_NetAdr.GetConnectionAddressString()));
		return;
	}
	for (const FFoundServer& Existing : Results)
	{
		if (Existing.Address == Address) return;
	}
	Results.Add({ Address, MAX_int32, false });
	UE_LOG(LogProject_NF, Display, TEXT("[ServerBrowser] %s is listed but did not answer its query port; kept as a fallback."), *Address);
}

void FNFSteamServerBrowser::RefreshComplete(HServerListRequest Request, EMatchMakingServerResponse Response)
{
	FScopeLock ScopeLock(&Lock);
	if (!AcceptsRequestLocked(Request))
	{
		return;
	}
	bComplete = true;
	UE_LOG(LogProject_NF, Display, TEXT("[ServerBrowser] Search complete (response %d, %d servers)."), static_cast<int32>(Response), Results.Num());
}
