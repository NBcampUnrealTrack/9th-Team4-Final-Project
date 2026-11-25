#pragma once

#include "CoreMinimal.h"
#include "InputCoreTypes.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "NF_KeyBindingSubsystem.generated.h"

class APlayerController;
class UInputAction;
class UInputMappingContext;
class UEnhancedInputLocalPlayerSubsystem;

/** 키 변경 결과. */
UENUM(BlueprintType)
enum class ENF_KeyRebindResult : uint8
{
	/** 그대로 적용됨 */
	Success,
	/** 다른 동작이 쓰던 키라서 두 동작의 키를 서로 바꿈 */
	Swapped,
	/** 이미 같은 키 */
	Unchanged,
	/** 바인딩할 수 없는 키 (게임패드/축/Esc 등) */
	InvalidKey,
	/** 변경 불가 동작(사격, 재장전 등)이 쓰는 키 */
	ReservedKey,
	/** 알 수 없는 바인딩 Id */
	UnknownBinding
};

/** UI 표시용 바인딩 정보. */
USTRUCT(BlueprintType)
struct FNF_KeyBindingInfo
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "NF|KeyBinding")
	FName Id;

	UPROPERTY(BlueprintReadOnly, Category = "NF|KeyBinding")
	FText DisplayName;

	UPROPERTY(BlueprintReadOnly, Category = "NF|KeyBinding")
	FKey CurrentKey;

	UPROPERTY(BlueprintReadOnly, Category = "NF|KeyBinding")
	FKey DefaultKey;

	UPROPERTY(BlueprintReadOnly, Category = "NF|KeyBinding")
	bool bIsDefault = true;
};

DECLARE_MULTICAST_DELEGATE(FNF_OnKeyBindingsChanged);

/**
 * 플레이어 키 바인딩 관리.
 *
 * - 원본 IMC 에셋은 건드리지 않는다. 원본을 런타임 복제(Transient)한 IMC에 사용자 키를 적용하고,
 *   Enhanced Input에 원본 대신 복제본을 등록한다.
 * - 사용자 설정은 GameUserSettings.ini 의 [NF.KeyBindings] 섹션에 기본값과 다른 것만 저장한다.
 * - 바인딩 대상/기본 키 목록은 cpp 의 GetBindingDefinitions() 한 곳에서 관리한다.
 */
UCLASS()
class PROJECT_NF_API UNF_KeyBindingSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding", meta = (WorldContext = "WorldContextObject"))
	static UNF_KeyBindingSubsystem* Get(const UObject* WorldContextObject);

	/**
	 * 플레이어 컨트롤러가 등록한 원본 IMC를 키가 적용된 복제본으로 교체한다. 여러 번 호출해도 안전하다.
	 * 보통은 직접 부를 필요 없다. Enhanced Input의 매핑 재구성 알림을 받아 서브시스템이 스스로 호출한다.
	 * @return 원본 IMC를 하나라도 교체했으면 true
	 */
	bool ApplyToPlayerController(APlayerController* PlayerController);

	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding")
	TArray<FNF_KeyBindingInfo> GetBindings() const;

	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding")
	bool GetBinding(FName Id, FNF_KeyBindingInfo& OutInfo) const;

	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding")
	ENF_KeyRebindResult RebindKey(FName Id, FKey NewKey, FText& OutMessage);

	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding")
	void ResetBinding(FName Id);

	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding")
	void ResetAllBindings();

	/** 키 이름을 한국어 표시용 텍스트로 변환 (예: LeftControl -> "왼쪽 Ctrl"). */
	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding")
	static FText GetKeyDisplayText(const FKey& Key);

	FNF_OnKeyBindingsChanged OnKeyBindingsChanged;

#pragma region InputMode
	/** 줌 입력 방식. true: 한 번 누르면 유지(토글), false: 누르고 있는 동안만 */
	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding|InputMode")
	bool IsZoomToggleEnabled() const { return bIsZoomToggleEnabled; }

	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding|InputMode")
	void SetZoomToggleEnabled(bool bEnabled);

	/** 달리기 입력 방식. 기본값 false(누르고 있기) = 현재 동작 */
	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding|InputMode")
	bool IsSprintToggleEnabled() const { return bIsSprintToggleEnabled; }

	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding|InputMode")
	void SetSprintToggleEnabled(bool bEnabled);

	/** 걷기 입력 방식. 기본값 true(한 번 누르기) = 현재 동작 */
	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding|InputMode")
	bool IsWalkToggleEnabled() const { return bIsWalkToggleEnabled; }

	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding|InputMode")
	void SetWalkToggleEnabled(bool bEnabled);

	/** 앉기 입력 방식. 기본값 true(한 번 누르기) = 현재 동작 */
	UFUNCTION(BlueprintPure, Category = "NF|KeyBinding|InputMode")
	bool IsCrouchToggleEnabled() const { return bIsCrouchToggleEnabled; }

	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding|InputMode")
	void SetCrouchToggleEnabled(bool bEnabled);

	/** 입력 방식(토글/홀드) 설정을 모두 기본값으로 */
	UFUNCTION(BlueprintCallable, Category = "NF|KeyBinding|InputMode")
	void ResetInputModes();

	/** 입력 방식(토글/홀드) 설정이 바뀌면 호출 */
	FNF_OnKeyBindingsChanged OnInputModeChanged;
#pragma endregion

private:
	/** 입력 방식 값을 바꾸고 저장 후 알림. 값이 같으면 아무것도 안 함 */
	void SetInputMode(bool& Target, const TCHAR* ConfigKey, bool bEnabled);

	/**
	 * 현재 입력 방식을 PlayerActionDelegateSubsystem::OnInputModeChanged로 보낸다. (플레이어 컨트롤러가 받음)
	 * 옵션에서 값이 바뀔 때와, 컨트롤러가 IMC를 처음 등록했을 때(초기값) 호출된다.
	 */
	void BroadcastInputModeToPlayer() const;

	bool bIsZoomToggleEnabled = false;
	bool bIsSprintToggleEnabled = false;
	bool bIsWalkToggleEnabled = true;
	bool bIsCrouchToggleEnabled = true;

	struct FRemappedMapping
	{
		FName Id;
		int32 MappingIndex = INDEX_NONE;
	};

	struct FRemappedContext
	{
		TWeakObjectPtr<const UInputMappingContext> Source;
		TArray<FRemappedMapping> Mappings;
		/** 변경 불가 매핑이 사용하는 키 */
		TSet<FKey> ReservedKeys;
	};

	FKey GetCurrentKey(FName Id) const;
	FKey GetDefaultKey(FName Id) const;
	FName FindBindingUsingKey(const FKey& Key, FName IgnoreId) const;
	bool IsReservedKey(const FKey& Key, FText& OutOwnerName) const;

	void SetKeyInternal(FName Id, const FKey& NewKey);
	void LoadSettings();
	void SaveSettings() const;
	void PushKeysToContexts();
	void RebuildPlayerMappings() const;

	UInputMappingContext* GetOrCreateRemappedContext(const UInputMappingContext* Source, const TMap<const UInputAction*, TArray<FName>>& ActionToIds);
	UEnhancedInputLocalPlayerSubsystem* GetEnhancedInputSubsystem() const;

	/**
	 * Enhanced Input이 매핑을 다시 만들 때마다 호출된다.
	 * 컨트롤러가 원본 IMC를 새로 등록했으면 복제본으로 바꿔 끼운다. (컨트롤러 코드 수정 불필요)
	 */
	UFUNCTION()
	void HandleControlMappingsRebuilt();

	/** 기본값과 다른 키만 보관 */
	TMap<FName, FKey> OverrideKeys;

	/** 원본 IMC -> 복제 IMC */
	UPROPERTY(Transient)
	TMap<TObjectPtr<const UInputMappingContext>, TObjectPtr<UInputMappingContext>> RemappedContexts;

	TMap<TObjectPtr<UInputMappingContext>, FRemappedContext> RemapInfo;
};
