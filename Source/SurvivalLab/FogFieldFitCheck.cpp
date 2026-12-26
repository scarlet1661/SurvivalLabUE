#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "FogPointerCheck.h"
#include "FogService.h"
#include "FogRun.h"
#include "RidgeSession.h"
#include "Kismet/GameplayStatics.h"
#include "Algo/Count.h"
#include "RidgeGloveCheck.h"
#include "RidgePropShell.h"

#if !UE_BUILD_SHIPPING
// Continue the paid Service scenario beside its real searched entry case.
// Pointer events are delivered only to the isolated viewport.
namespace FogProbe
{
#if WITH_EDITOR
// Test the posed support glove against the actual pistol / carried magazine
// in centimetres. A socket-only test also passes with fingers inside the grip.
static bool SupportFit(ARidgeCharacter* Ch,bool Transfer,const TCHAR* Stage,FString& Report)
{
    auto* Body=Ch->GetMesh();
    auto* Prop=Transfer?Ch->HandMagazine.Get():Ch->SideFrame.Get();
    TArray<FVector3f> Skin;
    TArray<int8> Parts;
    const bool Left=Ch->Pose.HandSide>0.f;
    if(!Prop||!Prop->IsVisible()||!RidgeTest::GloveSurface(Body,Left,Skin,Parts))return false;
    auto Frame=Prop->GetComponentTransform();
    const RidgeTest::FPropShell Shell(Prop,NAME_None,Frame.GetScale3D());
    if(Shell.Faces.IsEmpty())return false;
    Frame.SetScale3D(FVector::OneVector);
    const auto Local=Body->GetComponentTransform().GetRelativeTransform(Frame);
    TArray<FVector> Vertices;
    Vertices.SetNumUninitialized(Skin.Num());
    for(int J=0;J<Skin.Num();++J)if(Parts[J]>=0)Vertices[J]=Local.TransformPosition(FVector(Skin[J]));
    TArray<RidgeTest::FPropShell::FFacet> Other;
    if(!Transfer)
    {
        const auto& Data=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0];
        TArray<uint32> Indices;
        Data.MultiSizeIndexContainer.GetIndexBuffer(Indices);
        for(int I=2;I<Indices.Num();I+=3)
        {
            const auto A=Indices[I-2],B=Indices[I-1],C=Indices[I];
            if(!Parts.IsValidIndex(A)||!Parts.IsValidIndex(B)||!Parts.IsValidIndex(C))return false;
            if(Parts[A]<6||Parts[B]<6||Parts[C]<6)continue;
            const auto U=Vertices[B]-Vertices[A],V=Vertices[C]-Vertices[A];
            if(FVector::CrossProduct(U,V).SizeSquared()>1.e-12)
                Other.Add({Vertices[A],U,V,FBox(ForceInit)+Vertices[A]+Vertices[B]+Vertices[C]});
        }
        if(Other.IsEmpty())return false;
    }
    double Gap[]={2.,2.,2.,2.,2.,2.};
    double Depth=0.;
    int Seen=0,Deep=-1;
    for(int J=0;J<Parts.Num();++J)
    {
        const int D=Parts[J];
        if(D<0||D>=6)continue;
        Seen|=1<<D;
        const auto& X=Vertices[J];
        const double Inside=Shell.Inset(X);
        if(Inside>Depth){Depth=Inside;Deep=D;}
        if(Shell.Bounds.ComputeSquaredDistanceToPoint(X)<Gap[D]*Gap[D])
            Gap[D]=Shell.Nearest(Shell.Faces,X,Gap[D]);
        if(!Transfer)Gap[D]=Shell.Nearest(Other,X,Gap[D]);
    }
    int Fingers=0;
    for(int D=2;D<6;++D)Fingers+=Gap[D]<.30;
    Report=FString::Printf(TEXT("support %s %s palm=%.3f thumb=%.3f wrap=%d inset=%.3f part=%d digits=%.3f,%.3f,%.3f,%.3f"),
        Stage,Left?TEXT("L"):TEXT("R"),Gap[0],Gap[1],Fingers,Depth,Deep,Gap[2],Gap[3],Gap[4],Gap[5]);
    return Seen==63&&Gap[0]<.30&&Gap[1]<.30&&Fingers>=2&&Depth<.35;
}
#endif

// Use only viewport pointer events for the post-evacuation locker round trip.
void SidearmLocker(ARidgeController& PC,ARidgeHUD& H)
{
    using namespace FogStore;
    if(PC.Elapsed<.29f)return;
    auto* V=PC.Voyage();
    const auto& Fit=V->Selected;
    auto Check=[&](bool Result,const TCHAR* Name)
    {
        PC.Require(Result,Name);
        if(!Result){UE_LOG(LogTemp,Error,TEXT("SIDE_LOCKER_FAIL step=%d panel=%d row=%d report=%s"),PC.Stage,
            int(PC.Page),PC.Choice,*V->Report);PC.EndBench();}
        return Result;
    };
    const auto& M=H.ItemMenu;
    auto Pixel=[&](FVector2D P){return FVector2D(H.Left,H.Top)+P*H.Scale;};
    auto Press=[&](FVector2D P,FKey Key=EKeys::LeftMouseButton)
    {
        const auto At=Pixel(P);
        return P.X>=0&&ProbePointer(PC.GetWorld(),At,EProbe::Down,At,Key)&&ProbePointer(PC.GetWorld(),At,EProbe::Up,At,Key);
    };
    FVector2D Card(-1.,-1.);
    double RigBottom=-1.,PistolTop=-1.;
    for(const auto& B:H.Buttons)if(B.Key==EKeys::F9&&!B.bNav&&!B.bPin&&B.P.X<H.BoardAt.X)
    {
        if(B.Index==SideSlot){Card=B.P+B.Size*.5;PistolTop=B.P.Y;}
        if(B.Index==Rig)RigBottom=B.P.Y+B.Size.Y;
    }
    if(PC.Stage==120)
    {
        if(PC.Elapsed<.68f)return;
        if(!Check(RigBottom>0&&PistolTop>RigBottom,TEXT("belt card has a distinct hit area below the rig")))return;
        if(!Check(PC.Page==EFogPage::Loadout&&Fit.Rank[SideSlot]>0&&Card.X>0&&H.SidePin.X>0&&
            Press(Card),TEXT("left click the physical sidearm card beside the locker")))return;
        PC.Advance();return;
    }
    if(PC.Stage==121)
    {
        if(!Check(PC.Choice==SideSlot&&Fit.Attached(SideSlot)==Supply(2,2),TEXT("belt selection opens the short weapon, not the safe")))return;
        PC.TakeFrame(TEXT("refit-16-locker"));PC.Advance();return;
    }
    if(PC.Stage==122)
    {
        if(Check(Press(Card,EKeys::RightMouseButton),TEXT("worn pistol in the locker responds to right click")))PC.Advance();
        return;
    }
    if(PC.Stage==123)
    {
        const int I=M.Lines.IndexOfByPredicate([](const auto& L){return L.Op==EFogItemOp::Unseat&&L.Enabled;});
        if(Check(M.Open()&&I>=0&&Press(M.At+FVector2D(M.Width*.55,M.Top()+(I+.5)*M.Step)),
            TEXT("unseat pistol from its base context menu")))PC.Advance();
        return;
    }
    if(PC.Stage==124)
    {
        const auto* Loose=H.Board.Tiles.FindByPredicate([](const auto& T){return T.Kind==Supply(2,2);});
        if(!Check(Loose&&Fit.Details[SideSlot].Plain()&&Card.X>0,TEXT("the unseated pistol mag occupies one visible locker cell")))return;
        const auto A=Pixel(H.BoardAt+FVector2D(Loose->Cell%H.Board.Width+.44,Loose->Cell/H.Board.Width+.48)*H.CellSide);
        const auto B=Pixel(Card);
        if(Check(ProbePointer(PC.GetWorld(),A,EProbe::Down,A)&&ProbePointer(PC.GetWorld(),B,EProbe::Move,A)&&
            ProbePointer(PC.GetWorld(),B,EProbe::Up,A),TEXT("drag short magazine to actual holster card")))PC.Advance();
        return;
    }
    if(!Check(PC.Stage==125&&Fit.Attached(SideSlot)==Supply(2,2)&&
        !H.Board.Tiles.ContainsByPredicate([](const auto& T){return T.Kind==Supply(2,2);})&&V->FitReady(),
        TEXT("the dragged magazine is installed once in the worn pistol")))return;
    V->bLoaded=false;V->Load();
    if(!Check(!V->bWriteBlocked&&Fit.Attached(SideSlot)==Supply(2,2)&&V->FitReady(),TEXT("base drag survives readback")))return;
    const bool Basin=FParse::Param(FCommandLine::Get(),TEXT("RidgeKitBasin"));
    if(!Check(V->Choose(OtherPrimary,0)&&V->Choose(Primary,0)&&!Fit.Rank[Primary]&&!Fit.Rank[OtherPrimary]&&
        Fit.Attached(SideSlot)==Supply(2,2)&&V->FitReady(),TEXT("both rifles can be left in the locker for a sidearm-only deployment")))return;
    V->Contract=-1;V->bPractice=false;V->MapId=int(Basin);V->Kit=0;V->Level=0;V->Module=-1;
    PC.SyncFitting();
    PC.BenchTaps.Add(EKeys::E);PC.BenchTaps.Add(EKeys::Enter);PC.Advance(130);
}

void FieldFit(ARidgeController& PC,ARidgeHUD& H,AFogRun& Run)
{
    using namespace FogStore;
    const bool Filming=(PC.Stage==117||(PC.Stage>=120&&PC.Stage<=124))&&FParse::Param(FCommandLine::Get(),TEXT("RidgePistolClip"));
    if(Filming)PC.TakeFrame(FString::Printf(TEXT("short-pass-%03d"),PC.Subtest++));
    if(PC.Stage==120&&Run.Player().Body.IsValid())
    {
        auto* Ch=Run.Player().Body.Get();
        const FVector Local=Ch->GetActorTransform().InverseTransformPosition(Ch->SignalPoint());
        PC.MaxZ=FMath::Max(PC.MaxZ,float(FVector::Dist(Local,PC.ProbeOrigin)));
        PC.ProbeOrigin=Local;
        ++PC.SamplePatches;
        if(!PC.bObserved&&PC.Elapsed>=.24f)
        {
            PC.bObserved=true;
            const int Sent=Run.R().Sent;
            PC.Require(Ch->Pose.PassingPistol()&&!Run.Pulse(0)&&!Run.Pulse(0,true)&&Run.R().Sent==Sent&&!Run.ExchangeSideMag(),
                TEXT("pistol handoff blocks fire and a second operation on the well"));
            if(!Filming)PC.TakeFrame(TEXT("refit-16-between"));
        }
    }
    if(PC.Elapsed<.20f)return;
    auto ProbeGrip=[&](bool Magazine,const TCHAR* Stage)
    {
#if WITH_EDITOR
        FString Report=FString::Printf(TEXT("support %s missing glove or surface"),Stage);
        const bool OK=SupportFit(Run.Player().Body.Get(),Magazine,Stage,Report);
        PC.Require(OK,*Report);
        if(!OK)PC.EndBench();
        return OK;
#else
        return true;
#endif
    };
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
    auto Shot=[&](const TCHAR* Name){if(!Filming)PC.TakeFrame(FString(TEXT("refit-"))+Name);};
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
    auto Tap=[&](FKey Key){PC.Inject(Key,true);PC.Inject(Key,false);};
    FFogSpec WornPlate;WornPlate.Wear=7;
    FFogSpec SecondPlate;SecondPlate.Wear=39;
    // Each branch below owns an isolated test slot, never the live character.
    const bool Exact=FParse::Param(FCommandLine::Get(),TEXT("RidgeExactBench"));
    const int SpareVest=Kind(Vest,2);
    auto Again=[&](FVector2D Pt)
    {
        H.LastRifleClick=-10.;
        if(!Press(Pt))return false;
        const auto P=Pixel(Pt);
        return ProbePointer(PC.GetWorld(),P,EProbe::DoubleDown,P)&&ProbePointer(PC.GetWorld(),P,EProbe::Up,P);
    };
    const bool IndexTest=Exact&&FParse::Param(FCommandLine::Get(),TEXT("RidgeFieldIndex"));
    #include "FogFieldIndexCheck.inl"
    if(Exact&&PC.Stage>=140)
    {
        const int Slot=FFogGunTarget::Glass;
        const int Mixed=Supply(1,7,false,30);
        auto Find=[&](int K){return W.Layout.FindByPredicate([&](const FFogTile& T){return T.Kind==K;});};
        const auto* RifleTile=Find(Gun);
        const auto* VestTile=Find(SpareVest);
        if(PC.Stage==163)
        {
            if(Check(Outfit.bSecondActive&&Active.Sight==1&&Spare.Sight==2&&PC.WearPick==Primary,
                TEXT("explicit switch changes to the intended card without changing either sight")))PC.EndBench();
            return;
        }
        if(!Check(RifleTile&&VestTile&&Active.Sight==2&&Spare.Sight==1&&Coat.Front.Left()==113&&Coat.Back.Left()==69,
            TEXT("pack work never touches active rifle, slung twin or worn inserts")))return;
        switch(PC.Stage)
        {
        case 140:
            if(!Check(PC.Page==EFogPage::Inventory&&H.Board.Tiles==W.Layout&&Again(Item(Gun,false)),TEXT("double click the loose rifle, not its worn twin")))return;
            break;
        case 141:
            if(!Check(PC.GunOpen()&&PC.GunTarget.Piece==*RifleTile&&PC.GunTarget.bInPack&&PC.GunTarget.Order==37&&
                PC.GunStock.IsEmpty()&&Press(Button(EKeys::F8,Slot)),TEXT("real mixed well and empty local stocks, click glass")))return;
            break;
        case 142:
            if(!Check(PC.GunSocket==Slot&&PC.GunStock.Num()==1&&PC.GunStock[0].Kind==Dot&&Press(Button(EKeys::F9,0)),
                TEXT("only compatible bag sight offered")))return;
            break;
        case 143:
            if(!Check(PC.GunChoice==0&&!RifleTile->State.Sight&&Find(Dot),TEXT("bag preview not applied yet")))return;
            Shot(TEXT("bag-trial"));break;
        case 144:
            if(!Check(Press(Button(EKeys::Enter)),TEXT("fit bag sight from actual button")))return;
            break;
        case 145:
            if(!Check(RifleTile->State.Sight==1&&!Find(Dot)&&PC.GunTarget.Piece==*RifleTile&&Press(Button(EKeys::F8,FFogGunTarget::Well)),
                TEXT("sight on correct physical rifle, choose well")))return;
            break;
        case 146:
        {
            auto* Bag=W.Body->Pack();
            FFogGrid FilledGrid(BagWidth,Bag->Capacity);
            if(!Check(FilledGrid.Restore(W.Layout),TEXT("build full bag from current load")))return;
            auto Extra=W.Spares;
            while(FilledGrid.Insert(Dot))Extra.Add(Dot);
            TGuardValue<TArray<FFogTile>> LimitCells(W.Layout,FilledGrid.Tiles);
            TGuardValue<TArray<int32>> LimitStock(W.Spares,Extra);
            auto Target=PC.GunTarget;
            FString Reason;
            if(!Check(!FogService::RefitPack(Run,Target,FFogGunTarget::Well,nullptr,Reason)&&Reason.Contains(TEXT("空间不足"))&&
                W.Layout==FilledGrid.Tiles&&W.Spares==Extra&&Target==PC.GunTarget,TEXT("no space, full pack and exact magazine unchanged")))return;
            break;
        }
        case 147:
            if(!Check(Press(Button(EKeys::Delete)),TEXT("unseat the magazine into the pack")))return;
            break;
        case 148:
            if(!Check(RifleTile->State.Seated==INDEX_NONE&&Find(Mixed)&&Find(Mixed)->State.Layers==37&&Press(Button(EKeys::Escape)),
                TEXT("unloaded magazine retains exact count and order")))return;
            break;
        case 149:
            if(!Check(PC.Page==EFogPage::Inventory&&PC.BagPick==W.Layout.IndexOfByKey(*RifleTile)&&
                Drag(Item(Mixed,false),Item(Gun,false)),TEXT("return to actual rifle, drag mixed magazine onto it")))return;
            break;
        case 150:
            if(!Check(RifleTile->State.Seated==Mixed&&RifleTile->State.SeatedLayers==37&&!Find(Mixed)&&
                Press(Item(SpareVest,false),EKeys::RightMouseButton),TEXT("magazine reseated exactly, open loose vest context")))return;
            break;
        case 151:
            if(!Check(Inspect(),TEXT("inspect vest in bag through its context menu")))return;
            break;
        case 152:
        {
            const auto Options=W.Layout.FilterByPredicate([](const auto& T){return IsPlate(T.Kind);});
            const int Candidate=PC.GunStock.IndexOfByPredicate([&](const auto& T){return T.Kind==Hard&&T.State==WornPlate;});
            if(!Check(PC.GunOpen()&&PC.GunTarget.Carrier()&&PC.GunTarget.Piece==*VestTile&&PC.GunSocket==1&&
                PC.GunStock.Num()==Options.Num()&&Options.Num()>0&&
                !PC.GunStock.ContainsByPredicate([&](const auto& T){return !Options.Contains(T);})&&
                !Options.ContainsByPredicate([&](const auto& T){return !PC.GunStock.Contains(T);})&&
                Candidate>=0&&Press(Button(EKeys::F9,Candidate)),*FString::Printf(TEXT("empty rear; every carried plate only, stock %d expected %d candidate %d slot %d"),
                PC.GunStock.Num(),Options.Num(),Candidate,PC.GunSocket)))return;
            break;
        }
        case 153:
            if(!Check(PC.GunStock.IsValidIndex(PC.GunChoice)&&PC.GunStock[PC.GunChoice].Kind==Hard&&
                PC.GunStock[PC.GunChoice].State==WornPlate&&!VestTile->State.Back.Rank,
                TEXT("preview selected worn insert without applying")))return;
            Shot(TEXT("bag-plate"));break;
        case 154:
            if(!Check(PC.GunInput(EKeys::Escape)&&PC.GunOpen()&&Press(Button(EKeys::Escape)),TEXT("cancel and return to original bag tile")))return;
            break;
        case 155:
            if(!Check(PC.Page==EFogPage::Inventory&&PC.BagPick==W.Layout.IndexOfByKey(*VestTile)&&!VestTile->State.Back.Rank&&
                Drag(Item(Hard,false,7),Item(SpareVest,false)),TEXT("drag insert onto unequipped armor")))return;
            break;
        case 156:
            if(!Check(VestTile->State.Front.Left()==41&&VestTile->State.Back.Left()==113&&Again(Card(OtherPrimary)),
                TEXT("unequipped plate installed with wear intact, double click slung rifle")))return;
            break;
        case 157:
            if(!Check(PC.Page==EFogPage::Service&&!PC.GunOpen()&&PC.bOtherService&&PC.ServicePage==2&&PC.ServiceKey(EKeys::Escape),
                TEXT("slung rifle service follows exact mount")))return;
            break;
        case 158:
            if(!Check(PC.WearPick==OtherPrimary&&Again(Card(Vest)),TEXT("focus returns to sling, double click worn vest without removing it")))return;
            break;
        case 159:
            if(!Check(PC.Page==EFogPage::Service&&PC.ServicePage==0&&!PC.GunOpen()&&Coat.Front.Left()==113&&Active.Sight==2&&
                PC.ServiceKey(EKeys::Escape),TEXT("original equipped vest opened after editing both loose pieces")))return;
            break;
        case 160:
            if(!Check(PC.WearPick==Vest&&Press(Item(Gun,false)),TEXT("escape returns to the worn vest, single select loose rifle")))return;
            break;
        case 161:
            if(!Check(PC.ServiceKey(EKeys::L)&&PC.GunOpen()&&PC.GunTarget.Piece==*RifleTile&&PC.GunInput(EKeys::Escape),
                TEXT("L shortcut lands on the same rifle and comes back")))return;
            break;
        case 162:
            for(const auto& B:H.Buttons)if(B.Key==EKeys::BackSpace&&B.Index==OtherPrimary&&!B.bPin)
            {
                if(Check(Press(B.P+FVector2D(B.Size.X-30,17)),TEXT("single press on labelled switch corner")))Advance();
                return;
            }
            Check(false,TEXT("missing slung card switch"));return;
        default:Check(false,TEXT("unexpected exact trial step"));return;
        }
        Advance();return;
    }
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
        if(IndexTest)
        {
            // Simulate a stale popup with an item outside the visible prefix.
            H.ItemMenu={};H.ItemMenu.Place=EFogItemPlace::Cache;H.ItemMenu.Container=PC.SearchId;H.ItemMenu.Tile=*Hidden;
            if(!Check(H.IndexKey(&PC,EKeys::F2)&&H.IndexItem<0&&!H.ItemMenu.Open()&&Bin->Conceals(*Hidden)&&
                !Bin->bSearched&&W.Activity==EFogActivity::Search,TEXT("stale guide cannot reveal hidden duplicate or advance search")))return;
        }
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
        if(Exact)
        {
            PC.ServiceKey(EKeys::Tab);
            Outfit.Rank[Pack]=3;
            W.Body->Pack()->Capacity=PackSize(3);W.Body->Pack()->MaxKg=LoadKg(3);
            FFogGrid Grid(BagWidth,W.Body->Pack()->Capacity);
            const auto Issued=W.Layout;
            auto Add=[&](int K,const FFogSpec& Data)
            {
                if(!Grid.Insert(K))return false;
                W.Spares.Add(K);
                Grid.Tiles.Last().State=Data;
                return true;
            };
            FFogSpec ExtraGun;ExtraGun.Seated=Supply(1,7,false,30);ExtraGun.SeatedLayers=37;
            FFogSpec ExtraVest;ExtraVest.Front.Rank=2;ExtraVest.Front.Wear=39;
            if(!Check(Add(Gun,ExtraGun)&&(IndexTest?Add(Hard,SecondPlate):Add(SpareVest,ExtraVest))&&Add(Hard,WornPlate)&&Add(Dot,{}),
                *FString::Printf(TEXT("matching spare gun, protection and lens in live backpack, capacity %d"),Grid.Capacity)))return;
            for(const auto& T:Issued)
            {
                if(!Check(Grid.Insert(T.Kind),TEXT("preserve all issued stock while staging large items first")))return;
                Grid.Tiles.Last().State=T.State;
            }
            if(IndexTest)
            {
                if(!Check(Add(HeavyEmpty+6,{})&&Add(CareBrace,{})&&Add(HeavyPacket+8,{})&&
                    Grid.Insert(FogStore::Echo),*FString::Printf(TEXT("fit additional items after all plates (%d/30)"),Grid.Used())))return;
                W.bEcho=true;
            }
            W.Layout=Grid.Tiles;Run.ApplyCargo(W);
            PC.Advance(IndexTest?700:140);return;
        }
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
            PC.Advance(FParse::Param(FCommandLine::Get(),TEXT("RidgePistolFit"))?90:45);
        return;
    case 90:
    {
        // The tested impacts already happened. Keep nearby pilots from adding
        // unplanned plate wear during the longer magazine / persistence test.
        for(auto& Other:S.Runners)if(Other.Id)
        {
            if(auto* Pilot=Other.Pilot.Get()){Pilot->StopRace();Pilot->SetActorTickEnabled(false);}
            Other.NextPlan=Other.NextSignal=1.e5f;
        }
        const int PistolId=Sidearms+int(S.MapId!=0);
        FFogSpec Bad;Bad.Seated=RifleFull;
        if(!Check(!Bad.Valid(PistolId)&&!Outfit.Rank[SideSlot]&&!W.Body->bSideOut,
            TEXT("legacy empty holster never accepts a rifle magazine")))return;
        Bin->AddExtra(PistolId,{});
        Bin->Shelf(Run.MailAt(0));
        PC.ViewPage(EFogPage::Transfer);
        Advance();return;
    }
    case 91:
        if(Check(Drag(Item(Sidearms+int(S.MapId!=0),true),Card(SideSlot)),TEXT("drag individual sidearm from case to holster")))Advance();
        return;
    case 92:
    {
        auto* Ch=W.Body.Get();
        if(!Check(Outfit.Rank[SideSlot]==1+int(S.MapId!=0)&&Ch->Pose.Pistol==Outfit.Rank[SideSlot]&&
            Ch->HipBelt&&Ch->HipShell&&Ch->SideFrame&&Ch->SideFrame->IsVisible()&&
            Ch->SideFrame->GetAttachSocketName()==TEXT("Pelvis")&&Ch->HipShell->IsVisible()&&
            !Bin->StockCount(Sidearms+int(S.MapId!=0))&&Outfit.Rank[Primary]==1&&Outfit.Rank[OtherPrimary]==3,
            TEXT("worn sidearm occupies only the pelvis socket beside two intact rifles")))return;
        Shot(TEXT("09-holster-transfer"));
        PC.Advance(110);return;
    }
    case 110:
    {
        // Build a short mixed stack, moving any prior spare mags into this case.
        for(int I=Outfit.Pouches.Num()-1;I>=0;--I)
        {
            Bin->AddExtra(Outfit.Pouches[I],FFogSpec::Magazine(Outfit.LayersAt(I)));
            Outfit.RemovePocket(I);
        }
        int Shell=Supply(2,2),Packet=Supply(1,1,true);
        int64 Layers=0;
        if(!Check(Feed(Shell,Layers,Packet)==1&&Outfit.PutPocket(Shell,INDEX_NONE,Layers)&&
            Outfit.PocketGrid().Tiles.Num()==1,TEXT("a three-round mixed spare fits the real quick slot")))return;
        Run.ApplyCargo(W);
        PC.ViewPage(EFogPage::Inventory);PC.Advance(93);return;
    }
    case 93:
        if(PC.Elapsed<.54f)return;
        if(!Check(W.Body->HipBelt&&W.Body->HipShell&&H.StandLayers.Num()==Slots+2&&H.StandLayers[Slots]&&H.StandLayers[Slots+1]&&
            H.StandLayers[Slots]->GetSkeletalMeshAsset()==W.Body->HipBelt->GetSkeletalMeshAsset()&&
            H.StandLayers[Slots+1]->GetSkeletalMeshAsset()==W.Body->HipShell->GetSkeletalMeshAsset()&&
            H.SidePin.X>0&&H.SidePin.Y>0,TEXT("inventory projects the real belt and hip shell as separate skinned layers")))return;
        Shot(TEXT("10-holster-kit"));PC.Advance(111);return;
    case 111:
        PC.ViewPage(EFogPage::Field);PC.Advance(94);return;
    case 94:
        Tap(EKeys::Nine);Advance();return;
    case 95:
        if(PC.Elapsed<.94f)return;
        if(!Check(W.Body->bSideOut,TEXT("mapped sidearm key takes the pistol without changing primary cards")))return;
        if(!Check(W.Body->Pose.SideDraw>.99f&&W.Body->SideFrame->GetAttachSocketName()==TEXT("Hand_R")&&
            !W.Body->SideBase->IsVisible()&&!Run.Pulse(0),TEXT("empty pistol moved to the actual hand and cannot fire")))return;
        if(!ProbeGrip(false,TEXT("11-drawn-empty")))return;
        Shot(TEXT("11-drawn-empty"));Tap(EKeys::R);Advance();return;
    case 96:
        if(!Check(W.Body->Pose.PistolReload>=0.f,TEXT("short magazine reload starts from quick storage")))return;
        Tap(EKeys::Nine);Advance();return;
    case 97:
        if(PC.Elapsed<.85f)return;
        if(!Check(!W.Body->UsingSidearm()&&Outfit.Details[SideSlot].Plain()&&Outfit.Pouches.Num()==1&&
            W.Body->SideFrame->GetAttachSocketName()==TEXT("Pelvis"),TEXT("holstering before seat returns the exact mixed spare untouched")))return;
        Tap(EKeys::Nine);Advance();return;
    case 98:
        if(PC.Elapsed<.98f)return;
        Tap(EKeys::R);PC.Advance(109);return;
    case 109:
        if(!Check(W.Body->Pose.PistolReload>=0.f,TEXT("second draw and reload started")))return;
        {const int K=Outfit.Pouches[0];Outfit.Pouches[0]=Supply(0,3);Outfit.SetLayers(0,0);
        Bin->AddExtra(K,FFogSpec::Magazine(1));}
        PC.Advance(99);return;
    case 99:
        if(PC.Elapsed<1.33f)return;
        if(!Check(W.Body->Pose.PistolReload<0.f&&Outfit.Pouches[0]==Supply(0,3)&&Outfit.Details[SideSlot].Plain(),
            TEXT("swapped spare cannot be silently substituted during a reload")))return;
        Outfit.Pouches[0]=Supply(1,3);Outfit.SetLayers(0,1);
        {auto Mixed=FFogSpec::Magazine(1);Bin->RemoveExtra(Supply(1,3),&Mixed);}
        Tap(EKeys::R);Advance();return;
    case 100:
        if(PC.Elapsed<.77f)return;
        if(!Check(W.Body->HandMagazine&&W.Body->HandMagazine->IsVisible()&&!W.Body->SideBase->IsVisible()&&
            Outfit.Details[SideSlot].Plain()&&Outfit.Pouches.Num()==1,
            TEXT("short magazine follows the support hand before ownership changes")))return;
        if(!ProbeGrip(true,TEXT("12-reload")))return;
        if(Run.PreviewHour==1.f||Run.PreviewHour==12.f)
        {
            const auto* Near=W.Body->SkyReturn.Get();
            const bool Night=Run.PreviewHour==1.f;
            if(!Check(Night?(Near&&Near->IsVisible()&&Near->Intensity>0.f&&
                !Near->LightingChannels.bChannel0&&!Near->LightingChannels.bChannel1&&Near->LightingChannels.bChannel2&&
                !Near->CastShadows&&Near->VolumetricScatteringIntensity==0.f&&
                W.Body->GetMesh()->LightingChannels.bChannel2&&W.Body->HandMagazine->LightingChannels.bChannel2&&
                W.Body->SideFrame->LightingChannels.bChannel2&&W.Body->SideSlide->LightingChannels.bChannel2)
                :(!Near||!Near->IsVisible()),TEXT("near-hand bounce is isolated at night and absent at noon")))return;
        }
        if(Run.PreviewHour==17.f||Run.PreviewHour==18.f||Run.PreviewHour==6.f||Run.PreviewHour==7.f)
        {
            const auto* Fill=W.Body->SkyReturn.Get();
            if(!Check(Fill&&Fill->IsVisible()&&Fill->Intensity>.09f&&Fill->Intensity<1.21f&&
                !Fill->LightingChannels.bChannel0&&!Fill->LightingChannels.bChannel1&&Fill->LightingChannels.bChannel2&&
                Fill->VolumetricScatteringIntensity==0.f&&!Fill->CastShadows&&
                W.Body->HandMagazine->LightingChannels.bChannel2&&W.Body->SideSlide->LightingChannels.bChannel2,
                TEXT("soft twilight on the hand and slide only, without fog or world lighting")))return;
        }
        Shot(TEXT("12-reload"));Advance();return;
    case 101:
        if(PC.Elapsed<1.18f)return;
        if(!Check(Outfit.Pouches.IsEmpty()&&Outfit.Details[SideSlot].Seated==Supply(1,3)&&
            Outfit.Details[SideSlot].SeatedLayers==1&&W.Body->SideBase->IsVisible(),TEXT("only the chosen short magazine is physically seated")))return;
        if(!ProbeGrip(false,TEXT("13-hip")))return;
        Shot(TEXT("13-hip"));PC.Inject(EKeys::RightMouseButton,true);Advance();return;
    case 102:
    {
        if(PC.Elapsed<.86f)return;
        if(!ProbeGrip(false,TEXT("14-aim")))return;
        Shot(TEXT("14-aim"));PC.Advance(112);return;
    }
    case 112:
    {
        auto* Ch=W.Body.Get();
        const FVector From=Ch->SignalPoint();
        const int Prev=S.Sent,Before=W.Charge;
        const int64 Prior=W.LoadedLayers;
        const int LongGun=W.OtherMagazine;
        if(!Check(Ch->Pose.Focus>.93f&&FVector::Dist(From,Ch->SideFrame->GetComponentLocation())<12.&&
            !Run.Pulse(0)&&!Run.Pulse(0,true)&&S.Sent==Prev+1&&!S.Pulses.IsEmpty()&&S.Pulses.Last().Family==1&&
            S.Pulses.Last().At.Equals(From,.05)&&Outfit.Details[SideSlot].Seated==Supply(2,2)&&
            !Outfit.Details[SideSlot].SeatedLayers&&W.Charge==Before&&W.LoadedLayers==Prior&&W.OtherMagazine==LongGun,
            TEXT("pistol uses its own magazine without consuming rifle feed")))return;
        PC.Inject(EKeys::RightMouseButton,false);PC.Advance(103);return;
    }
    case 103:
        PC.ViewPage(EFogPage::Inventory);Advance();return;
    case 104:
        if(PC.Elapsed<.65f)return;
        Shot(TEXT("15-kit-held"));
        if(!Check(Press(Card(SideSlot),EKeys::RightMouseButton),TEXT("open sidearm context menu")))return;
        Advance();return;
    case 105:
    {
        const auto& M=H.ItemMenu;
        const int I=M.Lines.IndexOfByPredicate([](const auto& L){return L.Op==EFogItemOp::Unseat&&L.Enabled;});
        if(Check(M.Open()&&I>=0&&Press(M.At+FVector2D(M.Width*.5,M.Top()+(I+.5)*M.Step)),TEXT("choose physical side magazine removal")))Advance();
        return;
    }
    case 106:
        if(!Check(Outfit.Pouches.Num()==1&&Outfit.Pouches[0]==Supply(2,2)&&Outfit.Details[SideSlot].Plain(),
            TEXT("two remaining rounds and magazine reach one quick slot")))return;
        PC.ViewPage(EFogPage::Field);Tap(EKeys::R);Advance();return;
    case 107:
        if(PC.Elapsed<1.57f)return;
        if(!Check(Outfit.Details[SideSlot].Seated==Supply(2,2)&&Outfit.Pouches.IsEmpty(),TEXT("reinserted exact partial magazine once")))return;
        if(!Check(Outfit.PutPocket(Supply(0,5)),TEXT("prepare a distinct replacement for the partial magazine")))return;
        Tap(EKeys::R);PC.Advance(113);return;
    case 113:
        if(PC.Elapsed<.24f)return;
        if(!Check(W.Body->HandMagazine&&W.Body->HandMagazine->IsVisible()&&!W.Body->SideBase->IsVisible()&&
            Outfit.Details[SideSlot].Seated==Supply(2,2),TEXT("outgoing short magazine is in the hand and cannot be double spent")))return;
        if(!ProbeGrip(true,TEXT("12a-outgoing")))return;
        Shot(TEXT("12a-outgoing"));Advance();return;
    case 114:
        if(PC.Elapsed<.24f)return;
        Shot(TEXT("12b-at-rig"));Advance();return;
    case 115:
        if(PC.Elapsed<.27f)return;
        if(!ProbeGrip(true,TEXT("12c-incoming")))return;
        Shot(TEXT("12c-incoming"));Advance();return;
    case 116:
        if(PC.Elapsed<.67f)return;
        if(!Check(Outfit.Details[SideSlot].Seated==Supply(0,5)&&Outfit.Pouches.Num()==1&&
            Outfit.Pouches[0]==Supply(2,2)&&W.Body->SideBase->IsVisible()&&!W.Body->HandMagazine->IsVisible(),
            TEXT("different magazine seated and original returned to the rig")))return;
        PC.ProbeOrigin=W.Body->GetActorTransform().InverseTransformPosition(W.Body->SignalPoint());
        PC.MaxZ=0.f;PC.SamplePatches=0;PC.Subtest=0;
        Tap(EKeys::H);PC.Advance(120);return;
    case 120:
        if(PC.Elapsed<.73f)return;
        if(!Check(PC.bObserved&&PC.SamplePatches>=20&&PC.MaxZ<5.f&&W.Body->Pose.PistolLeft==1.f&&
            W.Body->SideFrame->GetAttachSocketName()==TEXT("Hand_L"),
            *FString::Printf(TEXT("H transfers the pistol to the left hand without jumping frames=%d maxcm=%.3f"),PC.SamplePatches,PC.MaxZ)))return;
        if(!ProbeGrip(false,TEXT("17-left-ready")))return;
        Shot(TEXT("17-left-ready"));PC.Inject(EKeys::RightMouseButton,true);Advance();return;
    case 121:
        if(PC.Elapsed<.62f)return;
        if(!Check(W.Body->Pose.Focus>.93f,TEXT("left hand acquires pistol sights")))return;
        if(!ProbeGrip(false,TEXT("18-left-aim")))return;
        Shot(TEXT("18-left-aim"));
        {
            const int Sent=S.Sent;
            const FVector Muzzle=W.Body->SignalPoint();
            if(!Check(!Run.Pulse(0)&&S.Sent==Sent+1&&!S.Pulses.IsEmpty()&&S.Pulses.Last().At.Equals(Muzzle,.05)&&
                Outfit.Details[SideSlot].Seated==Supply(0,4),TEXT("left hand fires from its own muzzle and consumes exactly one round")))return;
        }
        PC.Advance(124);return;
    case 124:
        if(PC.Elapsed<.34f)return;
        PC.Inject(EKeys::RightMouseButton,false);
        Tap(EKeys::R);PC.Advance(122);return;
    case 122:
        if(PC.Elapsed<.24f)return;
        if(!ProbeGrip(true,TEXT("19-left-out")))return;
        Tap(EKeys::H);Advance();return;
    case 123:
        if(PC.Elapsed<.51f)return;
        if(!Check(W.Body->Pose.PistolLeft==1.f&&W.Body->SideFrame->GetAttachSocketName()==TEXT("Hand_L")&&
            W.Body->Pose.PistolReload>0.f&&Outfit.Details[SideSlot].Seated==Supply(0,4),TEXT("H waits while the right glove owns the spare")))return;
        if(!ProbeGrip(true,TEXT("20-left-in")))return;
        Shot(TEXT("20-left-in"));PC.Advance(117);return;
    case 117:
        if(PC.Elapsed<1.48f)return;
        if(!Check(Outfit.Details[SideSlot].Seated==Supply(2,2)&&Outfit.Pouches.Num()==1&&
            Outfit.Pouches[0]==Supply(0,4),TEXT("reverse swap preserves both physical loads")))return;
        if(!Check(W.Body->Pose.PistolLeft==0.f&&W.Body->SideFrame->GetAttachSocketName()==TEXT("Hand_R"),
            TEXT("delayed hand change completes after the exchange")))return;
        if(!ProbeGrip(false,TEXT("21-right-restored")))return;
        Outfit.RemovePocket(0);
        Tap(EKeys::H);PC.Advance(127);return;
    case 127:
        if(PC.Elapsed<.33f)return;
        if(!Check(W.Body->Pose.PassingPistol(),TEXT("second handoff reaches transfer phase")))return;
        Tap(EKeys::H);Advance();return;
    case 128:
        if(PC.Elapsed<.62f)return;
        if(!Check(W.Body->Pose.PistolLeft==0.f&&W.Body->SideFrame->GetAttachSocketName()==TEXT("Hand_R")&&
            Outfit.Details[SideSlot].Seated==Supply(2,2),TEXT("reversing a handoff restores the same loaded sidearm")))return;
        Tap(EKeys::Zero);PC.Advance(118);return;
    case 118:
        if(PC.Elapsed<.95f)return;
        if(!Check(W.Body->bKnifeOut&&W.Body->Pose.Blade>.98f&&!W.Body->UsingSidearm()&&
            W.Body->SideFrame->GetAttachSocketName()==TEXT("Pelvis"),TEXT("knife draw stows the sidearm first")))return;
        Tap(EKeys::Three);Advance();return;
    case 119:
        if(PC.Elapsed<.94f)return;
        if(!Check(!W.Body->HandlingKnife(),TEXT("knife returns to rifle")))return;
        Tap(EKeys::Nine);PC.Advance(126);return;
    case 126:
        if(PC.Elapsed<.98f)return;
        if(!Check(W.Body->Pose.SideDraw>.99f,TEXT("draw once more after the knife")))return;
        Tap(EKeys::Three);PC.Advance(108);return;
    case 108:
        if(PC.Elapsed<.9f)return;
        if(Check(!W.Body->UsingSidearm()&&W.Body->SideFrame->GetAttachSocketName()==TEXT("Pelvis")&&
            W.Body->LinkProp&&W.Body->LinkProp->IsVisible(),TEXT("return to the previous rifle leaves the pistol holstered")))PC.Advance(45);
        return;
    default:Check(false,TEXT("unexpected phase in fitted gear test"));return;
    }
}
}
#endif
