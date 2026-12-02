# 수류탄 첫 충돌 후 물리 전환

C++ 변경을 빌드하고 에디터를 다시 연 다음 BP_NF_Grenade에서 설정한다.
이 작업에서는 컴파일과 테스트 실행을 하지 않았다.

- NF_ProjectileLaunch → Impact Physics → Simulate Physics After Impact: 체크
- Impact Angular Velocity: 전환 시 로컬 축 기준 회전 속도(deg/s). 기본 (0, 180, 0).
  더 약하게 돌리려면 Y를 60~90 정도로 낮춘다. (0, 0, 0)이면 추가 회전을 주지 않는다.
- ProjectileMovement → Should Bounce: 체크. 첫 바운스의 반사·마찰이 적용된 속도를 물리에 전달한다.
  바운스가 꺼져 있으면 충돌 정지 후 선속도 0으로 물리를 시작한다.
- NF_Detonation → Mode: Fuse, Stick on Impact: 해제
- Capsule: Movable, 피직스 시뮬레이트는 처음에 해제. 물리 전환은 코드가 처리한다.
- 외형 StaticMesh: Capsule의 자식, Simulate Physics 해제, NoCollision.

첫 유효 충돌에서 서버가 한 번만 전환한다. ProjectileMovement의 충돌 콜백 처리와
경쟁하지 않도록 다음 틱에 전환하며, 이후에는 루트 충돌체가 물리를 시뮬레이션한다.
추가 비행용 메시 회전은 정지하며, 액터의 ReplicatedMovement가 물리 상태와 속도를 동기화한다.
후속 물리 운동의 마찰/반발은 Capsule의 피직스 머티리얼을 따른다.
Fuse 타이머는 최초 투척 시점부터 그대로 유지된다. 폭발하면 예약된 전환과 물리를 정지한다.
Impact / FuseOrImpact 폭발이나 점착 옵션과 함께 사용하지 않는다.
프리뷰는 첫 충돌 이전의 탄도만 표시하며 이후의 물리 굴림은 예측하지 않는다.

진단: nf.Skill.ProjectileDebug 1 → 정상 전환 시 Stage=ImpactPhysics 로그.
자동화 테스트: NF.Skills.Projectile.ImpactPhysics (소스 추가, 실행하지 않음).
