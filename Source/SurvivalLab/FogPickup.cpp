#include "FogRun.h"
#include "FogFitNote.h"
#include "FogPoint.h"
#include "FogRoom.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeController.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

bool AFogRun::SameDeckAim(int32 Id,const FFogTile& Item,const FVector& Feet,const FVector& Axis)const
{
    return Id>=Fog::FirstDrop&&PreviewSite==Id&&GFrameCounter-PreviewFrame<=1&&
        Local&&Local->Page==EFogPage::Field&&Sighting()&&FogStore::IsMag(Item.Kind)&&
        Item.Kind==PreviewItem.Kind&&Item.State==PreviewItem.State&&
        FVector::DistSquared(Feet,DeckPreviewFeet)<=4.&&DeckPreviewAxis.Dot(Axis)>=.99996;
}

// Score actual exposed meshes and keep inspection of sealed cases separate.
// The only obstruction exception is a shelf's own lip, resolved by FogRoom.
int32 AFogRun::AimPiece(const AFogPoint& Site,const FFogCache& Bin,double& Score)const
{
    const auto& W=Player();
    if(!W.Body.IsValid()||!Bin.Exposed()||Site.IsHidden()||Site.ExposedItems.IsEmpty())return INDEX_NONE;
    const auto Feet=W.Body->FootPoint();
    if(FVector::DistSquared2D(Feet,Bin.Position)>181.*181.)return INDEX_NONE;
    const auto Eye=W.Body->FieldEye();
    const auto View=W.Body->AimHeading();
    const auto Axis=View.Vector();
    double ShelfScore=0.;
    const bool Fixture=Bin.RoomSlot>=0;
    if(Fixture&&!FogRoom::Target(W,Site,Bin,Feet,View,true,ShelfScore))return INDEX_NONE;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FogLooseReach),false,W.Body.Get());
    if(Bin.bLabDisplay&&Site.LabFixture.IsValid())Query.AddIgnoredActor(Site.LabFixture.Get());
    int32 Match=INDEX_NONE;
    for(int32 I=0;I<Site.ExposedItems.Num()&&Site.Inserts.IsValidIndex(I);++I)
    {
        const auto* Piece=Site.Inserts[I].Get();
        if(!Piece||!Piece->IsVisible()||!Piece->GetStaticMesh())continue;
        const auto Centre=Piece->Bounds.Origin;
        const auto Ray=Centre-Eye;
        const double Forward=Axis.Dot(Ray);
        const double Radius=FVector::Dist2D(Centre,Feet);
        if(Forward<1.||Radius>181.||(!Fixture&&FMath::Abs(Centre.Z-Feet.Z)>(Bin.bLabDisplay?184.:90.)))continue;
        const auto Bounds=Piece->Bounds.GetBox();
        const auto Nearest=Bounds.GetClosestPointTo(Eye+Axis*Forward);
        const double Miss=FVector::Distance(Nearest,Eye+Axis*Forward);
        // The head stops at -76 degrees. Allow a deliberate downward look
        // to reach an item resting right underneath the character.
        const bool AtFeet=!Fixture&&Radius<=32.&&View.Pitch<=-63.;
        if(!AtFeet&&Miss>FMath::Max(6.,Forward*.095))
        {
            // Looking down moves the eyes forward over the rig. Keep the first
            // sight line only for that motion, never to acquire a new target.
            if(Fixture||Site.ExposedItems.Num()!=1||!SameDeckAim(Bin.Serial,Site.ExposedItems[I],Feet,Axis))continue;
            const FVector Shift=Eye-DeckPreviewEye;
            const double Advance=Shift.Dot(Axis.GetSafeNormal2D());
            if(Advance<=0.||Advance>28.||Shift.SizeSquared()-Advance*Advance>9.)continue;
            const double Depth=Axis.Dot(Centre-DeckPreviewEye);
            const FVector Prior=DeckPreviewEye+Axis*Depth;
            if(Depth<1.||FVector::Distance(Prior,Bounds.GetClosestPointTo(Prior))>FMath::Max(6.,Depth*.095))continue;
        }
        if(!Fixture&&GetWorld()->LineTraceTestByChannel(Eye,Centre,ECC_Visibility,Query))continue;
        const double Cost=-400.+Miss+30.*(1.-Axis.Dot(Ray.GetSafeNormal()))+(Bin.bLabDisplay?.001:.03)*Radius;
        if(Match<0||Cost<Score){Score=Cost;Match=I;}
    }
    return Match;
}

FString AFogRun::PickupPrompt(int32 Id)const
{
    const auto* Stand=Node(Id);
    const auto* Bin=R().Cache(Id);
    if(!Stand||!Bin||!Local)return {};
    if(Bin->ClaimedBy>=0)return TEXT("已有行动员正在拿取");
    double Score=0.;
    const int32 At=AimPiece(*Stand,*Bin,Score);
    if(At<0){DeckPreviewAxis=FVector::ZeroVector;return {};}
    const auto& Shown=Stand->ExposedItems[At];
    if(Sighting()&&Id>=Fog::FirstDrop&&Stand->ExposedItems.Num()==1&&FogStore::IsMag(Shown.Kind))
    {
        const auto* Body=Player().Body.Get();
        const FVector Feet=Body->FootPoint(),Axis=Body->AimHeading().Vector();
        if(!SameDeckAim(Id,Shown,Feet,Axis))
        {
            DeckPreviewEye=Body->FieldEye();
            DeckPreviewFeet=Feet;
            DeckPreviewAxis=Axis;
        }
    }
    else DeckPreviewAxis=FVector::ZeroVector;
    PreviewItem=Shown;
    PreviewItem.Cell=At; // Display index, never a storage address.
    PreviewSite=Id;PreviewFrame=GFrameCounter;
    const int32 K=PreviewItem.Kind;
    const bool Equip=!Player().bHasPack&&FogStore::IsGear(K)&&FogStore::SlotOf(K)==FogStore::Pack;
    const FString Units=FogStore::IsBox(K)?TEXT(" 发"):TEXT(" ×1");
    return FString(Equip?TEXT("F   穿上  "):TEXT("F   拾取  "))+FogStore::Label(K)+Units+
        TEXT("    ·    G 摆放");
}

void AFogRun::Pickup(int32 Id)
{
    using namespace FogStore;
    auto& W=Player();
    auto* Stand=Node(Id);
    auto* Bin=R().Cache(Id);
    if(!HasAuthority()||!Local||!Stand||!Bin||Local->Page!=EFogPage::Field||R().bAway||
        !W.Body.IsValid()||!W.Body->Pack()||!W.IsActive())return;
    if(!W.Body->GetCharacterMovement()->IsMovingOnGround()){Notify(0,TEXT("落地后再拾取。"));return;}
    if(!Bin->Readable(W)){Notify(0,TEXT("目标暂不可取。"));return;}
    double Score=0.;
    const int32 At=AimPiece(*Stand,*Bin,Score);
    if(At<0){Notify(0,TEXT("请重新对准物品。"));return;}
    auto Actual=Stand->ExposedItems[At];Actual.Cell=At;
    if(PreviewSite==Id&&GFrameCounter-PreviewFrame<=2&&!(PreviewItem==Actual))
    {PreviewSite=INDEX_NONE;Notify(0,TEXT("物品已变化，请重新对准。"));return;}
    PreviewSite=INDEX_NONE;
    const auto List=Bin->Shelf(false);
    const auto* Tile=List.Tiles.FindByPredicate([&](const FFogTile& T)
    {return T.Kind==Actual.Kind&&T.State==Actual.State;});
    if(!Tile){Notify(0,TEXT("物品已被取走。"));return;}
    const int32 K=Tile->Kind;
    bool Transferred=false;
    // Only retire the targeted slot during the synchronous inventory refresh.
    // A failed fit or cancelled transfer must leave the display unchanged.
    TGuardValue<int32> Pending(Stand->PickingCell,
        Bin->bLabDisplay?Stand->ExposedItems[At].Cell:INDEX_NONE);
    if(Sighting()&&PocketItem(K))
    {
        // The range lends ammunition to the belt, even without a backpack.
        Transferred=IsBox(K)?StackPacket(Id,EFogItemPlace::Cache,*Tile,EFogItemPlace::Pocket):
            TakeTile(Id,*Tile,nullptr,false,true);
    }
    else if(!W.bHasPack)
    {
        if(!IsGear(K)||SlotOf(K)!=Pack){Notify(0,TEXT("尚未穿背包，可手动摆放。"));return;}
        Transferred=TakeTile(Id,*Tile,nullptr,true,false);
    }
    else if(IsBox(K))Transferred=StackPacket(Id,EFogItemPlace::Cache,*Tile,EFogItemPlace::Pack);
    else
    {
        auto* Bag=W.Body->Pack();
        if(Bag->Kg()+Mass(K)+Tile->State.MassDelta()>Bag->MaxKg+.0001f)
        {Notify(0,TEXT("超过背包负重，请先减重。物品在原地"));return;}
        FFogGrid Free(BagWidth,Bag->Capacity);
        if(!Free.Restore(W.Layout)){Notify(0,TEXT("格位已变，请重开背包再取"));return;}
        if(!Free.Insert(K)){Notify(0,FogFitNote::NoRoom(Free,K));return;}
        Free.Tiles.Last().State=Tile->State;
        Transferred=TakeTile(Id,*Tile,&Free.Tiles.Last(),false,false);
    }
    // A newly equipped pack can spill other supplies and reallocate Caches.
    if(!Transferred)return;
    if(Sighting())LeaveSearch(Id);
    else W.Visited.Add(Id);
    W.Body->MulticastCollect();
    NextHint=0;
}
