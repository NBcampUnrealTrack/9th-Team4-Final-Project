#include "Core/Customization/NF_CharacterPresetSubsystem.h"

#include "Core/Customization/NF_CharacterPreset.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Player/Component/NF_PlayerVisualMeshCustomizedComponent.h"
#include "TimerManager.h"

void UNF_CharacterPresetSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UGameplayStatics::DoesSaveGameExist(SlotName, 0))
	{
		SaveData = Cast<UNF_CharacterPresetSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, 0));
	}
	if (SaveData == nullptr)
	{
		SaveData = Cast<UNF_CharacterPresetSaveGame>(UGameplayStatics::CreateSaveGameObject(UNF_CharacterPresetSaveGame::StaticClass()));
	}
}

void UNF_CharacterPresetSubsystem::Deinitialize()
{
	if (APlayerController* Controller = BoundController.Get())
	{
		Controller->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePossessedPawnChanged);
	}
	BoundController.Reset();
	Super::Deinitialize();
}

void UNF_CharacterPresetSubsystem::PlayerControllerChanged(APlayerController* NewPlayerController)
{
	Super::PlayerControllerChanged(NewPlayerController);

	if (APlayerController* Previous = BoundController.Get())
	{
		Previous->OnPossessedPawnChanged.RemoveDynamic(this, &ThisClass::HandlePossessedPawnChanged);
	}
	BoundController = NewPlayerController;
	if (IsValid(NewPlayerController))
	{
		NewPlayerController->OnPossessedPawnChanged.AddDynamic(this, &ThisClass::HandlePossessedPawnChanged);
		// 이미 빙의한 상태로 컨트롤러가 바뀐 경우도 적용한다.
		ApplyToPawn(NewPlayerController->GetPawn());
	}
}

int32 UNF_CharacterPresetSubsystem::GetConfirmedIndex() const
{
	return SaveData ? NF_CharacterPreset::Wrap(SaveData->PresetIndex) : 0;
}

bool UNF_CharacterPresetSubsystem::HasConfirmed() const
{
	return SaveData && SaveData->bConfirmed;
}

void UNF_CharacterPresetSubsystem::ConfirmIndex(const int32 Index)
{
	if (SaveData == nullptr)
		return;

	SaveData->PresetIndex = NF_CharacterPreset::Wrap(Index);
	SaveData->bConfirmed = true;
	Save();
}

void UNF_CharacterPresetSubsystem::HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn)
{
	ApplyToPawn(NewPawn);
}

void UNF_CharacterPresetSubsystem::ApplyToPawn(APawn* Pawn) const
{
	if (IsValid(Pawn) == false || HasConfirmed() == false)
		return;

	UWorld* World = Pawn->GetWorld();
	if (World == nullptr)
		return;

	// 빙의 직후에는 컴포넌트 초기화가 끝나지 않았을 수 있어 다음 틱에 서버로 요청한다.
	const int32 Index = GetConfirmedIndex();
	TWeakObjectPtr<APawn> WeakPawn = Pawn;
	World->GetTimerManager().SetTimerForNextTick([WeakPawn, Index]()
	{
		APawn* TargetPawn = WeakPawn.Get();
		if (IsValid(TargetPawn) == false || TargetPawn->IsLocallyControlled() == false)
			return;

		if (UNF_PlayerVisualMeshCustomizedComponent* Customized = TargetPawn->FindComponentByClass<UNF_PlayerVisualMeshCustomizedComponent>())
		{
			Customized->TryChangeVisualMesh(Index);
		}
	});
}

void UNF_CharacterPresetSubsystem::Save()
{
	if (SaveData)
	{
		UGameplayStatics::SaveGameToSlot(SaveData, SlotName, 0);
	}
}
