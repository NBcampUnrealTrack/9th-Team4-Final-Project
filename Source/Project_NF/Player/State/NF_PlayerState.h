#pragma once

#include "CoreMinimal.h"
#include "AbilitySystemInterface.h"
#include "GameFramework/PlayerState.h"
#include "GamePlay/BuildSystem/Core/NF_BuildTypesInterface.h"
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
	
	
	//빌드쪽의 정보 저장 용도
	void SaveConfirmedBuild(const UNF_BuildRulesDataAsset* Rules, const TArray<FNF_BuildSelection>& Selections);
	const FNF_SavedPlayerBuild& GetSavedBuild() const { return SavedBuild; }
	
	//이 플레이어가 죽었을 때의 킬러 / 어시스트
	APlayerState* GetKillerPlayerState() const;
	APlayerState* GetAssistPlayerState() const;
	
	//민웅 추가: 기절 후 소생 성공 시 이전 피해량 기록을 초기화 하기 위한 함수 
	////PlayerLifeCompo에서 호출. Public 유지 요망
	void ResetDamageContributors();
	//민웅 추가 끝
	
	//민웅 수정: 팀 전멸로 기절단계 진입 없이 바로 사망하는 경우를 위해 PlayerLifeCompo에서 호출. Public으로 변경
	void SelectAssistPlayerState();
	//민웅 수정 끝
	
protected:
	virtual void BeginPlay() override;
	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	
private:
	UPROPERTY(Transient)
	FNF_SavedPlayerBuild SavedBuild;
	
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

#pragma region UI
public:
	const FNF_MatchCombatStats& GetMatchCombatStats() const { return MatchCombatStats; }
	void AuthorityAddKill();
	void AuthorityAddDeath();
	
	//민웅 추가: : 어시플레이어 어시회수 기록
	void AuthorityAddAssist();
	//민웅 추가 끝
	
	FNF_OnScoreboardDataChanged OnScoreboardDataChanged;
	
protected:
	virtual void OnRep_PlayerName() override;
	
private:
	UPROPERTY(ReplicatedUsing = OnRep_MatchCombatStats)
	FNF_MatchCombatStats MatchCombatStats;
	
	UFUNCTION()
	void OnRep_MatchCombatStats(); 
#pragma endregion 
};
