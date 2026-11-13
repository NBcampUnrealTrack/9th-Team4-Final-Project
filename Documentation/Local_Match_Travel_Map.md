# 매칭 성공 후 이동할 맵 지정 (로컬 IP 매칭)

`feat/test-match` 브랜치의 로컬 IP 매칭 이동 흐름만 가져왔고, 이동할 맵을 블루프린트에서 고를 수 있게 바꿨습니다.

## 흐름

1. 대기 서버가 `ANF_LocalMatchLobbyGameMode`(또는 이 클래스를 상속한 BP)로 실행됩니다.
2. 클라이언트는 `-NFLocalMatchAddress=IP:7777`로 실행합니다. 매칭 시작을 누르면 대기 서버로 `ClientTravel` 합니다.
3. 대기 서버에서 각자 매칭 시작을 누르고 4명(`NF_LocalMatchRules::PlayerCount`)이 모두 등록되면, 서버가 `MatchMap?listen?game=MatchGameModeClass`로 `ServerTravel` 합니다.

## 맵 바꾸는 법

1. 콘텐츠 브라우저에서 블루프린트 클래스를 만들고 부모를 `NF_LocalMatchLobbyGameMode`로 정합니다. 예: `BP_NF_LocalMatchLobbyGameMode`
2. Class Defaults > **Match|Travel**에서 아래 속성을 바꿉니다.
   - `Match Map`: 매칭 성공 후 이동할 맵입니다. 기본값은 `/Game/ProjectNF/Dev/Level/ReleaseLevel/Release_0_1_0_Level`입니다. 비어 있거나 잘못되면 DevLevel로 대체됩니다.
   - `Match Game Mode Class`: 이동한 맵에서 `?game=`으로 강제할 GameMode입니다. 기본값은 `BP_NF_TestGameMode`입니다. 비워 두면 맵의 World Settings에 지정된 GameMode를 씁니다.
3. 대기 서버를 이 BP로 실행합니다.
   - 실행 인자: `'/Engine/Maps/Entry?game=/Game/<경로>/BP_NF_LocalMatchLobbyGameMode.BP_NF_LocalMatchLobbyGameMode_C'`
   - 또는 대기 맵의 World Settings에서 GameMode Override를 이 BP로 지정합니다.

C++ 클래스를 그대로 쓰면(`?game=/Script/Project_NF.NF_LocalMatchLobbyGameMode`) ReleaseLevel + `BP_NF_TestGameMode`로 이동합니다.

## 대체 동작

- `Match Map`이 비어 있거나 해당 맵 패키지가 없으면, 경고 로그를 남기고 DevLevel로 이동합니다. 패키징 빌드에 쿡되지 않은 맵도 패키지가 없는 것으로 처리됩니다.
  - 로그: `LogProject_NF: Warning: [LocalMatch] MatchMap ... Falling back to /Game/ProjectNF/Dev/Level/DevLevel.`
- `Match Game Mode Class`의 BP가 없으면 경고를 남기고 `?game=` 없이 이동합니다.
- 클라이언트는 대기 서버의 GameState에서 복제된 맵 이름을 받아, 그 맵이 로드되면 매칭 상태를 `InProgress`로 바꿉니다.

## 패키징 주의

- 지정한 맵은 패키징에 포함되어야 합니다. 포함되지 않으면 패키징 빌드에서는 DevLevel로 대체됩니다.
- 현재 `Config/DefaultGame.ini`에는 `MapsToCook`(Project Settings > Packaging > **List of maps to include in a packaged build**)이 비어 있습니다. 이 경우 언리얼은 프로젝트의 모든 맵을 쿡하므로 지정한 맵도 자동으로 들어갑니다.
- 나중에 이 목록을 채우거나 "Cook only maps"를 켜면, `Match Map`에 지정한 맵과 DevLevel(대체 맵)을 반드시 목록에 추가해야 합니다.
- 대기 서버에서 쓰는 `/Engine/Maps/Entry`와 `Match Game Mode Class`의 BP도 쿡되어야 합니다. GameMode BP는 맵이나 다른 애셋에서 참조하지 않으면 빠질 수 있으니, 필요하면 Additional Asset Directories to Cook에 넣어 주세요.

## 참고

- `NF_GameMode`/`NF_TestGameMode`의 1인 팀(솔로 팀) 변경은 가져오지 않았습니다. 현재 `BP_NF_TestGameMode`는 4명을 2인 2팀으로 배정합니다.
- `DefaultEngine.ini`의 NetDriver(SteamSockets, IP fallback)는 바꾸지 않았습니다. `-nosteam`으로 IP 테스트가 안 되면 `feat/test-match`처럼 GameNetDriver를 `IpNetDriver`로 바꿔야 할 수 있습니다.
- 실행 예시는 `feat/test-match` 브랜치의 `Documentation/Local_8_Player_Match.md`를 참고하세요.
