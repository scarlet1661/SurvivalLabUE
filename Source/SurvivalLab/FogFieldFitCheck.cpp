#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogPointerCheck.h"
#include "FogService.h"
#include "FogRun.h"
#include "RidgeSession.h"
#include "Kismet/GameplayStatics.h"
#include "Algo/Count.h"

#if !UE_BUILD_SHIPPING
// Continue the paid Service scenario beside its real searched entry case.
// Pointer events are delivered only to the isolated viewport.
namespace FogProbe
{
void FieldFit(ARidgeController& PC,ARidgeHUD& H,AFogRun& Run)
{
    using namespace FogStore;
    if(PC.Elapsed<.20f)return;
    auto& S=Run.R();
    auto& W=Run.Player();
    auto& Outfit=W.Worn;
    const auto& Coat=Outfit.Details[Vest];
    const auto& Active=Outfit.Details[Primary];
    const auto& Spare=Outfit.Details[OtherPrimary];
    const int Scope=LensKind(2),Dot=LensKind(1),Hard=PlateKind(3),Handle=Fitting(Fore,2),Gun=Kind(Primary,3);
    auto* Bin=S.Cache(0);
    auto Check=[&](bool OK,const TCHAR* Description)
    {
        PC.Require(OK,Description);
        if(!OK)
        {
            UE_LOG(LogTemp,Error,TEXT("FIELD_FIT_FAIL stage=%d page=%d gear=%d,%d glass=%d,%d plate=%d,%d bag=%d drag=%d sel=%d,%d,%d service=%d,%d,%d,%d note=%s"),
                PC.Stage,int(PC.Page),Outfit.Rank[Primary],Outfit.Rank[OtherPrimary],Active.Sight,Spare.Sight,
                Coat.Front.Left(),Coat.Back.Left(),W.Layout.Num(),int(H.Dragging()),PC.Choice,PC.BagPick,PC.WearPick,PC.ServicePage,PC.ServicePick,int(PC.bSightPage),int(PC.bOtherService),*PC.ServiceNote);
            PC.EndBench();
        }
        return OK;
    };
    if(!Bin||!W.Body.IsValid()||!W.IsActive()){Check(false,TEXT("live refit context"));return;}
    auto Shot=[&](const TCHAR* Name){PC.TakeFrame(FString(TEXT("refit-"))+Name);};
    auto Pixel=[&](FVector2D P){return FVector2D(H.Left,H.Top)+P*H.Scale;};
    auto Press=[&](FVector2D P,FKey Key=EKeys::LeftMouseButton)
    {
        const auto At=Pixel(P);
        return P.X>=0&&ProbePointer(PC.GetWorld(),At,EProbe::Down,At,Key)&&ProbePointer(PC.GetWorld(),At,EProbe::Up,At,Key);
    };
    auto Button=[&](FKey Key,int Index=INDEX_NONE)
    {
        for(const auto& B:H.Buttons)if(B.Key==Key&&!B.bNav&&!B.bPin&&B.Index==Index)return B.P+B.Size*.5;
        return FVector2D(-100,-100);
    };
    auto Card=[&](int Slot){return Button(EKeys::BackSpace,Slot);};
    auto Item=[&](int K,bool Search,int Wear=INDEX_NONE)
    {
        const auto& Grid=Search?H.SearchBoard:H.Board;
        for(const auto& T:Grid.Tiles)if(T.Kind==K&&(Wear<0||T.State.Wear==Wear))
            return (Search?H.SearchAt:H.BoardAt)+FVector2D(T.Cell%Grid.Width+.43,T.Cell/Grid.Width+.47)*(Search?H.SearchSide:H.CellSide);
        return FVector2D(-100,-100);
    };
    auto Drag=[&](FVector2D A,FVector2D B,bool Release=true)
    {
        if(A.X<0||B.X<0)return false;
        A=Pixel(A);B=Pixel(B);
        return ProbePointer(PC.GetWorld(),A,EProbe::Down,A)&&ProbePointer(PC.GetWorld(),B,EProbe::Move,A)&&
            (!Release||ProbePointer(PC.GetWorld(),B,EProbe::Up,A));
    };
    auto Drop=[&](FVector2D Point)
    {
        const auto B=Pixel(Point);
        return ProbePointer(PC.GetWorld(),B,EProbe::Up,B);
    };
    auto Inspect=[&]()
    {
        const auto& Menu=H.ItemMenu;
        const int Row=Menu.Lines.IndexOfByPredicate([](const auto& L){return L.Op==EFogItemOp::Service&&L.Enabled;});
        return Menu.Open()&&Row>=0&&Press(Menu.At+FVector2D(Menu.Width*.5,Menu.Top()+(Row+.5)*Menu.Step));
    };
    auto Advance=[&](){PC.Advance();};
    FFogSpec WornPlate;WornPlate.Wear=7;
    FFogSpec SecondPlate;SecondPlate.Wear=39;
    switch(PC.Stage)
    {
    case 50:
    {
        if(!Check(PC.Page==EFogPage::Transfer&&PC.SearchId==0&&Run.Near(W)==0&&Outfit.Rank[OtherPrimary]==0&&
            Coat.Front.Left()==29&&Coat.Back.Left()==69&&Active.Sight==0,TEXT("real searched case and a worn vest with two damaged plates")))return;
        Bin->AddExtra(Hard,WornPlate);
        Bin->AddExtra(Dot,{});
        Bin->AddExtra(Scope,{});
        Bin->AddExtra(Handle,{});
        Bin->AddExtra(Hard,SecondPlate);
        FFogSpec Found;Found.Seated=INDEX_NONE;
        if(S.MapId)
        {
            Found.Seated=Rifle(2,2);
            int Packet=Supply(1,1,true);
            if(!Check(Feed(Found.Seated,Found.SeatedLayers,Packet)==1&&Packet==INDEX_NONE,
                TEXT("second district starts with three mixed rounds already in the spare gun")))return;
        }
        Bin->AddExtra(Gun,Found);
        if(!Check(Run.CollectExtra(0,Scope,false)&&Run.CollectExtra(0,Handle,false)&&
            Run.CollectExtra(0,Gun,true)&&Outfit.Rank[OtherPrimary]==3&&W.OtherMagazine==Found.Seated&&
            W.OtherLayers==Found.SeatedLayers&&Spare.Seated==FFogSpec::UnsetWell&&Spare.SeatedLayers==0,
            TEXT("two physical weapons and separate loose parts in world and pack")))return;
        // Re-open the fixture as fresh stock. One plate is in the first
        // cell, an identical type with different wear is still concealed.
        Bin->Placement.Insert(FFogTile(Hard,0,false,WornPlate),0);
        Bin->Shelf(Run.MailAt(0));
        Bin->bSearched=false;
        PC.ViewPage(EFogPage::Field);
        PC.Inject(EKeys::F,true);PC.Inject(EKeys::F,false);
        PC.Advance(85);
        return;
    }
    case 85:
    {
        const auto* Hidden=Bin->Placement.FindByPredicate([&](const auto& T){return T.Kind==Hard&&T.State==SecondPlate;});
        FString Note;
        if(!Check(PC.Page==EFogPage::Transfer&&W.Activity==EFogActivity::Search&&Hidden&&Bin->Conceals(*Hidden)&&
            !FogService::Refit(Run,Vest,0,Hidden,Note,0)&&Coat.Front.Left()==29&&Bin->HasExtra(Hard,SecondPlate),
            TEXT("a still hidden piece cannot be fitted through the visible item of the same type")))return;
        PC.Advance(51);return;
    }
    case 51:
        if(Item(Hard,true,7).X<0&&PC.Elapsed<2.f)return;
        if(Check(Drag(Item(Hard,true,7),Card(Vest),false),TEXT("hold exact revealed plate over vest")))Advance();
        return;
    case 52:
    {
        if(!Check(H.Dragging()&&H.DragPart.State==WornPlate&&Coat.Front.Left()==29,TEXT("hover does not spend or repair a piece")))return;
        FString Note;
        const auto Layout=W.Layout,Placement=Bin->Placement;
        const auto Before=Coat;
        auto* Bag=W.Body->Pack();
        if(!Check(Bag&&FogService::Refit(Run,Vest,0,&H.DragPart,Note,0,true)&&
            W.Layout==Layout&&Coat==Before&&Bin->Placement==Placement&&Bin->HasExtra(Hard,WornPlate),
            TEXT("legal hover leaves the inventory, search placement and vest untouched")))return;
        {
            TGuardValue<float> Limited(Bag->MaxKg,Bag->Kg());
            if(!Check(!FogService::Refit(Run,Vest,0,&H.DragPart,Note,0)&&Note.Contains(TEXT("超重"))&&
                W.Layout==Layout&&Coat==Before&&Bin->Placement==Placement&&Bin->HasExtra(Hard,WornPlate),
                TEXT("no spare mass for a replaced plate leaves both owners intact")))return;
        }
        Shot(TEXT("01-over-vest"));Advance();return;
    }
    case 53:
        if(Check(Drop(Card(Vest)),TEXT("release case plate over player vest")))Advance();
        return;
    case 54:
    {
        auto After=Outfit,Control=Outfit;Control.Details[Vest].Front={};
        const auto A=Impact(After,EFogZone::Front,0,1),B=Impact(Control,EFogZone::Front,0,1);
        if(!Check(W.Activity==EFogActivity::Search&&Coat.Front.Rank==3&&Coat.Front.Wear==7&&Coat.Back.Left()==69&&Bin->HasExtra(Hard,SecondPlate)&&
            !Bin->HasExtra(Hard,WornPlate)&&FindPiece(W.Layout,Plates,BestPiece(W.Layout,Plates))>=0&&
            A.Damage<B.Damage&&After.Details[Vest].Front.Left()<113&&After.Details[Vest].Back==Coat.Back,
            TEXT("case drop preserves exact wear, returns old plate, reduces front hit and leaves back unchanged")))return;
        PC.Advance(86);return;
    }
    case 86:
        if(!Bin->bSearched&&PC.Elapsed<6.f)return;
        if(Check(Bin->bSearched&&Bin->HasExtra(Hard,SecondPlate)&&!Bin->HasExtra(Hard,WornPlate)&&
            Drag(Item(Dot,true),Card(Outfit.PrimaryAt(1))),TEXT("drag discovered optic directly to right-hand primary card")))PC.Advance(55);
        return;
    case 55:
        if(!Check(!Active.Sight&&Spare.Sight==1&&!Bin->StockCount(Dot)&&!W.Spares.Contains(Dot)&&
            W.Charge==12&&W.LoadedType==2,TEXT("only weapon 02 changed and all ammunition was preserved")))return;
        Shot(TEXT("02-crate"));PC.Advance(83);return;
    case 83:
        PC.ViewPage(EFogPage::Inventory);PC.Advance(56);return;
    case 56:
        if(Check(Drag(Item(Scope,false),Card(Vest)),TEXT("try an optic over a vest")))Advance();
        return;
    case 57:
        if(!Check(!Active.Sight&&Coat.Front.Left()==113&&W.Spares.Contains(Scope)&&
            Drag(Item(Scope,false),Card(Outfit.PrimaryAt(0)),false),TEXT("reject wrong family then hold optic over 01")))return;
        Advance();return;
    case 58:
        if(!Check(H.Dragging()&&H.DragPart.Kind==Scope&&!Active.Sight,TEXT("weapon hover retains item in pack")))return;
        Shot(TEXT("03-over-gun"));Advance();return;
    case 59:
        if(Check(Drop(Card(Outfit.PrimaryAt(0))),TEXT("release bag optic over weapon 01")))Advance();
        return;
    case 60:
        if(Check(Active.Sight==2&&Spare.Sight==1&&!W.Spares.Contains(Scope)&&((W.Body->WornCode>>26)&3)==2&&
            Drag(Item(Handle,false),Card(Outfit.PrimaryAt(0))),TEXT("magnified optic updates model, now drop a foregrip")))Advance();
        return;
    case 61:
        if(!Check(Active.Guard==2&&Active.Mod==2&&Active.Sight==2&&Spare.Guard==0&&W.Body->bFrontGrip&&
            !W.Spares.Contains(Handle)&&Press(Card(Vest),EKeys::RightMouseButton),
            TEXT("foregrip changes actual hand pose, right-click worn vest")))return;
        Advance();return;
    case 62:
        if(!Check(H.ItemMenu.Open()&&H.ItemMenu.Index==Vest,TEXT("right-click selects precise worn armor")))return;
        Shot(TEXT("04-menu"));Advance();return;
    case 63:
        if(Check(Inspect(),TEXT("open fitted plates through context menu")))Advance();
        return;
    case 64:
        if(!Check(PC.Page==EFogPage::Service&&PC.ServicePage==0&&!UGameplayStatics::IsGamePaused(&PC)&&
            Press(Button(EKeys::G)),TEXT("select rear plate in live inspection")))return;
        Advance();return;
    case 65:
        if(!Check(PC.bRearPlate&&Coat.Back.Left()==69,TEXT("correct rear socket selected")))return;
        Shot(TEXT("05-armor"));Advance();return;
    case 66:
        if(Check(Press(Button(EKeys::Y)),TEXT("click field plate reversal")))Advance();
        return;
    case 67:
        if(!Check(Coat.Front.Left()==69&&Coat.Back.Left()==113&&!PC.bRearPlate&&Coat.Wear==8&&
            !W.Spares.Contains(Hard),TEXT("vest reversal follows selected physical plate and preserves both durabilities")))return;
        Shot(TEXT("06-reversed"));Advance();return;
    case 68:
        if(Check(Press(Button(EKeys::X)),TEXT("remove selected front insert into backpack")))Advance();
        return;
    case 69:
        if(!Check(!Coat.Front.Rank&&Coat.Back.Left()==113&&W.Spares.Contains(PlateKind(2))&&Press(Button(EKeys::Y)),
            TEXT("vacant front receives rear plate with no temporary cargo")))return;
        Advance();return;
    case 70:
        if(!Check(!Coat.Back.Rank&&Coat.Front.Left()==113&&!PC.bRearPlate,TEXT("single insert moved and retained exact wear")))return;
        PC.ServiceKey(EKeys::Tab);Advance();return;
    case 71:
        if(Check(Drag(Item(PlateKind(2),false,11),Card(Vest)),TEXT("drop bag insert onto partially loaded vest")))Advance();
        return;
    case 72:
        if(!Check(Coat.Front.Left()==113&&Coat.Back.Left()==69&&!W.Spares.Contains(PlateKind(2))&&
            Press(Card(Primary),EKeys::RightMouseButton),TEXT("automatic rear assignment does not replace existing front")))return;
        Advance();return;
    case 73:
        if(Check(Inspect(),TEXT("right-click installed rifle for field modification")))Advance();
        return;
    case 74:
        if(!Check(PC.Page==EFogPage::Service&&PC.ServicePage==2&&!PC.bOtherService&&PC.ServiceKey(EKeys::D),
            TEXT("inspect the actual active rifle and its optics")))return;
        Advance();return;
    case 75:
        PC.ServiceKey(EKeys::Tab);PC.ViewPage(EFogPage::Field);
        if(!Check(Run.SelectPrimary(false),TEXT("begin timed real weapon switch")))return;
        Advance();return;
    case 76:
        if(PC.Elapsed<.8f)return;
        if(!Check(Outfit.bSecondActive&&Active.Sight==1&&Spare.Sight==2&&Outfit.PrimaryAt(0)==OtherPrimary&&
            ((W.Body->WornCode>>26)&3)==1&&!W.Body->bFrontGrip&&W.MountedSupply(Primary)==(S.MapId?Rifle(1,3):INDEX_NONE)&&
            W.LoadedLayers==(S.MapId?1:0)&&W.OtherMagazine==Rifle(2,12),TEXT("physical cards survive active weapon switch")))return;
        Bin->AddExtra(Fitting(Palm,1),{});
        if(!Check(Run.Near(W)==0&&Run.CollectExtra(0,Fitting(Palm,1),false),TEXT("pick up grip after switch")))return;
        PC.ViewPage(EFogPage::Inventory);Advance();return;
    case 77:
        if(Check(Drag(Item(Fitting(Palm,1),false),Card(Outfit.PrimaryAt(0))),TEXT("fit physical 01 while 02 is held")))Advance();
        return;
    case 78:
    {
        if(!Check(Active.Grip==0&&Spare.Grip==1&&Active.Sight==1&&Spare.Sight==2&&
            !W.Spares.Contains(Fitting(Palm,1))&&Run.SelectPrimary(true)&&Active.Grip==1&&
            Active.Guard==2&&Active.Sight==2&&W.Charge==12&&W.LoadedType==2&&W.Body->bFrontGrip,
            TEXT("both modified weapons retain their parts and original magazines across switches")))return;
        FString Note;
        // Test every attachment class against the same authoritative field
        // logic, then put the two temporary fixtures back in their case.
        for(int Socket:{Tail,FrontEnd})
        {
            const int K=Fitting(Socket,1);
            Bin->AddExtra(K,{});
            const auto Cells=Bin->SeenShelf(Run.MailAt(0));
            const auto* Pick=Cells.Tiles.FindByPredicate([K](const auto& T){return T.Kind==K;});
            if(!Check(Pick&&FogService::Refit(Run,OtherPrimary,Socket,Pick,Note,0)&&
                Spare.Part(Socket)==1&&!Bin->HasExtra(K,{})&&!FogService::Refit(Run,OtherPrimary,Socket,Pick,Note,0)&&
                FogService::Refit(Run,OtherPrimary,Socket,nullptr,Note)&&!Spare.Part(Socket)&&
                Run.ReleaseExtra(K,0,INDEX_NONE,FindPiece(W.Layout,K,{})),
                TEXT("stock or muzzle from cache installs once, stale repeat refused and removal returns one copy")))return;
        }
        PC.Advance(84);return;
    }
    case 84:
    {
        // Read the button rebuilt after the active weapon swap.
        if(!Check(Press(Card(Outfit.PrimaryAt(0)),EKeys::RightMouseButton),TEXT("inspect reselected weapon 01")))return;
        PC.Advance(79);return;
    }
    case 79:
        if(Check(H.ItemMenu.Index==Primary&&Inspect(),TEXT("reopen modified gun using its card")))Advance();
        return;
    case 80:
        if(Check(PC.Page==EFogPage::Service&&PC.ServicePage==2&&PC.ServiceKey(EKeys::D)&&
            PC.bSightPage&&PC.ServicePick==2,TEXT("inspector opens on actual mounted glass")))Advance();
        return;
    case 81:
        Shot(TEXT("08-final-gun"));Advance();return;
    case 82:
        PC.ServiceKey(EKeys::Tab);PC.ViewPage(EFogPage::Field);
        if(Check(Coat.Front.Left()==113&&Coat.Back.Left()==69&&Active.Sight==2&&Spare.Sight==1&&
            W.Layout.ContainsByPredicate([](const auto& T){return T.Kind==Plates&&T.State.Wear==11;})&&
            Bin->HasExtra(Hard,SecondPlate),TEXT("field fitting complete with every physical instance accounted for")))
            PC.Advance(45);
        return;
    default:Check(false,TEXT("unexpected phase in fitted gear test"));return;
    }
}
}
#endif
