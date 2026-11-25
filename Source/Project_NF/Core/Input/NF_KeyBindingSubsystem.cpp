#include "Core/Input/NF_KeyBindingSubsystem.h"

#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/Engine.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/ConfigCacheIni.h"
#include "Input/MotionMatchingInputDataAsset.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/Data/NF_PlayerControllerDataAsset.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"

DEFINE_LOG_CATEGORY_STATIC(LogNFKeyBinding, Log, All);

namespace NF_KeyBinding
{
	const TCHAR* ConfigSection = TEXT("NF.KeyBindings");
	const TCHAR* InputModeSection = TEXT("NF.InputMode");
	const TCHAR* ZoomToggleKey = TEXT("ZoomToggle");
	const TCHAR* SprintToggleKey = TEXT("SprintToggle");
	const TCHAR* WalkToggleKey = TEXT("WalkToggle");
	const TCHAR* CrouchToggleKey = TEXT("CrouchToggle");

	// 입력 방식 기본값 (현재 게임 동작과 같게: 줌·달리기 누르고 있기, 걷기·앉기 한 번 누르기)
	constexpr bool DefaultZoomToggle = false;
	constexpr bool DefaultSprintToggle = false;
	constexpr bool DefaultWalkToggle = true;
	constexpr bool DefaultCrouchToggle = true;

	using FActionGetter = const UInputAction* (*)(const ANF_PlayerController&);

	struct FDefinition
	{
		FName Id;
		FText DisplayName;
		FKey DefaultKey;
		FActionGetter GetAction = nullptr;
		/**
		 * 한 InputAction에 여러 키가 묶여 있을 때(IA_Move의 W/S/A/D) IMC 안에서 어느 매핑인지 구분하는 원본 키.
		 * 비어 있으면 해당 Action의 첫 번째 키보드/마우스 매핑을 사용한다.
		 */
		FKey AssetKey;
	};

	const UMotionMatchingInputDataAsset* MM(const ANF_PlayerController& PC) { return PC.MotionMatchingInputDataAsset; }
	const UNF_PlayerControllerDataAsset* PCData(const ANF_PlayerController& PC) { return PC.NF_PlayerControllerDataAsset; }

	/** 바인딩 대상 목록. 동작을 추가/삭제할 때는 여기만 수정한다. */
	const TArray<FDefinition>& GetBindingDefinitions()
	{
		static const TArray<FDefinition> Definitions = {
			{ TEXT("MoveForward"),  FText::FromString(TEXT("앞으로 이동")),     EKeys::W,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->MoveAction.Get() : nullptr; }, EKeys::W },
			{ TEXT("MoveBackward"), FText::FromString(TEXT("뒤로 이동")),       EKeys::S,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->MoveAction.Get() : nullptr; }, EKeys::S },
			{ TEXT("MoveLeft"),     FText::FromString(TEXT("왼쪽으로 이동")),   EKeys::A,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->MoveAction.Get() : nullptr; }, EKeys::A },
			{ TEXT("MoveRight"),    FText::FromString(TEXT("오른쪽으로 이동")), EKeys::D,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->MoveAction.Get() : nullptr; }, EKeys::D },
			{ TEXT("Sprint"),       FText::FromString(TEXT("달리기")),          EKeys::LeftShift,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->SprintAction.Get() : nullptr; } },
			{ TEXT("Walk"),         FText::FromString(TEXT("걷기")),            EKeys::LeftControl,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->WalkAction.Get() : nullptr; } },
			{ TEXT("Crouch"),       FText::FromString(TEXT("앉기/일어서기")),   EKeys::C,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->CrouchAction.Get() : nullptr; } },
			{ TEXT("Skill1"),       FText::FromString(TEXT("스킬 1")),          EKeys::One,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return PCData(PC) ? PCData(PC)->SkillButton_A.Get() : nullptr; } },
			{ TEXT("Skill2"),       FText::FromString(TEXT("스킬 2")),          EKeys::Two,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return PCData(PC) ? PCData(PC)->SkillButton_B.Get() : nullptr; } },
			{ TEXT("Skill3"),       FText::FromString(TEXT("스킬 3")),          EKeys::Three,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return PCData(PC) ? PCData(PC)->SkillButton_C.Get() : nullptr; } },
			{ TEXT("Jump"),         FText::FromString(TEXT("점프")),            EKeys::SpaceBar,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return MM(PC) ? MM(PC)->JumpAction.Get() : nullptr; } },
			{ TEXT("UseHealPack"),  FText::FromString(TEXT("힐팩 사용")),       EKeys::H,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return PCData(PC) ? PCData(PC)->UseItemButton.Get() : nullptr; } },
			{ TEXT("MeleeAttack"),  FText::FromString(TEXT("근접 공격")),       EKeys::V,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return PCData(PC) ? PCData(PC)->MeleeAttack.Get() : nullptr; } },
			{ TEXT("Scoreboard"),   FText::FromString(TEXT("현재 점수 확인")),  EKeys::Tab,
				[](const ANF_PlayerController& PC) -> const UInputAction* { return PCData(PC) ? PCData(PC)->ScoreboardButton.Get() : nullptr; } },
		};
		return Definitions;
	}

	const FDefinition* FindDefinition(FName Id)
	{
		return GetBindingDefinitions().FindByPredicate([Id](const FDefinition& Def) { return Def.Id == Id; });
	}

	/** 사용자가 지정할 수 있는 키인지 (키보드/마우스 버튼만 허용). */
	bool IsBindableKey(const FKey& Key)
	{
		if (Key.IsValid() == false) return false;
		// Esc/F10은 옵션창 열기·닫기에 고정 사용
		if (Key == EKeys::AnyKey || Key == EKeys::Escape || Key == EKeys::F10) return false;
		if (Key.IsGamepadKey() || Key.IsTouch() || Key.IsAxis1D() || Key.IsAxis2D() || Key.IsAxis3D()) return false;
		return true;
	}

	/** IMC 안의 매핑이 키보드/마우스 버튼 매핑인지. */
	bool IsKeyboardOrMouseButton(const FKey& Key)
	{
		return Key.IsValid() && Key.IsGamepadKey() == false && Key.IsTouch() == false
			&& Key.IsAxis1D() == false && Key.IsAxis2D() == false && Key.IsAxis3D() == false;
	}
}

using namespace NF_KeyBinding;


void UNF_KeyBindingSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	// Enhanced Input 서브시스템이 먼저 만들어져 있어야 알림을 구독할 수 있다.
	Collection.InitializeDependency<UEnhancedInputLocalPlayerSubsystem>();
	Super::Initialize(Collection);
	LoadSettings();

	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInputSubsystem())
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.AddUniqueDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
	}
}

void UNF_KeyBindingSubsystem::Deinitialize()
{
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInputSubsystem())
	{
		EnhancedInput->ControlMappingsRebuiltDelegate.RemoveDynamic(this, &ThisClass::HandleControlMappingsRebuilt);
	}
	OnKeyBindingsChanged.Clear();
	OnInputModeChanged.Clear();
	RemapInfo.Empty();
	RemappedContexts.Empty();
	Super::Deinitialize();
}

UNF_KeyBindingSubsystem* UNF_KeyBindingSubsystem::Get(const UObject* WorldContextObject)
{
	if (const ULocalPlayer* LocalPlayer = Cast<ULocalPlayer>(WorldContextObject))
	{
		return LocalPlayer->GetSubsystem<UNF_KeyBindingSubsystem>();
	}
	const UWorld* World = GEngine ? GEngine->GetWorldFromContextObject(WorldContextObject, EGetWorldErrorMode::ReturnNull) : nullptr;
	const ULocalPlayer* LocalPlayer = World ? World->GetFirstLocalPlayerFromController() : nullptr;
	return LocalPlayer ? LocalPlayer->GetSubsystem<UNF_KeyBindingSubsystem>() : nullptr;
}


#pragma region Apply
void UNF_KeyBindingSubsystem::HandleControlMappingsRebuilt()
{
	// 복제본으로 교체하면 다시 재구성 → 이 함수가 또 호출되지만, 그때는 원본이 없어 교체가 일어나지 않으므로 반복되지 않는다.
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	if (LocalPlayer == nullptr) return;

	ApplyToPlayerController(LocalPlayer->PlayerController);
}

bool UNF_KeyBindingSubsystem::ApplyToPlayerController(APlayerController* PlayerController)
{
	const ANF_PlayerController* NFController = Cast<ANF_PlayerController>(PlayerController);
	if (IsValid(NFController) == false || NFController->IsLocalController() == false) return false;
	if (NFController->GetLocalPlayer() != GetLocalPlayer()) return false;

	UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInputSubsystem();
	if (IsValid(EnhancedInput) == false) return false;

	TArray<const UInputMappingContext*> Sources;
	if (NFController->NF_PlayerControllerDataAsset) Sources.Add(NFController->NF_PlayerControllerDataAsset->NF_PlayerIMC);
	if (NFController->MotionMatchingInputDataAsset) Sources.Add(NFController->MotionMatchingInputDataAsset->MappingContext);

	// 등록된 원본이 없으면 할 일이 없다. (매핑 재구성 때마다 불리므로 빠르게 끝낸다)
	const bool bHasRegisteredSource = Sources.ContainsByPredicate([EnhancedInput](const UInputMappingContext* Source)
	{
		int32 Priority = 0;
		return IsValid(Source) && EnhancedInput->HasMappingContext(Source, Priority);
	});
	if (bHasRegisteredSource == false) return false;

	TMap<const UInputAction*, TArray<FName>> ActionToIds;
	for (const FDefinition& Def : GetBindingDefinitions())
	{
		if (const UInputAction* Action = Def.GetAction(*NFController))
		{
			ActionToIds.FindOrAdd(Action).Add(Def.Id);
		}
	}

	bool bSwapped = false;
	for (const UInputMappingContext* Source : Sources)
	{
		if (IsValid(Source) == false) continue;

		UInputMappingContext* Remapped = GetOrCreateRemappedContext(Source, ActionToIds);
		if (Remapped == nullptr) continue;

		// 원본이 등록돼 있으면 같은 우선순위로 복제본과 교체한다.
		int32 Priority = 0;
		if (EnhancedInput->HasMappingContext(Source, Priority))
		{
			EnhancedInput->RemoveMappingContext(Source);
			EnhancedInput->AddMappingContext(Remapped, Priority);
			bSwapped = true;
		}
	}

	if (bSwapped)
	{
		PushKeysToContexts();
		RebuildPlayerMappings();
		// 컨트롤러가 입력을 처음 등록한 시점이므로 저장된 입력 방식 초기값을 보낸다.
		BroadcastInputModeToPlayer();
	}
	return bSwapped;
}

UInputMappingContext* UNF_KeyBindingSubsystem::GetOrCreateRemappedContext(const UInputMappingContext* Source, const TMap<const UInputAction*, TArray<FName>>& ActionToIds)
{
	if (const TObjectPtr<UInputMappingContext>* Found = RemappedContexts.Find(Source))
	{
		return *Found;
	}

	const FName CopyName = MakeUniqueObjectName(this, UInputMappingContext::StaticClass(), *FString::Printf(TEXT("%s_Remapped"), *Source->GetName()));
	UInputMappingContext* Copy = DuplicateObject<UInputMappingContext>(Source, this, CopyName);
	if (Copy == nullptr) return nullptr;
	Copy->SetFlags(RF_Transient);

	FRemappedContext Info;
	Info.Source = Source;

	TSet<FName> ClaimedIds;
	const TArray<FEnhancedActionKeyMapping>& Mappings = Copy->GetMappings();
	for (int32 Index = 0; Index < Mappings.Num(); ++Index)
	{
		const FEnhancedActionKeyMapping& Mapping = Mappings[Index];
		bool bClaimed = false;

		if (const TArray<FName>* Ids = ActionToIds.Find(Mapping.Action))
		{
			for (const FName Id : *Ids)
			{
				if (ClaimedIds.Contains(Id)) continue;
				const FDefinition* Def = FindDefinition(Id);
				if (Def == nullptr) continue;

				const bool bMatches = Def->AssetKey.IsValid()
					? Mapping.Key == Def->AssetKey
					: IsKeyboardOrMouseButton(Mapping.Key);
				if (bMatches == false) continue;

				Info.Mappings.Add({ Id, Index });
				ClaimedIds.Add(Id);
				bClaimed = true;
				break;
			}
		}

		if (bClaimed == false && Mapping.Key.IsValid())
		{
			Info.ReservedKeys.Add(Mapping.Key);
		}
	}

	for (const TPair<const UInputAction*, TArray<FName>>& Pair : ActionToIds)
	{
		if (Source->HasMappingForInputAction(Pair.Key) == false) continue;
		for (const FName Id : Pair.Value)
		{
			if (ClaimedIds.Contains(Id) == false)
			{
				UE_LOG(LogNFKeyBinding, Warning, TEXT("[KeyBinding] %s 에서 '%s' 바인딩에 해당하는 키 매핑을 찾지 못했습니다."), *Source->GetName(), *Id.ToString());
			}
		}
	}

	RemappedContexts.Add(Source, Copy);
	RemapInfo.Add(Copy, MoveTemp(Info));
	return Copy;
}

void UNF_KeyBindingSubsystem::PushKeysToContexts()
{
	for (TPair<TObjectPtr<UInputMappingContext>, FRemappedContext>& Pair : RemapInfo)
	{
		UInputMappingContext* Copy = Pair.Key;
		if (IsValid(Copy) == false) continue;

		for (const FRemappedMapping& Remap : Pair.Value.Mappings)
		{
			if (Copy->GetMappings().IsValidIndex(Remap.MappingIndex))
			{
				Copy->GetMapping(Remap.MappingIndex).Key = GetCurrentKey(Remap.Id);
			}
		}
	}
}

void UNF_KeyBindingSubsystem::RebuildPlayerMappings() const
{
	if (UEnhancedInputLocalPlayerSubsystem* EnhancedInput = GetEnhancedInputSubsystem())
	{
		EnhancedInput->RequestRebuildControlMappings();
	}
}

UEnhancedInputLocalPlayerSubsystem* UNF_KeyBindingSubsystem::GetEnhancedInputSubsystem() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	return LocalPlayer ? LocalPlayer->GetSubsystem<UEnhancedInputLocalPlayerSubsystem>() : nullptr;
}
#pragma endregion


#pragma region Query
TArray<FNF_KeyBindingInfo> UNF_KeyBindingSubsystem::GetBindings() const
{
	TArray<FNF_KeyBindingInfo> Result;
	for (const FDefinition& Def : GetBindingDefinitions())
	{
		FNF_KeyBindingInfo& Info = Result.AddDefaulted_GetRef();
		Info.Id = Def.Id;
		Info.DisplayName = Def.DisplayName;
		Info.DefaultKey = Def.DefaultKey;
		Info.CurrentKey = GetCurrentKey(Def.Id);
		Info.bIsDefault = Info.CurrentKey == Info.DefaultKey;
	}
	return Result;
}

bool UNF_KeyBindingSubsystem::GetBinding(FName Id, FNF_KeyBindingInfo& OutInfo) const
{
	const FDefinition* Def = FindDefinition(Id);
	if (Def == nullptr) return false;

	OutInfo.Id = Def->Id;
	OutInfo.DisplayName = Def->DisplayName;
	OutInfo.DefaultKey = Def->DefaultKey;
	OutInfo.CurrentKey = GetCurrentKey(Id);
	OutInfo.bIsDefault = OutInfo.CurrentKey == OutInfo.DefaultKey;
	return true;
}

FKey UNF_KeyBindingSubsystem::GetCurrentKey(FName Id) const
{
	if (const FKey* Override = OverrideKeys.Find(Id)) return *Override;
	return GetDefaultKey(Id);
}

FKey UNF_KeyBindingSubsystem::GetDefaultKey(FName Id) const
{
	const FDefinition* Def = FindDefinition(Id);
	return Def ? Def->DefaultKey : EKeys::Invalid;
}

FName UNF_KeyBindingSubsystem::FindBindingUsingKey(const FKey& Key, FName IgnoreId) const
{
	for (const FDefinition& Def : GetBindingDefinitions())
	{
		if (Def.Id != IgnoreId && GetCurrentKey(Def.Id) == Key) return Def.Id;
	}
	return NAME_None;
}

bool UNF_KeyBindingSubsystem::IsReservedKey(const FKey& Key, FText& OutOwnerName) const
{
	for (const TPair<TObjectPtr<UInputMappingContext>, FRemappedContext>& Pair : RemapInfo)
	{
		if (Pair.Value.ReservedKeys.Contains(Key))
		{
			OutOwnerName = FText::FromString(Pair.Value.Source.IsValid() ? Pair.Value.Source->GetName() : FString());
			return true;
		}
	}
	return false;
}
#pragma endregion


#pragma region Modify
ENF_KeyRebindResult UNF_KeyBindingSubsystem::RebindKey(FName Id, FKey NewKey, FText& OutMessage)
{
	const FDefinition* Def = FindDefinition(Id);
	if (Def == nullptr)
	{
		OutMessage = FText::FromString(TEXT("알 수 없는 동작입니다."));
		return ENF_KeyRebindResult::UnknownBinding;
	}

	if (IsBindableKey(NewKey) == false)
	{
		OutMessage = FText::FromString(TEXT("이 키는 지정할 수 없습니다."));
		return ENF_KeyRebindResult::InvalidKey;
	}

	const FKey OldKey = GetCurrentKey(Id);
	if (OldKey == NewKey)
	{
		OutMessage = FText::GetEmpty();
		return ENF_KeyRebindResult::Unchanged;
	}

	FText ReservedOwner;
	if (IsReservedKey(NewKey, ReservedOwner))
	{
		OutMessage = FText::FromString(FString::Printf(TEXT("'%s' 키는 변경할 수 없는 다른 기능에서 사용 중입니다."), *GetKeyDisplayText(NewKey).ToString()));
		return ENF_KeyRebindResult::ReservedKey;
	}

	ENF_KeyRebindResult Result = ENF_KeyRebindResult::Success;
	const FName OtherId = FindBindingUsingKey(NewKey, Id);
	SetKeyInternal(Id, NewKey);

	if (OtherId.IsNone() == false)
	{
		// 다른 동작이 쓰던 키면 서로 맞바꾼다.
		SetKeyInternal(OtherId, OldKey);
		const FDefinition* OtherDef = FindDefinition(OtherId);
		OutMessage = FText::FromString(FString::Printf(TEXT("'%s'과(와) 키를 서로 바꿨습니다."), OtherDef ? *OtherDef->DisplayName.ToString() : *OtherId.ToString()));
		Result = ENF_KeyRebindResult::Swapped;
	}
	else
	{
		OutMessage = FText::FromString(FString::Printf(TEXT("'%s' 키로 변경했습니다."), *GetKeyDisplayText(NewKey).ToString()));
	}

	SaveSettings();
	PushKeysToContexts();
	RebuildPlayerMappings();
	OnKeyBindingsChanged.Broadcast();
	return Result;
}

void UNF_KeyBindingSubsystem::ResetBinding(FName Id)
{
	const FDefinition* Def = FindDefinition(Id);
	if (Def == nullptr) return;

	const FKey OldKey = GetCurrentKey(Id);
	if (OldKey == Def->DefaultKey) return;

	// 기본 키를 다른 동작이 쓰고 있으면 그 동작에 현재 키를 넘겨 중복을 막는다.
	const FName OtherId = FindBindingUsingKey(Def->DefaultKey, Id);
	SetKeyInternal(Id, Def->DefaultKey);
	if (OtherId.IsNone() == false)
	{
		SetKeyInternal(OtherId, OldKey);
	}

	SaveSettings();
	PushKeysToContexts();
	RebuildPlayerMappings();
	OnKeyBindingsChanged.Broadcast();
}

void UNF_KeyBindingSubsystem::ResetAllBindings()
{
	if (OverrideKeys.IsEmpty()) return;

	OverrideKeys.Empty();
	SaveSettings();
	PushKeysToContexts();
	RebuildPlayerMappings();
	OnKeyBindingsChanged.Broadcast();
}

void UNF_KeyBindingSubsystem::SetKeyInternal(FName Id, const FKey& NewKey)
{
	if (NewKey == GetDefaultKey(Id))
	{
		OverrideKeys.Remove(Id);
	}
	else
	{
		OverrideKeys.Add(Id, NewKey);
	}
}
#pragma endregion


#pragma region Save
void UNF_KeyBindingSubsystem::LoadSettings()
{
	OverrideKeys.Empty();
	if (GConfig == nullptr) return;

	GConfig->GetBool(InputModeSection, ZoomToggleKey, bIsZoomToggleEnabled, GGameUserSettingsIni);
	GConfig->GetBool(InputModeSection, SprintToggleKey, bIsSprintToggleEnabled, GGameUserSettingsIni);
	GConfig->GetBool(InputModeSection, WalkToggleKey, bIsWalkToggleEnabled, GGameUserSettingsIni);
	GConfig->GetBool(InputModeSection, CrouchToggleKey, bIsCrouchToggleEnabled, GGameUserSettingsIni);

	TSet<FKey> UsedKeys;
	for (const FDefinition& Def : GetBindingDefinitions())
	{
		FString Value;
		FKey Key = Def.DefaultKey;
		if (GConfig->GetString(ConfigSection, *Def.Id.ToString(), Value, GGameUserSettingsIni))
		{
			const FKey Saved(*Value);
			if (IsBindableKey(Saved)) Key = Saved;
		}

		// 저장 파일이 손상돼 키가 중복되면 기본값으로 되돌린다.
		if (UsedKeys.Contains(Key))
		{
			Key = Def.DefaultKey;
		}
		UsedKeys.Add(Key);

		if (Key != Def.DefaultKey) OverrideKeys.Add(Def.Id, Key);
	}
}

void UNF_KeyBindingSubsystem::SaveSettings() const
{
	if (GConfig == nullptr) return;

	for (const FDefinition& Def : GetBindingDefinitions())
	{
		if (const FKey* Override = OverrideKeys.Find(Def.Id))
		{
			GConfig->SetString(ConfigSection, *Def.Id.ToString(), *Override->GetFName().ToString(), GGameUserSettingsIni);
		}
		else
		{
			GConfig->RemoveKey(ConfigSection, *Def.Id.ToString(), GGameUserSettingsIni);
		}
	}
	GConfig->Flush(false, GGameUserSettingsIni);
}
#pragma endregion


#pragma region InputMode
void UNF_KeyBindingSubsystem::SetInputMode(bool& Target, const TCHAR* ConfigKey, bool bEnabled)
{
	if (Target == bEnabled) return;

	Target = bEnabled;
	if (GConfig)
	{
		GConfig->SetBool(InputModeSection, ConfigKey, Target, GGameUserSettingsIni);
		GConfig->Flush(false, GGameUserSettingsIni);
	}
	// 컨트롤러는 SyncInputModeSettings, 옵션 ViewModel은 RefreshInputMode로 받는다.
	OnInputModeChanged.Broadcast();
	BroadcastInputModeToPlayer();
}

void UNF_KeyBindingSubsystem::BroadcastInputModeToPlayer() const
{
	const ULocalPlayer* LocalPlayer = GetLocalPlayer();
	APlayerController* PC = LocalPlayer ? LocalPlayer->PlayerController : nullptr;
	if (IsValid(PC) == false) return;

	UWorld* World = PC->GetWorld();
	auto* PADS = World ? World->GetSubsystem<UNF_PlayerActionDelegateSubsystem>() : nullptr;
	if (IsValid(PADS) == false) return;

	// TODO(플레이어 담당과 합의 후): NF_PlayerActionDelegateSubsystem.h에
	// FNF_InputModeSettings 구조체와 FNF_OnInputModeChanged OnInputModeChanged 델리게이트가 추가되면 주석 해제
	/*
	FNF_InputModeSettings Settings;
	Settings.bIsZoomToggle   = bIsZoomToggleEnabled;
	Settings.bIsSprintToggle = bIsSprintToggleEnabled;
	Settings.bIsWalkToggle   = bIsWalkToggleEnabled;
	Settings.bIsCrouchToggle = bIsCrouchToggleEnabled;
	PADS->OnInputModeChanged.Broadcast(PC, Settings);
	*/
}

void UNF_KeyBindingSubsystem::SetZoomToggleEnabled(bool bEnabled)
{
	SetInputMode(bIsZoomToggleEnabled, ZoomToggleKey, bEnabled);
}

void UNF_KeyBindingSubsystem::SetSprintToggleEnabled(bool bEnabled)
{
	SetInputMode(bIsSprintToggleEnabled, SprintToggleKey, bEnabled);
}

void UNF_KeyBindingSubsystem::SetWalkToggleEnabled(bool bEnabled)
{
	SetInputMode(bIsWalkToggleEnabled, WalkToggleKey, bEnabled);
}

void UNF_KeyBindingSubsystem::SetCrouchToggleEnabled(bool bEnabled)
{
	SetInputMode(bIsCrouchToggleEnabled, CrouchToggleKey, bEnabled);
}

void UNF_KeyBindingSubsystem::ResetInputModes()
{
	SetZoomToggleEnabled(DefaultZoomToggle);
	SetSprintToggleEnabled(DefaultSprintToggle);
	SetWalkToggleEnabled(DefaultWalkToggle);
	SetCrouchToggleEnabled(DefaultCrouchToggle);
}
#pragma endregion


FText UNF_KeyBindingSubsystem::GetKeyDisplayText(const FKey& Key)
{
	if (Key.IsValid() == false) return FText::FromString(TEXT("없음"));

	static const TMap<FKey, FString> KoreanNames = {
		{ EKeys::LeftControl,       TEXT("왼쪽 Ctrl") },
		{ EKeys::RightControl,      TEXT("오른쪽 Ctrl") },
		{ EKeys::LeftShift,         TEXT("왼쪽 Shift") },
		{ EKeys::RightShift,        TEXT("오른쪽 Shift") },
		{ EKeys::LeftAlt,           TEXT("왼쪽 Alt") },
		{ EKeys::RightAlt,          TEXT("오른쪽 Alt") },
		{ EKeys::SpaceBar,          TEXT("스페이스") },
		{ EKeys::LeftMouseButton,   TEXT("왼쪽 버튼") },
		{ EKeys::RightMouseButton,  TEXT("오른쪽 버튼") },
		{ EKeys::MiddleMouseButton, TEXT("가운데 버튼") },
		{ EKeys::ThumbMouseButton,  TEXT("마우스 4번") },
		{ EKeys::ThumbMouseButton2, TEXT("마우스 5번") },
		{ EKeys::MouseScrollUp,     TEXT("휠 위") },
		{ EKeys::MouseScrollDown,   TEXT("휠 아래") },
	};

	if (const FString* Name = KoreanNames.Find(Key))
	{
		return FText::FromString(*Name);
	}
	return Key.GetDisplayName(false);
}
