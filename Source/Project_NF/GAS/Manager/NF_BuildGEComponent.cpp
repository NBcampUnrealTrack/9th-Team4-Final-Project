#include "NF_BuildGEComponent.h"
#include "AbilitySystemComponent.h"
#include "GameplayEffect.h"
#include "GameplayEffectComponent.h"

UNF_BuildGEComponent::UNF_BuildGEComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UNF_BuildGEComponent::ValidateEquippedEffects(const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses, int32 AbilityLevel, FString& OutError)
{
	OutError.Reset();
	
	if (AbilityLevel < 1)
	{
		OutError = TEXT("[BuildGE] AbilityLevel은 1 이상이어야 합니다");
		return false;
	}
	
	 for (const TSubclassOf<UGameplayEffect>& EffectClass : EffectClasses)
    {
        if (!EffectClass)
        {
            OutError = TEXT("[BuildGE] GE 클래스가 지정되지 않았습니다");
            return false;
        }

        if (EffectClass->HasAnyClassFlags(CLASS_Abstract))
        {
            OutError = FString::Printf(
                TEXT("[BuildGE] 추상 GE는 사용할 수 없습니다: %s"),
                *GetNameSafe(EffectClass.Get())
            );
            return false;
        }

        const UGameplayEffect* Effect =
            EffectClass->GetDefaultObject<UGameplayEffect>();

        if (!IsValid(Effect))
        {
            OutError = FString::Printf(
                TEXT("[BuildGE] GE 기본 객체가 유효하지 않습니다: %s"),
                *GetNameSafe(EffectClass.Get())
            );
            return false;
        }

        if (Effect->DurationPolicy !=
            EGameplayEffectDurationType::Infinite)
        {
            OutError = FString::Printf(
                TEXT("[BuildGE] Infinite가 아닌 GE: %s"),
                *GetNameSafe(EffectClass.Get())
            );
            return false;
        }
	     // UE 5.7 GetStackingType() Export 문제로 인한 임시 대응
	     PRAGMA_DISABLE_DEPRECATION_WARNINGS

         const bool bHasStacking = Effect->StackingType != EGameplayEffectStackingType::None;

	     PRAGMA_ENABLE_DEPRECATION_WARNINGS
	     
	     if (bHasStacking)
        {
            OutError = FString::Printf(
                TEXT("[BuildGE] 중첩 GE는 허용되지 않습니다: %s"),
                *GetNameSafe(EffectClass.Get())
            );
            return false;
        }

        if (Effect->Period.GetValueAtLevel(AbilityLevel) != 0.f)
        {
            OutError = FString::Printf(
                TEXT("[BuildGE] 주기적 GE는 허용되지 않습니다: %s"),
                *GetNameSafe(EffectClass.Get())
            );
            return false;
        }
	     
        if (!Effect->Executions.IsEmpty())
        {
            OutError = FString::Printf(
                TEXT("[BuildGE] Execution이 포함된 GE: %s"),
                *GetNameSafe(EffectClass.Get())
            );
            return false;
        }
	     
        if (Effect->FindComponent<UGameplayEffectComponent>())
        {
            OutError = FString::Printf(
                TEXT("[BuildGE] GE Component가 포함된 GE: %s"),
                *GetNameSafe(EffectClass.Get())
            );
            return false;
        }
    }

    return true;
}

bool UNF_BuildGEComponent::ValidateTargetAttributes(const UAbilitySystemComponent* TargetASC, const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses, FString& OutError)
{
    if (!IsValid(TargetASC))
    {
        OutError = TEXT("[BuildGE] 대상 ASC가 유효하지 않습니다");
        return false;
    }

    for (const TSubclassOf<UGameplayEffect>& EffectClass : EffectClasses)
    {
        const UGameplayEffect* Effect = EffectClass->GetDefaultObject<UGameplayEffect>();

        for (const FGameplayModifierInfo& Modifier : Effect->Modifiers)
        {
            if (!Modifier.Attribute.IsValid())
            {
                OutError = FString::Printf(
                    TEXT("[BuildGE] Modifier Attribute가 유효하지 않습니다: %s"),
                    *GetNameSafe(EffectClass.Get())
                );
                return false;
            }

            if (!TargetASC->HasAttributeSetForAttribute(Modifier.Attribute))
            {
                OutError = FString::Printf(
                    TEXT("[BuildGE] ASC에 필요한 AttributeSet이 없습니다: %s / %s"),
                    *GetNameSafe(EffectClass.Get()),
                    *Modifier.Attribute.GetName()
                );
                return false;
            }
        }
    }

    return true;
}

bool UNF_BuildGEComponent::RemoveEffectHandles(UAbilitySystemComponent* TargetASC, TArray<FActiveGameplayEffectHandle>& EffectHandles)
{
    if (!IsValid(TargetASC))
    {
        return false;
    }
    
    const AActor* ASCOwner = TargetASC->GetOwnerActor();
    
    if (!IsValid(ASCOwner) || !ASCOwner->HasAuthority())
    {
        return false;
    }
    
    bool bAllRemoved = true;
    
    for (int32 Index = EffectHandles.Num() - 1; Index >= 0; --Index)
    {
        const FActiveGameplayEffectHandle Handle = EffectHandles[Index];

        if (!Handle.IsValid() || !TargetASC->GetActiveGameplayEffect(Handle))
        {
            EffectHandles.RemoveAt(Index);
            continue;
        }

        if (TargetASC->RemoveActiveGameplayEffect(Handle))
        {
            EffectHandles.RemoveAt(Index);
        }
        else
        {
            bAllRemoved = false;
        }
    }

    return bAllRemoved && EffectHandles.IsEmpty();
}

bool UNF_BuildGEComponent::ApplyEquippedEffects(UAbilitySystemComponent* TargetASC, const TArray<TSubclassOf<UGameplayEffect>>& EffectClasses, int32 AbilityLevel, UObject* SourceObject, FGuid& OutApplyId, FString& OutError)
{
    OutApplyId.Invalidate();
    OutError.Reset();
    
    if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority())
    {
        OutError = TEXT("[BuildGE] 서버에서만 GE를 적용할 수 있습니다");
        return false;
    }
    
    if (!IsValid(TargetASC))
    {
        OutError = TEXT("[BuildGE] 대상 ASC가 유효하지 않습니다");
        return false;
    }
    
    const AActor* ASCOwner = TargetASC->GetOwnerActor();

    if (!IsValid(ASCOwner) || !ASCOwner->HasAuthority())
    {
        OutError = TEXT("[BuildGE] 대상 ASC에 서버 권한이 없습니다");
        return false;
    }
    
    if (!ValidateEquippedEffects(EffectClasses, AbilityLevel, OutError))
    {
        return false;
    }
    
    if (EffectClasses.IsEmpty())
    {
        return true;
    }
    
    if (!IsValid(SourceObject))
    {
        OutError = TEXT("[BuildGE] GE SourceObject가 유효하지 않습니다");
        return false;
    }
    
    if (!ValidateTargetAttributes(
        TargetASC, EffectClasses, OutError))
    {
        return false;
    }
    
    FNF_BuildGEApplyRecord NewRecord;
    NewRecord.AppliedASC = TargetASC;
    
    for (const TSubclassOf<UGameplayEffect>& EffectClass : EffectClasses)
    {
        FGameplayEffectContextHandle Context = TargetASC->MakeEffectContext();

        Context.AddSourceObject(SourceObject);

        const FGameplayEffectSpecHandle Spec =
            TargetASC->MakeOutgoingSpec(EffectClass,AbilityLevel,Context);

        if (!Spec.Data.IsValid())
        {
            OutError = FString::Printf(TEXT("[BuildGE] GE Spec 생성 실패: %s"),
                *GetNameSafe(EffectClass.Get()));
            break;
        }

        const FActiveGameplayEffectHandle ActiveHandle = TargetASC->ApplyGameplayEffectSpecToSelf(
                *Spec.Data.Get());

        if (!ActiveHandle.IsValid())
        {
            OutError = FString::Printf(TEXT("[BuildGE] GE 적용 실패: %s"),
                *GetNameSafe(EffectClass.Get()));
            break;
        }

        NewRecord.EffectHandles.Add(ActiveHandle);
    }
    
    if (!OutError.IsEmpty())
    {
        const bool bRollbackSucceeded =
            RemoveEffectHandles(TargetASC,NewRecord.EffectHandles);

        if (!bRollbackSucceeded)
        {
            const FGuid RecoveryId = FGuid::NewGuid();

            AppliedEffects.Add(RecoveryId,MoveTemp(NewRecord)
            );

            OutApplyId = RecoveryId;

            OutError += TEXT(" / 부분 롤백 실패: 재회수 필요");
        }

        UE_LOG(LogTemp,Error,TEXT("%s"), *OutError);

        return false;
    }

    const FGuid NewApplyId = FGuid::NewGuid();

    AppliedEffects.Add(NewApplyId,MoveTemp(NewRecord));

    OutApplyId = NewApplyId;

    return true;
}

bool UNF_BuildGEComponent::RemoveEquippedEffects(const FGuid& ApplyId)
{
    if (!IsValid(GetOwner()) || !GetOwner()->HasAuthority())
    {
        return false;
    }
    
    if (!ApplyId.IsValid())
    {
        return true;
    }

    FNF_BuildGEApplyRecord* Record = AppliedEffects.Find(ApplyId);
    
    if (!Record)
    {
        return true;
    }

    UAbilitySystemComponent* TargetASC = Record->AppliedASC.Get();
    
    if (!IsValid(TargetASC))
    {
        UE_LOG(LogTemp, Error, TEXT("[BuildGE] 적용 ASC가 유효하지 않습니다 ApplyId=%s"), 
            *ApplyId.ToString());
        return false;
    }
    
    if (!RemoveEffectHandles(TargetASC, Record->EffectHandles))
    {
        UE_LOG(LogTemp, Error, TEXT("[BuildGE] GE 회수 실패 ApplyId=%s"),
            *ApplyId.ToString());
        return false;
    }
    
    AppliedEffects.Remove(ApplyId);
    
    return true;
}

void UNF_BuildGEComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
    
    if (IsValid(GetOwner()) && GetOwner()->HasAuthority())
    {
        for (TPair<FGuid, FNF_BuildGEApplyRecord>& Pair : AppliedEffects)
        {
            UAbilitySystemComponent* TargetASC = Pair.Value.AppliedASC.Get();

            if (!IsValid(TargetASC) || !RemoveEffectHandles(TargetASC,Pair.Value.EffectHandles))
            {
                UE_LOG(LogTemp, Error, TEXT("[BuildGE] EndPlay GE 회수 실패 ApplyId=%s"),
                    *Pair.Key.ToString());
            }
        }
    }

    AppliedEffects.Empty();

    Super::EndPlay(EndPlayReason);
}
