#include "Core/Match/NF_ServerDirectory.h"

#include "Project_NF.h"
#include "GenericPlatform/GenericPlatformHttp.h"
#include "HttpModule.h"
#include "Interfaces/IHttpResponse.h"
#include "Dom/JsonObject.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	// 쓰기 비밀 키. 서버 실행 인자 또는 환경 변수로만 받는다(클라 패키지 설정에는 넣지 않는다).
	FString GetDirectorySecret()
	{
		FString Secret;
		if (!FParse::Value(FCommandLine::Get(), TEXT("NFDirectorySecret="), Secret) || Secret.IsEmpty())
		{
			Secret = FPlatformMisc::GetEnvironmentVariable(TEXT("NF_DIRECTORY_SECRET"));
		}
		return Secret.TrimStartAndEnd();
	}

	// Firebase 키에 못 쓰는 문자( . $ # [ ] / )가 없는 큐 ID만 받는다.
	FString MakeQueueKey(const FName QueueId)
	{
		FString Key = QueueId.ToString().ToLower();
		for (TCHAR& C : Key)
		{
			if (!FChar::IsAlnum(C) && C != TEXT('_') && C != TEXT('-')) C = TEXT('_');
		}
		return Key;
	}

	int64 UnixMilliseconds(const FDateTime& Time)
	{
		return (Time - FDateTime(1970, 1, 1)).GetTicks() / ETimespan::TicksPerMillisecond;
	}
}

FString NF_ServerDirectory::GetDirectoryUrl()
{
	FString Url;
	GConfig->GetString(TEXT("NF.Matchmaking"), TEXT("ServerDirectoryUrl"), Url, GGameIni);
	Url.TrimStartAndEndInline();
	Url.RemoveFromEnd(TEXT("/"));
	return Url;
}

// ---------------------------------------------------------------------------------------------
// 서버 쪽
// ---------------------------------------------------------------------------------------------

void FNFServerDirectoryEntry::Publish(const FName QueueId, const uint64 ServerSteamId, const FString& Address, const int32 RulesVersion, const bool bBusy)
{
	const FString BaseUrl = NF_ServerDirectory::GetDirectoryUrl();
	if (BaseUrl.IsEmpty() || QueueId.IsNone() || ServerSteamId == 0 || Address.IsEmpty()) return;

	const FString Secret = GetDirectorySecret();
	if (Secret.IsEmpty() && !bWarnedNoSecret)
	{
		bWarnedNoSecret = true;
		UE_LOG(LogProject_NF, Warning, TEXT("[ServerDirectory] No write key (-NFDirectorySecret= or NF_DIRECTORY_SECRET). Writing without auth only works if the database rules allow it."));
	}

	EntryUrl = FString::Printf(TEXT("%s/nf_servers/%s/%llu.json"), *BaseUrl, *MakeQueueKey(QueueId), ServerSteamId);
	const FString RequestUrl = Secret.IsEmpty() ? EntryUrl : EntryUrl + TEXT("?auth=") + FGenericPlatformHttp::UrlEncode(Secret);
	// "updated"는 Firebase 서버 시각으로 채운다. 클라는 응답 Date 헤더(같은 서버 시각)와 비교해 오래된 항목을 거른다.
	const FString Body = FString::Printf(TEXT("{\"address\":\"%s\",\"rules\":%d,\"state\":\"%s\",\"updated\":{\".sv\":\"timestamp\"}}"),
		*Address.ReplaceCharWithEscapedChar(), RulesVersion, bBusy ? TEXT("busy") : TEXT("idle"));

	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(RequestUrl);
	Request->SetVerb(TEXT("PUT"));
	Request->SetHeader(TEXT("Content-Type"), TEXT("application/json"));
	Request->SetContentAsString(Body);
	Request->SetTimeout(8.0f);
	const FString LogAddress = Address;
	const bool bFirst = !bLoggedFirstPublish;
	bLoggedFirstPublish = true;
	Request->OnProcessRequestComplete().BindLambda([LogAddress, bBusy, bFirst](FHttpRequestPtr, FHttpResponsePtr Response, bool bSucceeded)
	{
		const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
		if (!bSucceeded || Code < 200 || Code >= 300)
		{
			UE_LOG(LogProject_NF, Warning, TEXT("[ServerDirectory] Write failed (HTTP %d): %s"), Code,
				Response.IsValid() ? *Response->GetContentAsString().Left(200) : TEXT("no response"));
			return;
		}
		if (bFirst)
		{
			UE_LOG(LogProject_NF, Display, TEXT("[ServerDirectory] Registered %s (%s)."), *LogAddress, bBusy ? TEXT("busy") : TEXT("idle"));
		}
	});
	Request->ProcessRequest();
}

void FNFServerDirectoryEntry::Remove()
{
	if (EntryUrl.IsEmpty()) return;
	const FString Secret = GetDirectorySecret();
	const FString RequestUrl = Secret.IsEmpty() ? EntryUrl : EntryUrl + TEXT("?auth=") + FGenericPlatformHttp::UrlEncode(Secret);
	const TSharedRef<IHttpRequest, ESPMode::ThreadSafe> Request = FHttpModule::Get().CreateRequest();
	Request->SetURL(RequestUrl);
	Request->SetVerb(TEXT("DELETE"));
	Request->SetTimeout(3.0f);
	Request->ProcessRequest();
	EntryUrl.Reset();
	UE_LOG(LogProject_NF, Display, TEXT("[ServerDirectory] Removed this server's entry."));
}

// ---------------------------------------------------------------------------------------------
// 클라 쪽
// ---------------------------------------------------------------------------------------------

FNFServerDirectoryQuery::~FNFServerDirectoryQuery()
{
	Cancel();
}

bool FNFServerDirectoryQuery::Start(const FName QueueId, const int32 RulesVersion)
{
	Cancel();
	const FString BaseUrl = NF_ServerDirectory::GetDirectoryUrl();
	if (BaseUrl.IsEmpty() || QueueId.IsNone()) return false;

	ExpectedQueue = QueueId;
	ExpectedRules = RulesVersion;
	Results.Reset();
	bComplete = false;
	bFailed = false;

	ActiveRequest = FHttpModule::Get().CreateRequest();
	ActiveRequest->SetURL(FString::Printf(TEXT("%s/nf_servers/%s.json"), *BaseUrl, *MakeQueueKey(QueueId)));
	ActiveRequest->SetVerb(TEXT("GET"));
	ActiveRequest->SetTimeout(6.0f);
	ActiveRequest->OnProcessRequestComplete().BindSP(AsShared(), &FNFServerDirectoryQuery::HandleResponse);
	if (!ActiveRequest->ProcessRequest())
	{
		ActiveRequest.Reset();
		return false;
	}
	UE_LOG(LogProject_NF, Display, TEXT("[ServerDirectory] Looking up idle %s servers (rules %d)."), *QueueId.ToString(), RulesVersion);
	return true;
}

void FNFServerDirectoryQuery::Cancel()
{
	if (ActiveRequest.IsValid())
	{
		ActiveRequest->OnProcessRequestComplete().Unbind();
		ActiveRequest->CancelRequest();
		ActiveRequest.Reset();
	}
}

void FNFServerDirectoryQuery::HandleResponse(FHttpRequestPtr Request, FHttpResponsePtr Response, const bool bSucceeded)
{
	if (Request != ActiveRequest) return;
	ActiveRequest.Reset();
	bComplete = true;
	Results.Reset();

	const int32 Code = Response.IsValid() ? Response->GetResponseCode() : 0;
	if (!bSucceeded || Code < 200 || Code >= 300)
	{
		UE_LOG(LogProject_NF, Warning, TEXT("[ServerDirectory] Lookup failed (HTTP %d)."), Code);
		bFailed = true;
		return;
	}

	// 명부의 "updated"는 Firebase 서버 시각이다. 응답의 Date 헤더(같은 서버 시각)와 비교해 PC 시계 차이를 피한다.
	FDateTime ServerNow = FDateTime::UtcNow();
	FDateTime HeaderTime;
	if (FDateTime::ParseHttpDate(Response->GetHeader(TEXT("Date")), HeaderTime))
	{
		ServerNow = HeaderTime;
	}
	const int64 NowMs = UnixMilliseconds(ServerNow);
	// Date 헤더는 초 단위라 최대 1초 늦을 수 있다.
	const int64 StaleMs = static_cast<int64>(NF_ServerDirectory::StaleSeconds * 1000.0) + 1000;

	TSharedPtr<FJsonObject> Root;
	const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(Response->GetContentAsString());
	if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
	{
		// 서버가 하나도 없으면 Firebase는 null을 돌려준다.
		UE_LOG(LogProject_NF, Display, TEXT("[ServerDirectory] No %s servers registered."), *ExpectedQueue.ToString());
		return;
	}

	struct FEntry { FString Address; int64 Updated = 0; };
	TArray<FEntry> Idle;
	int32 Total = 0, Busy = 0, Stale = 0, OtherRules = 0;
	for (const TPair<FString, TSharedPtr<FJsonValue>>& Pair : Root->Values)
	{
		const TSharedPtr<FJsonObject>* EntryObject = nullptr;
		if (!Pair.Value.IsValid() || !Pair.Value->TryGetObject(EntryObject) || !EntryObject) continue;
		++Total;
		FString Address, State;
		int32 Rules = 0;
		double Updated = 0.0;
		(*EntryObject)->TryGetStringField(TEXT("address"), Address);
		(*EntryObject)->TryGetStringField(TEXT("state"), State);
		(*EntryObject)->TryGetNumberField(TEXT("rules"), Rules);
		(*EntryObject)->TryGetNumberField(TEXT("updated"), Updated);
		if (Address.IsEmpty()) continue;
		if (Rules != ExpectedRules) { ++OtherRules; continue; }
		if (NowMs - static_cast<int64>(Updated) > StaleMs) { ++Stale; continue; }
		if (!State.Equals(TEXT("idle"), ESearchCase::IgnoreCase)) { ++Busy; continue; }
		Idle.Add({ Address, static_cast<int64>(Updated) });
	}
	// 최근에 갱신된(=살아 있을 가능성이 가장 높은) 서버부터 시도한다.
	Idle.Sort([](const FEntry& A, const FEntry& B) { return A.Updated > B.Updated; });
	for (const FEntry& Entry : Idle)
	{
		Results.AddUnique(Entry.Address);
	}
	UE_LOG(LogProject_NF, Display, TEXT("[ServerDirectory] %s: %d idle of %d registered (busy %d, stale %d, other rules %d)%s%s"),
		*ExpectedQueue.ToString(), Results.Num(), Total, Busy, Stale, OtherRules,
		Results.Num() > 0 ? TEXT(": ") : TEXT(""), *FString::Join(Results, TEXT(", ")));
}
