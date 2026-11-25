#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "GamePlay/Combat/Weapons/Trinket/NF_TrinketTypes.h"
#include "NF_TrinketLoadoutSubsystem.generated.h"

class UNF_TrinketDataAsset;

/** 무기 종류별로 고른 악세사리. 고른 적이 있는 무기만 키가 있고, 값이 비어 있으면 장착 해제다. */
UCLASS()
class PROJECT_NF_API UNF_TrinketSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	TMap<ENF_WeaponType, TSoftObjectPtr<UNF_TrinketDataAsset>> Selections;
};

DECLARE_MULTICAST_DELEGATE_TwoParams(FNF_OnTrinketLoadoutChanged, ENF_WeaponType /* WeaponType */, UNF_TrinketDataAsset* /* Trinket */);

/**
 * 로컬 플레이어가 로비에서 고른 악세사리를 보관하고 디스크에 저장한다.
 * 레벨 이동(로비 → 매치 서버)에도 유지되며, 게임 내 악세사리 컴포넌트가 이 값을 서버로 보낸다.
 * TODO: 도전 과제 해금이 생기면 IsUnlocked에서 판정한다.
 */
UCLASS()
class PROJECT_NF_API UNF_TrinketLoadoutSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	FNF_OnTrinketLoadoutChanged OnLoadoutChanged;

	/** 한 번이라도 고른 적이 있으면 true. 없으면 Config의 기본 선택값을 쓴다. */
	bool HasSavedLoadout() const;

	UNF_TrinketDataAsset* GetTrinket(ENF_WeaponType WeaponType) const;

	/** Trinket이 nullptr이면 해당 무기의 악세사리를 해제한다. 바로 디스크에 저장한다. */
	void SetTrinket(ENF_WeaponType WeaponType, UNF_TrinketDataAsset* Trinket);

	/** 저장된 선택값(해제된 무기는 제외)을 서버 전송용 배열로 만든다. */
	void GetSelections(TArray<FNF_TrinketSelection>& OutSelections) const;

	bool IsUnlocked(const UNF_TrinketDataAsset* Trinket) const;

private:
	void Save();

	UPROPERTY(Transient)
	TObjectPtr<UNF_TrinketSaveGame> SaveData;

	static constexpr const TCHAR* SlotName = TEXT("NF_TrinketLoadout");
};
