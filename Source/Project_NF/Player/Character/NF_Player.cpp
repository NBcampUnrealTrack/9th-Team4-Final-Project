#include "NF_Player.h"

#include "AbilitySystemComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"
#include "Component/MotionMatchingComponent.h"
#include "MotionWarpingComponent.h"
#include "NFGA_MeleeAttack.h"
#include "NF_PlayerLevelAttribute.h"
#include "NF_PlayerStatusAttribute.h"
#include "Components/SphereComponent.h"
#include "Data/HelperFunction/NF_GASFunctionLibrary.h"
#include "Data/Interface/NF_InteractionUIPopUpInterface.h"
#include "GamePlay/BuildSystem/Player/NF_BuildComponent.h"
#include "GamePlay/Combat/Armor/NF_ArmorComponent.h"
#include "GamePlay/Combat/Components/NF_PlayerLifeComponent.h"
#include "GamePlay/Combat/Weapons/NF_WeaponComponent.h"
#include "GAS/Tags/NFTag_LifeState.h"
#include "GAS/Tags/NFTag_Player.h"
#include "Net/UnrealNetwork.h"
#include "Player/Component/NF_CharacterMovementComponent.h"
#include "Player/Controller/NF_PlayerController.h"
#include "Player/Data/NF_PlayerActionDelegateSubsystem.h"
#include "Player/State/NF_PlayerState.h"
#include "Engine/LocalPlayer.h"
#include "GamePlay/Combat/Weapons/NF_WeaponBase.h"
#include "GamePlay/ConsumableItems/NF_ConsumableComponent.h"
#include "GAS/Data/NF_PlayerGEDataAsset.h"
#include "GAS/Manager/NF_GEManagerSubsystem.h"
#include "Player/Component/NF_DownedStatusComponent.h"
#include "Player/Component/NF_InteractionComponent.h"
#include "Player/Component/NF_PlayerCameraCosmeticComponent.h"
#include "Player/Component/NF_PlayerVisualMeshCustomizedComponent.h"
#include "Player/Data/NF_PlayerDataAsset.h"
#include "UI/SubSystem/NF_ViewModelSubsystem.h"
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
	}
	
	
	//CameraSet
	SpringArmComponent = CreateDefaultSubobject<USpringArmComponent>(TEXT("SpringArm"));
	SpringArmComponent->SetupAttachment(GetRootComponent());
	SpringArmComponent->SetRelativeLocation(FVector::ZeroVector);
	SpringArmComponent->SocketOffset = FVector(0.0f, 100.0f, 0.0f);	
	SpringArmComponent->TargetOffset = FVector(0.0f, 0.0f, 75.0f);
	SpringArmComponent->TargetArmLength = 200.0f;
	SpringArmComponent->bUsePawnControlRotation = true;
	SpringArmComponent->bEnableCameraLag = true;
	SpringArmComponent->CameraLagSpeed = 10.0f;
	SpringArmComponent->bDoCollisionTest = false;
	
	CameraComponent = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	CameraComponent->SetupAttachment(SpringArmComponent, USpringArmComponent::SocketName);
	CameraComponent->SetFieldOfView(100.0f);
	CameraComponent->bUsePawnControlRotation = false;

	
	//MotionMatching
	MotionMatchingComponent = CreateDefaultSubobject<UMotionMatchingComponent>(TEXT("MotionMatchingComponent"));
	CreateDefaultSubobject<UMotionWarpingComponent>(TEXT("MotionWarping"));
	MotionMatchingComponent->AddTraversalOwnedTag(NFTag_Player::Player_State_Traversal);
	
	//Interaction
	NF_InteractionComponent = CreateDefaultSubobject<UNF_InteractionComponent>(TEXT("NF_InteractionComponent"));
	
	//Build
	NF_BuildComponent = CreateDefaultSubobject<UNF_BuildComponent>(TEXT("NF_BuildComponent"));
	
	//Equipment
	NF_WeaponComponent = CreateDefaultSubobject<UNF_WeaponComponent>(TEXT("NF_WeaponComponent"));
	NF_ArmorComponent = CreateDefaultSubobject<UNF_ArmorComponent>(TEXT("NF_ArmorComponent"));
	
	MeleeAttackMeshComponent = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("MeleeAttackMeshComponent"));
	MeleeAttackMeshComponent->SetupAttachment(VisualMesh, GunKeepSocket);
	MeleeAttackMeshComponent->SetHiddenInGame(true);
	MeleeAttackMeshComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	
	//Life
	NF_PlayerLifeComponent = CreateDefaultSubobject<UNF_PlayerLifeComponent>(TEXT("NF_PlayerLifeComponent"));
	NF_DownedStatusComponent = CreateDefaultSubobject<UNF_DownedStatusComponent>(TEXT("NF_DownedStatusComponent"));
	NF_DownedStatusComponent->SetupAttachment(DownedHPPopUpUISceneComponent);
	
	
	//Consumable
	NF_ConsumableComponent = CreateDefaultSubobject<UNF_ConsumableComponent>(TEXT("NF_ConsumableComponent"));
	
	//Cosmetic
	NF_PlayerVisualMeshCustomizedComponent = CreateDefaultSubobject<UNF_PlayerVisualMeshCustomizedComponent>(TEXT("NF_PlayerVisualMeshCustomizedComponent"));
	NF_PlayerCameraCosmeticComponent = CreateDefaultSubobject<UNF_PlayerCameraCosmeticComponent>(TEXT("NF_PlayerCameraCosmeticComponent"));
	
	PopUpUIOverlapComponent = CreateDefaultSubobject<USphereComponent>(TEXT("PopUpUIOverlapComponent"));
	PopUpUIOverlapComponent->SetupAttachment(GetRootComponent());
	PopUpUIOverlapComponent->SetSphereRadius(InteractionRange);
	
	NF_InteractionPopUpComponent = CreateDefaultSubobject<UNF_InteractionPopUpComponent>(TEXT("NF_InteractionPopUpComponent"));
	NF_InteractionPopUpComponent->SetupAttachment(InteractionPopUpUISceneComponent);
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
	PopUpUIOverlapComponent->OnComponentBeginOverlap.RemoveAll(this);
	PopUpUIOverlapComponent->OnComponentEndOverlap.RemoveAll(this);
		
	PopUpUIOverlapComponent->OnComponentBeginOverlap.AddDynamic(this, &ANF_Player::OnBeginPopUpUIButton);
	PopUpUIOverlapComponent->OnComponentEndOverlap.AddDynamic(this, &ANF_Player::OnEndPopUpUIButton);
	
	NF_BINDING_FUNCTION_TO_PLAYER_DELEGATE(OnPlayerAction, OnTryAction);
	NF_BINDING_FUNCTION_TO_PLAYER_DELEGATE(OnPlayerBindingSkill, OnSkillBind);
	
	NF_WeaponComponent->OnEquippedWeaponChanged.AddUObject(this, &ThisClass::OnEquippedWeaponChanged);
	OnEquippedWeaponChanged(NF_WeaponComponent->GetEquippedWeapon());
}


void ANF_Player::OnRep_NF_WeaponType()
{
	if (IsValid(MeleeAttackMeshComponent) == false) return;
	
	FName SocketName = MeleeKeepSocket;
	if (NF_WeaponType == ENF_WeaponType::Dagger)
	{
		SocketName = MeleeAttackSocket;
	}
	
	MeleeAttackMeshComponent->AttachToComponent(VisualMesh, FAttachmentTransformRules::SnapToTargetNotIncludingScale, SocketName);
}


void ANF_Player::OnBeginPopUpUIButton(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
                                      UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (IsValid(OtherActor) == false) return;
	if (OtherActor->IsA<ANF_Player>() == true)
	{
		if (IsTeamPlayerWithDowned(OtherActor) == false) return;
	}
	
	RequestInteractionPopUp(OtherActor, true);
}

void ANF_Player::OnEndPopUpUIButton(UPrimitiveComponent* OverlappedComp, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	if (IsValid(OtherActor) == false) return;
	
	RequestInteractionPopUp(OtherActor, false);
}


bool ANF_Player::IsTeamPlayerWithDowned(AActor* OtherActor)
{
	if (IsValid(OtherActor) == false) return false;
	if (OtherActor == this) return false;
	
	auto* OtherPlayer = Cast<ANF_Player>(OtherActor);
	if (IsValid(OtherPlayer) == false) return false;
	
	auto* NF_PlayerState_Other = Cast<ANF_PlayerState>(OtherPlayer->GetPlayerState());
	if (IsValid(NF_PlayerState_Other) == false) return false;
		
	auto* NF_PlayerState_Local = Cast<ANF_PlayerState>(GetPlayerState());
	if (IsValid(NF_PlayerState_Local) == false) return false;
		
	auto* ASC_Other = NF_PlayerState_Other->GetAbilitySystemComponent();
	if (IsValid(ASC_Other) == false) return false;
	
	if (NF_PlayerState_Other == NF_PlayerState_Local) return false;
	if (NF_PlayerState_Other->GetNFTeamID() == NF_PlayerState_Local->GetNFTeamID())
	{
		if (ASC_Other->HasMatchingGameplayTag(NFTag_Player::Player_State_Death) == true) return false;
		if (ASC_Other->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true) return false;
		
		if (ASC_Other->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true) return true;
	}
	
	return false;
}


void ANF_Player::RequestInteractionPopUp(AActor* OtherActor, bool bShowPopUp)
{
	if (IsLocallyControlled() == true)
	{
		auto* NF_PlayerController = Cast<ANF_PlayerController>(this->GetController());
		if (IsValid(NF_PlayerController) == false) return;
		
		auto* PopUpUIButtonActor = Cast<INF_InteractionUIPopUpInterface>(OtherActor);
		if (PopUpUIButtonActor == nullptr) return;
		
		PopUpUIButtonActor->ShowInteractionPopUp(NF_PlayerController, bShowPopUp);
	}
}


void ANF_Player::ConfigData()
{
	auto* NF_PlayerState = Cast<ANF_PlayerState>(GetPlayerState());
	if (IsValid(NF_PlayerState) == false) return;
	
	const auto& NF_PlayerDataAsset = NF_PlayerState->NF_PlayerDataAsset;
	if (IsValid(NF_PlayerDataAsset) == false) return;
	
	checkf(IsValid(MeleeAttackMeshComponent) == true, TEXT("[Player]의 [MeleeAttackMeshComponent]가 비어있습니다."));
		
	GunKeepSocket = NF_PlayerDataAsset->GunKeepSocket;
	MeleeKeepSocket = NF_PlayerDataAsset->MeleeKeepSocket;
	MeleeAttackSocket = NF_PlayerDataAsset->MeleeAttackSocket;
	
	InteractionRange = NF_PlayerDataAsset->InteractionRange;
	
	NF_InteractionComponent->SetInteractionRange(InteractionRange);
	PopUpUIOverlapComponent->SetSphereRadius(InteractionRange);
	
	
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
}


#pragma region OnTryAction
void ANF_Player::OnTryAction(APlayerController* SendController, ENF_PlayerActionType ActionType)
{
	if (UNF_PlayerActionDelegateSubsystem::IsControllerMatchedToThisPawn(SendController, this) == false) return;
	
	auto* ASC = GetAbilitySystemComponent();
	if (IsValid(ASC) == false) return;
	if (ASC->HasMatchingGameplayTag(NFTag_Player::Player_State_Death) == true) return;
	if (ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Downed) == true) return;
	if (ASC->HasMatchingGameplayTag(NFTag_LifeState::State_Life_Dead) == true) return;
		
	if (ActionType == ENF_PlayerActionType::MeleeAttack)
	{
		TryMeleeAttack();
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::Fire)
	{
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
		
	if (ActionType == ENF_PlayerActionType::Reload)
	{
		TryReload();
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
			
	if (ActionType == ENF_PlayerActionType::Interaction)
	{
		TryInteraction(SendController);
		return;
	}	
	
	if (ActionType == ENF_PlayerActionType::UseItem)
	{
		TryUseItem();
		return;
	}
	
	if (ActionType == ENF_PlayerActionType::TestMeshSwap_Pre)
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
	}
}	

	#pragma region TryAction Function
	void ANF_Player::TryMeleeAttack()
	{
		GetAbilitySystemComponent()->TryActivateAbilityByClass(UNFGA_MeleeAttack::StaticClass());	
	}
	void ANF_Player::TryStartFire()
	{
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(this, true);
		NF_WeaponComponent->StartFire();
	}
	void ANF_Player::TryStopFire()
	{
		NF_WeaponComponent->StopFire();
		UUpperBodyLayerLibrary::SetUpperBodyCombatStanceByFire(this, false);
	}

	void ANF_Player::TryZoom(ENF_PlayerActionType ActionType)
	{
		if (NF_WeaponType == ENF_WeaponType::Dagger || NF_WeaponType == ENF_WeaponType::None) return;
	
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
		NF_WeaponComponent->Reload();
	}

	void ANF_Player::TrySkillActionWithInputID(int32 InputID)
	{
		UKismetSystemLibrary::PrintString(this,
			FString::Printf(TEXT("%d 번 스킬을 사용 합니다."), InputID + 1));
			
		GetAbilitySystemComponent()->AbilityLocalInputPressed(InputID);
	}

	void ANF_Player::TryInteraction(APlayerController* SendController)
	{
		NF_InteractionComponent->TryInteraction(SendController);
	}

	void ANF_Player::TryUseItem()
	{
		if (IsValid(NF_ConsumableComponent) == false) return;
		
		INF_UseItemInterface::Execute_NF_UseItem(NF_ConsumableComponent, 0);
	}


	void ANF_Player::TryChangeVisualMesh(int32 Index)
	{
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
}


void ANF_Player::InitAbilitySystem()
{
	auto* NF_PlayerState = GetPlayerState<ANF_PlayerState>();
	if (IsValid(NF_PlayerState) == false) return;

	NF_PlayerState->InitAbilitySystem(this);
	
	auto* AbilitySystemComponent = GetAbilitySystemComponent();
	if (IsValid(AbilitySystemComponent) == true)
	{
		FOnGameplayEffectTagCountChanged& DownedTagEvent = AbilitySystemComponent->RegisterGameplayTagEvent(
			NFTag_LifeState::State_Life_Downed, EGameplayTagEventType::NewOrRemoved);
		DownedTagEvent.RemoveAll(this);
		DownedTagEvent.AddUObject(this, &ThisClass::OnDownedTagChanged);
		
		FOnGameplayEffectTagCountChanged& InteractionTagEvent = AbilitySystemComponent->RegisterGameplayTagEvent(
			NFTag_Player::State_Interaction_Active, EGameplayTagEventType::NewOrRemoved);
		InteractionTagEvent.RemoveAll(this);
		InteractionTagEvent.AddUObject(this, &ThisClass::OnInteractionTagChanged);
	}
	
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
		const bool bIsStrafing = MotionMatchingComponent->GetCharacterInputState().bIsWantsToStrafe;
		if (bIsFeatureEnabled == false && bIsStrafing == true)
		{
			MotionMatchingComponent->ToggleWantsToStrafe();
		}
		if (bIsFeatureEnabled == true && bIsStrafing == false)
		{
			MotionMatchingComponent->ToggleWantsToStrafe();
		}
	}
	
	if (IsLocallyControlled() == false)
	{
		auto* LocalPlayerController = GetWorld()->GetFirstPlayerController();
		if (IsValid(LocalPlayerController) == false) return;
		if (LocalPlayerController->IsLocalController() == false) return;

		auto* NF_Player_Local = Cast<ANF_Player>(LocalPlayerController->GetPawn());
		if (IsValid(NF_Player_Local) == false) return;
		if (NF_Player_Local->PopUpUIOverlapComponent->IsOverlappingActor(this) == false) return;

		const bool bIsShowPopUp = NF_Player_Local->IsTeamPlayerWithDowned(this);
		NF_Player_Local->RequestInteractionPopUp(this, bIsShowPopUp);
	}
	
}

void ANF_Player::OnInteractionTagChanged(const FGameplayTag CallbackTag, int32 NewCount)
{
	if (IsLocallyControlled() == false) return;
	if (IsValid(PopUpUIOverlapComponent) == false) return;
	
	TArray<AActor*> OverlappingActors;
	PopUpUIOverlapComponent->GetOverlappingActors(OverlappingActors);
	
	for (AActor* OverlappingActor : OverlappingActors)
	{
		if (IsValid(OverlappingActor) == false) continue;
		
		//소생 시작
		if (NewCount > 0)
		{
			RequestInteractionPopUp(OverlappingActor, false);
			continue;
		}
		
		//소생 종료
		bool bShowPopUp = true;
		if (OverlappingActor->IsA<ANF_Player>() == true)
		{
			bShowPopUp = IsTeamPlayerWithDowned(OverlappingActor);
		}
		
		RequestInteractionPopUp(OverlappingActor, bShowPopUp);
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
		GainExpToKiller();
	}
}


void ANF_Player::GainExpToKiller()
{
	auto* VictimPlayerStatusAttribute = GetAbilitySystemComponent()->GetSet<UNF_PlayerStatusAttribute>();
	if (IsValid(VictimPlayerStatusAttribute) == false) return;
		
	auto* NF_KillerPlayerState = Cast<ANF_PlayerState>(VictimPlayerStatusAttribute->GetLethalDamageInstigatorPlayerState());
	if (IsValid(NF_KillerPlayerState) == true)
	{
		if (IsValid(NF_KillerPlayerState->NF_PlayerDataAsset) == false) return;
		
		auto* NF_KillerPlayerASC = NF_KillerPlayerState->GetAbilitySystemComponent();
		const auto& NF_IncomingExp_GEClass = 
			UNF_GEManagerSubsystem::FindEffect(this, &UNF_PlayerGEDataAsset::NF_IncomingExp_GEClass);
		float PlayerKillExp = NF_KillerPlayerState->NF_PlayerDataAsset->ExpByPlayerKill;
		
		UNF_GASFunctionLibrary::NF_ApplyGameplayEffectToSelfWithSetByCaller(
			NF_KillerPlayerASC, NF_IncomingExp_GEClass, PlayerKillExp,NFTag_Player::Data_InComingEXP);
		
		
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


void ANF_Player::OnOutOfShieldCpp()
{
	UKismetSystemLibrary::PrintString(this,
										  (TEXT("쉴드가 깨짐에 대한 로직 실행 예정")),
										  true, true, FColor::Magenta, 10.0f);
}


void ANF_Player::ConfigLevelAttribute()
{
	auto* PlayerLevelAttribute = GetAbilitySystemComponent()->GetSet<UNF_PlayerLevelAttribute>(); 
	if (IsValid(PlayerLevelAttribute) == true)
	{
		PlayerLevelAttribute->OnLevelUp.AddUniqueDynamic(this, &ThisClass::OnLevelUpCpp);
	}
}


void ANF_Player::OnLevelUpCpp(int32 NewLevel)
{
	UKismetSystemLibrary::PrintString(this,
		FString::Printf(TEXT("레벨업! 현재 레벨 : %d"), NewLevel),
		true, true, FColor::Cyan, 5.0f);
}






