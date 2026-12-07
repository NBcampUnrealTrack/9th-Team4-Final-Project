
#include "NF_PlayerState.h"

#include "AbilitySystemComponent.h"
#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GamePlay/BuildSystem/Data/DataAsset/NF_BuildRulesDataAsset.h"
#include "Player/GAS/Attribute/NF_KeyHolderAttributeSet.h"
#include "Common/GAS/GEManager/Data/NF_PlayerGEDataAsset.h"
#include "Common/GAS/Foundation/NF_AbilitySystemComponent.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Net/UnrealNetwork.h"
#include "Player/GAS/GameplayAbility/NFGA_MeleeAttack.h"
#include "Player/GAS/Attribute/NF_PlayerLevelAttribute.h"
#include "Player/Data/NF_PlayerLevelDataTable.h"

ANF_PlayerState::ANF_PlayerState()
{
	//Net
	SetNetUpdateFrequency(100.0f);
	
	//ASC
	PlayerASC = CreateDefaultSubobject<UNF_AbilitySystemComponent>(TEXT("PlayerASC"));
	PlayerASC->SetIsReplicated(true);
	PlayerASC->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);
	
	PlayerStatusAttribute = CreateDefaultSubobject<UNF_PlayerStatusAttribute>(TEXT("PlayerStatusAttribute"));
	PlayerLevelAttribute = CreateDefaultSubobject<UNF_PlayerLevelAttribute>(TEXT("PlayerLevelAttribute"));
	KeyHolderAttributeSet = CreateDefaultSubobject<UNF_KeyHolderAttributeSet>(TEXT("KeyHolderAttributeSet"));
}


void ANF_PlayerState::InitAbilitySystem(APawn* AvatarPawn)
{
	if (IsValid(PlayerASC) == false) return;
	if (IsValid(AvatarPawn) == false) return;

	PlayerASC->InitAbilityActorInfo(this, AvatarPawn);

	GiveDefaultAbility();
	
	if (HasAuthority() == true)
	{
		//민웅 추가: 소생 성공 시 피해량 기록 초기화를 위한 함수 호출
		ResetDamageContributors();
		//민웅 추가 끝
		UNF_GASFunctionLibrary::NF_RemoveLooseGameplayTagFromActor(this, NFTag_Player::Player_State_Death);
		UNF_GASFunctionLibrary::NF_RemoveLooseGameplayTagFromActor(this, NFTag_Player::Player_State_DownedDeath);
		UNF_GASFunctionLibrary::NF_RemoveLooseGameplayTagFromActor(this, NFTag_LifeState::State_Life_Dead);
		UNF_GASFunctionLibrary::NF_RemoveLooseGameplayTagFromActor(this, NFTag_LifeState::State_Life_Downed);
		
		if (IsValid(NF_PlayerDataAsset) == true && NF_PlayerDataAsset->bIsDevTest == false)
		{
			PlayerASC->SetLooseGameplayTagCount(NFTag_Player::Player_State_TeamBase, 1, EGameplayTagReplicationState::TagOnly);
		}
		
		if(IsValid(PlayerStatusAttribute) == true)
		{
			//Health가 바뀔 때마다(GE, SetHealth 모두) 저체력 비네트 큐 판정. 리스폰마다 다시 불리므로 먼저 해제해서 중복 연결 방지
			PlayerASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetHealthAttribute()).RemoveAll(PlayerStatusAttribute.Get());
			PlayerASC->GetGameplayAttributeValueChangeDelegate(UNF_PlayerStatusAttribute::GetHealthAttribute()).AddUObject(PlayerStatusAttribute.Get(), &UNF_PlayerStatusAttribute::UpdateLowHealthVignetteCue);
			
			PlayerStatusAttribute->OnDamagedByInstigator.RemoveAll(this);
			PlayerStatusAttribute->OnDamagedByInstigator.AddUObject(this, &ThisClass::RecordKillerPlayerState);
			PlayerStatusAttribute->OnOutOfDownedHealth.RemoveAll(this);
			PlayerStatusAttribute->OnOutOfDownedHealth.AddUObject(this, &ThisClass::SelectAssistPlayerState);
			
			PlayerStatusAttribute->SetInComingDamage(0.0f);
			PlayerStatusAttribute->SetHealth(PlayerStatusAttribute->GetMaxHealth());
			PlayerStatusAttribute->SetShield(PlayerStatusAttribute->GetMaxShield());
			PlayerStatusAttribute->SetDownedHealth(PlayerStatusAttribute->GetMaxDownedHealth());
		}
		
		if (IsValid(PlayerLevelAttribute) == true)
		{
			PlayerLevelAttribute->OnLevelUp.AddUObject(this, &ThisClass::OnLevelUpRewardToPlayerStatusCpp);
			
			PlayerLevelAttribute->SetCurrentLevel(PlayerLevelAttribute->GetCurrentLevel());
			PlayerLevelAttribute->SetMaxLevel(PlayerLevelAttribute->GetDatatableSizeFromPlayerLevel());
			PlayerLevelAttribute->SetTargetExp(PlayerLevelAttribute->GetDatatableFromPlayerLevel().TargetExp);
			PlayerLevelAttribute->SetCurrentCost(PlayerLevelAttribute->GetDatatableFromPlayerLevel().MaxCost);
		}
	}
	
	PlayerShieldRecovery();
}


void ANF_PlayerState::GiveDefaultAbility()
{
	if (HasAuthority() == false) return;
	if (bIsGiveAbility == true) return;
	if (IsValid(NF_PlayerDataAsset) == false) return;

	for (const auto& EachAbility : NF_PlayerDataAsset->NF_GameplayAbility_Array)
	{
		if (IsValid(EachAbility) == false) continue;

		if (PlayerASC->FindAbilitySpecFromClass(EachAbility) == nullptr)
		{
			PlayerASC->GiveAbility(FGameplayAbilitySpec(EachAbility, 1, INDEX_NONE, NF_PlayerDataAsset));
		}
	}
	
	PlayerASC->GiveAbility(FGameplayAbilitySpec(NF_PlayerDataAsset->BP_NFGA_HitStop, 1, INDEX_NONE, NF_PlayerDataAsset));

	bIsGiveAbility = true;
}


UAbilitySystemComponent* ANF_PlayerState::GetAbilitySystemComponent() const
{
	return PlayerASC;
}


bool ANF_PlayerState::SetNFTeamID(int32 NewTeamID)
{
	if (HasAuthority() == false || NewTeamID < 1)
	{
		return false;
	}

	NF_TeamID = NewTeamID;
	OnTeamIDChanged.Broadcast();
	
	ForceNetUpdate();
	return true;
}


void ANF_PlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ThisClass, NF_TeamID);
	DOREPLIFETIME(ThisClass, MatchCombatStats);
}


void ANF_PlayerState::SaveConfirmedBuild(const UNF_BuildRulesDataAsset* Rules, const TArray<FNF_BuildSelection>& Selections)
{
	if (HasAuthority() == true)
	{
		if (IsValid(Rules) == false) return;
		SavedBuild.Rules = const_cast<UNF_BuildRulesDataAsset*>(Rules);
		SavedBuild.Selections = Selections;
	}
}

void ANF_PlayerState::BeginPlay()
{
	Super::BeginPlay();
	
	if (HasAuthority() == true)
	{
		NF_PlayerID = GetPlayerId();
	}
	
	ConfigDataAsset();
}


void ANF_PlayerState::ConfigDataAsset()
{
	checkf(IsValid(NF_PlayerDataAsset) == true, TEXT("[NF_PlayerState]의 [NF_PlayerDataAsset]가  삽입되어있지않습니다."));
	checkf(IsValid(NF_PlayerDataAsset->BP_NFGA_HitStop) == true, TEXT("[NF_PlayerState]의 [NF_PlayerDataAsset]의 [BP_NFGA_HitStop]가 삽입되어있지않습니다."));
}


void ANF_PlayerState::PlayerShieldRecovery()
{
	if (HasAuthority() == true)
	{
		if (bIsApplyShieldRecovery == true) return;
		if (IsValid(NF_PlayerDataAsset) == false) return;
		
		auto NF_ShieldRecovery_GEClass = UNF_GEManagerSubsystem::FindEffect(this, &UNF_PlayerGEDataAsset::NF_ShieldRecovery_GEClass);
		if (IsValid(NF_ShieldRecovery_GEClass) == false) return;
		
		const FGameplayEffectSpecHandle EffectSpecHandle = 
			PlayerASC->MakeOutgoingSpec(NF_ShieldRecovery_GEClass, 1.0f, PlayerASC->MakeEffectContext());
		if (EffectSpecHandle.IsValid() == false) return;
		
		EffectSpecHandle.Data->SetSetByCallerMagnitude(NFTag_Player::Player_Data_ShieldRecoveryAmount, NF_PlayerDataAsset->ShieldRecoveryAmount);
		PlayerASC->ApplyGameplayEffectSpecToSelf(*EffectSpecHandle.Data.Get());
		
		bIsApplyShieldRecovery = true;
	}
}


void ANF_PlayerState::OnLevelUpRewardToPlayerStatusCpp(int32 NewLevel)
{
	if (IsValid(PlayerStatusAttribute) == true && IsValid(PlayerLevelAttribute) == true)
	{
		float AdditionalHP = GetAdditionalHP();
		float AdditionalShield = GetAdditionalShield();
		
		PlayerStatusAttribute->SetMaxHealth(PlayerLevelAttribute->GetDatatableFromPlayerLevel().MaxHP);
		PlayerStatusAttribute->SetHealth(AdditionalHP);
		
		PlayerStatusAttribute->SetMaxShield(PlayerLevelAttribute->GetDatatableFromPlayerLevel().MaxShield);
		PlayerStatusAttribute->SetShield(AdditionalShield);
		
		PlayerStatusAttribute->SetDefence(PlayerLevelAttribute->GetDatatableFromPlayerLevel().AdditionalDefence);
		PlayerStatusAttribute->SetAdditionalDamageToBoss(PlayerLevelAttribute->GetDatatableFromPlayerLevel().AdditionalDamageToBoss);
	}
}


float ANF_PlayerState::GetAdditionalHP()
{
	return PlayerStatusAttribute->GetHealth() + 
		(PlayerLevelAttribute->GetDatatableFromPlayerLevel().MaxHP - PlayerStatusAttribute->GetMaxHealth());
}


float ANF_PlayerState::GetAdditionalShield()
{
	return PlayerStatusAttribute->GetShield() + 
			(PlayerLevelAttribute->GetDatatableFromPlayerLevel().MaxShield - PlayerStatusAttribute->GetMaxShield());
}


void ANF_PlayerState::OnRep_NFTeamID()
{
	OnTeamIDChanged.Broadcast();
}


#pragma region UI
APlayerState* ANF_PlayerState::GetKillerPlayerState() const
{
	return KillerPlayerState.Get();
}


APlayerState* ANF_PlayerState::GetAssistPlayerState() const
{
	return AssistPlayerState.Get();
}


void ANF_PlayerState::RecordKillerPlayerState(AActor* InstigatorActor, float Damage)
{
	if (IsValid(InstigatorActor) == false) return;
	
	//피해자 = 이 PlayerState 자신 (DownedHP가 스스로 깎이는 경우)
	if (InstigatorActor == this) return;
	
	//교전 중이라면 현재 기준이 될 체력을 맴버변수에 저장
	if (PlayerASC->HasMatchingGameplayTag(NFTag_Player::Player_State_ShieldRecoveryBlocked) == false &&
		PlayerASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == false)
	{
		AssistHpThreshold = PlayerStatusAttribute->GetHealth() + Damage;
	}
	
	//킬러가 플레이어가 아니면 무효
	KillerPlayerState = Cast<APlayerState>(InstigatorActor);
	if (KillerPlayerState == nullptr) return;
	
	float AccumulatedDamage = DamageInstigatorPlayerState_Map.FindRef(KillerPlayerState);
	
	DamageInstigatorPlayerState_Map.Add(KillerPlayerState, AccumulatedDamage + Damage);
}


void ANF_PlayerState::SelectAssistPlayerState()
{
	AssistPlayerState = nullptr;
	
	//민웅 수정 : 마무리 일격이 몬스터나 자연감소여도 누적피해량 1등을 어시로 기록하기 위함
	//if (KillerPlayerState.IsValid() == false) return;
	//민웅 수정 끝
	
	if (IsValid(NF_PlayerDataAsset) == false) return;
	if (IsValid(PlayerStatusAttribute) == false) return;
	
	const float MinimumAssistDamage = AssistHpThreshold * (NF_PlayerDataAsset->AssistDamagePercent / 100.0f);
	
	float MaxCumulativeDamage = 0.0f;
	
	//킬러를 뺀 사람 중 누적 데미지가 가장 큰 사람을 어시스트로
	for (const auto& DamageInstigatorPlayerState : DamageInstigatorPlayerState_Map)
	{
		if (DamageInstigatorPlayerState.Key.IsValid() == false) continue;
		
		//어시스트 후보에서 제외
		if (DamageInstigatorPlayerState.Key == KillerPlayerState) continue;
		if (DamageInstigatorPlayerState.Value < MinimumAssistDamage) continue;
		if (DamageInstigatorPlayerState.Value <= MaxCumulativeDamage) continue;
		
		MaxCumulativeDamage = DamageInstigatorPlayerState.Value;
		AssistPlayerState = DamageInstigatorPlayerState.Key;
	}
}


void ANF_PlayerState::ResetDamageContributors()
{
	DamageInstigatorPlayerState_Map.Reset();
	KillerPlayerState.Reset();
	AssistPlayerState.Reset();
}


void ANF_PlayerState::AuthorityAddKill()
{
	if (HasAuthority() == true)
	{
		MatchCombatStats.KillCount++;
		OnScoreboardDataChanged.Broadcast();
	}
}


void ANF_PlayerState::AuthorityAddDeath()
{
	if (HasAuthority() == true)
	{
		MatchCombatStats.DeathCount++;
		OnScoreboardDataChanged.Broadcast();
	}
}

void ANF_PlayerState::AuthorityAddAssist()
{
	if (!HasAuthority()) return;

	++MatchCombatStats.AssistCount;
	OnScoreboardDataChanged.Broadcast();
}


void ANF_PlayerState::OnRep_MatchCombatStats()
{
	OnScoreboardDataChanged.Broadcast();
}


void ANF_PlayerState::OnRep_PlayerName()
{
	Super::OnRep_PlayerName();
	OnScoreboardDataChanged.Broadcast();
}
#pragma endregion 