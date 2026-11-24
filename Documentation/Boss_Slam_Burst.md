# 내려찍기 8방향 투사체 패턴 (HandWalker 1패턴)

`NFGA_BossSlamBurst` + `NF_BossLinearProjectile`.

- 내려찍기를 `SlamCount`(기본 3)번 반복한다. 매 회차:
  1. `bFaceNearestPlayer`가 켜져 있으면 `FaceTargetRange`(기본 50m) 안의 가장 가까운 생존 플레이어 쪽으로
     메시 정면(`MeshForwardAxis`, 기본 메시 +Y)을 `TurnDuration`(0.35초) 동안 돌린다. 대상이 없으면 회전하지 않는다.
  2. `SlamMontage`를 재생한다. `ImpactTime`(애니 기준 1.70초, 재생 속도 반영)에 바닥을 찍는다.
  3. 착지 지점에서 `ProjectileCount`(기본 8)발을 360°/개수 간격(45°)으로 동시에 발사한다. 경고 데칼은 없다.
  4. 몽타주가 끝나고 `SlamInterval`(0.2초) 뒤 다음 회차를 시작한다. 3회차 몽타주가 끝나면 GA가 종료된다.
- 보스 액터는 이동하지 않는다. Attack3는 앞으로 약 4~5m 도약하는 애니메이션(루트 본 고정)이라,
  재생이 끝나면 메시가 원래 자리로 돌아간다. 착지 지점은 메시 공간 오프셋
  `ImpactMeshOffset`(기본 (0, 400, 0))을 바닥으로 투영해서 구한다. BP의 메시 회전/스케일이 반영된다.
- 첫 투사체 방향은 메시 정면 + `ProjectileAngleOffset`. `ProjectileAngleStepPerSlam`을 22.5로 두면
  회차마다 8방향이 엇갈린다(기본 0 = 매번 같은 방향).

## 투사체 (`NF_BossLinearProjectile`)

- 지면에서 `ProjectileHeight`(60cm), 착지점에서 `ProjectileSpawnRadius`(100cm) 떨어진 곳에서 출발한다.
- `ProjectileSpeed`(1200cm/s)로 직진하고 `ProjectileMaxDistance`(25m)를 가면 사라진다.
- 서버가 매 틱 이동 구간을 반경 `ProjectileHitRadius`(60cm) 구체로 Sweep해서 생존 플레이어를 찾는다.
  플레이어마다 한 번만 피해를 준다. 기본은 첫 명중 시 소멸하며, BP에서 `bDestroyOnPlayerHit`를 끄면 관통한다.
- `bStopOnWorldStatic`이 켜져 있으면 벽(WorldStatic)에 닿을 때 소멸한다. 중심선으로만 검사하므로 바닥에는 막히지 않는다.
- 클라이언트는 복제된 속도로 직접 직선 이동하므로(이동 복제 없음) 끊김이 없다. 소멸은 서버가 복제한다.
- 정상 종료 후에도 날아가는 투사체는 유지된다. GA가 취소되면(보스 사망 등) 남은 투사체를 제거한다.

## 피해

- `DT_BossCombat` 행의 `PatternDamage`에 `Boss.Damage.SlamBurst.Projectile`을 추가한다. 없으면 GA의 `Damage`(30)를 쓴다.
- GE는 `DamageEffectClass`가 비어 있으면 `DA_NF_DamageGE`의 CommonDamageEffectClass를 사용한다.

## BP 설정

1. GA BP: `NFGA_BossSlamBurst` 파생. `NF|Boss|Slam Burst|Animation`의 `SlamMontage`에
   `Anim_SciFi_HandWalker_Attack3_Montage`(Boss_Hand 애님 폴더)를 지정한다.
2. 투사체 BP(선택): `NF_BossLinearProjectile` 파생. 메시와 `HitNiagaraSystem`을 지정하고 GA의 `ProjectileClass`에 넣는다.
   비우면 기본 구체 메시를 쓴다.
3. 착지 연출: GA의 `ImpactNiagara`를 지정하거나, `Event OnSlamImpact(SlamIndex, ImpactLocation)`에서
   `Spawn Replicated Boss Niagara`를 호출한다. 둘 다 쓰면 두 번 재생된다.
4. 보스 BP의 `CombatPatternAbilities`(또는 StateTree의 `NF Activate Boss Gameplay Ability`)에 GA BP를 추가한다.

## 실행 점검

PIE에서 확인할 것: 회차마다 가장 가까운 플레이어 쪽으로 회전, 착지 순간과 투사체 발사 시점 일치,
착지점 위치(필요하면 `ImpactMeshOffset`/`ImpactTime` 조정), 8방향 간격, 명중 시 1회 피해와 소멸,
벽 충돌 소멸, 보스 사망 시 투사체 제거, 리슨/데디케이티드 서버에서 클라이언트 투사체 위치 일치.
