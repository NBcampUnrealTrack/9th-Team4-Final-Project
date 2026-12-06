# 스킬 베이스 리팩터링 이전 원본

- 기준: 2026-11-02 첫 분리 커밋 `8d1006b55`의 직전 상태.
- 원본 커밋: `ab80de36cbdb5819743b1b12bae2a4756f881bd1`.
- 요청한 이름대로 `REGACY` 폴더에 보관한다.

## 포함한 클래스

1. `Data/NF_SkillDataAsset.h/.cpp`: 당시 DA. AbilityClass/AbilityLevel/Icon을 보관하며 종류·코스트는 GA 기본값에서 조회한다.
2. `NFGA_SkillBase.h/.cpp`: 액티브 입력·프리뷰·실행과 패시브 GE·이벤트 관리가 함께 들어 있던 베이스.
3. `Execution/NF_SkillExecutionActor.h/.cpp`: 당시 조합형 스킬 실행 액터.

## 사용 범위

Git 원본 바이트를 그대로 복원한 비교·문서화용 스냅샷이다. 현재 클래스의 동작은 변경하지 않았다.
`Source` 밖에 두어 현재 Unreal 모듈 빌드에는 포함하지 않는다. 에디터에서 새 DA/BP 부모로 선택하는 클래스가 아니다.
옛 클래스·enum·generated header 이름을 유지하므로 현재 Source에 그대로 복사하면 중복 정의 또는 호환성 문제가 생길 수 있다.
옛 include가 참조하는 컴포넌트·인터페이스 전체를 함께 복원한 독립 실행 프로젝트는 아니다.

`manifest.json`에 원본 경로, 커밋, 파일 크기와 SHA-256을 기록했다.
빌드/UHT/BP 컴파일/PIE는 실행하지 않았다.
