#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "GamePlay/BuildSystem/Data/Interface/NF_BuildTypesInterface.h"
#include "NF_PlayerState.generated.h"

class UNF_BuildRulesDataAsset;
class UNF_PlayerLevelAttribute;
class UNF_KeyHolderAttributeSet;
class UGameplayAbility;
class UNF_PlayerDataAsset;
class UNF_PlayerStatusAttribute;
class UNF_AbilitySystemComponent;

DECLARE_MULTICAST_DELEGATE(FNF_OnTeamIDChanged);
DECLARE_MULTICAST_DELEGATE(FNF_OnScoreboardDataChanged);

USTRUCT()
struct FNF_MatchCombatStats
{
	GENERATED_BODY()

	UPROPERTY()
	int32 KillCount = 0;

	UPROPERTY()
	int32 DeathCount = 0;
	
	//민웅 추가: 어시카운트 추가
	UPROPERTY()
	int32 AssistCount = 0;
	//민웅 추가 끝
};

UCLASS()
class PROJECT_NF_API ANF_PlayerState : public APlayerState, public IAbilitySystemInterface
{
	GENERATED_BODY()
	
public:
	ANF_PlayerState();
	
	void InitAbilitySystem(APawn* AvatarPawn);
	void GiveDefaultAbility();

	bool bIsGiveAbility = false; 
	bool bIsApplyShieldRecovery = false;
	
	UPROPERTY(EditAnywhere, Category = "Player|Data")
	TObjectPtr<UNF_PlayerDataAsset> NF_PlayerDataAsset;  
	
	UPROPERTY()
	TArray<TSubclassOf<UGameplayAbility>> NF_PlayerNewAbility_Array;
	
	
	//Core
	UPROPERTY(ReplicatedUsing = OnRep_NFTeamID, BlueprintReadOnly, Category = "Core|ID")
	int32 NF_TeamID = INDEX_NONE;
	
	UPROPERTY(EditAnywhere, Category = "Core|ID")
	int32 NF_PlayerID;
	
	int32 GetNFTeamID() const {return NF_TeamID;}
	int32 GetNFPlayerID() const {return NF_PlayerID;}
	
	
	//GAS
	virtual class UAbilitySystemComponent* GetAbilitySystemComponent() const override;
	bool SetNFTeamID(int32 NewTeamID);
	
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|ASC")
	TObjectPtr<UNF_AbilitySystemComponent> PlayerASC;
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Attribute")
	TObjectPtr<UNF_PlayerStatusAttribute> PlayerStatusAttribute; 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Attribute")
	TObjectPtr<UNF_PlayerLevelAttribute> PlayerLevelAttribute; 
	
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Player|Attribute")
	TObjectPtr<UNF_KeyHolderAttributeSet> KeyHolderAttributeSet; 

	FNF_OnTeamIDChanged OnTeamIDChanged;

protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	
private:
	UFUNCTION()
	void OnRep_NFTeamID();
	
	void ConfigDataAsset();
	void PlayerShieldRecovery();
	
	void OnLevelUpRewardToPlayerStatusCpp(int32 NewLevel);
	
	float GetAdditionalHP();
	float GetAdditionalShield();
	
	TWeakObjectPtr<APlayerState> KillerPlayerState;
	
	TWeakObjectPtr<APlayerState> AssistPlayerState;
	
	TMap<TWeakObjectPtr<APlayerState>, float> DamageInstigatorPlayerState_Map;
	
	void RecordKillerPlayerState(AActor* InstigatorActor, float Damage);
	
	float AssistHpThreshold = 0.0f;

#pragma region UI
public:
	APlayerState* GetKillerPlayerState() const;
	APlayerState* GetAssistPlayerState() const;
	
	void ResetDamageContributors();
	void SelectAssistPlayerState();
	
	const FNF_MatchCombatStats& GetMatchCombatStats() const { return MatchCombatStats; }
	void AuthorityAddKill();
	void AuthorityAddDeath();
	void AuthorityAddAssist();
	
	FNF_OnScoreboardDataChanged OnScoreboardDataChanged;
protected:
	virtual void OnRep_PlayerName() override;
	
private:
	UPROPERTY(ReplicatedUsing = OnRep_MatchCombatStats)
	FNF_MatchCombatStats MatchCombatStats;
	
	UFUNCTION()
	void OnRep_MatchCombatStats(); 
#pragma endregion 
	
	
	
#pragma region BuildSystem
public:
	//빌드쪽의 정보 저장 용도
	void SaveConfirmedBuild(const UNF_BuildRulesDataAsset* Rules, const TArray<FNF_BuildSelection>& Selections);
	const FNF_SavedPlayerBuild& GetSavedBuild() const { return SavedBuild; }
	
private:
	UPROPERTY(Transient)
	FNF_SavedPlayerBuild SavedBuild;
#pragma endregion 
};
