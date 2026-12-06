# 에디터용 Regacy 스킬 클래스

## 기준과 목적

기준 커밋은 `ab80de36cbdb5819743b1b12bae2a4756f881bd1`이다. 2026-11-02 스킬 베이스 분리 직전 코드를 현재 프로젝트에 별도 타입으로 등록하도록 옮겼다.
리팩터링 전후 클래스 디폴트와 책임 구조를 에디터에서 비교하거나 별도 BP를 만드는 용도다.

## 에디터에서 사용

C++ 빌드 후 에디터를 다시 실행한다. 이 작업에서는 빌드/UHT/BP 컴파일을 실행하지 않았다.

- 데이터 에셋 생성: `NF Skill Data Asset (Regacy)` / `NF_RegacySkillDataAsset` 검색.
- GA BP 부모: 모든 클래스에서 `NFGA_RegacySkillBase` 검색.
- 실행 액터 BP 부모: `NF_RegacySkillExecutionActor` 검색.
- 프리뷰 BP 부모: `NF_RegacySkillPreviewActor` 검색.
- 예시 에셋 이름: `DA_Regacy_Test`, `BP_GA_Regacy_Test`, `BP_Regacy_Execution`, `BP_Regacy_Preview`.

GA 클래스 디폴트에서 Skill Type, Skill Category, Build Cost, Execution Actor Class, Cast Time, Passive Effects 등을 한 베이스에서 설정한다.
Regacy DA의 Ability Class에는 Regacy GA BP를, Regacy GA의 Execution Actor Class / Preview Actor Class에는 Regacy 실행/프리뷰 BP를 지정한다.
기존 에셋의 부모나 원본 DA 연결은 자동 변경하지 않는다.

## 원본과 달라진 호환 처리

- 클래스·enum·실행 Frame·delegate 이름에 Regacy를 붙여 현재 타입과의 충돌을 방지했다.
- DA는 현재 빌드 원본 DA 부모 `NF_BuildItemSourceDataAsset`을 상속한다. 기존 종류·코스트 조회 로직과 AbilityClass/AbilityLevel/Icon 설정은 유지한다.
- 프리뷰는 현재 Active GA 전용 캐스팅에 의존하지 않도록 당시 Preview를 함께 분리했다.
- 타기팅·효과·폭발 등 컴포넌트와 피해 라이브러리는 현재 프로젝트 버전을 공유한다. 프로젝트 전체를 과거 시점으로 되돌린 것은 아니다.

## 현재 입력/상점 시스템과의 범위

Regacy GA는 당시처럼 `UGameplayAbility`를 직접 상속한다. 현재 `NFGA_ActiveSkillBase` 전용 입력 라우팅이나 스킬 DA 기반 UI 자동 연동 대상은 아니다.
에디터에서 설정 비교와 BP 생성은 가능하도록 소스를 추가했지만, 기존 스킬을 Regacy로 교체해 현행 플레이어 입력으로 바로 실행하는 호환 작업은 포함하지 않았다.
독립 테스트에서는 서버 ASC에 GA를 부여하고 기존 GAS/BP 활성화 경로를 사용한다. 목표 데이터가 필요한 스킬은 서버의 PrepareConfirmedTargetData 처리가 선행되어야 한다.

원본 바이트를 그대로 보관한 자료는 저장소 루트 `REGACY/Skill_BeforeRefactor_20261102`에 남아 있다.
