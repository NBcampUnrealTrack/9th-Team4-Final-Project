# 빌드 상점 툴팁 연동: 스킬 DA 작업 요청

작성일: 2026-11-12
전달 대상: 이정준님(스킬 DA 담당)
빌드 연동 담당: 준현

## 1. 요청 목적

빌드 상점에서 카탈로그 항목이나 장착 칸에 마우스를 올리면, 커서 옆에 아이템 툴팁이 뜨도록 만들고 있습니다.
툴팁 내용은 다음과 같습니다.

- 아이콘
- 이름
- 종류
- 코스트
- 설명 문구
- 수치

이 중 **설명 문구, 수치 줄, 아이콘은 원본 스킬 DA가 제공**해야 합니다.

- 설명 문구: 스킬 고유 정보라서 다른 UI(HUD 스킬 슬롯 등)에서도 같은 문구를 쓰게 됩니다.
- 수치 줄: 쿨다운 같은 값을 설명에 직접 쓰면 밸런스를 조정할 때 설명과 실제 값이 어긋납니다. 그래서 DA 값으로 자동으로 만듭니다.

툴팁 위젯과 ViewModel은 빌드/UI 쪽에서 맡습니다. 스킬 DA에는 아래 내용만 추가하면 됩니다.

## 2. 선행 작업 (준현, 완료)

`Source/Project_NF/GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h`의 `INF_BuildItemSource`에 UI 전용 가상 함수 3개를 추가했습니다.
기본 구현이 있으므로, 필요한 것만 override하면 됩니다.

```cpp
// 상점 툴팁 등 UI 표시 전용 정보. 서버 검증과 복제에는 쓰지 않는다.
virtual FText GetBuildItemDescription() const { return FText::GetEmpty(); }
virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const {}
virtual UTexture2D* GetBuildItemIcon() const { return nullptr; }
```

- 지금까지 빌드 ViewModel은 아이콘을 가져오려고 `Cast<UNF_SkillDataAsset>`을 직접 했습니다.
- 이번 작업 후에는 `GetBuildItemIcon()`으로 가져오도록 바꿉니다. 그래서 스킬 DA에서 이 함수를 override해 주셔야 아이콘이 계속 나옵니다.

---

## Task 1. 설명 필드와 override 선언 추가

**파일:** `Source/Project_NF/GamePlay/Combat/Skill/Data/NF_SkillDataAsset.h`
**위치:** `UNF_SkillDataAsset` 안, `GetSkillIcon()` 바로 아래

```cpp
	// 빌드 상점 툴팁에 표시할 설명. 수치는 아래 값에서 자동으로 표시되므로 적지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="NF|Skill|Display", meta=(MultiLine=true))
	FText Description;

	virtual FText GetBuildItemDescription() const override { return Description; }
	virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const override;
	virtual UTexture2D* GetBuildItemIcon() const override { return Icon.Get(); }
```

- 부모 클래스(`UNF_SkillDataAsset`)에 한 번만 추가하면, 액티브와 패시브 DA 모두 적용됩니다.
- `GetBuildItemIcon()`은 기존 `Icon` 필드를 그대로 돌려줍니다. 새 필드가 아닙니다.

## Task 2. 수치 줄 구현

**파일:** `Source/Project_NF/GamePlay/Combat/Skill/Data/NF_SkillDataAsset.cpp`
**위치:** 파일 맨 아래

```cpp
void UNF_SkillDataAsset::GetBuildItemStatLines(TArray<FText>& OutLines) const
{
	FNumberFormattingOptions OneDecimal;
	OneDecimal.SetMaximumFractionalDigits(1);

	if (const UNF_ActiveSkillDataAsset* Active = Cast<UNF_ActiveSkillDataAsset>(this))
	{
		if (Active->CastTime > 0.f)
		{
			OutLines.Add(FText::Format(FText::FromString(TEXT("시전 시간 {0}초")), FText::AsNumber(Active->CastTime, &OneDecimal)));
		}
	}
	if (bUseSharedCooldown && CooldownDuration > 0.f)
	{
		OutLines.Add(FText::Format(FText::FromString(TEXT("재사용 대기시간 {0}초")), FText::AsNumber(CooldownDuration, &OneDecimal)));
	}
}
```

- 지금은 DA에서 바로 읽을 수 있는 값만 표시합니다.
  - 액티브 스킬: 시전 시간
  - 공용 쿨다운을 켠 스킬: 재사용 대기시간
- 공용 쿨다운이 꺼진 예전 방식 스킬(`bUseSharedCooldown = false`)은 쿨다운이 GA 쪽에 있어서 표시되지 않습니다. `ImportLegacyCooldown`으로 옮기면 표시됩니다.
- 스킬 피해량이나 버프 수치처럼 GE 안에 있는 값은 DA에서 바로 읽을 수 없어서 넣지 않았습니다.
  - 그 값도 자동으로 표시하고 싶으면, 그 값을 어디서 읽을지 스킬 쪽에서 정해 이 함수에 추가해 주세요.
  - 그 전까지는 설명 문구에 적어도 됩니다.
- 액티브와 패시브의 표시 내용을 크게 다르게 하고 싶으면, 이 함수를 `UNF_ActiveSkillDataAsset`와 `UNF_PassiveSkillDataAsset`에서 각각 override해도 됩니다.

## Task 3. 스킬 DA 에셋에 설명 입력

빌드 카탈로그에 등록된 스킬 DA마다 `NF|Skill|Display > Description`에 설명을 적습니다.

- 시전 시간과 쿨다운 숫자는 적지 않습니다. 자동으로 표시됩니다.
- 비워 두면 툴팁에서 설명 줄이 숨겨집니다.

예: `전방으로 돌진하며 경로상의 적을 밀쳐낸다.`

---

## 3. 참고

- **함수 성격**
  - 세 함수는 UI에서만 호출합니다. 서버에서는 호출되지 않습니다.
  - 상태를 바꾸지 않는 `const` 조회로 유지해 주세요.
- **확인 방법**
  - PIE에서 빌드창을 열고 스킬 항목에 마우스를 올립니다.
  - 툴팁에 아이콘, 설명, 수치가 나오면 정상입니다.
