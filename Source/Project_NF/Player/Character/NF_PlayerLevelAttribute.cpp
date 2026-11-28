#include "NF_PlayerLevelAttribute.h"

#include "GameplayEffectExtension.h"
#include "NF_PlayerStatusAttribute.h"
#include "GAS/Tags/NFTag_Player.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Net/UnrealNetwork.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "Player/Data/NF_PlayerLevelDataTable.h"
#include "Player/State/NF_PlayerState.h"
#include "TimerManager.h"

UNF_PlayerLevelAttribute::UNF_PlayerLevelAttribute()
{
	InitCurrentLevel(1.0f);
}


void UNF_PlayerLevelAttribute::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
}


void UNF_PlayerLevelAttribute::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	
	if (Data.EvaluatedData.Attribute == GetIncomingExpAttribute())
	{
		float ReceivedExp = GetIncomingExp(); //들어온 경험치 사전 저장
		SetIncomingExp(0.0f); //들어온 경험치 초기화
		
		if (GetCurrentLevel() >= GetMaxLevel())
		{	
			SetCurrentExp(GetDatatableFromPlayerLevel().TargetExp);
			
			return;
		}
		
		SetCurrentExp(GetCurrentExp() + ReceivedExp);
		
		IsLevelUpCondition();
		
		UKismetSystemLibrary::PrintString(this,FString::Printf(TEXT("현재 코스트: %f"), GetCurrentCost()));
	}
}


void UNF_PlayerLevelAttribute::IsLevelUpCondition()
{
	//레벨업 조건 충족 시
	if (GetCurrentExp() >= GetTargetExp() && GetCurrentLevel() < GetMaxLevel())
	{
		SetCurrentExp(GetCurrentExp() - GetTargetExp());   //목표치만큼 빼고 남은 경험치는 이월
		SetCurrentLevel(GetCurrentLevel() + 1.0f);         //1레벨 업
		SetCurrentCost(GetDatatableFromPlayerLevel().MaxCost);
		SetTargetExp(GetDatatableFromPlayerLevel().TargetExp);
		
		OnSkillUnlockIfLimitReached();
		
		LevelUpVFX();
		
		OnLevelUp.Broadcast(FMath::FloorToInt32(GetCurrentLevel())); //레벨은 소수점 내림으로 정수 유지
	}
}


void UNF_PlayerLevelAttribute::LevelUpVFX()
{
	//GC에서 LevelUpVFXSocket 이름을 읽도록 플레이어 데이터 에셋을 SourceObject로 전달
	FGameplayCueParameters LevelUpCueParameters;
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetOwningActor());
	if (IsValid(NF_PlayerState) == true)
	{
		LevelUpCueParameters.SourceObject = NF_PlayerState->NF_PlayerDataAsset;
	}
		
	UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (IsValid(ASC) == true)
	{
		//ASC->AddGameplayCue(NFTag_Player::GameplayCue_Player_LevelUp, LevelUpCueParameters);
		
		TWeakObjectPtr<UAbilitySystemComponent> WeakASC = ASC;
		
		GetOwningActor()->GetWorldTimerManager().SetTimerForNextTick(
		[WeakASC, LevelUpCueParameters]()
		{
			if (WeakASC.IsValid() == true)
			{
				WeakASC->AddGameplayCue(NFTag_Player::GameplayCue_Player_LevelUp, LevelUpCueParameters);
			}
		});
		
		FTimerHandle LevelUpCueTimerHandle;
		GetOwningActor()->GetWorldTimerManager().SetTimer(LevelUpCueTimerHandle, FTimerDelegate::CreateLambda([WeakASC]()
		{
			if (WeakASC.IsValid() == true)
			{
				WeakASC->RemoveGameplayCue(NFTag_Player::GameplayCue_Player_LevelUp);
			}
		}), 1.0f, false);
	}
}


void UNF_PlayerLevelAttribute::OnSkillUnlockIfLimitReached()
{
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetOwningActor());
	if (IsValid(NF_PlayerState) == false) return;
	if (IsValid(NF_PlayerState->NF_PlayerDataAsset) == false) return;
	
	if (GetCurrentLevel() >= NF_PlayerState->NF_PlayerDataAsset->ActiveSkillC_Limit)
	{
		bIsActiveSkillC_UnLocked = true;
	}
		
	if (GetCurrentLevel() >= NF_PlayerState->NF_PlayerDataAsset->PassiveSkillB_Limit)
	{
		bIsPassiveSkillB_UnLocked = true;
	}
}


FNF_PlayerLevelDataTable UNF_PlayerLevelAttribute::GetDatatableFromPlayerLevel() const
{
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetOwningActor());
	if (IsValid(NF_PlayerState) == false) return FNF_PlayerLevelDataTable();
	if (IsValid(NF_PlayerState->NF_PlayerDataAsset) == false) return FNF_PlayerLevelDataTable();
	
	UDataTable* NF_PlayerLevelDataTable = NF_PlayerState->NF_PlayerDataAsset->PlayerLevelDataTable;
	if (IsValid(NF_PlayerLevelDataTable) == false) return FNF_PlayerLevelDataTable();
	
	TArray<FNF_PlayerLevelDataTable*> NF_PlayerLevelDataTableStructArray;
	
	NF_PlayerLevelDataTable->GetAllRows<FNF_PlayerLevelDataTable>(
		TEXT("NF_PlayerLevelDataTable"), NF_PlayerLevelDataTableStructArray);
	
	int32 LevelIndex = FMath::FloorToInt32(GetCurrentLevel()) - 1;   //1레벨 → 0번째 행
	if (NF_PlayerLevelDataTableStructArray.IsValidIndex(LevelIndex) == false) return FNF_PlayerLevelDataTable();
	
	return *NF_PlayerLevelDataTableStructArray[LevelIndex];
}

int32 UNF_PlayerLevelAttribute::GetDatatableSizeFromPlayerLevel() const
{
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetOwningActor());
	if (IsValid(NF_PlayerState) == false) return 0;
	if (IsValid(NF_PlayerState->NF_PlayerDataAsset) == false) return 0;
	
	UDataTable* NF_PlayerLevelDataTable = NF_PlayerState->NF_PlayerDataAsset->PlayerLevelDataTable;
	if (IsValid(NF_PlayerLevelDataTable) == false) return 0;
	
	TArray<FNF_PlayerLevelDataTable*> NF_PlayerLevelDataTableStructArray;
	
	NF_PlayerLevelDataTable->GetAllRows<FNF_PlayerLevelDataTable>(
		TEXT("NF_PlayerLevelDataTable"), NF_PlayerLevelDataTableStructArray);
	
	return NF_PlayerLevelDataTableStructArray.Num();
}



void UNF_PlayerLevelAttribute::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxLevel, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, CurrentLevel, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, CurrentExp, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, TargetExp, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, IncomingExp, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, CurrentCost, COND_None, REPNOTIFY_Always);
	
	DOREPLIFETIME(ThisClass, bIsActiveSkillC_UnLocked);
	DOREPLIFETIME(ThisClass, bIsPassiveSkillB_UnLocked);
}


void UNF_PlayerLevelAttribute::OnRep_MaxLevel(const FGameplayAttributeData& OldMaxLevel)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, MaxLevel, OldMaxLevel);
}


void UNF_PlayerLevelAttribute::OnRep_CurrentLevel(const FGameplayAttributeData& OldCurrentLevel)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, CurrentLevel, OldCurrentLevel);
}


void UNF_PlayerLevelAttribute::OnRep_CurrentExp(const FGameplayAttributeData& OldCurrentExp)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, CurrentExp, OldCurrentExp);
}


void UNF_PlayerLevelAttribute::OnRep_TargetExp(const FGameplayAttributeData& OldTargetExp)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, TargetExp, OldTargetExp);
}


void UNF_PlayerLevelAttribute::OnRep_IncomingExp(const FGameplayAttributeData& OldIncomingExp)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, IncomingExp, OldIncomingExp);
}

void UNF_PlayerLevelAttribute::OnRep_CurrentCost(const FGameplayAttributeData& OldCurrentCost)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, CurrentCost, OldCurrentCost);
}



#pragma region Skill_UnLocked
void UNF_PlayerLevelAttribute::OnRep_ActiveSkillCUnLocked()
{
	if (bIsActiveSkillC_UnLocked == true)
	{
		OnActiveSkillCUnLocked.Broadcast();
	}
}

void UNF_PlayerLevelAttribute::OnRep_PassiveSkillCUnLocked()
{
	if (bIsPassiveSkillB_UnLocked == true)
	{
		OnPassiveSkillCUnLocked.Broadcast();
	}
}
#pragma endregion 
