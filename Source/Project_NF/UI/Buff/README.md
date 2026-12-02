# 공통 버프창 상태 조회

`NF_BuffStatusComponent`가 서버에서 출혈·버서커·불굴 상태를 수집하고 소유 클라이언트에 복제한다. 기존 플레이어 클래스에 컴포넌트를 직접 추가하지 않는다. 패시브가 부여되면 캐릭터에 자동 생성되며, 출혈만 걸린 대상에게도 자동 생성된다. 이미 같은 컴포넌트가 있으면 재사용한다.

## 위젯 연결

1. `Get Owning Player Pawn` → `Find Buff Status Component`로 소유 캐릭터의 컴포넌트를 찾는다.
2. 컴포넌트 복제가 HUD 생성보다 늦을 수 있다. 유효하지 않으면 잠시 후 다시 찾고, 유효해진 뒤 이벤트를 한 번만 연결한다.
3. `On Buff Statuses Changed`에 버프창 갱신 함수를 바인딩한다. 연결 직후에도 갱신 함수를 한 번 호출해 현재 상태를 표시한다.
4. 갱신 함수에서 `Get Buff Statuses` → 각 `NF Buff Status Entry`를 읽어 아이콘·스택을 표시한다. 목록에서 빠진 항목은 제거한다.
5. 남은 시간은 `Get Remaining Time(Status)`으로 갱신한다. 초마다 상태 변경 이벤트가 오지는 않는다. UI 타이머/틱에서 시간 표시를 갱신하되 이벤트를 매번 재바인딩하지 않는다.
6. 리스폰/빙의 변경 시 이전 컴포넌트의 이벤트 연결을 해제하고 새 캐릭터의 컴포넌트로 다시 연결한다.

특정 상태만 필요하면 `Get Buff Status(EffectTag)`를 사용한다. 반환값 false는 해당 효과가 현재 활성화되지 않았다는 뜻이다. GA의 `Is Active`는 장착형 패시브의 버프 활성 여부와 다르므로 UI에서는 이 공통 데이터를 사용한다.

| EffectTag | 표시 기준 |
|---|---|
| `UI.Status.Bleed` | 대상에게 걸린 모든 공격자의 출혈 스택 합계. 디버프 |
| `UI.Status.Berserker` | 버서커의 현재 스택. 버프 |
| `UI.Status.Indomitable` | 보호 효과가 유지되는 동안 1스택. 쿨타임은 이 항목에 포함하지 않음 |
| `UI.Status.OutOfCombatRegen` | 비전투 회복 진행 중 1스택. 전투 재개/최대 체력에서 제거 |
| `State.KeyHolder` | 열쇠 소지 중. 버프 (아이콘 2개: 소지 + 소지 버프) |
| `State.Debuff.LowestContributionPenalty` | 보스 기여도 최하위 팀 최대 실드 감소. 디버프 |
| `State.Buff.SkillDamageReduction` | 스킬 피해 감소. 버프 |
| `State.Stunned` | 기절. 디버프 |

위 네 항목은 ASC 상태 태그를 그대로 EffectTag로 전달한다. 감시 목록은 `NF_BuffStatusComponent.cpp`의 `GetTagStatusSources()`에 있다. 태그를 부여한 GE가 있으면 가장 늦게 끝나는 GE의 시간을, GE 없이 붙은 태그나 무기한 GE는 무기한으로 표시한다. 새 상태를 추가할 때는 이 목록에 한 줄 추가하고 `DA_NF_BuffIcons`에 아이콘 행을 추가한다.

모든 플레이어 캐릭터는 `ANF_Player::PossessedBy`(서버)에서 `EnsureForActor`로 컴포넌트를 붙인다(패시브가 없어도 상태 표시 가능).

## HUD 버프창

`WBP_NF_BuffDebuff`(부모 `UNF_BuffDebuffWidget`)는 HUD가 넘겨준 `UNF_BuffDebuffViewModel`의 `Statuses`를 읽고, Class Defaults의 `IconData`(`DA_NF_BuffIcons`)에서 EffectTag로 아이콘을 찾아 `HB_Buffs`에 `IconWidgetClass`(`WBP_NF_BuffIcon`) 칸을 만든다. 행이 없는 상태는 표시하지 않으며, `SortOrder`가 작은 아이콘이 왼쪽에 온다.

아이콘·이름은 UI에서 EffectTag에 매핑한다. 위 태그는 버프창 식별자이며 실제 ASC에 같은 상태 태그를 부여한다는 의미는 아니다.

## 공통 데이터

- `bActive`: 현재 효과가 켜져 있는지. 목록은 활성 항목만 반환한다.
- `StackCount` / `MaxStackCount`: 현재/최대 스택. 여러 출처가 있으면 각각 합산한다.
- `bIsDebuff`: 출혈 true, 버서커·불굴 false.
- `bInfinite`: 무기한 여부. true이면 시간 표시를 숨긴다. 무기한 효과의 Remaining Time은 0이다.
- `Duration` / `EndServerTime`: 기준 지속시간과 서버 종료 시각. Remaining Time은 서버 시각에 맞춰 계산한다.

출혈처럼 출처별로 만료 시점이 다르면 스택은 합산하고 시간은 마지막으로 만료되는 효과를 기준으로 표시한다. 먼저 끝난 출혈의 스택은 다음 상태 수집 때 합계에서 빠진다. 유한/무기한 버프가 합쳐지면 무기한으로 표시한다.

서버는 0.1초 간격으로 변경을 확인하고 내용이 달라질 때만 목록을 복제/알림한다. 출혈 적용 직후에는 즉시 수집한다. 소유 플레이어의 버프창용 데이터이며 다른 플레이어의 버프 목록을 보여주는 기능은 포함하지 않는다. UI 위젯이나 이미지 에셋은 생성하지 않았다.

`NF.UI.BuffStatus.SharedSnapshotAndCleanup` 테스트 소스는 출혈 합산/출처별 제거, 버서커의 유한·무기한 스택, 불굴 보호 종료, 스킬 해제에 따른 제거를 확인한다. 빌드·테스트 실행과 실제 네트워크 PIE 확인은 수행하지 않았다.
