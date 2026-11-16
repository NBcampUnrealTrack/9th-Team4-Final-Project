# 빌드 상점 툴팁 연동: 무기·방어구 DA 작업 요청

작성일: 2026-11-12
전달 대상: 정용준님(무기 DA, 방어구 DA 담당)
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

이 중 **설명 문구와 수치 줄은 원본 DA가 제공**해야 합니다.

- 설명 문구: 아이템 고유 정보라서, 빌드창이 아닌 다른 UI에서도 같은 문구를 쓰게 됩니다.
- 수치 줄: 데미지, 방어력 같은 값을 설명에 직접 쓰면 밸런스를 조정할 때 설명과 실제 값이 어긋납니다. 그래서 DA에 이미 있는 값으로 자동으로 만듭니다.

툴팁 위젯과 ViewModel은 빌드/UI 쪽에서 맡습니다. DA 쪽은 아래 두 가지만 추가하면 됩니다.

## 2. 선행 작업 (준현, 완료)

`Source/Project_NF/GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h`의 `INF_BuildItemSource`에 UI 전용 가상 함수 3개를 추가했습니다.
기본 구현이 있으므로, 필요한 것만 override하면 됩니다.

```cpp
// 상점 툴팁 등 UI 표시 전용 정보. 서버 검증과 복제에는 쓰지 않는다.
virtual FText GetBuildItemDescription() const { return FText::GetEmpty(); }
virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const {}
virtual UTexture2D* GetBuildItemIcon() const { return nullptr; }
```

- 서버 검증과 복제에 쓰는 `FNF_BuildItemData`는 바꾸지 않았습니다.
- 그래서 네트워크 데이터와 장착 로직에는 영향이 없습니다.

---

## Part A. 무기 DA (`NF_WeaponDataAsset`)

### Task A-1. 설명 필드와 override 선언 추가

**파일:** `Source/Project_NF/GamePlay/Combat/Weapons/NF_WeaponDataAsset.h`
**위치:** `GetBuildItemData_Implementation` 선언 바로 아래

```cpp
	// 빌드 상점 툴팁에 표시할 설명. 수치는 아래 값에서 자동으로 표시되므로 적지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI", meta=(MultiLine=true))
	FText Description;

	virtual FText GetBuildItemDescription() const override { return Description; }
	virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const override;
```

### Task A-2. 수치 줄 구현

**파일:** `Source/Project_NF/GamePlay/Combat/Weapons/NF_WeaponDataAsset.cpp`
**위치:** 파일 맨 아래

```cpp
void UNF_WeaponDataAsset::GetBuildItemStatLines(TArray<FText>& OutLines) const
{
	const FText DamageText = FText::AsNumber(Damage);
	OutLines.Add(ProjectilesPerShot > 1
		? FText::Format(FText::FromString(TEXT("피해량 {0} x {1}")), DamageText, FText::AsNumber(ProjectilesPerShot))
		: FText::Format(FText::FromString(TEXT("피해량 {0}")), DamageText));

	FNumberFormattingOptions Rounded;
	Rounded.SetMaximumFractionalDigits(0);
	OutLines.Add(FText::Format(FText::FromString(TEXT("연사 속도 분당 {0}발")), FText::AsNumber(RoundsPerMinute, &Rounded)));
	OutLines.Add(FText::Format(FText::FromString(TEXT("탄창 {0}발")), FText::AsNumber(MagazineSize)));

	if (FireMode == ENF_FireMode::Automatic)
	{
		OutLines.Add(FText::FromString(TEXT("자동 사격")));
	}
	else if (FireMode == ENF_FireMode::SemiAutomatic)
	{
		OutLines.Add(FText::FromString(TEXT("단발 사격")));
	}
}
```

- 표시할 수치는 무기 담당자가 정하면 됩니다. 반동, 탄속처럼 추가하거나 빼고 싶은 줄은 이 함수만 수정하면 됩니다.
- 한 줄이 툴팁의 한 줄이 됩니다. 툴팁이 앞에 "· "를 붙여 줍니다.

### Task A-3. 무기 DA 에셋에 설명 입력

빌드 카탈로그에 등록된 무기 DA마다 `UI > Description`에 설명을 적습니다.

- 숫자(데미지, 연사 속도 등)는 적지 않습니다. A-2에서 자동으로 표시됩니다.
- 비워 두면 툴팁에서 설명 줄이 숨겨지고, 이름과 수치만 나옵니다.

예: `근거리에서 강력한 산탄을 발사한다. 거리가 멀어질수록 탄이 넓게 퍼진다.`

---

## Part B. 방어구 DA (`NF_ArmorDataAsset`)

### Task B-1. 설명 필드와 override 선언 추가

**파일:** `Source/Project_NF/GamePlay/Combat/Armor/NF_ArmorDataAsset.h`
**위치:** `GetBuildItemData_Implementation` 선언 바로 아래

```cpp
	// 빌드 상점 툴팁에 표시할 설명. 수치는 아래 값에서 자동으로 표시되므로 적지 않는다.
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category="UI", meta=(MultiLine=true))
	FText Description;

	virtual FText GetBuildItemDescription() const override { return Description; }
	virtual void GetBuildItemStatLines(TArray<FText>& OutLines) const override;
```

### Task B-2. 수치 줄 구현

**파일:** `Source/Project_NF/GamePlay/Combat/Armor/NF_ArmorDataAsset.cpp`
**위치:** 파일 맨 아래

```cpp
void UNF_ArmorDataAsset::GetBuildItemStatLines(TArray<FText>& OutLines) const
{
	const float TotalDefence = BaseDefence + AdditionalDefence;
	if (!FMath::IsNearlyZero(TotalDefence))
	{
		OutLines.Add(FText::Format(FText::FromString(TEXT("방어력 {0}")), FText::AsNumber(TotalDefence)));
	}
}
```

- 지금은 기본 방어력과 추가 방어력을 합쳐 한 줄로 보여줍니다.
- 둘을 나눠 보여주고 싶으면(예: `방어력 10 (+5)`) 이 함수만 바꾸면 됩니다.

### Task B-3. 방어구 DA 에셋에 설명 입력

빌드 카탈로그에 등록된 방어구 DA마다 `UI > Description`에 설명을 적습니다. 방어력 숫자는 적지 않습니다.

---

## 3. 참고

- **아이콘**
  - 지금 무기와 방어구 DA에는 아이콘 필드가 없어서, 툴팁과 카탈로그에 아이콘이 나오지 않습니다.
  - 아이콘을 넣고 싶으면 `TObjectPtr<UTexture2D> Icon` 필드를 추가하고 `GetBuildItemIcon()`을 override하면 됩니다. 빌드/UI 쪽은 따로 고칠 필요가 없습니다.
- **함수 성격**
  - 세 함수는 UI에서만 호출합니다. 서버에서는 호출되지 않습니다.
  - 상태를 바꾸지 않는 `const` 조회로 유지해 주세요.
- **확인 방법**
  - PIE에서 빌드창을 열고 무기나 장비 항목에 마우스를 올립니다.
  - 툴팁에 설명과 수치가 나오면 정상입니다.
