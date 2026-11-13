# Steam 매칭(8인 2인 4팀) → 데디 서버 접속과 Match Map 지정

## 흐름

1. 클라이언트는 로비 맵에서 `UNF_MatchmakingSubsystem`으로 Steam 로비 매칭을 합니다. 8명이 모이면 로비 방장이 파티를 고려해 2인 4팀을 편성하고, 모두 `ServerPreparing` 상태가 됩니다.
2. 로비 방장이 데디 서버 주소를 Steam 로비 데이터 `NF_SERVER_ADDRESS`에 올립니다. 주소는 아래에서 읽습니다.
   - 실행 인자 `-NFServerAddress=HOST:7777` (우선)
   - `Config/DefaultGame.ini`의 `[NF.Matchmaking] DedicatedServerAddress=`
   - 또는 BP/코드에서 `HandleDedicatedServerReady("HOST:7777")` 호출
3. 8명 모두 그 주소로 `ClientTravel` 합니다. 접속 후 `NF_PlayerController`가 팀 편성을 서버로 보내면, `UNF_DedicatedMatchSubsystem`이 검증하고 TeamId를 적용합니다.
4. 접속 실패, 이동 실패, 6분 안에 준비가 끝나지 않으면 매칭 실패로 처리하고 로비로 돌아갑니다.

## 이동할 맵 바꾸기

클라이언트는 서버 주소로만 접속하므로, 플레이어가 도착하는 맵은 **데디 서버가 연 맵**입니다.

- **Project Settings > Game > NF Match > Match Map**에서 맵을 고릅니다(애셋 피커). 기본값은 `/Game/ProjectNF/Dev/Level/ReleaseLevel/Release_0_1_0_Level`입니다 (`DefaultGame.ini`의 `[/Script/Project_NF.NF_MatchSettings]`에도 지정됨).
  - 저장하면 `Config/DefaultGame.ini`의 `[/Script/Project_NF.NF_MatchSettings]`에 기록됩니다.
- 데디 서버는 시작할 때(`UNF_DedicatedMatchSubsystem::Initialize`) 이 값을 기본 맵으로 사용합니다.
- 서버 실행 인자에 맵을 직접 주면(`Project_NFServer.exe /Game/.../MyMap -port=7777`) 그 맵이 우선합니다.
- `Match Map`이 비었거나 맵이 없으면(쿡되지 않은 경우 포함) 경고 로그를 남기고 DevLevel로 대체합니다.
  - 로그: `LogProject_NF: Warning: [MatchSettings] MatchMap ... Falling back to /Game/ProjectNF/Dev/Level/DevLevel.`
- BP에서는 `NF Match Settings`의 `Resolve Match Map Package Name`으로 실제 사용될 맵 이름을 읽을 수 있습니다.

## 데디 서버 빌드

- 서버 타깃 `Source/Project_NFServer.Target.cs`를 추가했습니다. 서버 빌드는 소스 빌드 엔진이 필요합니다(런처 엔진은 Server 타깃을 빌드할 수 없음).
- 서버 실행 예: `Project_NFServer.exe -port=7777 -log`

## 패키징 주의

- `Match Map`에 지정한 맵과 DevLevel(대체 맵)은 반드시 패키징에 포함되어야 합니다.
- 현재 Project Settings > Packaging > **List of maps to include in a packaged build**(`MapsToCook`)가 비어 있어 프로젝트의 모든 맵이 쿡됩니다. 이 목록을 채우는 순간 목록에 있는 맵만 들어가니, 그때는 Match Map, DevLevel, 로비 맵을 모두 넣어야 합니다.

## 함께 바뀐 공유 설정과 애셋

`feat/build-match` 브랜치와 같은 설정입니다. 팀 전체에 영향을 줍니다.

- `Config/DefaultEngine.ini`
  - `[OnlineSubsystem] DefaultPlatformService=Steam` (이전에는 `Null`이었음. Steam 없이 데디 테스트하던 방식에 영향이 있을 수 있음)
  - `GameNetDriver`를 `IpNetDriver`로, `bUseSteamNetworking=false` (데디 서버에 IP:포트로 접속). SteamSockets 설정은 주석 처리
  - `GameDefaultMap=/Game/ProjectNF/Dev/Level/L_MatchLobby.L_MatchLobby` (클라이언트가 로비 맵에서 시작하고, 매치가 끝나면 로비 맵으로 돌아옴), `ServerDefaultMap=DevLevel`
  - 에디터 시작 맵(`EditorStartupMap`)은 DevLevel 그대로입니다.
- `Config/DefaultGame.ini`: `[NF.Matchmaking] DedicatedServerAddress=` 추가 (비어 있으면 `-NFServerAddress=`로 지정)
- 로비 애셋 추가: `Dev/Level/L_MatchLobby.umap`, `Dev/Core/Lobby/BP_NF_MatchLobbyGameMode`, `Dev/Core/Lobby/BP_NF_MatchLobbyPlayerController`
- Steam은 AppID 480(테스트용)입니다. 클라이언트는 Steam 클라이언트가 실행 중이어야 합니다.
