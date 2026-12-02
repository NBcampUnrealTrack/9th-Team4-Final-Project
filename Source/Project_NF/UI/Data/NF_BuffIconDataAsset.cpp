#include "UI/Data/NF_BuffIconDataAsset.h"

const FNF_BuffIconRow* UNF_BuffIconDataAsset::FindRow(const FGameplayTag& StatusTag) const
{
	if (!StatusTag.IsValid()) { return nullptr; }
	return Rows.FindByPredicate([&StatusTag](const FNF_BuffIconRow& Row) { return Row.StatusTag == StatusTag; });
}
