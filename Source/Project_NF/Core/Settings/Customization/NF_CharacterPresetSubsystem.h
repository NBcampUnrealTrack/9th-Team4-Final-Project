#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/LocalPlayerSubsystem.h"
#include "NF_CharacterPresetSubsystem.generated.h"

class APawn;
class APlayerController;

UCLASS()
class PROJECT_NF_API UNF_CharacterPresetSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	int32 PresetIndex = 0;

	/** 한 번이라도 확정한 적이 있으면 true. 없으면 게임에서 외형을 바꾸지 않는다(플레이어 기본 외형 = 0번). */
	UPROPERTY(SaveGame)
	bool bConfirmed = false;
};

/**
 * 로비에서 확정한 캐릭터 프리셋을 저장하고, 게임에서 이 플레이어가 빙의할 때마다(리스폰 포함) 그 외형을 적용한다.
 * 적용은 플레이어의 NF_PlayerVisualMeshCustomizedComponent::TryChangeVisualMesh(Index)를 호출하는 방식이라
 * 플레이어 코드·BP를 수정하지 않는다(서버 RPC와 복제는 그 컴포넌트가 처리).
 */
UCLASS()
class PROJECT_NF_API UNF_CharacterPresetSubsystem : public ULocalPlayerSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;
	virtual void PlayerControllerChanged(APlayerController* NewPlayerController) override;

	int32 GetConfirmedIndex() const;
	bool HasConfirmed() const;

	/** 인덱스를 확정하고 바로 디스크에 저장한다. */
	void ConfirmIndex(int32 Index);

private:
	UFUNCTION()
	void HandlePossessedPawnChanged(APawn* OldPawn, APawn* NewPawn);

	void ApplyToPawn(APawn* Pawn) const;
	void Save();

	UPROPERTY(Transient)
	TObjectPtr<UNF_CharacterPresetSaveGame> SaveData;

	TWeakObjectPtr<APlayerController> BoundController;

	static constexpr const TCHAR* SlotName = TEXT("NF_CharacterPreset");
};
