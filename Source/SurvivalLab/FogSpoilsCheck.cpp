#include "RidgeController.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
// Isolated transfer test. The assisted location and forced outcome are
// deliberate. No claim about the skill or movement of a real opponent.
bool ARidgeController::CheckSpoils()
{
    using namespace FogStore;
    auto* V=Voyage();
    auto* Run=Fog();
    if(!bTesting||!V||V->Phase!=7||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Stores_"))||
        !Run||!Run->bReady||!Runner()||Page!=EFogPage::Field)return false;
    auto& S=Run->R();
    if(!S.Runners.IsValidIndex(1)||S.bEnded)return false;
    auto& Opponent=S.Runners[1];
    auto& W=Run->Player();
    auto* OtherBody=Opponent.Body.Get();
    if(!OtherBody||!Opponent.IsActive()||W.Worn.Rank[Headset]!=0||
        Opponent.Worn.Rank[Headset]!=1||!W.Worn.Borrowed())return false;
    const int Item=Kind(Headset,1),Next=S.NextSerial;
    const int AmmoBefore=Opponent.Bullets()+(Opponent.bMagazine?Opponent.Charge:0);
    const auto Position=Runner()->GetActorLocation()+FVector(-83,0,0);
    if(!OtherBody->SetActorLocation(Position,false,nullptr,ETeleportType::TeleportPhysics))return false;
    OtherBody->GetCharacterMovement()->StopMovementImmediately();
    OtherBody->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
    Opponent.LastSafe=OtherBody->FootPoint();
    for(int I=0;I<12&&Opponent.IsActive();++I)Run->Tag(1,0);
    const auto* Container=S.Cache(Next);
    if(Opponent.Outcome!=EFogOutcome::Lost||!Opponent.Worn.Empty()||W.Tags!=1||
       S.NextSerial!=Next+1||!Container||!Container->bSearched||!Run->Node(Next)||
       Container->StockCount(Item)!=1||Container->Rank(Safe)||Run->Near(W)!=Next)return false;
    int RoundsFound=0;
    for(int K:Container->Extras)RoundsFound+=Rounds(K);
    if(AmmoBefore<=0||RoundsFound!=AmmoBefore)return false;
    Hotkey(EKeys::G);
    if(Page!=EFogPage::Transfer)return false;
    PickRow(Item);
    Hotkey(EKeys::Enter);
    if(Container->StockCount(Item)!=0||Run->CollectExtra(Next,Item,true)||
       W.Worn.Rank[Headset]!=1||W.Spares.Contains(Item)||S.NextSerial!=Next+1)return false;
    Hotkey(EKeys::G);
    return Page==EFogPage::Field&&W.Worn.Borrowed();
}
#endif
