#include "NF_PlayerStatusAttribute.h"

#include "GameplayEffectExtension.h"
#include "Common/GAS/GameplayEffect/NFGE_TacticalSkills.h"
#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "GameFramework/PlayerState.h"
#include "GamePlay/Weapons/Combat/NF_WeaponProjectile.h"
#include "NF_KeyHolderAttributeSet.h"
#include "Common/GAS/GEManager/Data/NF_PlayerGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_Armor.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Net/UnrealNetwork.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Player/Character/Component/NF_PlayerCameraCosmeticComponent.h"
#include "Player/Data/DataAsset/NF_PlayerCosmeticDataAsset.h"
#include "Player/State/NF_PlayerState.h"


UNF_PlayerStatusAttribute::UNF_PlayerStatusAttribute()
{
	InitHealth(GetMaxHealth());
	InitDownedHealth(GetMaxDownedHealth());
	InitShield(GetMaxShield());
}


void UNF_PlayerStatusAttribute::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);
	
	if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max<float>(1.0f, NewValue);
	}
	
	else if (Attribute == GetHealthAttribute())
	{
		if (GetShield() > 0.0f && GetHealth() > NewValue)
		{
			NewValue = GetHealth();
			return;
		}
		
		float ReceivedDamage = GetHealth() - NewValue;
		
		if (ReceivedDamage > 0.0f)
		{
			UNF_GASFunctionLibrary::NF_SendGameplayEventTagToActorWithPayloadData(
			GetOwningAbilitySystemComponent()->GetAvatarActor(),
			NFTag_Player::Player_Event_DamagedCheck,
			ReceivedDamage);
		}
		
		NewValue = FMath::Clamp<float>(NewValue, 0.0f, GetMaxHealth());
	}
	

	if (Attribute == GetMaxShieldAttribute())
	{
		NewValue = FMath::Max<float>(1.0f, NewValue);
	}
	
	else if (Attribute == GetShieldAttribute())
	{
		NewValue = FMath::Clamp<float>(NewValue, 0.0f, GetMaxShield());
	}
}


void UNF_PlayerStatusAttribute::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);
	
	if (IsPlayerDead() == true) return; 
	if (IsPlayerInTeamBase() == true) return;
	if (IsDamagedByTeam(Data) == true) return;
	
	if (Data.EvaluatedData.Attribute == GetInComingDamageAttribute())
	{
		SetInComingDamage(GetInComingDamage() * NFGetSkillDamageMultiplier(GetOwningAbilitySystemComponent()));
	}
	
	if (GetOwningAbilitySystemComponent()->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true)
	{
		EffectToDownedState(Data);
		return;
	}
	
	EffectToNormalState(Data);
	
	IsOutOfHealth(Data);
	IsOutOfShield(Data);
	
	BlockShieldRecovery(Data);
}



void UNF_PlayerStatusAttribute::EffectToDownedState(const FGameplayEffectModCallbackData& Data)
{
	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		IsOutOfHealth(Data);
		return;
	}

	//데미지에 대한 처리
	if (Data.EvaluatedData.Attribute == GetInComingDamageAttribute())
	{
		if (GetOwningAbilitySystemComponent()->HasMatchingGameplayTag(NFTag_Player::Player_State_Invincible) == true)
		{
			SetInComingDamage(0.0f);
			return;
		}
		
		if (Data.EffectSpec.GetPeriod() <= 0.0f)
		{
			//데미지 GE의 Context(HitResult 포함)를 NFGA_HitReact로 넘겨 GameplayCue_Player_HitReact에서 사용
			FGameplayEventData HitReactPayload;
			HitReactPayload.ContextHandle = Data.EffectSpec.GetContext();
			//공격 종류 태그(Attack.Type.Melee 등)를 NFGA_HitReact로 넘김
			HitReactPayload.InstigatorTags = Data.EffectSpec.GetDynamicAssetTags();
			
			UNF_GASFunctionLibrary::NF_SendGameplayEventTagToActorWithPayloadData(this, NFTag_Player::Player_Event_HitReact, 0.0f, HitReactPayload);
			
			NotifyVictimDamageReceived(Data);
		}
		
		SetDownedHealth(GetDownedHealth() - GetInComingDamage());
		
		//민웅님 요청 추가 블록
		const float PreviousDownedHealth = GetDownedHealth();
		SetDownedHealth(PreviousDownedHealth - GetInComingDamage());

		if (GetDownedHealth() < PreviousDownedHealth)
		{
			UNF_GASFunctionLibrary::NF_RefreshCombatReveal(&Data.Target);
		}
		//
		
		NotifyWeaponHitConfirmed(Data);
		
		//DownedHealth에 피해를 줬으면 킬러 갱신
		if (GetInComingDamage() > 0.0f)
		{
			//이번 피해를 준 가해자
			AActor* InstigatorActor = Data.EffectSpec.GetContext().GetOriginalInstigator();
			
			OnDamagedByInstigator.Broadcast(InstigatorActor, GetInComingDamage());
		}
		
		SetInComingDamage(0.0f);
	}
	
	if (GetDownedHealth() <= 0.0f)
	{
		GetOwningAbilitySystemComponent()->SetLooseGameplayTagCount(
			NFTag_Player::Player_State_DownedDeath, 1, EGameplayTagReplicationState::TagAndCountToAll);
		
		//사망 확정 시 어시스트가 누군지 판정
		OnOutOfDownedHealth.Broadcast();
	}
	
	return;
}


void UNF_PlayerStatusAttribute::EffectToNormalState(const FGameplayEffectModCallbackData& Data)
{
	//데미지에 대한 처리
	if (Data.EvaluatedData.Attribute == GetInComingDamageAttribute())
	{
		if (GetOwningAbilitySystemComponent()->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true) return;
		if (GetOwningAbilitySystemComponent()->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true) return;
		
		//데미지 GE의 Context(HitResult 포함)를 NFGA_HitReact로 넘겨 GameplayCue_Player_HitReact에서 사용
		FGameplayEventData HitReactPayload;
		HitReactPayload.ContextHandle = Data.EffectSpec.GetContext();
		//공격 종류 태그(Attack.Type.Melee 등)를 NFGA_HitReact로 넘김
		HitReactPayload.InstigatorTags = Data.EffectSpec.GetDynamicAssetTags();
		
		UNF_GASFunctionLibrary::NF_SendGameplayEventTagToActorWithPayloadData(this, NFTag_Player::Player_Event_HitReact, 0.0f, HitReactPayload);
	
		const float OldHealth = GetHealth();
		const float OldShield = GetShield();
		
		ApplyDamageAfterDefence(Data);
		NotifyWeaponHitConfirmed(Data);
		
		SetInComingDamage(0.0f);
		
		if (OldHealth > GetHealth() || OldShield > GetShield())
		{
			//민웅님 요청 추가
			UNF_GASFunctionLibrary::NF_RefreshCombatReveal(&Data.Target);
			
			NotifyAttackerTeam(Data);
			NotifyVictimDamageReceived(Data);
			
			float Damage = OldHealth - GetHealth();
			
			//이번 피해를 준 가해자
			AActor* InstigatorActor = Data.EffectSpec.GetContext().GetOriginalInstigator();
			
			OnDamagedByInstigator.Broadcast(InstigatorActor, Damage);
		}
	}
}


void UNF_PlayerStatusAttribute::ApplyDamageAfterDefence(const FGameplayEffectModCallbackData& Data)
{
	auto* PlayerState = Cast<ANF_PlayerState>(GetOwningActor());
	if (IsValid(PlayerState) == false) return;
	const auto& NF_PlayerDataAsset = PlayerState->NF_PlayerDataAsset;
	if (IsValid(NF_PlayerDataAsset) == false) return;
	
	float DamageToHP = (GetInComingDamage() * GetDamageReductionIfHasKey()) - GetShield();
	SetShield(GetShield() - (GetInComingDamage() * GetDamageReductionIfHasKey()));
	
	if (DamageToHP > 0.0f)
	{
		/*기존 코드
		float DamageToHPAfterDefence = DamageToHP - GetTotalAdditionalDefence(Data);*/
		
		//수정 된 개선 코드
		float TotalDefence = GetTotalAdditionalDefence(Data);
		float DamageToHPAfterDefence = DamageToHP * (1.0f - (TotalDefence / (TotalDefence + NF_PlayerDataAsset->Efficiency)));
		
		DamageToHPAfterDefence = FMath::Max(DamageToHPAfterDefence, 1.0f);
		
		if (DamageToHPAfterDefence > 0.0f)
		{
			SetHealth(GetHealth()-DamageToHPAfterDefence);
		}
	}
}


float UNF_PlayerStatusAttribute::GetTotalAdditionalDefence(const FGameplayEffectModCallbackData& Data)
{
	FGameplayTagContainer HitTags;
	Data.EffectSpec.GetAllAssetTags(HitTags);
	
	float RegionDefence = 0.0f;
	
	if (HitTags.HasTagExact(NFTag_Armor::Hit_Region_Head) == true)
	{
		RegionDefence = GetAdditionalDefence_Head();
	}
		
	else if (HitTags.HasTagExact(NFTag_Armor::Hit_Region_Body) == true)
	{
		RegionDefence = GetAdditionalDefence_Body();
	}
		
	else if (HitTags.HasTagExact(NFTag_Armor::Hit_Region_Leg) == true)
	{
		RegionDefence = GetAdditionalDefence_Leg();
	}
	
	float TotalDefence = GetDefence() + GetAdditionalDefence() + RegionDefence;
	
	return TotalDefence;
}


bool UNF_PlayerStatusAttribute::IsPlayerDead()
{
	if (GetOwningAbilitySystemComponent()->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true)
	{
		SetInComingDamage(0.0f);
		return true;
	}
	
	return false;
}


bool UNF_PlayerStatusAttribute::IsPlayerInTeamBase()
{
	if (GetOwningAbilitySystemComponent()->HasMatchingGameplayTag(NFTag_Player::Player_State_TeamBase) == true)
	{
		SetInComingDamage(0.0f);
		return true;
	}
	
	return false;
}


bool UNF_PlayerStatusAttribute::IsDamagedByTeam(const FGameplayEffectModCallbackData& Data)
{
	auto* AttackerPlayerState = Cast<ANF_PlayerState>(Data.EffectSpec.GetContext().GetOriginalInstigator());
	auto* VictimPlayerState = Cast<ANF_PlayerState>(GetOwningActor());
	if (AttackerPlayerState == nullptr || VictimPlayerState == nullptr) return false;
	
	if (AttackerPlayerState == VictimPlayerState) return false;
	
	if (AttackerPlayerState->GetNFTeamID() == VictimPlayerState->GetNFTeamID())
	{
		SetInComingDamage(0.0f);
		return  true;
	}
	
	return false;
}


void UNF_PlayerStatusAttribute::BlockShieldRecovery(const FGameplayEffectModCallbackData& Data)
{
	bool bIsDamaged = false;
	if (Data.EvaluatedData.Attribute == GetInComingDamageAttribute() && Data.EvaluatedData.Magnitude > 0.0f)
	{
		bIsDamaged = true;
	}
	if (Data.EvaluatedData.Attribute == GetShieldAttribute() && Data.EvaluatedData.Magnitude < 0.0f)
	{
		bIsDamaged = true;
	}
	if (Data.EvaluatedData.Attribute == GetHealthAttribute() && Data.EvaluatedData.Magnitude < 0.0f)
	{
		bIsDamaged = true;
	}
	if (bIsDamaged == false) return;
	
	auto* PlayerState = Cast<ANF_PlayerState>(GetOwningActor());
	if (IsValid(PlayerState) == false) return;
	if (IsValid(PlayerState->NF_PlayerDataAsset) == false) return;
	
	UAbilitySystemComponent* ASC = &Data.Target;
	
	float ShieldRecoveryBlockedDuration = PlayerState->NF_PlayerDataAsset->ShieldRecoveryBlockedDuration;
	
	const auto& NF_ShieldRecoveryBlocked_GEClass = UNF_GEManagerSubsystem::FindEffect(this, &UNF_PlayerGEDataAsset::NF_ShieldRecoveryBlocked_GEClass);
	if (IsValid(NF_ShieldRecoveryBlocked_GEClass) == false) return;
	
	UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelfWithSetByCaller(ASC, 
		NF_ShieldRecoveryBlocked_GEClass,ShieldRecoveryBlockedDuration,NFTag_Player::Player_Data_ShieldRecoveryBlockedDuration);
}


float UNF_PlayerStatusAttribute::GetDamageReductionIfHasKey()
{
	float DamageReductionRate = 0.0f;
	
	const UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (IsValid(ASC) == false) return 0.0f;
	
	const float Rate = ASC->GetNumericAttribute(UNF_KeyHolderAttributeSet::GetDamageReductionRateAttribute());
	
	return DamageReductionRate = 1.0f - FMath::Clamp(Rate, 0.0f, 1.0f);
}


void UNF_PlayerStatusAttribute::IsOutOfHealth(const FGameplayEffectModCallbackData& Data)
{
	if (Data.EvaluatedData.Attribute == GetHealthAttribute() || Data.EvaluatedData.Attribute == GetInComingDamageAttribute())
	{
		SetHealth(FMath::Clamp<float>(GetHealth(), 0.0f, GetMaxHealth()));
		
		if (GetHealth() <= 0.0f)
		{
			//GetOwningAbilitySystemComponent()->AddLooseGameplayTag(NFTag_Player::Player_State_Death);
			LethalDamageInstigatorPlayerState = Cast<APlayerState>(Data.EffectSpec.GetContext().GetOriginalInstigator());
			OnOutOfHealth.Broadcast();
		}
		
		if (GetHealth() > 0.0f)
		{
			//GetOwningAbilitySystemComponent()->RemoveLooseGameplayTag(NFTag_Player::Player_State_Death);
			//TODO 체력이 바뀜에 대한 브로드캐스트?
		}
	}
}


void UNF_PlayerStatusAttribute::IsOutOfShield(const FGameplayEffectModCallbackData& Data)
{
	if (Data.EvaluatedData.Attribute == GetShieldAttribute())
	{
		SetShield(FMath::Clamp<float>(GetShield(), 0.0f, GetMaxShield()));
		
		if (GetShield() <= 0.0f && bIsOutOfShield == false)
		{
			bIsOutOfShield = true;
			OnOutOfShield.Broadcast();
		}
		else if (GetShield() > 0.0f)
		{
			bIsOutOfShield = false;
			//TODO 쉴드량이 바뀜에 대한 브로드캐스트?
		}
	}
}


void UNF_PlayerStatusAttribute::NotifyAttackerTeam(const FGameplayEffectModCallbackData& Data)
{
	auto* Attacker = Cast<ANF_PlayerState>(Data.EffectSpec.GetContext().GetOriginalInstigator());
	if (IsValid(Attacker) == false) return;

	auto* NF_AttackerController =Cast<ANF_PlayerController>(Attacker->GetOwner());
	if (IsValid(NF_AttackerController) == false) return;

	NF_AttackerController->AuthorityNotifyTeamHit(Cast<APawn>(Data.Target.GetAvatarActor()));
}


void UNF_PlayerStatusAttribute::NotifyWeaponHitConfirmed(const FGameplayEffectModCallbackData& Data)
{
	const auto* VictimPS = Cast<ANF_PlayerState>(Data.Target.GetOwnerActor());
	if (IsValid(VictimPS) == false) return;
	if(VictimPS->HasAuthority() == false) return;
	
	const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetContext();
	if (Cast<ANF_WeaponProjectile>(Context.GetSourceObject()) == nullptr) return;

	auto* AttackerPS = Cast<ANF_PlayerState>(Context.GetOriginalInstigator());
	if (IsValid(AttackerPS) == false) return;
	if (AttackerPS == VictimPS) return;
	
	auto* AttackerPC = Cast<ANF_PlayerController>(AttackerPS->GetOwner());
	if (IsValid(AttackerPC))
	{
		AttackerPC->NotifyWeaponHitConfirmed();
	}
}


void UNF_PlayerStatusAttribute::NotifyVictimDamageReceived(const FGameplayEffectModCallbackData& Data)
{
	auto* VictimPS = Cast<ANF_PlayerState>(Data.Target.GetOwnerActor());
	if (IsValid(VictimPS) == false) return;
	
	if (VictimPS->HasAuthority() == false) return;

	auto* VictimPC = Cast<ANF_PlayerController>(VictimPS->GetOwner());
	if (IsValid(VictimPC) == false) return;
  
	VictimPC->NotifyDamageReceived();
}





//Health 전용 델리게이트로 호출됨 (GE, SetHealth 모두)
void UNF_PlayerStatusAttribute::UpdateLowHealthVignetteCue(const FOnAttributeChangeData& Data)
{
	UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent();
	if (IsValid(ASC) == false) return;
	
	//아바타(BP_NF_Player)의 코스메틱 컴포넌트에서 DA를 꺼냄
	AActor* AvatarActor = ASC->GetAvatarActor();
	if (IsValid(AvatarActor) == false) return;
	
	auto* NF_PlayerCameraCosmeticComponent = AvatarActor->FindComponentByClass<UNF_PlayerCameraCosmeticComponent>();
	if (IsValid(NF_PlayerCameraCosmeticComponent) == false) return;
	
	const UNF_PlayerCosmeticDataAsset* NF_PlayerCosmeticDataAsset = NF_PlayerCameraCosmeticComponent->GetPlayerCosmeticDataAsset();
	if (IsValid(NF_PlayerCosmeticDataAsset) == false) return;
	
	const float LowHealthThreshold = GetMaxHealth() * NF_PlayerCosmeticDataAsset->LowHealthVignetteRatio;
	const bool bIsLowHealthCueActive = ASC->IsGameplayCueActive(NFTag_Player::GameplayCue_Player_LowHealth);
	
	//HP 30% 이하로 떨어지면 저체력 GC 켜기 (이미 켜져 있으면 중복 추가 안 함)
	if (GetHealth() <= LowHealthThreshold && bIsLowHealthCueActive == false)
	{
		ASC->AddGameplayCue(NFTag_Player::GameplayCue_Player_LowHealth);
	}
	
	//HP 30% 초과로 다시 채워지면 저체력 GC 끄기
	if (GetHealth() > LowHealthThreshold && bIsLowHealthCueActive == true)
	{
		ASC->RemoveGameplayCue(NFTag_Player::GameplayCue_Player_LowHealth);
	}
}


APlayerState* UNF_PlayerStatusAttribute::GetLethalDamageInstigatorPlayerState() const
{
	return LethalDamageInstigatorPlayerState.Get();
}



void UNF_PlayerStatusAttribute::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxDownedHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, DownedHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ReviveDuration, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, ReviveProgress, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, InComingDamage, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, AdditionalDamageToBoss, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Defence, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, AdditionalDefence, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, AdditionalDefence_Head, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, AdditionalDefence_Body, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, AdditionalDefence_Leg, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, MaxShield, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(ThisClass, Shield, COND_None, REPNOTIFY_Always);
}


void UNF_PlayerStatusAttribute::OnRep_MaxHealth(const FGameplayAttributeData& OldMaxHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, MaxHealth, OldMaxHealth);
}


void UNF_PlayerStatusAttribute::OnRep_Health(const FGameplayAttributeData& OldHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, Health, OldHealth);
}

void UNF_PlayerStatusAttribute::OnRep_MaxDownedHealth(const FGameplayAttributeData& OldMaxDownedHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, MaxDownedHealth, OldMaxDownedHealth);
	
}

void UNF_PlayerStatusAttribute::OnRep_DownedHealth(const FGameplayAttributeData& OldDownedHealth)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, DownedHealth, OldDownedHealth);
	
}

void UNF_PlayerStatusAttribute::OnRep_ReviveDuration(const FGameplayAttributeData& OldReviveDuration)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, ReviveDuration, OldReviveDuration);
	
}

void UNF_PlayerStatusAttribute::OnRep_ReviveProgress(const FGameplayAttributeData& OldReviveProgress)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, ReviveProgress, OldReviveProgress);
}

void UNF_PlayerStatusAttribute::OnRep_InComingDamage(const FGameplayAttributeData& OldInComingDamage)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, InComingDamage, OldInComingDamage);
}

void UNF_PlayerStatusAttribute::OnRep_AdditionalDamageToBoss(const FGameplayAttributeData& OldAdditionalDamageToBoss)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, AdditionalDamageToBoss, OldAdditionalDamageToBoss);
}

void UNF_PlayerStatusAttribute::OnRep_Defence(const FGameplayAttributeData& OldDefence)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, Defence, OldDefence);
}

void UNF_PlayerStatusAttribute::OnRep_AdditionalDefence(const FGameplayAttributeData& OldDefence)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, AdditionalDefence, OldDefence);
}

void UNF_PlayerStatusAttribute::OnRep_AdditionalDefence_Head(const FGameplayAttributeData& OldDefence)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, AdditionalDefence_Head, OldDefence);
}

void UNF_PlayerStatusAttribute::OnRep_AdditionalDefence_Body(const FGameplayAttributeData& OldDefence)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, AdditionalDefence_Body, OldDefence);
}

void UNF_PlayerStatusAttribute::OnRep_AdditionalDefence_Leg(const FGameplayAttributeData& OldDefence)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, AdditionalDefence_Leg, OldDefence);
}


void UNF_PlayerStatusAttribute::OnRep_MaxShield(const FGameplayAttributeData& OldMaxShield)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, MaxShield, OldMaxShield);
}


void UNF_PlayerStatusAttribute::OnRep_Shield(const FGameplayAttributeData& OldShield)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(ThisClass, Shield, OldShield);
}



