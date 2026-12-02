# 수류탄 투척 Notify 설정

2.2초 모션의 0.7초에 수류탄을 생성하고 나머지 모션을 유지하는 설정이다.
기존 완료 후 실행 및 차징 방식은 새 옵션을 켜지 않으면 그대로 유지된다.

1. 수류탄 DA에서 Execution Mode를 Instant, Cast Time을 0으로 설정한다.
2. Charge Montage는 비우고 Loop Charge Montage를 끈다.
3. Cast Montage에 전체 2.2초 던지기 몽타주를 지정한다.
4. Execute After Cast Montage Completes와 Loop Cast Montage는 끈다.
5. Execute On Cast Montage Notify를 켜고 Cast Montage Execution Notify는 SkillExecute로 둔다.
6. 몽타주 자체의 Notify 트랙에서 0.7초에 우클릭 → Add Notify → New Notify → SkillExecute를 추가한다.
   원본 애니메이션 시퀀스가 아니라 몽타주 트랙에 이름 있는 단발 Notify 하나를 배치한다.
7. DA와 몽타주를 저장한다. C++ 변경을 빌드한 뒤 에디터를 다시 열어야 새 옵션이 나타난다.

서버가 몽타주 Notify 위치를 읽어 실행한다. 렌더링 서버는 실제 재생 위치를,
전용 서버는 재생속도·속도 커브·몽타주 RateScale을 반영한 시계를 사용한다.
클라이언트 알림으로 수류탄 생성을 승인하지 않는다. 투척 시 비용/쿨다운을 적용한다.
Notify 전 취소하면 생성하지 않는다. 투척 후 취소해도 분리된 수류탄은 유지된다.
옵션은 현재 Instant 스킬만 지원하며, 몽타주의 루프/섹션 점프 및 루트 모션은 지원하지 않는다.

검증용 자동화 테스트: NF.Skills.Animation.ExecuteAfterMontageCompletion
Notify 중복/누락, 투척 시점, 중복 방지, 후속 모션 대기, 투척 전 취소, 서버 시계를 확인한다.
이 변경 작업에서는 사용자 요청에 따라 컴파일과 테스트 실행을 하지 않았다.
