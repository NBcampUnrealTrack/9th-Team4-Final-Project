#include "NF_Player.h"

#include "AbilitySystemComponent.h"
#include "EngineUtils.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Component/MotionMatchingComponent.h"
#include "MotionWarpingComponent.h"
#include "Player/GAS/GameplayAbility/NFGA_MeleeAttack.h"
#include "Player/GAS/GameplayAbility/NFGA_SlayerAttack.h"
#include "Player/GAS/Attribute/NF_PlayerLevelAttribute.h"
#include "Player/GAS/Attribute/NF_PlayerStatusAttribute.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Common/Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "Common/Data/Interface/NF_InteractionUIPopUpInterface.h"
#include "Player/Character/Component/NF_BuildComponent.h"
#include "Player/Character/Component/NF_ArmorComponent.h"
#include "Player/Character/Component/NF_PlayerLifeComponent.h"
#include "Player/Character/Component/NF_WeaponComponent.h"
#include "Common/GAS/Tags/NFTag_LifeState.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "Net/UnrealNetwork.h"
#include "Player/Character/Component/NF_CharacterMovementComponent.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/System/NF_PlayerActionDelegateSubsystem.h"
#include "Player/State/NF_PlayerState.h"
#include "Engine/LocalPlayer.h"
#include "GamePlay/Weapons/WeaponBase/NF_WeaponBase.h"
#include "Player/Character/Component/NF_WeaponTrinketComponent.h"
#include "Player/Character/Component/NF_ConsumableComponent.h"
#include "GamePlay/TeamBaseVolume/NF_TeamBaseVolume.h"
#include "Common/GAS/GEManager/Data/NF_PlayerGEDataAsset.h"
#include "Common/GAS/GEManager/NF_GEManagerSubsystem.h"
#include "Common/GAS/Tags/NFTag_Skill.h"
#include "Player/Character/Component/NF_DownedStatusComponent.h"
#include "Player/Character/Component/NF_InteractionComponent.h"
#include "Player/Character/Component/NF_PingComponent.h"
#include "Player/Character/Component/NF_PlayerCameraCosmeticComponent.h"
#include "Player/Character/Component/NF_PlayerVisualMeshCustomizedComponent.h"
#include "Player/Character/Component/NF_TeamSignWidgetComponent.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Player/Data/NF_PlayerLevelDataTable.h"
#include "Common/Component/NF_BuffStatusComponent.h"
#include "Player/Controller/Component/NF_EnemyStatusWidgetComponent.h"
#include "UI/System/NF_ViewModelSubsystem.h"
#include "UpperBodyBlend/UpperBodyLayer.h"


ANF_Player::ANF_Player(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer.SetDefaultSubobjectClass<UNF_CharacterMovementComponent>(ACharacter::CharacterMovementComponentName))
{
	bReplicates = true;
	bAlwaysRelevant = true;
	
	InteractionPopUpUISceneComponent = CreateDefaultSubobject<USceneComponent>(TEXT("InteractionPopUpUISceneComponent"));
	InteractionPopUpUISceneComponent->SetupAttachment(GetRootComponent());
	DownedHPPopUpUISceneComponent = CreateDefaultSubobject<USceneComponent>(TEXT("DownedHPPopUpUISceneComponent"));
	DownedHPPopUpUISceneComponent->SetupAttachment(GetRootComponent());
	
	//VisualMesh
	VisualMesh = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("VisualMesh"));
	if (IsValid(GetMesh()) == true)
	{
		GetMesh()->SetHiddenInGame(true);
		GetMesh()->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		VisualMesh->SetupAttachment(GetMesh());
		VisualMesh->SetRelativeScale3D(FVector(0.94f, 0.94f, 0.94f));
		VisualMesh->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		VisualMesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		VisualMesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		VisualMesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
		VisualMesh->SetCollisionObjectType(ECC_Pawn);
		VisualMesh->SetReceivesDecals(false);
	}
	
	
	//CameraSet
	SpringArmComponent = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArmComponent"));
	SpringArmComponent->SetupAttachment(GetRootComponent());
	SpringArmComponent->SetRelativeLocation(FVector::ZeroVector);
	SpringArmComponent->SocketOffset = FVector(0.0f, 100.0f, 0.0f);	
	SpringArmComponent->TargetOffset = FVector(0.0f, 0.0f, 75.0f);
	SpringArmComponent->TargetArmLength = 200.0f;
	SpringArmComponent->bUsePawnControlRotation = true;
	SpringArmComponent->bEnableCameraLag = true;
	SpringArmComponent->CameraLagSpeed = 10.0f;
	SpringArmComponent->bDoCollisionTest = true;
	SpringArmComponent->ProbeChannel = ECC_GameTraceChannel3;
	
	CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("CameraComponent"));
	CameraComponent->SetupAttachment(SpringArmComponent, USpringArmComponent::SocketName);
	CameraComponent->SetFieldOfView(100.0f);
	CameraComponent->bUsePawnControlRotation = false;

	
	//MotionMatching
	MotionMatchingComponent = CreateDefaultSubobject<UMotionMatchingComponent>(TEXT("MotionMatchingComponent"));
	CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
	MotionMatchingComponent->AddTraversalOwnedTag(NFTag_Player::Player_State_Traversal);
	
	//Interaction
	NF_InteractionComponent = CreateDefaultSubobject<UNF_InteractionComponent>(TEXT("NF_InteractionComponent"));
	NF_PingComponent = CreateDefaultSubobject<UNF_PingComponent>(TEXT("NF_PingComponent"));
	
	//Build
	NF_BuildComponent = CreateDefaultSubobject<UNF_BuildComponent>(TEXT("NF_BuildComponent"));
	
	//Equipment
	NF_WeaponComponent = CreateDefaultSubobject<UNF_WeaponComponent>(TEXT("NF_WeaponComponent"));
	NF_ArmorComponent = CreateDefaultSubobject<UNF_ArmorComponent>(TEXT("NF_ArmorComponent"));
	
	MeleeAttackMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeleeAttackMeshComponent"));
	MeleeAttackMeshComponent->SetupAttachment(VisualMesh, MeleeKeepSocket);
	//MeleeAttackMeshComponent->SetHiddenInGame(true);
	MeleeAttackMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	SwordMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("SwordMeshComponent"));
	SwordMeshComponent->SetupAttachment(VisualMesh, SwordKeepSocket);
	//SwordMeshComponent->SetHiddenInGame(true);
	SwordMeshComponent->SetVisibility(false);
	SwordMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	LaserMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LaserMeshComponent"));
	LaserMeshComponent->SetupAttachment(VisualMesh, LaserKeepSocket);
	LaserMeshComponent->SetVisibility(false);
	LaserMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	GrenadeMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GrenadeMeshComponent"));
	GrenadeMeshComponent->SetupAttachment(VisualMesh, SkillWeaponKeepSocket);
	GrenadeMeshComponent->SetVisibility(false);
	GrenadeMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	StickyBombMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("StickyBombMeshComponent"));
	StickyBombMeshComponent->SetupAttachment(VisualMesh, SkillWeaponKeepSocket);
	StickyBombMeshComponent->SetVisibility(false);
	StickyBombMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	//Life
	NF_PlayerLifeComponent = CreateDefaultSubobject<UNF_PlayerLifeComponent>(TEXT("NF_PlayerLifeComponent"));
	NF_DownedStatusComponent = CreateDefaultSubobject<UNF_DownedStatusComponent>(TEXT("NF_DownedStatusComponent"));
	NF_DownedStatusComponent->SetupAttachment(DownedHPPopUpUISceneComponent);
	
	
	//Consumable
	NF_ConsumableComponent = CreateDefaultSubobject<UNF_ConsumableComponent>(TEXT("NF_ConsumableComponent"));
	NF_WeaponTrinketComponent = CreateDefaultSubobject<UNF_WeaponTrinketComponent>(TEXT("NF_WeaponTrinketComponent"));
	
	//Cosmetic
	NF_PlayerVisualMeshCustomizedComponent = CreateDefaultSubobject<UNF_PlayerVisualMeshCustomizedComponent>(TEXT("NF_PlayerVisualMeshCustomizedComponent"));
	NF_PlayerCameraCosmeticComponent = CreateDefaultSubobject<UNF_PlayerCameraCosmeticComponent>(TEXT("NF_PlayerCameraCosmeticComponent"));
	
	//UI
	NF_InteractionPopUpComponent = CreateDefaultSubobject<UNF_InteractionPopUpComponent>(TEXT("NF_InteractionPopUpComponent"));
	NF_InteractionPopUpComponent->SetupAttachment(InteractionPopUpUISceneComponent);
	
	NF_TeamSignWidgetComponent = CreateDefaultSubobject<UNF_TeamSignWidgetComponent>(TEXT("NF_TeamSignWidgetComponent"));
	NF_TeamSignWidgetComponent->SetupAttachment(GetRootComponent());
	NF_TeamSignWidgetComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 120.0f));
	//민웅 추가
	NF_EnemyStatusWidgetComponent = CreateDefaultSubobject<UNF_EnemyStatusWidgetComponent>(TEXT("NF_EnemyStatusWidgetComponent"));
	NF_EnemyStatusWidgetComponent->SetupAttachment(GetRootComponent());
	NF_EnemyStatusWidgetComponent->SetRelativeLocation(FVector(0.0f, 0.0f, 110.0f));
	//민웅 추가 끝
}


void ANF_Player::BeginPlay()
{
	Super::BeginPlay();
	
	ConfigBindDelegate();
}


void ANF_Player::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	
	InitAbilitySystem();
	ConfigData();
	RestoreSavedBuildOnPossesed();
}


void ANF_Player::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();
	
	//클라이언트를 위한 ASC 초기화
	InitAbilitySystem();
	
	ConfigData();
}


void ANF_Player::ConfigBindDelegate()
{
	NF_BINDING_FUNCTION_TO_PLAYER_DELEGATE(OnPlayerAction, OnTryAction);
	NF_BINDING_FUNCTION_TO_PLAYER_DELEGATE(OnPlayerBindingSkill, OnSkillBind);
	
	NF_WeaponComponent->OnEquippedWeaponChanged.AddUObject(this, &ThisClass::OnEquippedWeaponChanged);
	OnEquippedWeaponChanged(NF_WeaponComponent->GetEquippedWeapon());
}


void ANF_Player::OnRep_NF_WeaponType()
{
	if (IsValid(MeleeAttackMeshComponent) == false) return;
	if (IsValid(SwordMeshComponent) == false) return;
	if (IsValid(LaserMeshComponent) == false) return;
	if (IsValid(GrenadeMeshComponent) == false) return;
	if (IsValid(StickyBombMeshComponent) == false) return;
	
	FName MeleeSocketName = MeleeKeepSocket;
	FName SwordSocketName = SwordKeepSocket;
	FName LaserSocketName = LaserKeepSocket;
	// GrenadeSocketName / StickyBombSocketName - 붙일 소켓 (기본은 스킬 무기 보관 소켓)
	FName GrenadeSocketName = SkillWeaponKeepSocket;
	FName StickyBombSocketName = SkillWeaponKeepSocket;
	
	SwordMeshComponent->SetVisibility(false);
	LaserMeshComponent->SetVisibility(false);
	GrenadeMeshComponent->SetVisibility(false);
	StickyBombMeshComponent->SetVisibility(false);
	
	if (NF_WeaponType == ENF_WeaponType::Dagger)
	{
		MeleeSocketName = MeleeAttackSocket;
	}
	
	if (NF_WeaponType == ENF_WeaponType::Sword)
	{
		SwordSocketName = SwordAttackSocket;
		
		SwordMeshComponent->SetVisibility(true);
		
		if (IsValid(PreviousWeaponMesh) == true)
		{
			PreviousWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GunKeepSocket);
		}
	}
	
	if (NF_WeaponType == ENF_WeaponType::Laser)
	{
		LaserSocketName = LaserAttackSocket;
		LaserMeshComponent->SetVisibility(true);
		
		// 다른 플레이어 화면에서도 왼손 IK 대상을 레이저로
		UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(this, LaserMeshComponent);
		
		if (IsValid(PreviousWeaponMesh) == true)
		{
			PreviousWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GunKeepSocket);
		}
	}
	
	// 수류탄으로 스위칭 - 총은 GunKeepSocket으로, 수류탄은 손으로
	if (NF_WeaponType == ENF_WeaponType::Grenade)
	{
		GrenadeSocketName = GrenadeAttackSocket;
		GrenadeMeshComponent->SetVisibility(true);
		
		UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(this, GrenadeMeshComponent);
		
		if (IsValid(PreviousWeaponMesh) == true)
		{
			PreviousWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GunKeepSocket);
		}
	}
	
	// 점착폭탄으로 스위칭 - 총은 GunKeepSocket으로, 점착폭탄은 손으로
	if (NF_WeaponType == ENF_WeaponType::StickyBomb)
	{
		StickyBombSocketName = StickyBombAttackSocket;
		StickyBombMeshComponent->SetVisibility(true);
		
		UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(this, StickyBombMeshComponent);
		
		if (IsValid(PreviousWeaponMesh) == true)
		{
			PreviousWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GunKeepSocket);
		}
	}
	
	if (NF_WeaponType >= ENF_WeaponType::AR && NF_WeaponType <= ENF_WeaponType::SR && IsValid(NF_WeaponComponent) == true)
	{
		// EquippedWeaponMesh: 지금 장착 중인 총의 메시 (없으면 nullptr)
		UStaticMeshComponent* EquippedWeaponMesh = NF_WeaponComponent->GetEquippedWeaponMesh();
		if (IsValid(EquippedWeaponMesh) == true)
		{
			EquippedWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, NF_WeaponComponent->GetEquippedWeaponSocketName());
			
			// 다른 플레이어 화면에서 총으로 돌아올 때 왼손 IK 대상도 총으로
			UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(this, EquippedWeaponMesh);
		}
	}
	
	
	MeleeAttackMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, MeleeSocketName);
	SwordMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SwordSocketName);
	LaserMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, LaserSocketName);
	GrenadeMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GrenadeSocketName);
	StickyBombMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, StickyBombSocketName);
}


void ANF_Player::ConfigData()
{
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetPlayerState());
	if (IsValid(NF_PlayerState) == false) return;
	
	const auto& NF_PlayerDataAsset = NF_PlayerState->NF_PlayerDataAsset;
	if (IsValid(NF_PlayerDataAsset) == false) return;
	
	checkf(IsValid(MeleeAttackMeshComponent) == true, TEXT("[Player]의 [MeleeAttackMeshComponent]가 비어있습니다."));
	
	SkillWeaponKeepSocket = NF_PlayerDataAsset->SkillWeaponKeepSocket;
	GrenadeAttackSocket = NF_PlayerDataAsset->GrenadeAttackSocket;
	StickyBombAttackSocket = NF_PlayerDataAsset->StickyBombAttackSocket;
	LaserKeepSocket = NF_PlayerDataAsset->LaserKeepSocket;
	LaserAttackSocket = NF_PlayerDataAsset->LaserAttackSocket;
	GunKeepSocket = NF_PlayerDataAsset->GunKeepSocket;
	SwordKeepSocket = NF_PlayerDataAsset->SwordKeepSocket;
	SwordAttackSocket = NF_PlayerDataAsset->SwordAttackSocket;
	MeleeKeepSocket = NF_PlayerDataAsset->MeleeKeepSocket;
	MeleeAttackSocket = NF_PlayerDataAsset->MeleeAttackSocket;
	
	float InteractionRange = NF_PlayerDataAsset->InteractionRange;
	float ReviveInteractionRange = NF_PlayerLifeComponent->GetMaxReviveDistance();
	float InteractionDotAngle = (NF_PlayerDataAsset->InteractionDotAngle/2);
	bool bIsDebugTest = NF_PlayerDataAsset->bIsDebugTest;
	
	bIsDevTest = NF_PlayerDataAsset->bIsDevTest;
	
	NF_InteractionComponent->SetReviveInteractionRange(ReviveInteractionRange);
	NF_InteractionComponent->SetInteractionRange(InteractionRange);
	NF_InteractionComponent->SetInteractionDotAngle(InteractionDotAngle);
	NF_InteractionComponent->SetIsDebugTest(bIsDebugTest);
	
	// 기절 중 기어가기 속도를 이동 컴포넌트에 전달 (서버: PossessedBy, 클라: OnRep_PlayerState 둘 다 여기를 지나감)
	auto* NF_CharacterMovementComponent = Cast<UNF_CharacterMovementComponent>(GetCharacterMovement());
	if (IsValid(NF_CharacterMovementComponent) == true)
	{
		NF_CharacterMovementComponent->DownedCrawlSpeed = NF_PlayerDataAsset->DownedCrawlSpeed;
	}
	
	MeleeAttackMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, MeleeKeepSocket);
	
	//추가: 팀 값 변경(서버 SetNFTeamID / 클라 OnRep) 시 팀 색 재적용. ConfigData가 여러 번 불려도 중복 바인딩되지 않게 먼저 해제
	if (IsValid(NF_PlayerVisualMeshCustomizedComponent) == true)
	{
		NF_PlayerState->OnTeamIDChanged.RemoveAll(NF_PlayerVisualMeshCustomizedComponent.Get());
		NF_PlayerState->OnTeamIDChanged.AddUObject(NF_PlayerVisualMeshCustomizedComponent.Get(), &UNF_PlayerVisualMeshCustomizedComponent::ApplyTeamColor);
		NF_PlayerVisualMeshCustomizedComponent->ApplyTeamColor();
	}
	
	NF_PlayerState->OnTeamIDChanged.RemoveAll(this);
	NF_PlayerState->OnTeamIDChanged.AddUObject(this, &ThisClass::ApplyTeamBaseBlockingIgnore);
	ApplyTeamBaseBlockingIgnore();
	
	//민웅 추가
	UNF_BuffStatusComponent::EnsureForActor(this);
}


#pragma region OnTryAction
void ANF_Player::OnTryAction(APlayerController* SendController, ENF_PlayerActionType ActionType)
{
	if (UNF_PlayerActionDelegateSubsystem::IsControllerMatchedToThisPawn(SendController, this) == false) return;
	
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (IsValid(ASC) == false) return;
	if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death) == true) return;
	if (ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true) return;
	if (ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true) return;
		
	if (ActionType == ENF_PlayerActionType::Interaction)
	{
		TryInteraction(SendController);
		return;
	}	
	
	if (ActionType == ENF_PlayerActionType::Ping)
	{
		TryPing();
		return;
	}
	
		
	if (ActionType == ENF_PlayerActionType::Reload)
	{
		TryReload();
		return;
	}
	
	if (bIsDevTest == false)
	{
		if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_TeamBase) == true) return;
	}
	
	if (ActionType == ENF_PlayerActionType::MeleeAttack)
	{
		if (ASC->HasMatchingGameplayTag(NFTag_Skill::State_Skill_BlockAttack) == true) return;
		TryMeleeAttack();
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::Fire)
	{
		if (ASC->HasMatchingGameplayTag(NFTag_Skill::State_Skill_BlockAttack) == true) return;
		
		if (IsCanSlayerAttack() == true) return; 
		
		TryStartFire();
		return;
	}
		
	if (ActionType == ENF_PlayerActionType::StopFire)
	{
		TryStopFire();
		return;
	}
		
	if (ActionType == ENF_PlayerActionType::ZoomIn)
	{
		TryZoom(ActionType);
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::ZoomOut)
	{
		TryZoom(ActionType);
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::SkillA)
	{
		TrySkillActionWithInputID(SkillButtonA_InputID);
		return;
	}
		
	if (ActionType == ENF_PlayerActionType::SkillB)
	{
		TrySkillActionWithInputID(SkillButtonB_InputID);
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::SkillC)
	{
		bool bIsActiveSkillC_UnLocked = GetAbilitySystemComponent()->GetSet<UNF_PlayerLevelAttribute>()->bIsActiveSkillC_UnLocked;
		if (bIsActiveSkillC_UnLocked == false) return;
		
		TrySkillActionWithInputID(SkillButtonC_InputID);
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::UseItem)
	{
		TryUseItem();
		return;
	}
	
	/*if (ActionType == ENF_PlayerActionType::TestMeshSwap_Pre)
	{
		++TestCustomizedIndex;
		TestCustomizedIndex = FMath::Clamp(TestCustomizedIndex, 0, 7);
		TryChangeVisualMesh(TestCustomizedIndex);
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::TestMeshSwap_Next)
	{
		--TestCustomizedIndex;
		TestCustomizedIndex = FMath::Clamp(TestCustomizedIndex, 0, 7);
		TryChangeVisualMesh(TestCustomizedIndex);
		return;
	}*/
}	

	#pragma region TryAction Function
	void ANF_Player::TryMeleeAttack()
	{
		if (IsMainWeaponLocked() == true) return;
	
		GetAbilitySystemComponent()->TryActivateAbilityByClass(UNFGA_MeleeAttack::StaticClass());	
	}

	bool ANF_Player::IsCanSlayerAttack()
	{
		UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
		if (IsValid(ASC) == false) return false;
		if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerMode) == true)
		{
			if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerAttack) == true)
			{
				// 콤보윈도우 밖 클릭은 버리지 않고 기억 (false를 반환하면 총 발사 쪽으로 넘어가므로 true)
				if (ASC->HasMatchingGameplayTag(NFTag_Player::ComboWindow_Open) == false)
				{
					bIsSlayerComboInputBuffered = true;
					return true;
				}
				SlayerComboIndex = ++SlayerComboIndex;
				SlayerComboIndex = FMath::Clamp(SlayerComboIndex, 0, 2);
			}
			else
			{
				SlayerComboIndex = 0;
			}
				
			UNF_GASFunctionLibrary::NF_SendGameplayEventTagToActorWithPayloadData(
						this, NFTag_Player::Player_Event_ComboInput, SlayerComboIndex, FGameplayEventData(), this);
			return true;
		}
		
		return false;
	}

	void ANF_Player::TryStartFire()
	{
		if (IsReadyToFire() == false) return;
		if (IsEquippedToMainWeapon() == false) return;
	
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(this, true);
	
		if (IsValid(NF_WeaponComponent) == false) return;
		NF_WeaponComponent->StartFire();
	}

	void ANF_Player::TryStopFire()
	{
		if (IsValid(NF_WeaponComponent) == true)
		{
			NF_WeaponComponent->StopFire();
		}
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(this, false);
	
		/*if (IsReadyToFire() == false) return;
		if (IsEquippedToMainWeapon() == false) return;
	
		if (IsValid(NF_WeaponComponent) == false) return;
		NF_WeaponComponent->StopFire();
	
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(this, false);*/
	}

	void ANF_Player::TryZoom(ENF_PlayerActionType ActionType)
	{
		if (IsMainWeaponLocked() == true) return;
	
		if (IsEquippedToMainWeapon() == false) return;

		if (GetAbilitySystemComponent()->HasMatchingGameplayTag(FGameplayTag(NFTag_Player::Player_State_Reload))) return;
	
		if (ActionType == ENF_PlayerActionType::OpenOption)
		{
			const FName Pending = NF_BuildComponent->GetPendingSkill();
			if (Pending.IsNone() || !NF_BuildComponent->RevertDraftItem(Pending))
			{
				NF_BuildComponent->CloseBuildSession();
			}
			return;
		}
	
		if (IsValid(NF_WeaponComponent) == false) return;
	
		if (ActionType == ENF_PlayerActionType::ZoomIn)
		{
			NF_WeaponComponent->StartZoom();
			UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(this, true);
			
			MotionMatchingComponent->SetForceWalk(true);
		}
	
		if (ActionType == ENF_PlayerActionType::ZoomOut)
		{
			NF_WeaponComponent->StopZoom();
			UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(this, false);
			
			MotionMatchingComponent->SetForceWalk(false);
		}	
	}

	void ANF_Player::TryReload()
	{
		if (IsMainWeaponLocked() == true) return;
	
		if (IsEquippedToMainWeapon() == false) return;
	
		if (IsValid(NF_WeaponComponent) == false) return;
	
		NF_WeaponComponent->Reload();
	}

	void ANF_Player::TrySkillActionWithInputID(int32 InputID)
	{
		UKismetSystemLibrary::PrintString(this,
			FString::Printf(TEXT("%d 번 스킬을 사용 합니다."), InputID + 1));
	
		if (IsValid(NF_WeaponComponent) == true)
		{
			NF_WeaponComponent->StopZoom();
			UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(this, false);
			MotionMatchingComponent->SetForceWalk(false);
		}
	
		GetAbilitySystemComponent()->AbilityLocalInputPressed(InputID);
	}

	void ANF_Player::TryInteraction(APlayerController* SendController)
	{
		if (IsValid(NF_InteractionComponent) == false) return;
		NF_InteractionComponent->TryInteraction(SendController);
	}

	void ANF_Player::TryUseItem()
	{
		if (IsValid(NF_ConsumableComponent) == false) return;
		
		INF_UseItemInterface::Execute_NF_UseItem(NF_ConsumableComponent, 0);
	}

	void ANF_Player::TryPing()
	{
		if (IsValid(NF_PingComponent) == false) return;
		NF_PingComponent->TryPing();
	}

bool ANF_Player::IsReadyToFire()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (IsValid(ASC) == false) return false;
	if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerMode) == true) return false;
	if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_MeleeAttack) == true) return false;
	if (ASC->HasMatchingGameplayTag(FGameplayTag(NFTag_Player::Player_State_Reload))) return false;
	
	return true;
}


	void ANF_Player::TryChangeVisualMesh(int32 Index)
	{
		if (IsValid(NF_PlayerVisualMeshCustomizedComponent) == false) return;
		NF_PlayerVisualMeshCustomizedComponent->TryChangeVisualMesh(Index);
	}
	#pragma endregion 
#pragma endregion 


void ANF_Player::OnSkillBind(APlayerController* SendController, ENF_PlayerActionType ActionType)
{
	if (UNF_PlayerActionDelegateSubsystem::IsControllerMatchedToThisPawn(SendController, this) == false) return;
	
	if (ActionType == ENF_PlayerActionType::SkillA)
	{
		NF_BuildComponent->AssignSelectedActiveSkill(SkillButtonA_InputID);
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::SkillB)
	{
		NF_BuildComponent->AssignSelectedActiveSkill(SkillButtonB_InputID);
		return;
	}
	return;
}


void ANF_Player::SwitchToSubWeapon(ENF_WeaponType SubWeaponType)
{
	// 이 함수로 바꿀 수 있는 무기는 Sword, Laser, Grenade, StickyBomb만 (총·대거 등 다른 무기는 거부)
	if (SubWeaponType != ENF_WeaponType::Sword && SubWeaponType != ENF_WeaponType::Laser &&
		SubWeaponType != ENF_WeaponType::Grenade && SubWeaponType != ENF_WeaponType::StickyBomb) return;
	
	if (IsValid(NF_WeaponComponent) == false) return;
	if (IsValid(NF_WeaponComponent->GetEquippedWeapon()) == false) return;
	
	// 규정: 지금 손에 든 무기가 총기류(AR~SR)일 때만 스위칭 (서브 무기 상태에서 다시 호출되는 것도 막음)
	if (NF_WeaponType < ENF_WeaponType::AR || NF_WeaponType > ENF_WeaponType::SR) return;
	
	// SubWeaponMesh / SubWeaponAttackSocket: 이넘 값에 따라 손에 쥘 내 캐릭터의 메시 컴포넌트와 소켓
	UStaticMeshComponent* SubWeaponMesh = nullptr;
	FName SubWeaponAttackSocket = NAME_None;
	
	if (SubWeaponType == ENF_WeaponType::Sword)
	{
		SubWeaponMesh = SwordMeshComponent;
		SubWeaponAttackSocket = SwordAttackSocket;
	}
	
	if (SubWeaponType == ENF_WeaponType::Laser)
	{
		SubWeaponMesh = LaserMeshComponent;
		SubWeaponAttackSocket = LaserAttackSocket;
	}
	
	if (SubWeaponType == ENF_WeaponType::Grenade)
	{
		SubWeaponMesh = GrenadeMeshComponent;
		SubWeaponAttackSocket = GrenadeAttackSocket;
	}
	
	if (SubWeaponType == ENF_WeaponType::StickyBomb)
	{
		SubWeaponMesh = StickyBombMeshComponent;
		SubWeaponAttackSocket = StickyBombAttackSocket;
	}
	
	if (IsValid(SubWeaponMesh) == false) return;
	
	// 되돌릴 때 쓸 현재 총 정보 저장 (총 자체는 바꾸지 않고 위치 정보만 기억)
	SetPreviousWeaponMesh(NF_WeaponComponent->GetEquippedWeaponMesh());
	SetPreviousWeaponSocketName(NF_WeaponComponent->GetEquippedWeaponSocketName());
	SetPreviousWeaponType(NF_WeaponType);
	
	if (IsValid(PreviousWeaponMesh) == true)
	{
		PreviousWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, GunKeepSocket);
	}
	
	SubWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SubWeaponAttackSocket);
	SubWeaponMesh->SetVisibility(true);
	
	// 왼손 IK 대상을 서브 무기 메시로 교체 (서브 무기의 LeftHandIK 소켓을 잡음)
	UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(this, SubWeaponMesh);
	
	SetNF_WeaponType(SubWeaponType);
}

void ANF_Player::RestorePreviousWeapon()
{
	// SwitchToSubWeapon을 거치지 않았으면 되돌릴 게 없음
	if (PreviousWeaponType == ENF_WeaponType::None) return;
	// 지금 든 무기가 Sword/Laser/Grenade/StickyBomb일 때만 되돌림 (근접공격 GA의 대거 상태는 건드리지 않음)
	if (NF_WeaponType != ENF_WeaponType::Sword && NF_WeaponType != ENF_WeaponType::Laser &&
		NF_WeaponType != ENF_WeaponType::Grenade && NF_WeaponType != ENF_WeaponType::StickyBomb) return;
	
	UStaticMeshComponent* SubWeaponMesh = nullptr;
	FName SubWeaponKeepSocket = NAME_None;
	
	//변경: Dagger 분기 삭제
	if (NF_WeaponType == ENF_WeaponType::Sword)
	{
		SubWeaponMesh = SwordMeshComponent;
		SubWeaponKeepSocket = SwordKeepSocket;
	}
	
	if (NF_WeaponType == ENF_WeaponType::Laser)
	{
		SubWeaponMesh = LaserMeshComponent;
		SubWeaponKeepSocket = LaserKeepSocket;
	}
	
	// 수류탄 → 스킬 무기 보관 소켓
	if (NF_WeaponType == ENF_WeaponType::Grenade)
	{
		SubWeaponMesh = GrenadeMeshComponent;
		SubWeaponKeepSocket = SkillWeaponKeepSocket;
	}
	
	// 점착폭탄 → 스킬 무기 보관 소켓
	if (NF_WeaponType == ENF_WeaponType::StickyBomb)
	{
		SubWeaponMesh = StickyBombMeshComponent;
		SubWeaponKeepSocket = SkillWeaponKeepSocket;
	}
	
	if (IsValid(SubWeaponMesh) == true)
	{
		SubWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SubWeaponKeepSocket);
		//변경: Sword/Laser만 오므로 대거 예외 없이 바로 숨김
		SubWeaponMesh->SetVisibility(false);
	}
	
	if (IsValid(PreviousWeaponMesh) == true)
	{
		PreviousWeaponMesh->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, PreviousWeaponSocketName);
	}
	
	// 왼손 IK 대상을 원래 총 메시로 되돌림
	UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(this, PreviousWeaponMesh);
	
	SetNF_WeaponType(PreviousWeaponType);
	SetPreviousWeaponType(ENF_WeaponType::None);
}

void ANF_Player::PostInitializeComponents()
{
	Super::PostInitializeComponents();
}


UAbilitySystemComponent* ANF_Player::GetAbilitySystemComponent() const
{
	auto* NF_PlayerState = GetPlayerState<ANF_PlayerState>();
	if (IsValid(NF_PlayerState) == false) return nullptr;
	
	return NF_PlayerState->GetAbilitySystemComponent();
}


void ANF_Player::GetLifetimeReplicatedProps(TArray<class FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	
	DOREPLIFETIME(ThisClass, NF_WeaponType);
	DOREPLIFETIME(ThisClass, PreviousWeaponMesh);
	DOREPLIFETIME(ThisClass, PreviousWeaponType);
	DOREPLIFETIME(ThisClass, PreviousWeaponSocketName);
}


void ANF_Player::InitAbilitySystem()
{
	auto* NF_PlayerState = GetPlayerState<ANF_PlayerState>();
	if (IsValid(NF_PlayerState) == false) return;

	NF_PlayerState->InitAbilitySystem(this);
	
	OnBindTagEvent();
	
	if (HasAuthority() == true)
	{
		NF_ArmorComponent->ClearArmorDefence();
		NF_ArmorComponent->RefreshArmorDefence();
	
		ConfigStatusAttribute();
		ConfigLevelAttribute();
	}
	
	if (IsLocallyControlled() == true)
	{
		auto* PlayerController = GetController<APlayerController>();
		if (IsValid(PlayerController) == false) return;
	
		auto* ViewModelSubsystem = ULocalPlayer::GetSubsystem<UNF_ViewModelSubsystem>(PlayerController->GetLocalPlayer());
		if (IsValid(ViewModelSubsystem) == false) return;

		ViewModelSubsystem->RefreshViewModelContext();
	}
}

void ANF_Player::CancelAbilities()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (ASC == nullptr) return;
	ASC->CancelAllAbilities();
}


void ANF_Player::OnBindTagEvent()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (IsValid(ASC) == false) return;
	
	FOnGameplayEffectTagCountChanged& DownedTagEvent = ASC->RegisterGameplayTagEvent(
			NFTag_LifeState::State_Life_Downed, EGameplayTagEventType::NewOrRemoved);
	DownedTagEvent.RemoveAll(this);
	DownedTagEvent.AddUObject(this, &ThisClass::OnDownedTagChanged);
	
	FOnGameplayEffectTagCountChanged& ReloadTagEvent = ASC->RegisterGameplayTagEvent(
		NFTag_Player::Player_State_Reload, EGameplayTagEventType::NewOrRemoved);
	ReloadTagEvent.RemoveAll(this);
	ReloadTagEvent.AddUObject(this, &ThisClass::OnReloadTagChanged);
	
	FOnGameplayEffectTagCountChanged& SlayerModeTagEvent = ASC->RegisterGameplayTagEvent(
		NFTag_Player::Player_State_SlayerMode, EGameplayTagEventType::NewOrRemoved);
	SlayerModeTagEvent.RemoveAll(this);
	SlayerModeTagEvent.AddUObject(this, &ThisClass::OnSlayerModeTagChanged);
	
	FOnGameplayEffectTagCountChanged& ComboWindowTagEvent = ASC->RegisterGameplayTagEvent(
		NFTag_Player::ComboWindow_Open, EGameplayTagEventType::NewOrRemoved);
	ComboWindowTagEvent.RemoveAll(this);
	ComboWindowTagEvent.AddUObject(this, &ThisClass::OnComboWindowTagChanged);
	
	FOnGameplayEffectTagCountChanged& SlayerAttackTagEvent = ASC->RegisterGameplayTagEvent(
		NFTag_Player::Player_State_SlayerAttack, EGameplayTagEventType::NewOrRemoved);
	SlayerAttackTagEvent.RemoveAll(this);
	SlayerAttackTagEvent.AddUObject(this, &ThisClass::OnSlayerAttackTagChanged);
	
	FOnGameplayEffectTagCountChanged& PlayerInTeamBaseEvent = ASC->RegisterGameplayTagEvent(
	NFTag_Player::Player_State_TeamBase, EGameplayTagEventType::NewOrRemoved);
	PlayerInTeamBaseEvent.RemoveAll(this);
	PlayerInTeamBaseEvent.AddUObject(this, &ThisClass::OnPlayerInTeamBaseTagChanged);
}


void ANF_Player::OnDownedTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (IsValid(MotionMatchingComponent) == false) return;
	
	bool bIsFeatureEnabled = false;
	if (NewCount == 0)
	{
		bIsFeatureEnabled = true;
	}
	
	if (HasAuthority() == true)
	{
		MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Jump, bIsFeatureEnabled);
		MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Traversal, bIsFeatureEnabled);
		MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Crouch, bIsFeatureEnabled);
		MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Sprint, bIsFeatureEnabled);
		MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Aim, bIsFeatureEnabled);
	}
	
	if (IsLocallyControlled() == true)
	{
		// 조종 클라도 태그가 바뀐 순간 같은 스위치를 적용 (서버 프로퍼티 복제를 기다리면 이동 예측이 서버와 어긋나 러버밴딩 발생)
		MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Sprint, bIsFeatureEnabled);
		MotionMatchingComponent->SetFeatureEnabled(EMotionMatchingFeature::Aim, bIsFeatureEnabled);
		
		const bool bIsStrafing = MotionMatchingComponent->GetCharacterInputState().bIsWantsToStrafe;
		if (bIsFeatureEnabled == false && bIsStrafing == true)
		{
			MotionMatchingComponent->ToggleWantsToStrafe();
		}
		/*if (bIsFeatureEnabled == true && bIsStrafing == false)
		{
			MotionMatchingComponent->ToggleWantsToStrafe();
		}*/
	}
}

void ANF_Player::OnReloadTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	NF_WeaponComponent->StopZoom();
	UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByZoom(this, false);
	MotionMatchingComponent->SetForceWalk(false);
}

void ANF_Player::OnComboWindowTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount <= 0) return;
	if (bIsSlayerComboInputBuffered == false) return;
	
	// 태그가 붙는 이 순간은 노티파이 처리 도중이라, 다음 타 GA 실행은 다음 프레임으로 미룸
	GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::SendBufferedSlayerComboInput);
}


void ANF_Player::OnSlayerAttackTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount > 0) return;
	
	// [테스트] 공격이 끝나면 기억해 둔 클릭은 이어 주지 않고 지움 (풀린 자세에서 다음 타가 시작되지 않게)
	bIsSlayerComboInputBuffered = false;
	
	// [테스트] 기존: 공격이 끝난 뒤에도 기억해 둔 클릭으로 다음 타를 이어 주던 부분
	/*if (bIsSlayerComboInputBuffered == false) return;
	
	if (SlayerComboIndex >= 2)
	{
		bIsSlayerComboInputBuffered = false;
		return;
	}
	
	// 태그가 떨어지는 이 순간은 GA의 EndAbility 도중이라, 다음 타 GA 실행은 다음 프레임으로 미룸
	GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::SendBufferedSlayerComboInput);*/
}


void ANF_Player::SendBufferedSlayerComboInput()
{
	if (bIsSlayerComboInputBuffered == false) return;
	bIsSlayerComboInputBuffered = false;
	
	SlayerComboIndex += 1;
	if (SlayerComboIndex > 2)
	{
		SlayerComboIndex = 2;
	}
	
	UNF_GASFunctionLibrary::NF_SendGameplayEventTagToActorWithPayloadData(
				this, NFTag_Player::Player_Event_ComboInput, SlayerComboIndex, FGameplayEventData(), this);
}


void ANF_Player::OnSlayerModeTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount <=0)
	{
		if (IsValid(PreviousWeaponMesh) == false) return;
		if (IsValid(NF_WeaponComponent) == false) return;
		if (IsValid(NF_WeaponComponent->GetEquippedWeapon()) == false) return;
		
		PreviousWeaponMesh->AttachToComponent(
			VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale,  PreviousWeaponSocketName);
		
		/*NF_WeaponComponent->GetEquippedWeaponMesh()->AttachToComponent(
			VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale,  PreviousWeaponSocketName);*/
		
		SwordMeshComponent->AttachToComponent(
			VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SwordKeepSocket);
		SwordMeshComponent->SetVisibility(false);
		
		if (HasAuthority() == true)
		{
			SetNF_WeaponType(PreviousWeaponType);
			
			GetAbilitySystemComponent()->ExecuteGameplayCue(
				NFTag_Player::GameplayCue_Slayer_UnEquip, GetAbilitySystemComponent()->MakeEffectContext());
			
			FGameplayAbilitySpec* SlayerAttackSpec = GetAbilitySystemComponent()->FindAbilitySpecFromClass(UNFGA_SlayerAttack::StaticClass());
			if ((SlayerAttackSpec == nullptr) == false)
			{
				GetAbilitySystemComponent()->CancelAbilityHandle(SlayerAttackSpec->Handle);
			}
		}
		
		if (IsLocallyControlled() == true)
		{
			SetNF_WeaponType(PreviousWeaponType);
		}
		return;
	}
}

void ANF_Player::OnPlayerInTeamBaseTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (NewCount >= 1)
	{
		TryStopFire();
		MotionMatchingComponent->SetForceWalk(false);
		GetWorldTimerManager().SetTimerForNextTick(this, &ThisClass::CancelAbilities);
	}
}


void ANF_Player::ConfigStatusAttribute()
{
	auto* PlayerStatusAttribute = GetAbilitySystemComponent()->GetSet<UNF_PlayerStatusAttribute>(); 
	if (IsValid(PlayerStatusAttribute) == true)
	{
		PlayerStatusAttribute->OnOutOfHealth.AddUniqueDynamic(this, &ThisClass::OnOutOfHealthCpp);  
		PlayerStatusAttribute->OnOutOfShield.AddUniqueDynamic(this, &ThisClass::OnOutOfShieldCpp); 
	}
}


void ANF_Player::OnOutOfHealthCpp()
{
	if (HasAuthority() == true)
	{
		NF_PlayerLifeComponent->HandleHealthReachedZero();
		GainExp();
	}
}


void ANF_Player::GainExp()
{
	auto* VictimPlayerStatusAttribute = GetAbilitySystemComponent()->GetSet<UNF_PlayerStatusAttribute>();
	if (IsValid(VictimPlayerStatusAttribute) == false) return;
	
	auto* VictimPlayerLevelAttribute = GetAbilitySystemComponent()->GetSet<UNF_PlayerLevelAttribute>();
	if (IsValid(VictimPlayerLevelAttribute) == false) return;
	
	auto* VictimPlayerState = GetPlayerState<ANF_PlayerState>();
	if (IsValid(VictimPlayerState) == false) return;
	
	auto* NF_KillerPlayerState = Cast<ANF_PlayerState>(VictimPlayerStatusAttribute->GetLethalDamageInstigatorPlayerState());
	
	const auto& NF_IncomingExp_GEClass = 
		UNF_GEManagerSubsystem::FindEffect(this, &UNF_PlayerGEDataAsset::NF_IncomingExp_GEClass);
	
	float VictimPlayerDropExpOnDeath = VictimPlayerLevelAttribute->GetDatatableFromPlayerLevel().DropExpOnDeath;
	
	GainExpToKiller(NF_KillerPlayerState, VictimPlayerState, NF_IncomingExp_GEClass, VictimPlayerDropExpOnDeath);
	GainExpToAssist(NF_KillerPlayerState, VictimPlayerState, NF_IncomingExp_GEClass, VictimPlayerDropExpOnDeath);
	
	#pragma region 명우님 요청으로 주석
	//TODO 명우님 요청 사항으로 주석 된 내용
	/*if (UWorld* World = GetWorld())
	{
		if (auto* GameMode = World->GetAuthGameMode<ANF_GameMode>())
		{
			GameMode->HandlePlayerEliminated(
				GetPlayerState<ANF_PlayerState>(), KillerPlayerState, GetActorLocation(), this);
		}
	}*/
	#pragma endregion 
}


void ANF_Player::GainExpToKiller(ANF_PlayerState* KillerPlayerState, ANF_PlayerState* VictimPlayerState, 
TSubclassOf<UGameplayEffect> GE_Class, float GE_Magnitude)
{
	if (IsValid(KillerPlayerState) == true)
	{
		if (IsValid(KillerPlayerState->NF_PlayerDataAsset) == false) return;
	
		if (KillerPlayerState == VictimPlayerState) return;
	
		auto* NF_KillerPlayerASC = KillerPlayerState->GetAbilitySystemComponent();
		
		UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelfWithSetByCaller(
			NF_KillerPlayerASC, GE_Class, GE_Magnitude,NFTag_Player::Data_InComingEXP);
	}
}


void ANF_Player::GainExpToAssist(ANF_PlayerState* KillerPlayerState, ANF_PlayerState* VictimPlayerState, TSubclassOf<UGameplayEffect> GE_Class, float GE_Magnitude)
{
	VictimPlayerState->SelectAssistPlayerState();
	
	auto* NF_AssistPlayerState = Cast<ANF_PlayerState>(VictimPlayerState->GetAssistPlayerState());
	if (IsValid(NF_AssistPlayerState) == true)
	{
		if (IsValid(NF_AssistPlayerState->NF_PlayerDataAsset) == false) return;
		if (NF_AssistPlayerState == KillerPlayerState) return;
		
		float AssistExp = GE_Magnitude * NF_AssistPlayerState->NF_PlayerDataAsset->AssistExpPercent / 100.0f;
	
		UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelfWithSetByCaller(
			NF_AssistPlayerState->GetAbilitySystemComponent(), GE_Class, AssistExp, NFTag_Player::Data_InComingEXP);
	}
}


void ANF_Player::OnEquippedWeaponChanged(ANF_WeaponBase* NewWeapon)
{
	UMeshComponent* NewWeaponMesh = nullptr;
	if (IsValid(NewWeapon) == true)
	{
		NewWeaponMesh = NewWeapon->GetWeaponMesh();
	}

	UUpperBodyLayerLibrary::SetUpperBodyTwoHandIKWeapon(this, NewWeaponMesh);

	if (HasAuthority() == true)
	{
		if (IsValid(NewWeapon) == false) return;
		if (IsValid(NewWeapon->GetWeaponData()) == false) return;

		NF_WeaponType = NewWeapon->GetWeaponData()->WeaponType;
	}
}

bool ANF_Player::IsEquippedToMainWeapon()
{
	if (NF_WeaponType == ENF_WeaponType::None || NF_WeaponType == ENF_WeaponType::Dagger || 
		NF_WeaponType == ENF_WeaponType::Sword || NF_WeaponType == ENF_WeaponType::Laser ||
		NF_WeaponType == ENF_WeaponType::Grenade || NF_WeaponType == ENF_WeaponType::StickyBomb)
	{
		//UI 알림용 함수 작성
		return false;
	}
	
	return true;
}

void ANF_Player::RestoreSavedBuildOnPossesed()
{
	if (IsValid(NF_BuildComponent) == false) return;
	
	bool bIsRestoreSavedBuild = NF_BuildComponent->RestoreSavedBuild();
	if (bIsRestoreSavedBuild == false)
	{
		UE_LOG(LogTemp,Error,TEXT("Player build restoration failed: %s"),*GetName());
	}
}

bool ANF_Player::IsMainWeaponLocked()
{
	if (NF_WeaponType == ENF_WeaponType::Sword || NF_WeaponType == ENF_WeaponType::Laser ||
		NF_WeaponType == ENF_WeaponType::Grenade || NF_WeaponType == ENF_WeaponType::StickyBomb) return true;
	
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (IsValid(ASC) == false) return false;
	if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_SlayerMode) == false) return false;
	
	return true;
}

void ANF_Player::ApplyTeamBaseBlockingIgnore()
{
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetPlayerState());
	if (IsValid(NF_PlayerState) == false) return;
	
	//변경: CapsuleComponent → PlayerCapsuleComponent (ACharacter::CapsuleComponent와 이름 충돌 회피)
	UCapsuleComponent* PlayerCapsuleComponent = GetCapsuleComponent();
	if (IsValid(PlayerCapsuleComponent) == false) return;
	
	for (TActorIterator<ANF_TeamBaseVolume> It(GetWorld()); It; ++It)
	{
		ANF_TeamBaseVolume* TeamBaseVolume = *It;
		
		if (TeamBaseVolume->TeamBaseID == NF_PlayerState->GetNFTeamID())
		{
			//변경: 변수 이름 교체
			PlayerCapsuleComponent->IgnoreComponentWhenMoving(TeamBaseVolume->BlockingBoxComponent, true);
			continue;
		}
		
		//변경: 변수 이름 교체
		PlayerCapsuleComponent->IgnoreComponentWhenMoving(TeamBaseVolume->BlockingBoxComponent, false);
	}
}


void ANF_Player::OnOutOfShieldCpp()
{
	
}


void ANF_Player::ConfigLevelAttribute()
{
	if (HasAuthority() == true)
	{
		auto* PlayerLevelAttribute = GetAbilitySystemComponent()->GetSet<UNF_PlayerLevelAttribute>(); 
		if (IsValid(PlayerLevelAttribute) == true)
		{
			PlayerLevelAttribute->OnLevelUp.AddUObject(this, &ThisClass::OnLevelUpCpp);
		}
	}
}


void ANF_Player::OnLevelUpCpp(int32 NewLevel)
{
	UKismetSystemLibrary::PrintString(this,
		FString::Printf(TEXT("레벨업! 현재 레벨 : %d"), NewLevel),
		true, true, FColor::Cyan, 5.0f);
}






