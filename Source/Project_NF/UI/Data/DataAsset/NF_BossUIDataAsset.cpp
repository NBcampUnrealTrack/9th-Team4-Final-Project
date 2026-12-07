#include "NF_BossUIDataAsset.h"

#include "Engine/Texture2D.h"
#include "Enemy/Boss/Character/NF_BossBase.h"

UTexture2D* UNF_BossUIDataAsset::FindBossIcon(const UClass* BossClass) const
{
	for (const UClass* Class = BossClass; IsValid(Class); Class = Class->GetSuperClass())
	{
		const TSoftClassPtr<ANF_BossBase> Key(Class);
		if (const TObjectPtr<UTexture2D>* Found = BossIcons.Find(Key))
		{
			return Found->Get();
		}
	}
	return nullptr;
}
