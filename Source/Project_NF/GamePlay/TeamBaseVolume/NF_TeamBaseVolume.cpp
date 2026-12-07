#include "NF_TeamBaseVolume.h"

#include "AbilitySystemComponent.h"
#include "EngineUtils.h"
#include "NavModifierComponent.h"
#include "Components/BillboardComponent.h"
#include "Components/BoxComponent.h"
#include "Core/Spawn/NF_TeamPlayerStart.h"
#include "Common/GAS/Tags/NFTag_Player.h"
#include "NavAreas/NavArea_Null.h"
#include "Player/Character/NF_Player.h"
#include "Player/Data/DataAsset/NF_PlayerDataAsset.h"
#include "Player/State/NF_PlayerState.h"


ANF_TeamBaseVolume::ANF_TeamBaseVolume()
{
	TeamBaseVolumeBoxComponent = CreateDefaultSubobject<UBoxComponent>(TEXT("TeamBaseVolumeBoxComponent"));
	TeamBaseVolumeBoxComponent->SetCollisionResponseToChannel(ECC_GameTraceChannel2, ECR_Ignore);
	
	BlockingBoxComponent = CreateDefaultSubobject<UBoxComponent>(TEXT("BlockingBoxComponent"));
	BlockingBoxComponent->SetupAttachment(TeamBaseVolumeBoxComponent);
	BlockingBoxComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block);
	
	SelectBillboardComponent = CreateEditorOnlyDefaultSubobject<UBillboardComponent>(TEXT("SelectBillboardComponent"));
	if (IsValid(SelectBillboardComponent) == true)
	{
		SelectBillboardComponent->SetupAttachment(TeamBaseVolumeBoxComponent);
	}
	
	NavModifierComponent = CreateDefaultSubobject<UNavModifierComponent>(TEXT("NavModifierComponent"));
	NavModifierComponent->SetAreaClass(UNavArea_Null::StaticClass());
}


void ANF_TeamBaseVolume::BeginPlay()
{
	Super::BeginPlay();
	
	if (IsDevTest() == true) return;
	
	SetTeamBaseIDFromPlayerStart();
	
	TeamBaseVolumeBoxComponent->OnComponentBeginOverlap.RemoveAll(this);
	TeamBaseVolumeBoxComponent->OnComponentBeginOverlap.AddDynamic(this, &ANF_TeamBaseVolume::OnPlayerOverlap);
	TeamBaseVolumeBoxComponent->OnComponentEndOverlap.AddDynamic(this, &ANF_TeamBaseVolume::OnPlayerEndOverlap);
}


bool ANF_TeamBaseVolume::IsDevTest()
{
	if (IsValid(NF_PlayerDataAsset) == false) return false;
	
	if (NF_PlayerDataAsset->bIsDevTest == true)
	{
		TeamBaseVolumeBoxComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		BlockingBoxComponent->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		return true;
	}
	
	return false;
}

void ANF_TeamBaseVolume::SetTeamBaseIDFromPlayerStart()
{
	const FBox TeamBaseBox = TeamBaseVolumeBoxComponent->Bounds.GetBox();
	for (ANF_TeamPlayerStart* TeamPlayerStart : TActorRange<ANF_TeamPlayerStart>(GetWorld()))
	{
		if (IsValid(TeamPlayerStart) == false) continue;
		if (TeamBaseBox.IsInsideXY(TeamPlayerStart->GetActorLocation()) == false) continue;
		
		TeamBaseID = TeamPlayerStart->GetTeamId();
		break;
	}
}


bool ANF_TeamBaseVolume::IsMyTeamBase(ANF_Player* Player)
{
	if (IsValid(Player) == false) return false;
	
	auto* NF_PlayerState = Cast<ANF_PlayerState>(Player->GetPlayerState());
	if (IsValid(NF_PlayerState) == false) return false;
	
	if (NF_PlayerState->GetNFTeamID() < 1 || NF_PlayerState->GetNFTeamID() > 4) return false;

	if (TeamBaseID == NF_PlayerState->GetNFTeamID())
	{
		//BlockingBoxComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);  
		return true;
	}
	
	//BlockingBoxComponent->SetCollisionResponseToChannel(ECC_Pawn, ECR_Block); 
	return false;
}


void ANF_TeamBaseVolume::OnPlayerOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
                                         UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	auto* NF_Player = Cast<ANF_Player>(OtherActor);
	if (IsValid(NF_Player) == false) return;
	
	if (IsMyTeamBase(NF_Player) == false) return;

	UAbilitySystemComponent* ASC = NF_Player->GetAbilitySystemComponent();
	if(ASC == nullptr) return;

	if (HasAuthority() == true)
	{
		ASC->SetLooseGameplayTagCount(NFTag_Player::Player_State_TeamBase, 1, EGameplayTagReplicationState::TagOnly);
	}
}


void ANF_TeamBaseVolume::OnPlayerEndOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor,
	UPrimitiveComponent* OtherComp, int32 OtherBodyIndex)
{
	auto* NF_Player = Cast<ANF_Player>(OtherActor);
	if (IsValid(NF_Player) == false) return;
	
	if (IsMyTeamBase(NF_Player) == false) return;
	
	UAbilitySystemComponent* ASC = NF_Player->GetAbilitySystemComponent();
	if(ASC == nullptr) return;

	if (HasAuthority() == true)
	{
		ASC->SetLooseGameplayTagCount(NFTag_Player::Player_State_TeamBase, 0, EGameplayTagReplicationState::TagOnly);
	}
}


