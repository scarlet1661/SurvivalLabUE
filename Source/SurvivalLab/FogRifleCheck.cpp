#include "RidgeController.h"
#include "FogRun.h"
#include "FogPointerCheck.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "RidgeCharacter.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Engine/TextureRenderTarget2D.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::RifleBenchCheck()
{
    using namespace FogStore;
    using namespace FogProbe;
    using Gun=FFogGunTarget;
    auto* V=Voyage();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    auto& L=V->Ledger;
    auto CorrectRear=[](UStaticMeshComponent* Prop,const TArray<TObjectPtr<UStaticMeshComponent>>& FittedPieces,int Option)
    {
        if(!Prop||!Prop->GetStaticMesh())return false;
        const int Slot=Prop->GetMaterialIndex(TEXT("FactoryStock"));
        const auto* Rear=FittedPieces.IsValidIndex(Tail)?FittedPieces[Tail].Get():nullptr;
        if(Slot==INDEX_NONE||!Prop->GetMaterial(Slot))return false;
        if(!Option)return !Rear&&Prop->GetMaterial(Slot)==Prop->GetStaticMesh()->GetMaterial(Slot);
        return Rear&&Rear->GetAttachParent()==Prop&&Rear->GetStaticMesh()&&
            Rear->GetStaticMesh()->GetFName()==(Option==1?TEXT("SM_SailTail"):TEXT("SM_BayTail"))&&
            Prop->GetMaterial(Slot)->GetFName()==TEXT("M_StockHidden")&&
            Prop->GetMaterial(Slot)->GetBlendMode()==BLEND_Masked&&!Prop->GetMaterial(Slot)->IsCompiling();
    };
    auto Test=[&](bool OK,const TCHAR* Reason)
    {
        Require(OK,Reason);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("RIFLE_FAIL stage=%d page=%d rev=%d stock=%d pick=%d note=%s"),
                Stage,int(Page),L.Revision,GunStock.Num(),GunChoice,*V->Report);
            EndBench();
        }
        return OK;
    };
    int32 ViewGrade=0;
    FParse::Value(FCommandLine::Get(),TEXT("RidgeStockView="),ViewGrade);
    const int K=Kind(Primary,ViewGrade>=1&&ViewGrade<=3?ViewGrade:2),Mixed=Supply(1,7,false,30),Alt=Supply(2,11,false,12);
    const auto Twist=FFogSpec::Magazine(37);
    auto Find=[&](int Item){return L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==Item;});};
    auto First=[&]() {return L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==K&&T.State.Plain();});};
    auto Modified=[&](){return L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==K&&!T.State.Plain();});};
    auto Finish=[&](){Require(true,TEXT("weapon bench verified"));EndBench();};
    if(!V->SlotName(0).StartsWith(TEXT("Test_Fog_GunDesk_")))
    {Test(false,TEXT("refuse non-isolated armory writes"));return;}
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeGunDeskRead")))
    {
        if(V->Phase==1)
        {
            auto* Run=Fog();
            if(!Run||!Run->bReady)
            {
                if(Elapsed>8)Test(false,TEXT("enter raid from the stored kit"));
                return;
            }
            const auto& W=Run->Player();
            if(Stage==0)
            {
                if(!Test(W.MountedSupply(Primary)==Mixed&&W.LoadedLayers==37&&W.Charge==7&&W.ActiveCapacity==30&&
                    W.OtherMagazine==RifleMag&&W.OtherLayers==0&&W.Worn.Details[Primary].Sight==1&&W.Worn.Details[Primary].Butt&&
                    W.Worn.Details[Primary].Seated==FFogSpec::UnsetWell&&!L.Count(K)&&!L.Count(Mixed)&&L.Count(Alt)==1&&
                    L.Expeditions==2&&L.Revision==V->Expected+1&&!V->Start(),
                    TEXT("actual deployment seats both magazines once without refilling or dropping mixed rounds")))return;
                auto* Ch=Runner();
                if(!Test(Ch&&CorrectRear(Ch->LinkProp,Ch->HeldLayers,W.Worn.Details[Primary].Butt)&&
                    CorrectRear(Ch->Slung,Ch->OtherLayers,0),TEXT("deployed fitted and original twins keep independent visible stocks")))return;
                if(!Test(Run->Pulse(0),TEXT("fire first round from warehouse-fitted rifle")))return;
                Advance();return;
            }
            if(!Test(W.Charge==6&&W.LoadedType==2&&W.LoadedLayers==12&&W.OtherMagazine==RifleMag,
                TEXT("live fire advances mixed blue to red in order while spare rifle stays empty")))return;
            Finish();return;
        }
        const auto& Set=V->Selected;
        if(!Test(V->Slot>=0&&L.Placed()&&L.Returns==1&&L.Count(K)==2&&Set.Rank[Primary]==2&&
            Set.Rank[OtherPrimary]==2&&Set.Attached(Primary)==Mixed&&Set.AttachedOrder(Primary)==37&&
            Set.Attached(OtherPrimary)==RifleMag&&Set.Details[Primary].Sight==1&&
            Set.Details[OtherPrimary].Sight==0&&!L.Count(Mixed)&&!L.Count(RifleMag)&&L.Count(Alt)==1&&V->FitReady(),
            TEXT("new process restores two identical rifles with distinct sights, mixed and empty magazines")))return;
        V->Phase=1;V->Expected=L.Revision;
        ViewPage(EFogPage::Depot);BenchTaps.Add(EKeys::Enter);
        Advance();return;
    }
    const bool Exact=FParse::Param(FCommandLine::Get(),TEXT("RidgeExactBench"));
    const int VestKind=Kind(Vest,2);
    if(Stage==0)
    {
        FFogLedger Fixture;
        if(Exact)
        {
            FFogSpec Plate;Plate.Wear=7;
            FFogSpec Spare;Spare.Front.Rank=2;Spare.Front.Wear=11;
            if(!Test(V->Slot<0&&L.Revision==0&&Fixture.Deposit(VestKind)&&Fixture.Deposit(VestKind,Spare)&&
                Fixture.Deposit(PlateKind(3),Plate)&&Fixture.Deposit(Kind(Primary,1))&&Fixture.Deposit(LensKind(1)),
                TEXT("two stored carriers, one damaged front plate and separate candidate")))return;
            Fixture.Arrange();
            if(!Test(V->Commit(Fixture)&&L.Placed(),TEXT("isolated carriers stored")))return;
            for(const auto& T:L.Shelves)if(T.Kind==VestKind&&T.State.Loaded())V->SampleCount=T.Cell;
            V->Expected=L.Revision;
            ViewPage(EFogPage::Warehouse);Advance();return;
        }
        if(!Test(V->Slot<0&&L.Revision==0&&!V->bWriteBlocked&&Fixture.Deposit(K)&&Fixture.Deposit(K)&&
            Fixture.Deposit(Mixed,Twist)&&Fixture.Deposit(RifleMag)&&Fixture.Deposit(Alt)&&
            Fixture.Deposit(LensKind(1))&&Fixture.Deposit(LensKind(2))&&Fixture.Deposit(Kind(Primary,ViewGrade==1?2:1)),
            TEXT("seed two equal rifles, one other model and loose interchangeable equipment")))return;
        for(int I=0;I<Mounts;++I)for(int J=1;J<=2;++J)
            if(!Test(Fixture.Deposit(Fitting(I,J)),TEXT("seed one fitting")))return;
        Fixture.Arrange();
        if(!Test(!Fixture.Waiting()&&V->Commit(Fixture)&&L.Placed(),TEXT("isolated stock committed")))return;
        if(!Test(L.Shelves.FilterByPredicate([&](const auto& Tile){return Tile.Kind==K;}).Num()==2,TEXT("two rifle cells ready")))return;
        for(const auto& Tile:L.Shelves)if(Tile.Kind==K)V->SampleCount=Tile.Cell;
        V->Expected=L.Revision;
        ViewPage(EFogPage::Warehouse);
        Advance();return;
    }
    if(Stage==303&&H&&H->bDeskCapturePending&&Elapsed<6.f)return;
    if(!Test(H&&H->Scale>0,TEXT("warehouse viewport active")))return;
    auto Screen=[&](FVector2D Pt){return Pt*H->Scale+FVector2D(H->Left,H->Top);};
    auto Grid=[&](int Cell)
    {return H->BoardAt+FVector2D(Cell%DepotWidth+.5,Cell/DepotWidth+.5)*H->CellSide;};
    auto Press=[&](FVector2D Where,FKey Button=EKeys::LeftMouseButton)
    {
        const auto P=Screen(Where);
        return ProbePointer(GetWorld(),P,EProbe::Down,P,Button)&&ProbePointer(GetWorld(),P,EProbe::Up,P,Button);
    };
    auto DoublePress=[&](FVector2D Where)
    {
        const auto P=Screen(Where);
        return ProbePointer(GetWorld(),P,EProbe::DoubleDown,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P);
    };
    auto Drag=[&](FVector2D Start,FVector2D End)
    {
        const auto A=Screen(Start),B=Screen(End);
        return ProbePointer(GetWorld(),A,EProbe::Down,A)&&ProbePointer(GetWorld(),B,EProbe::Move,A)&&ProbePointer(GetWorld(),B,EProbe::Up,A);
    };
    auto ButtonAt=[&](FKey KeyCode,int I=INDEX_NONE)
    {
        for(const auto& Btn:H->Buttons)if(!Btn.bPin&&Btn.Key==KeyCode&&Btn.Index==I)return Btn.P+Btn.Size*.5;
        return FVector2D(-2000,-2000);
    };
    auto Hit=[&](FKey KeyCode,int I=INDEX_NONE)
    {
        const auto At=ButtonAt(KeyCode,I);
        return At.X>=0&&Press(At);
    };
    const int Cell=V->SampleCount;
    if(Exact)
    {
        auto Row=[&](){return L.Shelves.IndexOfByPredicate([&](const auto& T){return T.Kind==VestKind&&T.Cell==Cell;});};
        if(!Test(Row()>=0&&L.Shelves.ContainsByPredicate([&](const auto& T){return T.Kind==VestKind&&T.Cell!=Cell&&T.State.Plain();}),
            TEXT("original and unmodified twin both in place")))return;
        const auto& Suit=L.Shelves[Row()].State;
        if(Stage==1)
        {
            Gun Origin;
            if(!Test(V->InspectRifle(Row(),INDEX_NONE,Origin)&&Origin.Carrier(),TEXT("carrier source available from exact ledger row")))return;
            if(!Test(Press(Grid(Cell)),TEXT("press second stored carrier")))return;
        }
        if(Stage==2&&!Test(Choice==Row()&&H->LastRifle==L.Shelves[Row()]&&GetWorld()->GetRealTimeSeconds()-H->LastRifleClick<=.42&&DoublePress(Grid(Cell)),
            TEXT("double click stored carrier within the real input window")))return;
        if(Stage==3&&!Test(GunOpen()&&GunTarget.Carrier()&&GunTarget.Piece.Cell==Cell&&GunSocket==1&&
            GunStock.Num()==1&&Hit(EKeys::F9,0),TEXT("vacant back auto-selected and only actual plates offered")))return;
        if(Stage==4)
        {
            Gun Look;
            if(!Test(GunChoice==0&&GunTarget.Preview(1,&GunStock[0],Look)&&Look.Piece.State.Back.Left()==113&&
                !Suit.Back.Rank&&L.Revision==V->Expected,TEXT("plate preview knows real wear before committing")))return;
            TakeFrame(TEXT("stored-plate-trial"));
        }
        if(Stage==5&&!Test(GunInput(EKeys::Escape)&&GunOpen()&&GunChoice<0&&L.Revision==V->Expected&&Hit(EKeys::Escape),
            TEXT("escape cancels preview then returns without touching either suit")))return;
        if(Stage==6&&!Test(Page==EFogPage::Warehouse&&Choice==Row()&&Find(PlateKind(3))>=0&&
            Drag(Grid(L.Shelves[Find(PlateKind(3))].Cell),Grid(Cell)),TEXT("drop hard plate on the same stored carrier")))return;
        if(Stage==7&&!Test(Suit.Front.Left()==69&&Suit.Back.Left()==113&&!L.Count(PlateKind(3))&&
            Press(Grid(Cell),EKeys::RightMouseButton),TEXT("drop exactly matches preview, right click modified piece")))return;
        if(Stage==8)
        {
            const auto& M=H->ItemMenu;
            int I=M.Lines.IndexOfByPredicate([](const auto& E){return E.Op==EFogItemOp::Service;});
            if(!Test(M.Open()&&I>=0&&Press(M.At+FVector2D(M.Width*.5,M.Top()+(I+.5)*M.Step)),
                TEXT("context opens the same plate detail")))return;
        }
        if(Stage==9&&!Test(GunOpen()&&GunTarget.Piece.Cell==Cell&&GunSocket==0&&Hit(EKeys::Y),
            TEXT("reverse front and back on stored item")))return;
        if(Stage==10&&!Test(Suit.Front.Left()==113&&Suit.Back.Left()==69&&Hit(EKeys::Delete),
            TEXT("both worn inserts reversed, remove front plate")))return;
        if(Stage==11)
        {
            if(!Test(!Suit.Front.Rank&&Suit.Back.Left()==69&&L.Count(PlateKind(3))==1&&Find(PlateKind(3))>=0&&
                L.Shelves[Find(PlateKind(3))].State.Wear==7&&L.Placed()&&GunInput(EKeys::Escape)&&Choice==Row(),
                TEXT("single worn plate returned and focus restored to exact carrier")))return;
            Finish();return;
        }
        Advance();if(Stage==2)Elapsed=.34f;return;
    }
    if(Stage==1)
    {
        if(!Test(Page==EFogPage::Warehouse&&H->Board.Tiles==V->LockerItems()&&H->CellSide>0&&Press(Grid(Cell)),
            TEXT("single mouse press on second stored rifle")))return;
    }
    if(Stage==2)
    {
        if(!Test(Page==EFogPage::Warehouse&&!GunOpen()&&L.Shelves.IsValidIndex(Choice)&&L.Shelves[Choice].Cell==Cell&&
            L.Revision==V->Expected&&DoublePress(Grid(Cell)),TEXT("single click only selected the right tile, repeat without a drag")))return;
    }
    if(Stage==3)
    {
        if(!Test(GunOpen()&&Page==EFogPage::Service&&GunTarget.Piece.Cell==Cell&&GunTarget.Piece.Kind==K&&
            GunStock.Num()==3&&H->BenchProp&&H->BenchMag&&!H->BenchMag->IsVisible()&&GunChoice<0,
            TEXT("double click opens the actual rifle with an empty well")))return;
        if(H->bDeskCapturePending)TakeFrame(TEXT("rifle-opening"));
        Advance(303);return;
    }
    if(Stage==303)
    {
        auto* Target=H->BenchLens?H->BenchLens->TextureTarget.Get():nullptr;
        TArray<FColor> Picture;
        if(!Test(GunOpen()&&!H->bDeskCapturePending&&GunChoice<0&&L.Revision==V->Expected&&
            H->ServiceMat&&H->BenchShade&&Target&&Target->GameThread_GetRenderTargetResource()->ReadPixels(Picture)&&
            Picture.Num()==Target->SizeX*Target->SizeY,TEXT("first preview resolves with no second input")))return;
        int Visible=0,Clear=0;
        for(const FColor C:Picture)
        {
            if(C.A<90&&FMath::Max3(C.R,C.G,C.B)>15)++Visible;
            else if(C.A>200)++Clear;
        }
        UE_LOG(LogTemp,Display,TEXT("FIRST_EXHIBIT pixels=%d clear=%d"),Visible,Clear);
        if(!Test(Visible>Picture.Num()/50&&Clear>Picture.Num()/3,
            TEXT("first preview has a lit silhouette on a transparent background")))return;
        TakeFrame(TEXT("rifle-00-empty"));
        const int Id=GunStock.IndexOfByPredicate([&](const auto& T){return T.Kind==Mixed;});
        if(!Test(Id>=0&&Hit(EKeys::F9,Id),TEXT("select a mixed magazine from the compatible shelf")))return;
        Advance(4);return;
    }
    if(Stage==611){if(Elapsed>.18f)Finish();return;}
    if(Stage==4)
    {
        if(!Test(H->BenchMag->IsVisible()&&L.Revision==V->Expected&&L.Count(Mixed)==1&&First()>=0&&Modified()<0,
            TEXT("preview model shows a magazine without actually taking it")))return;
        TakeFrame(TEXT("rifle-01-preview"));
        if(ViewGrade)
        {
            if(!Test(H->BenchProp->GetStaticMesh()&&H->BenchMag->GetStaticMesh()&&
                H->BenchMag->GetStaticMesh()->GetName()==TEXT("SM_LongCase")&&
                H->BenchMag->GetRelativeLocation().Equals(FRidgePose::MagazineHome(),.01),
                TEXT("preview uses actual separate long mesh in the common well")))return;
            Advance(611);return;
        }
        const int Pick=GunChoice;
        GunOrigin=FVector2D(GunYaw,GunTilt);bGunDrag=true;GunYaw+=21.f;
        Hotkey(EKeys::Escape);
        if(!Test(GunOpen()&&!bGunDrag&&GunYaw==float(GunOrigin.X)&&GunChoice==Pick,
            TEXT("cancel the active drag before the uncommitted preview")))return;
        if(!Test(Hit(EKeys::Escape),TEXT("cancel preview with the upper right button")))return;
        Advance(304);return;
    }
    if(Stage==304)
    {
        if(!Test(GunOpen()&&GunChoice<0&&GunTarget.Piece.Cell==Cell&&L.Revision==V->Expected&&
            L.Count(Mixed)==1&&!H->BenchMag->IsVisible(),TEXT("preview cancel keeps rifle and loose mag untouched")))return;
        const int Pick=GunStock.IndexOfByPredicate([&](const auto& T){return T.Kind==Mixed;});
        if(!Test(Pick>=0&&Hit(EKeys::F9,Pick),TEXT("pick the same magazine again")))return;
        Advance(305);return;
    }
    if(Stage==305)
    {
        if(!Test(GunStock.IsValidIndex(GunChoice)&&GunStock[GunChoice].Kind==Mixed&&Hit(EKeys::Enter),
            TEXT("seat the previewed physical magazine")))return;
        Advance(5);return;
    }
    if(Stage==5)
    {
        if(!Test(GunTarget.Piece.Cell==Cell&&GunTarget.Shell==Mixed&&GunTarget.Order==37&&L.Count(Mixed)==0&&
            First()>=0&&L.Shelves[First()].Cell!=Cell&&Modified()>=0&&L.Shelves[Modified()]==GunTarget.Piece&&
            L.Revision==V->Expected+1&&Hit(EKeys::F8,Gun::Glass),TEXT("seating consumed one magazine on the clicked twin only")))return;
    }
    if(Stage==6)
    {
        const int Id=GunStock.IndexOfByPredicate([](const auto& T){return T.Kind==LensKind(1);});
        if(!Test(GunSocket==Gun::Glass&&GunStock.Num()==2&&Id>=0&&Hit(EKeys::F9,Id),TEXT("select a sight from stock")))return;
    }
    if(Stage==7)
    {
        TakeFrame(TEXT("rifle-02-sight"));
        if(!Test(GunTarget.Piece.State.Sight==0&&Hit(EKeys::Enter),TEXT("confirm sight after preview")))return;
    }
    if(Stage==8)
    {
        const auto P=ButtonAt(EKeys::F10);
        if(!Test(GunTarget.Piece.State.Sight==1&&L.Count(LensKind(1))==0&&P.X>0&&Drag(P,P+FVector2D(73,25)),
            TEXT("rotate assembled weapon with mouse drag")))return;
    }
    if(Stage==9)
    {
        if(!Test(GunYaw>25&&GunTilt< -5&&!bGunDrag&&H->DeskYaw>25&&Hit(EKeys::F8,Tail),
            TEXT("rotated model stays in place after mouse release")))return;
    }
    // Measure the same physical patch before and after mounting SailTail.
    // A late shader may leave the gray fallback in a cached preview even
    // when the component already reports the right material and attachment.
    auto RearOpening=[H](bool Open)
    {
        auto* Camera=H->BenchLens.Get();
        UTextureRenderTarget2D* Surface=Camera?Camera->TextureTarget.Get():nullptr;
        if(!Surface||!H->BenchProp||Camera->OrthoWidth<=0)return false;
        TArray<FColor> Pixels;
        if(!Surface->GameThread_GetRenderTargetResource()->ReadPixels(Pixels)||
            Pixels.Num()!=Surface->SizeX*Surface->SizeY)return false;
        const auto Probe=H->BenchProp->GetComponentTransform().TransformPosition(FVector(-22,0,4.55));
        const auto Local=Camera->GetComponentTransform().InverseTransformPosition(Probe);
        const float Rate=Surface->SizeX/Camera->OrthoWidth;
        const int CX=FMath::RoundToInt(Surface->SizeX*.5+Local.Y*Rate);
        const int CY=FMath::RoundToInt(Surface->SizeY*.5-Local.Z*Rate);
        if(CX<2||CY<2||CX+2>=Surface->SizeX||CY+2>=Surface->SizeY)return false;
        int Clear=0;
        for(int Y=CY-2;Y<=CY+2;++Y)for(int X=CX-2;X<=CX+2;++X)
            Clear+=Pixels[Y*Surface->SizeX+X].A>200;
        UE_LOG(LogTemp,Display,TEXT("RIFLE_APERTURE open=%d clear=%d/25"),Open,Clear);
        return Open?Clear>=22:Clear<=3;
    };
    if(Stage==10)
    {
        if(!Test(CorrectRear(H->BenchProp,H->BenchLayers,0),TEXT("factory stock visible before fitting")))return;
        if(!Test(RearOpening(false),TEXT("factory stock covers the center of its panel")))return;
        TakeFrame(TEXT("rifle-03-original"));
        if(!Test(GunSocket==Tail&&GunStock.Num()==2&&Hit(EKeys::F9,0),TEXT("choose alternate buttstock")))return;
    }
    if(Stage==11)
    {
        TakeFrame(TEXT("rifle-03-compare"));
        if(!Test(!GunTarget.Piece.State.Butt&&GunStock.IsValidIndex(GunChoice)&&
            CorrectRear(H->BenchProp,H->BenchLayers,GunStock[GunChoice].Kind==Fitting(Tail,1)?1:2),
            TEXT("preview replaces factory silhouette before touching the owned rifle")))return;
        if(!Test(Hit(EKeys::Enter),TEXT("fit chosen stock")))return;
    }
    if(Stage==12)
    {
        if(!Test(GunTarget.Piece.State.Butt&&GunTarget.Piece.State.Sight==1&&GunTarget.Order==37&&Hit(EKeys::F8,Gun::Well),
            TEXT("only requested socket changed")))return;
    }
    if(Stage==13)
    {
        TakeFrame(TEXT("rifle-04-fitted"));
        if(!Test(RearOpening(true),TEXT("preview background visible through the open stock without a second click")))return;
        if(!Test(CorrectRear(H->BenchProp,H->BenchLayers,GunTarget.Piece.State.Butt),TEXT("fitted rear remains after switching sockets")))return;
        if(!Test(Hit(EKeys::Delete),TEXT("unseat magazine at the ship desk")))return;
    }
    if(Stage==14)
    {
        if(!Test(GunTarget.Shell==INDEX_NONE&&Find(Mixed)>=0&&L.Shelves[Find(Mixed)].State==Twist&&
            !H->BenchMag->IsVisible()&&L.Count(Mixed)==1&&Hit(EKeys::Escape),TEXT("empty well and one exact mixed magazine returned")))return;
    }
    if(Stage==15)
    {
        if(!Test(!GunOpen()&&Page==EFogPage::Warehouse&&Choice==Modified()&&Find(Alt)>=0&&
            Drag(Grid(L.Shelves[Find(Alt)].Cell),Grid(Cell)),TEXT("drag another magazine straight onto the rifle in storage")))return;
    }
    if(Stage==16)
    {
        if(!Test(Modified()>=0&&L.Shelves[Modified()].State.Seated==Alt&&!L.Count(Alt)&&
            Press(Grid(Cell),EKeys::RightMouseButton),TEXT("open context menu of the loaded warehouse gun")))return;
    }
    if(Stage==17)
    {
        const auto& M=H->ItemMenu;
        const int I=M.Lines.IndexOfByPredicate([](const auto& Entry){return Entry.Op==EFogItemOp::Unseat;});
        if(!Test(M.Open()&&I>0&&M.Lines[I].Separate()&&M.Lines[0].Op==EFogItemOp::First&&
            !M.Lines.ContainsByPredicate([](const auto& Entry){return Entry.Op==EFogItemOp::Offer;})&&
            M.Row(M.At+FVector2D(72,M.Top()+I*M.Step+1))<0,
            TEXT("use before inspection, no sale while loaded and no clicks in the unseat divider")))return;
        if(!Test(M.Open()&&I>=0&&Press(M.At+FVector2D(M.Width*.5,M.Top()+(I+.5)*M.Step)),
            TEXT("use unload command without opening the game map")))return;
    }
    if(Stage==18)
    {
        if(!Test(!H->ItemMenu.Open()&&L.Count(Alt)==1&&Modified()>=0&&L.Shelves[Modified()].State.Seated==INDEX_NONE,
            TEXT("right-click returned a complete magazine exactly once")))return;
        Gun A;
        if(!Test(V->InspectRifle(Modified(),INDEX_NONE,A)&&First()>=0&&Find(Mixed)>=0&&Find(Alt)>=0&&Find(RifleMag)>=0,
            TEXT("all three real mags accessible on shelf with no map loaded")))return;
        const auto Bare=L.Shelves[First()];
        const auto Stale=A;
        auto Outdated=Stale;
        const auto Insert=L.Shelves[Find(Mixed)];
        if(!Test(!V->RefitRifle(A,Gun::Glass,&Insert)&&V->RefitRifle(A,Gun::Well,&Insert)&&
            !V->RefitRifle(Outdated,Gun::Well,&Insert)&&L.Count(Mixed)==0&&A.Order==37&&L.Shelves.Contains(Bare),
            TEXT("wrong socket and duplicate stale request cannot consume anything")))return;
        for(int Socket:{Palm,Fore,FrontEnd,Tail})
        {
            const int Part=Fitting(Socket,A.Piece.State.Part(Socket)==2?1:2);
            const auto Prev=A.Piece.State.Part(Socket);
            if(!Test(Find(Part)>=0&&V->RefitRifle(A,Socket,&L.Shelves[Find(Part)])&&
                A.Piece.State.Part(Socket)!=Prev&&!L.Count(Part)&&A.Order==37&&L.Shelves.Contains(Bare),
                TEXT("each physical accessory installs independently and preserves ammunition")))return;
        }
        auto Filled=L;
        FFogGrid Space(DepotWidth,L.Capacity());
        if(!Test(Space.Restore(L.Shelves),TEXT("stock grid intact before filling free cells")))return;
        const int N=L.Capacity()-Space.Used();
        if(!Test(Area(Clasps)==1&&N>0,TEXT("one-cell filler matches every unused cell")))return;
        for(int I=0;I<N;++I)Filled.Deposit(Clasps);
        Filled.Arrange();
        if(!Test(!Filled.Waiting()&&V->Commit(Filled)&&V->InspectRifle(Modified(),INDEX_NONE,A)&&
            Find(Alt)>=0,TEXT("fill storage with no spare magazine footprint")))return;
        const auto Before=L.Key();
        const auto Replacement=L.Shelves[Find(Alt)];
        FString Reason;
        const auto SavedReport=V->Report;
        const auto SameGun=A;
        if(!Test(!V->RefitRifle(A,Gun::Well,nullptr,EFogMagOrigin::Shelf,&Reason)&&!Reason.IsEmpty()&&
            V->RefitRifle(A,Gun::Well,&Replacement,EFogMagOrigin::Shelf,&Reason)&&Reason.IsEmpty()&&
            A==SameGun&&L.Key()==Before&&V->Report==SavedReport,
            TEXT("preview rejects full-shelf removal, permits a swap and never saves or changes the selected gun")))return;
        if(!Test(!V->RefitRifle(A,Gun::Well,nullptr)&&L.Key()==Before&&A.Shell==Mixed&&L.Shelves.Contains(Replacement),
            TEXT("full warehouse keeps mounted magazine and entire inventory intact on a failed removal")))return;
        if(!Test(V->RefitRifle(A,Gun::Well,&Replacement)&&A.Shell==Alt&&Find(Mixed)>=0&&
            L.Shelves[Find(Mixed)].Cell==Replacement.Cell&&L.Shelves[Find(Mixed)].State==Twist&&!L.Waiting()&&
            V->RefitRifle(A,Gun::Well,&L.Shelves[Find(Mixed)])&&A.Order==37&&L.Count(Alt)==1,
            TEXT("full warehouse exchanges both ways in the vacated cell including the exact round order")))return;
        auto Restore=L;
        Restore.Units(Clasps)-=N;Restore.Arrange();
        if(!Test(V->Commit(Restore)&&Modified()>=0&&V->Choose(Primary,2,Modified())&&
            First()>=0&&V->Choose(OtherPrimary,2,First())&&V->FitReady()&&V->InspectRifle(INDEX_NONE,OtherPrimary,A)&&
            Find(RifleMag)>=0&&V->RefitRifle(A,Gun::Well,&L.Shelves[Find(RifleMag)])&&
            V->Selected.Attached(Primary)==Mixed&&V->Selected.Attached(OtherPrimary)==RifleMag&&
            V->FitReady(),TEXT("first sortie reservations remain distinct after servicing the back gun")))return;
        auto Returned=L;
        Returned.Returns=Returned.Expeditions=1;
        auto GearSet=V->Selected;
        GearSet.PrepareMagazines();
        if(!Test(Returned.Deposit(Mixed,Twist)&&Returned.Deposit(RifleMag)&&
            Returned.Withdraw(K,V->Selected.Details[Primary])&&Returned.Withdraw(K,V->Selected.Details[OtherPrimary])&&
            Returned.Deposit(K,GearSet.Details[Primary])&&Returned.Deposit(K,GearSet.Details[OtherPrimary])&&
            Returned.Dress(GearSet)&&V->Commit(Returned),TEXT("recreate a returned pair with legacy separate hand and back magazines")))return;
        V->Selected=L.Outfit();
        if(!Test(V->InspectRifle(INDEX_NONE,Primary,A)&&A.Order==37&&V->RefitRifle(A,Gun::Well,nullptr)&&
            A.Shell==INDEX_NONE&&L.Count(Mixed)==1&&V->Selected.Attached(OtherPrimary)==RifleMag&&
            Find(Mixed)>=0&&V->RefitRifle(A,Gun::Well,&L.Shelves[Find(Mixed)])&&
            V->InspectRifle(INDEX_NONE,OtherPrimary,A)&&V->RefitRifle(A,Gun::Well,nullptr)&&
            Find(RifleMag)>=0&&V->RefitRifle(A,Gun::Well,&L.Shelves[Find(RifleMag)])&&V->FitReady(),
            TEXT("returned rifles separately unload and reattach an empty and a mixed magazine without duplicating either")))return;
        SyncFitting();
    }
    if(Stage==19)
    {
        TakeFrame(TEXT("rifle-05-storage"));
        if(!Test(Hit(EKeys::F9,OtherPrimary),TEXT("select the second primary card in the warehouse")))return;
    }
    if(Stage==20)
    {
        if(!Test(!GunOpen()&&V->Selected.bSecondActive&&V->Selected.Attached(Primary)==RifleMag&&
            DoublePress(ButtonAt(EKeys::F9,Primary)),TEXT("native second click follows the selected physical card")))return;
    }
    if(Stage==21)
    {
        if(!Test(GunOpen()&&GunTarget.Shell==RifleMag&&GunTarget.Order==0&&!GunTarget.Piece.State.Sight&&
            Hit(EKeys::Escape),TEXT("second card opened its own inserted empty mag, leaving the mixed twin untouched")))return;
    }
    if(Stage==22)
    {
        if(!Test(Hit(EKeys::F9,OtherPrimary),TEXT("return to original physical primary")))return;
    }
    if(Stage==23)
    {
        if(!Test(!V->Selected.bSecondActive&&Hit(EKeys::F9,Primary),TEXT("two regular presses also open the same card")))return;
    }
    if(Stage==24)
    {
        TakeFrame(TEXT("rifle-06-complete"));
        if(!Test(GunOpen()&&GunTarget.Order==37&&GunTarget.Piece.State.Sight==1&&GunTarget.Shell==Mixed&&
            H->BenchMag&&H->BenchMag->IsVisible(),TEXT("carried gun renders its mounted magazine at the ship desk")))return;
    }
    if(Stage==25)
    {
        if(!Test(GunTarget.Piece.State.Butt==2&&CorrectRear(H->BenchProp,H->BenchLayers,2)&&Hit(EKeys::F8,Tail),
            TEXT("reopening carried rifle shows second stock only")))return;
    }
    if(Stage==26)
    {
        if(!Test(Hit(EKeys::Delete),TEXT("return replacement to warehouse from the carried rifle")))return;
    }
    if(Stage==27)
    {
        TakeFrame(TEXT("rifle-07-restored"));
        const int Pick=GunStock.IndexOfByPredicate([](const auto& T){return T.Kind==Fitting(Tail,2);});
        if(!Test(!GunTarget.Piece.State.Butt&&CorrectRear(H->BenchProp,H->BenchLayers,0)&&
            L.Count(Fitting(Tail,2))==1&&Pick>=0&&Hit(EKeys::F9,Pick),
            TEXT("removal restores factory section even with other fittings present")))return;
    }
    if(Stage==28)
    {
        if(!Test(CorrectRear(H->BenchProp,H->BenchLayers,2)&&Hit(EKeys::Enter),TEXT("refit returned stock on same preview component")))return;
    }
    if(Stage==29)
    {
        if(!Test(GunTarget.Piece.State.Butt==2&&GunTarget.Order==37&&!L.Count(Fitting(Tail,2))&&
            CorrectRear(H->BenchProp,H->BenchLayers,2)&&V->FitReady(),TEXT("refit preserves exact ammunition and component state")))return;
        Finish();return;
    }
    Advance();
    if(Stage==2||Stage==20||Stage==23)Elapsed=.34f;
}
#endif
