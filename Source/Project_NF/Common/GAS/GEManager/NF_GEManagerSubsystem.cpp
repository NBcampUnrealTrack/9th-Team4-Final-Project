#include "NF_GEManagerSubsystem.h"
#include "NF_GEManagerSettings.h"
#include "Common/GAS/GEManager/Data/NF_GERootDataAsset.h"
#include "Engine/GameInstance.h"
#include "Kismet/GameplayStatics.h"
#include "Engine/DataAsset.h"
#include "GameplayEffect.h"
#include "UObject/UnrealType.h"
#include "Common/GAS/GEManager/Data/NF_BossGEDataAsset.h"
#include "Common/GAS/GEManager/Data/NF_MonsterGEDataAsset.h"
#include "Common/GAS/GEManager/Data/NF_SurvivalGEDataAsset.h"
#include "Common/GAS/GEManager/Data/NF_ConsumableGEDataAsset.h"

namespace
{
	void ValidateGEDataAssets(const UNF_GERootDataAsset* RootDA)
	{
		checkf(IsValid(RootDA), TEXT("[GEManager] Root GE DataAsset이 유효하지 않습니다."));
		
		for (TFieldIterator<FProperty> RootIt(RootDA->GetClass(), 
			EFieldIteratorFlags::ExcludeSuper);
			RootIt; ++RootIt)
		{
			if (RootIt->GetFName() == GET_MEMBER_NAME_CHECKED(UNF_GERootDataAsset, BossGEDataAsset))
			{
				checkf(!RootDA->BossGEDataAsset.IsNull(), TEXT("[GEManager] Root DA에 보스 GE 카테고리 경로가 지정되지 않았습니다."));
				continue;
			}
			
			if (RootIt->GetFName() == GET_MEMBER_NAME_CHECKED(UNF_GERootDataAsset, MonsterGEDataAsset))
			{
				checkf(!RootDA->MonsterGEDataAsset.IsNull(),
					TEXT("[GEManager] Root DA에 몬스터 GE 카테고리 경로가 지정되지 않았습니다"));
				continue;
			}
			
			if (RootIt->GetFName() == GET_MEMBER_NAME_CHECKED(UNF_GERootDataAsset, SurvivalGEDataAsset))
			{
				checkf(!RootDA->SurvivalGEDataAsset.IsNull(),
					TEXT("[GEManager] 생존 GE 카테고리 경로가 비어 있습니다."));
				continue;
			}
			
			if (RootIt->GetFName() == GET_MEMBER_NAME_CHECKED(UNF_GERootDataAsset, ConsumableGEDataAsset))
			{
				checkf(!RootDA->ConsumableGEDataAsset.IsNull(),
					TEXT("[GEManager] 소모품 GE 카테고리 경로가 비어 있습니다."));
				continue;
			}
			
			const FObjectPropertyBase* CategoryProperty = CastField<FObjectPropertyBase>(*RootIt);
			
			if (!CategoryProperty || !CategoryProperty->PropertyClass || 
				!CategoryProperty->PropertyClass->IsChildOf(UDataAsset::StaticClass()))
			{
				continue;
			}
			
			const UObject* CategoryDA = CategoryProperty->GetObjectPropertyValue_InContainer(RootDA);
			
			checkf(IsValid(CategoryDA), TEXT("[GEManager] RootDA = %s / 카테고리 DA 누락: %s"),
				*GetNameSafe(RootDA), *CategoryProperty->GetName());
			
			for (TFieldIterator<FProperty> EffectIt(CategoryDA->GetClass(), 
				EFieldIteratorFlags::ExcludeSuper);
				EffectIt; ++EffectIt)
			{
				const FClassProperty* EffectProperty = CastField<FClassProperty>(*EffectIt);
				
				if (!EffectProperty || !EffectProperty->MetaClass || !EffectProperty->MetaClass->IsChildOf(
				UGameplayEffect::StaticClass()))
				{
					continue;
				}
				
				const UObject* EffectClass = EffectProperty->GetObjectPropertyValue_InContainer(CategoryDA);
				
				checkf(IsValid(EffectClass), TEXT("[GEManager] DA = %s / GE 클래스 누락: %s"),
					*GetNameSafe(CategoryDA), *EffectProperty->GetName());
			}
		}
		
		UE_LOG(LogTemp, Log, TEXT("[GEManager] 등록 누락 검사 완료 - 누락 없음"));
	}
}

void UNF_GEManagerSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	
	const UNF_GEManagerSettings* Settings = GetDefault<UNF_GEManagerSettings>();
	
	checkf(IsValid(Settings), TEXT("[GEManager] GE Manager Settings가 유효하지 않습니다."));
	checkf(!Settings->RootGEDataAsset.IsNull(), TEXT("[GEManager] Root GE DataAsset이 설정되지 않았습니다."));
	
	LoadedRootGEDataAsset = Settings->RootGEDataAsset.LoadSynchronous();
	
	checkf(IsValid(LoadedRootGEDataAsset), TEXT("[GEManager] Root GE DataAsset 로드에 실패했습니다."));
	
	UE_LOG(LogTemp, Log, TEXT("[GEManager] Root GE DataAsset 로드: %s"), *GetNameSafe(LoadedRootGEDataAsset));
	
	ValidateGEDataAssets(LoadedRootGEDataAsset.Get());
}

void UNF_GEManagerSubsystem::Deinitialize()
{
	LoadedRootGEDataAsset = nullptr;
	Super::Deinitialize();
}

UNF_GEManagerSubsystem* UNF_GEManagerSubsystem::Get(const UObject* WorldContextObject)
{
	if (!IsValid(WorldContextObject))
	{
		return nullptr;
	}
	
	UGameInstance* GameInstance = UGameplayStatics::GetGameInstance(WorldContextObject);
	
	if (!IsValid(GameInstance))
	{
		return nullptr;
	}
	
	return  GameInstance->GetSubsystem<UNF_GEManagerSubsystem>();
}

const UNF_DamageGEDataAsset* UNF_GEManagerSubsystem::GetDamageGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->DamageGEDataAsset.Get() : nullptr;
}	

const UNF_RewardGEDataAsset* UNF_GEManagerSubsystem::GetRewardGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->RewardGEDataAsset.Get() : nullptr;
}

const UNF_SurvivalGEDataAsset* UNF_GEManagerSubsystem::GetSurvivalGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->SurvivalGEDataAsset.Get() : nullptr;
}

const UNF_PlayerGEDataAsset* UNF_GEManagerSubsystem::GetPlayerGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->PlayerGEDataAsset.Get() : nullptr;
}

const UNF_MonsterGEDataAsset* UNF_GEManagerSubsystem::GetMonsterGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->MonsterGEDataAsset.Get() : nullptr;
}

const UNF_BossGEDataAsset* UNF_GEManagerSubsystem::GetBossGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->BossGEDataAsset.Get() : nullptr;
}

const UNF_SkillGEDataAsset* UNF_GEManagerSubsystem::GetSkillGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->SkillGEDataAsset.Get() : nullptr;
}

const UNF_EquipmentGEDataAsset* UNF_GEManagerSubsystem::GetEquipmentGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->EquipmentGEDataAsset.Get() : nullptr;
}

const UNF_ConsumableGEDataAsset* UNF_GEManagerSubsystem::GetConsumableGEDataAsset() const
{
	return IsValid(LoadedRootGEDataAsset) ? LoadedRootGEDataAsset->ConsumableGEDataAsset.Get() : nullptr;
}

bool UNF_GEManagerSubsystem::ValidateLoadedBossEffects(FString& OutError) const
{
	OutError.Reset();
	
	const UNF_BossGEDataAsset* BossGE = GetBossGEDataAsset();
	
	if (!IsValid(BossGE))
	{
		OutError = TEXT("루트가 가리키는 보스 GE 카테고리가 로드되지 않았습니다");
		return false;
	}
	
	if (!BossGE->PlayerDamageToBossEffectClass)
	{
		OutError = TEXT("DA_NF_BossGE의 PlayerDamageToBossEffectClass가 비어 있습니다");
		return false;
	}
	
	if (!BossGE->BossStunEffectClass)
	{
		OutError = TEXT("DA_NF_BossGE의 BossStunEffectClass가 비어 있습니다");
		return false;
	}
	
	if (!BossGE->BossAirborneEffectClass)
	{
		OutError = TEXT("DA_NF_BossGE의 BossAirborneEffectClass가 비어 있습니다");
		return false;
	}
	
	return true;
}

bool UNF_GEManagerSubsystem::ValidateLoadedMonsterEffects(FString& OutError) const
{
	OutError.Reset();

	const UNF_MonsterGEDataAsset* MonsterGE = GetMonsterGEDataAsset();

	if (!IsValid(MonsterGE))
	{
		OutError = TEXT("루트 DA가 가리키는 몬스터 GE 카테고리가 로드되지 않았습니다.");
		return false;
	}

	for (TFieldIterator<FClassProperty> It(MonsterGE->GetClass(),
		EFieldIteratorFlags::ExcludeSuper); It; ++It)
	{
		const FClassProperty* Property = *It;

		if (!Property->MetaClass ||
			!Property->MetaClass->IsChildOf(UGameplayEffect::StaticClass()))
		{
			continue;
		}

		if (!IsValid(Property->GetObjectPropertyValue_InContainer(MonsterGE)))
		{
			OutError = FString::Printf(
				TEXT("%s의 %s에 GE 클래스가 지정되지 않았습니다."),
				*GetNameSafe(MonsterGE), *Property->GetName());

			return false;
		}
	}

	return true;
}

bool UNF_GEManagerSubsystem::ValidateLoadedConsumableEffects(FString& OutError) const
{
	OutError.Reset();

	const UNF_ConsumableGEDataAsset* ConsumableGE = GetConsumableGEDataAsset();

	if (!IsValid(ConsumableGE))
	{
		OutError = TEXT("루트 DA가 가리키는 DA_NF_ConsumableGE가 로드되지 않았습니다.");
		return false;
	}

	if (!ConsumableGE->HealthPotionEffectClass)
	{
		OutError = TEXT("DA_NF_ConsumableGE의 HealthPotionEffectClass가 비어 있습니다.");
		return false;
	}

	return true;
}

bool UNF_GEManagerSubsystem::ValidateLoadedSurvivalEffects(FString& OutError) const
{
	OutError.Reset();

	const UNF_SurvivalGEDataAsset* SurvivalGE = GetSurvivalGEDataAsset();

	if (!IsValid(SurvivalGE))
	{
		OutError = TEXT("루트 DA가 가리키는 DA_NF_SurvivalGE가 로드되지 않았습니다.");
		return false;
	}

	if (!SurvivalGE->ReviveHealthEffectClass)
	{
		OutError = TEXT("DA_NF_SurvivalGE의 ReviveHealthEffectClass가 비어 있습니다.");
		return false;
	}

	return true;
}