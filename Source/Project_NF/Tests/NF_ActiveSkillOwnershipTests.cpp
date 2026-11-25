#if WITH_DEV_AUTOMATION_TESTS
#include "Misc/AutomationTest.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_Stealth.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_MeleeStun.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_DamageReduction.h"
#include "GamePlay/Combat/Skill/Active/Utility/NFGA_Drone.h"
#include "GamePlay/Combat/Skill/NF_SkillRedirects.h"
#include "UObject/CoreRedirects.h"
#include "UObject/UnrealType.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FNF_ActiveSkillOwnershipTest, "NF.Skills.Active.ConcreteOwnershipAndLegacyPropertyReferences",
 EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FNF_ActiveSkillOwnershipTest::RunTest(const FString& Parameters)
{
 NFRegisterSkillOwnershipRedirects();
 for (UClass* SkillClass : {UNFGA_Stealth::StaticClass(), UNFGA_MeleeStun::StaticClass(),
  UNFGA_DamageReduction::StaticClass(), UNFGA_Drone::StaticClass()})
 {
  TestTrue(*FString::Printf(TEXT("%s directly inherits ActiveSkillBase"), *SkillClass->GetName()),
   SkillClass->GetSuperClass() == UNFGA_ActiveSkillBase::StaticClass());
  TestNull(TEXT("Obsolete Mode setting is not exposed"), FindFProperty<FProperty>(SkillClass, TEXT("Mode")));
 }
 struct FMovedProperty { const TCHAR* Name; UClass* Owner; };
 const FMovedProperty Properties[] = {
  {TEXT("MeleeRange"), UNFGA_MeleeStun::StaticClass()},
  {TEXT("MeleeHalfWidth"), UNFGA_MeleeStun::StaticClass()},
  {TEXT("StunDuration"), UNFGA_MeleeStun::StaticClass()},
  {TEXT("ReductionRate"), UNFGA_DamageReduction::StaticClass()},
  {TEXT("DroneClass"), UNFGA_Drone::StaticClass()},
  {TEXT("DroneOffset"), UNFGA_Drone::StaticClass()}
 };
 for (const auto& Entry : Properties)
 {
  const auto* Property = FindFProperty<FProperty>(Entry.Owner, Entry.Name);
  if (TestNotNull(Entry.Name, Property))
  {
   TestTrue(TEXT("Setting is owned by the concrete skill"), Property->GetOwnerClass() == Entry.Owner);
   TestTrue(TEXT("Existing settings remain editable in BP defaults"), Property->HasAnyPropertyFlags(CPF_Edit));
  }
  const FCoreRedirectObjectName OldName(FString(TEXT("/Script/Project_NF.NFGA_TacticalSkillBase.")) + Entry.Name);
  const FCoreRedirectObjectName Expected(Entry.Owner->GetPathName() + TEXT(".") + Entry.Name);
  TestTrue(TEXT("Legacy BP property reference resolves to its new owner"),
   FCoreRedirects::GetRedirectedName(ECoreRedirectFlags::Type_Property, OldName) == Expected);
  for (UClass* Other : {UNFGA_Stealth::StaticClass(), UNFGA_MeleeStun::StaticClass(),
   UNFGA_DamageReduction::StaticClass(), UNFGA_Drone::StaticClass()})
  {
   if (Other != Entry.Owner) TestNull(TEXT("Unrelated skill does not expose this setting"), FindFProperty<FProperty>(Other, Entry.Name));
  }
 }
 return true;
}
#endif
