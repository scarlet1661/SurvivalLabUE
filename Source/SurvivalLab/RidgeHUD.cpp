#include "RidgeController.h"
#include "FogAmounts.h"
#include "FogVisit.h"
#include "FogParty.h"
#include "FogOrigin.h"
#include "FogCabin.h"
#include "ClinicBoard.h"
#include "FogRun.h"
#include "FogBuddy.h"
#include "FogStyle.h"
#include "RidgeSession.h"
#include "RidgeCharacter.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "Engine/Font.h"
#include "CanvasItem.h"
#include "Fonts/SlateFontInfo.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"

namespace
{
    const FLinearColor PressedFill=FogStyle::SelectedInk;
    FString TimeText(float Seconds)
    {
        int32 N=FMath::Max(0,FMath::FloorToInt(Seconds*100));
        return FString::Printf(TEXT("%02d:%02d.%02d"),N/6000,N/100%60,N%100);
    }
}
void ARidgeHUD::Panel(float X,float Y,float W,float H,FLinearColor C)
{ DrawRect(C,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale); }
void ARidgeHUD::Ink(float X,float Y,float A,float B,FLinearColor C,float T)
{DrawLine(Left+X*Scale,Top+Y*Scale,Left+A*Scale,Top+B*Scale,C,FMath::Max(.8f,T*Scale));}
void ARidgeHUD::Label(const FString& Text,float X,float Y,float Size,FLinearColor Tint,bool Centre)
{
    const float Max=Centre?2.f*FMath::Min(X,Width-X):Width-X;
    Type(Text,Centre?X-Max*.5f:X,Y+Size*.55f,Max,Size,Tint,Size>=20?FogStyle::Heavy:FogStyle::Body,Centre?.5f:0.f);
}
void ARidgeHUD::Box(float X,float Y,float W,float H,const FString& Text,FKey Key,bool Lit)
{
    using namespace FogStyle;
    const bool Hover=Over(X,Y,W,H);
    const float Light=Highlight(X,Y,Hover);
    const auto Base=Lit?PressedFill:SteelPlate;
    const auto Edge=Lit?Brass:SeaGlass;
    const auto Surface=FMath::Lerp(Base,Lit?FLinearColor(.213f,.122f,.044f):TabFill,Light);
    Wash(X,Y,W,H,Surface,FMath::Lerp(Surface,Carbon,.39f),true);
    Panel(X,Y,W,1,Opacity(Edge,(Lit?.38f:.14f)+.46f*Light));
    Panel(X,Y+H-1,W,1,Lit?Opacity(Brass,.76f):FMath::Lerp(Rule,SeaGlass,Light));
    if(Light>0.f||Lit)Panel(X,Y,3,H,Lit?Brass:Opacity(Edge,Light));
    if(Text==TEXT("<")||Text==TEXT(">"))
        Glyph(Text==TEXT("<")?Icon::Prev:Icon::Next,X+W*.5f-11,Y+H*.5f-11,22,Hover?Brass:Ivory);
    else if(!Text.IsEmpty())
    {
        FString Hot,Task;
        if(Text.Split(TEXT("  "),&Hot,&Task)&&Hot.Len()<=6&&Hot.Len()>0&&Hot[0]<128&&H>=31&&W>74)
        {
            Task.TrimStartAndEndInline();
            const float Tag=FMath::Clamp(float(TypeWidth(Hot,14,Heavy))+7.f,23.f,W*.4f);
            const float Pad=W<115.f?6.f:11.f;
            KeyTag(X+Pad,Y+H*.5f,Tag,Hot,Lit||Hover);
            Type(Task,X+Tag+Pad+10,Y+H*.5f,W-Tag-2*Pad-10,H<40?15:17,Hover?Ivory:Lit?Warm:Ivory,Lit?Heavy:Body,W<155?.5f:0.f);
        }
        else Type(Text,X+7,Y+H*.5f,W-14,17,Lit?Warm:Ivory,Lit?Heavy:Body,.5f);
    }
    Buttons.Add({{X,Y},{W,H},Key});
}
bool ARidgeHUD::DispatchClick(float X,float Y,bool Context)
{
    const FVector2D Point((X-Left)/Scale,(Y-Top)/Scale);
    auto* OwnerPC=Cast<ARidgeController>(PlayerOwner);
    if(OwnerPC&&OwnerPC->PersonalVitals)
    {
        for(const auto& B:Buttons)
        {
            const auto D=Point-B.P;
            if(B.Key==EKeys::Escape&&D.X>=0&&D.Y>=0&&D.X<B.Size.X&&D.Y<B.Size.Y)
            {OwnerPC->PersonalKey(EKeys::Escape);break;}
        }
        return true;
    }
    if(OwnerPC&&IndexItem>=0)
    {
        if(FogStore::IsBox(IndexItem)&&RoundSize.X>0&&Point.X>=RoundAt.X&&Point.X<RoundAt.X+RoundSize.X&&
            Point.Y>=RoundAt.Y&&Point.Y<RoundAt.Y+RoundSize.Y)
        {RoundGrab=Point;RoundStart=RoundAngle;bRoundGrab=true;return true;}
        for(const auto& B:Buttons)
        {
            const auto D=Point-B.P;
            if(D.X<0||D.Y<0||D.X>=B.Size.X||D.Y>=B.Size.Y)continue;
            if(!SourcePath.IsEmpty())return SourceKey(OwnerPC,B.Key,B.Index);
            if(B.Key==EKeys::F2&&B.Index>=0)
            {
                IndexItem=B.Index;IndexPair=INDEX_NONE;RoundSize=FVector2D::ZeroVector;Buttons.Reset();return true;
            }
            return IndexKey(OwnerPC,B.Key);
        }
        return true;
    }
    const bool Desk=OwnerPC&&OwnerPC->AtFittingDesk()&&OwnerPC->Voyage()&&OwnerPC->Voyage()->DeskPack.Goal;
    auto* Session=OwnerPC&&(OwnerPC->Page==EFogPage::Inventory||OwnerPC->Page==EFogPage::Transfer||
        OwnerPC->Page==EFogPage::Service)?OwnerPC->Fog():nullptr;
    const bool Packing=Desk||(Session&&Session->bReady&&!Session->R().Runners.IsEmpty()&&
        Session->Player().Activity==EFogActivity::PackRounds);
    const bool Turntable=OwnerPC&&(OwnerPC->Page==EFogPage::Inventory||
        (!Packing&&(OwnerPC->Page==EFogPage::Market||OwnerPC->Page==EFogPage::Service)));
    if(Turntable&&!ItemMenu.Open()&&!Dragging()&&
        Point.X>=RoundAt.X&&Point.X<RoundAt.X+RoundSize.X&&Point.Y>=RoundAt.Y&&Point.Y<RoundAt.Y+RoundSize.Y)
    {
        if(Context){RoundAngle=FVector2D(25,13);bRoundGrab=false;}
        else {RoundGrab=Point;RoundStart=RoundAngle;bRoundGrab=true;}
        return true;
    }
    if(Packing)
        {
            for(const auto& Button:Buttons)
            {
                if(Desk?Button.Index!=-128:
                   (Button.Key!=EKeys::Tab&&Button.Key!=EKeys::G&&Button.Key!=EKeys::Escape&&
                    !(Button.Key==EKeys::F&&Button.Index==-40)))continue;
                const auto D=Point-Button.P;
                if(D.X>=0&&D.Y>=0&&D.X<Button.Size.X&&D.Y<Button.Size.Y){OwnerPC->FogKey(Button.Key);return true;}
            }
            return true;
        }
    if(auto* PC=Cast<ARidgeController>(PlayerOwner);PC&&
       (PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Transfer||PC->AtFittingDesk()))
    {
        if(Context)
        {
            const bool Hit=PC->AtFittingDesk()?OpenLockerMenu(PC,Point):OpenItemMenu(PC,Point);
            if(Hit&&ItemMenu.Open()&&(PC->IsInputKeyDown(EKeys::LeftAlt)||PC->IsInputKeyDown(EKeys::RightAlt)))
                OpenIndex(PC,ItemMenu.Tile.Kind);
            return Hit;
        }
        if(ItemMenu.Open()&&ItemMenuClick(PC,Point))return true;
        if(!ItemMenu.Open()&&ItemShortcut(PC,Point))return true;
    }
    if(Context)return true;
    if(auto* PC=Cast<ARidgeController>(PlayerOwner);PC&&BeginDrag(PC,Point))return true;
    const FHotspot* Hit=nullptr;
    double Nearest=1.e20;
    for(const auto& Button:Buttons)
    {
        const auto D=Point-Button.P;
        if(D.X<0||D.Y<0||D.X>=Button.Size.X||D.Y>=Button.Size.Y)continue;
        const double Distance=Button.Key==EKeys::F12?1.e12:(D-Button.Size*.5).SizeSquared();
        if(Distance<Nearest){Nearest=Distance;Hit=&Button;}
    }
    if(Hit)
    {
        // A view change in Hotkey may invalidate the hotspot array.
        const auto B=*Hit;
        if(auto* PC=Cast<ARidgeController>(PlayerOwner))
        {
            if(PC->GunOpen()&&PC->Page==EFogPage::Service)
            {
                if(B.Key==EKeys::F10)
                {
                    PC->bGunDrag=true;PC->GunGrab=Point;
                    PC->GunOrigin=FVector2D(PC->GunYaw,PC->GunTilt);
                    return true;
                }
                return PC->GunInput(B.Key,B.Index);
            }
            if(PC->EditingKeys())
            {
                if(B.Key==EKeys::F10)PC->KeyPanelAction(B.Index);
                return true;
            }
            if(B.bNav)
            {
                const FKey To=B.Key;
                if(PC->Fog()||PC->Page==EFogPage::Field)return true;
                if(PC->Page!=EFogPage::Depot)PC->ViewPage(EFogPage::Depot);
                if(To.IsValid())PC->Hotkey(To);
                return true;
            }
            if(PC->Page==EFogPage::Fabricate||PC->Page==EFogPage::Workshop)
            {
                if(B.Key==EKeys::F10)
                {
                    if(PC->WorkPending<0){PC->WorkMaterial=B.Index;PC->WorkMore=0;}
                    return true;
                }
                if(B.Key==EKeys::F11){PC->FollowOrder(B.Index);return true;}
                if(B.Key==EKeys::F8){PC->WorkMore=B.Index;return true;}
            }
            if(PC->Page==EFogPage::Market)
            {
                auto* V=PC->Voyage();
                if(!V||V->Suspended())return true;
                if(B.Key==EKeys::F8||B.Key==EKeys::F11)
                {
                    if(MarketStamp!=V->Ledger.Revision)
                    {V->Report=TEXT("库存已变，请重新选择。");return true;}
                    if(B.Key==EKeys::F8)PC->SelectOffer(B.Index);
                    else if(V->Cart.Open())V->Report=TEXT("退出多选后再撤单");
                    else if(V->RecallListing(B.Index,MarketStamp))
                    {PC->OfferRow=INDEX_NONE;PC->OfferRevision=V->Ledger.Revision;}
                    return true;
                }
                if(B.Key==EKeys::F10)
                {
                    PC->PickRow(FogStore::Primary);
                    PC->CompareTier=B.Index;
                    return true;
                }
            }
            if(PC->AtFittingDesk()&&B.Key!=EKeys::F12)
            {
                const bool ShelfClick=B.P.X>=Width*.5f+287;
                if(B.Key==EKeys::F9&&!ShelfClick&&!B.bPin&&
                   (B.Index==FogStore::Primary||B.Index==FogStore::OtherPrimary))
                {
                    PC->FocusFitting(false);
                    const auto& Kit=PC->Voyage()->Selected;
                    const bool WasSecond=Kit.bSecondActive;
                    PC->PickRow(B.Index);
                    // Clicking the slung weapon makes it primary. Record the
                    // post-selection identity, since the next click hits it there.
                    if(!PC->bEditOther&&(B.Index==FogStore::Primary||WasSecond!=Kit.bSecondActive))
                        RifleTap(PC,Point,INDEX_NONE,FogStore::Primary);
                    else LastRifleClick=-10.;
                    return true;
                }
                if(B.Key==EKeys::F9&&!ShelfClick&&B.Index==FogStore::Vest&&RifleTap(PC,Point,INDEX_NONE,B.Index))return true;
            if(B.Key==EKeys::F9&&ShelfClick)
                {
                    PC->FocusFitting(true);
                    PC->PickRow(B.Index);
                    return true;
                }
                if(B.Key!=EKeys::Escape&&B.Key!=EKeys::E&&B.Key!=EKeys::Tab)
                    PC->FocusFitting(ShelfClick);
            }
            if(PC->Page==EFogPage::Health)
            {
                if(B.Key==EKeys::F8){PC->BeginFitDrag(Point,FFogBodyState::Count+B.Index);return true;}
                if(B.Key==EKeys::F9||B.Key==EKeys::F11){PC->BeginFitDrag(Point,B.Index);return true;}
                if(B.Key==EKeys::F10)
                {
                    PC->CarePick=B.Index;PC->MessageEnd=0;
                    if(PC->Runner())PC->Runner()->ItemCue(B.Index);
                    return true;
                }
            }
            if(B.Key==EKeys::F8)
            {
                if(auto* Run=PC->Fog();Run&&(PC->Page==EFogPage::District||(PC->Page==EFogPage::FieldOrders&&Run->R().City())))
                    Run->Track(0,B.Index,true);
                return true;
            }
            if((B.Key==EKeys::F12||B.bPin)&&(PC->Page==EFogPage::Depot||PC->Page==EFogPage::Loadout||PC->Page==EFogPage::Warehouse||PC->LiveKit()))
            {
                PC->BeginFitDrag(Point,B.bPin?B.Index:INDEX_NONE);
                return true;
            }
            if(B.Key==EKeys::BackSpace&&(PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Transfer))
            {
                auto* Run=PC->Fog();
                if(!Run||!Run->bReady||Run->R().bEnded||!FMath::IsWithin(B.Index,0,FogStore::WearSlots))return true;
                const int Tier=Run->Player().Worn.Rank[B.Index];
                if(Tier<0&&B.Index==FogStore::OtherPrimary&&(PC->Page==EFogPage::Inventory||PC->BagPick<0))
                {
                    if(Run->SelectPrimary(true))PC->PickRow(INDEX_NONE);
                    return true;
                }
                if(PC->Page==EFogPage::Inventory||Tier>0)
                {
                    PC->MessageEnd=0;
                    PC->PickRow(Tier>0?FogStore::Kind(B.Index,Tier):INDEX_NONE);
                    PC->WearPick=B.Index;PC->bItemInfo=false;
                if(Tier>0&&RifleTap(PC,Point,INDEX_NONE,B.Index))return true;
                    if(Tier>0&&PC->Runner())PC->Runner()->ItemCue(PC->Choice);
                    if(Tier>0)
                    {
                        DragWear=B.Index;DragKind=PC->Choice;DragSpec=Run->Player().Worn.Details[B.Index];
                        GrabCell=FIntPoint::ZeroValue;bTurnTile=false;
                    }
                    return true;
                }
                if(PC->BagPick>=0&&FogStore::IsGear(PC->Choice)&&FogStore::SlotOf(PC->Choice)==FogStore::FamilySlot(B.Index)&&
                    Tier!=FogStore::GradeOf(PC->Choice))
                {
                    if(Run->ChangeWear(PC->Choice,INDEX_NONE,false,PC->BagPick,nullptr,false,nullptr,B.Index))PC->PickRow(0);
                }
                else PC->Notice(Tier<0?TEXT("选一件同类装备替换借用件。"):TEXT("可将对应装备从背包拖至此处。"));
                return true;
            }
            if(B.Key==EKeys::F7)
            {
                if(PC->AtFittingDesk())
                {
                    const auto& Fit=PC->Voyage()->Selected;
                    if(!Fit.Pouches.IsValidIndex(B.Index)||Fit.Borrowed())return true;
                    const auto Ready=Fit.PocketGrid();
                    if(!Ready.Tiles.IsValidIndex(B.Index))return true;
                    DragPart=Ready.Tiles[B.Index];bPartOnSecond=Fit.bSecondActive;
                    DragKind=Fit.Pouches[B.Index];DragSpec=FFogSpec::Magazine(Fit.LayersAt(B.Index));
                    DragQuick=B.Index;GrabCell=FIntPoint::ZeroValue;bTurnTile=false;
                    if(PC->Runner())PC->Runner()->ItemCue(DragKind);
                }
                else if(PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Transfer)
                {
                    auto* Run=PC->Fog();
                    if(!Run||!Run->bReady||!Run->Player().Worn.Pouches.IsValidIndex(B.Index))return true;
                    const auto Ready=Run->Player().Worn.PocketGrid();
                    if(!Ready.Tiles.IsValidIndex(B.Index))return true;
                    DragPart=Ready.Tiles[B.Index];bPartOnSecond=Run->Player().Worn.bSecondActive;
                    DragKind=Run->Player().Worn.Pouches[B.Index];
                    DragSpec=FFogSpec::Magazine(Run->Player().Worn.LayersAt(B.Index));
                    PC->PickRow(DragKind);
                    if(PC->Runner())PC->Runner()->ItemCue(DragKind);
                    PC->bItemInfo=false;
                    DragQuick=B.Index;
                    GrabCell=FIntPoint::ZeroValue;bTurnTile=false;
                }
                PC->MessageEnd=0;PC->ReservePick=B.Index;PC->BagPick=INDEX_NONE;
                return true;
            }
            if(B.Key==EKeys::F11)
            {
                if(auto* Run=PC->Fog();Run&&(PC->Page==EFogPage::Transfer||PC->Page==EFogPage::Inventory))
                {
                    const int At=SafeCellAt(Point);
                    const int Index=SafeBoard.At(At);
                    const auto& W=Run->Player();
                    if(At!=INDEX_NONE?(Index==INDEX_NONE||SafeBoard.Tiles!=W.Vault||SafeBoard.Tiles[Index].Kind!=B.Index):
                        (W.Worn.Rank[FogStore::Safe]||W.Protected!=B.Index))return true;
                    PC->PickRow(B.Index);
                    PC->VaultPick=At==INDEX_NONE?FFogTile(B.Index,INDEX_NONE):SafeBoard.Tiles[Index];
                    PC->MessageEnd=0;
                    if(PC->Runner())PC->Runner()->ItemCue(B.Index);
                }
                return true;
            }
            if(B.Key==EKeys::Equals&&B.Index>=70&&B.Index<=110&&(PC->Page==EFogPage::Settings||PC->Page==EFogPage::Pause||PC->bMenu))
            {PC->SetViewDegrees(B.Index);return true;}
            if(B.Key==EKeys::F9){PC->PickRow(B.Index);return true;}
            if(B.Key==EKeys::F10){PC->Selected=FMath::Clamp(B.Index,0,5);return true;}
            if(B.Key==EKeys::SpaceBar){PC->bMouseSpace=true;PC->Key(B.Key);return true;}
            if(PC->bBag&&(B.Key==EKeys::Left||B.Key==EKeys::Right)){PC->bHealth=B.Key==EKeys::Right;return true;}
            PC->Hotkey(B.Key);return true;
        }
    }
    return false;
}
void ARidgeHUD::DrawHUD()
{
    Super::DrawHUD();
    if(!Canvas||!PlayerOwner)return;
    auto* PC=Cast<ARidgeController>(PlayerOwner);
    auto* Ch=PC?PC->Runner():nullptr;
    if(!Ch||!Ch->Record())return;
    if(PendingDisplays.Num())FinishDisplays();
    if(!PC->bBag)LastSubject.Reset();
    if(PC->Page!=EFogPage::Loadout&&PC->Page!=EFogPage::Warehouse&&PC->Page!=EFogPage::Depot&&!PC->LiveKit()){FitCode=-3;LiveSpan=0;}
    const bool CanInspect=IndexItem>=0?FogStore::IsBox(IndexItem):
        PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Market||PC->Page==EFogPage::Service;
    if(!CanInspect||RoundSize.X<=0||!PC->bShowMouseCursor)bRoundGrab=false;
    RoundSize=FVector2D::ZeroVector;
    Buttons.Reset();PocketSites.Reset();CellSide=QuickSide=QuickWidth=SafeSide=SearchSide=StagedSide=0;
    bReadLarge=PC->bLargePrint;
    Scale=FMath::Max(.35f,FMath::Min(Canvas->SizeX/1366.f,Canvas->SizeY/768.f));
    Width=Canvas->SizeX/Scale;Height=Canvas->SizeY/Scale;
    float X,Y;
    const FVector2D Before=CursorPos;
    CursorPos=!PC->bAway&&PC->bShowMouseCursor&&PC->GetMousePosition(X,Y)?FVector2D(X/Scale,Y/Scale):FVector2D(-300,-300);
    if(Before.X>=0&&CursorPos.X>=0&&(CursorPos-Before).SizeSquared()>=1.)PC->bPointerHints=true;
    StepPaper(PC->Page);
    if((PC->Page==EFogPage::Resolve||GetNetMode()!=NM_Standalone)&&PC->InFog())
        if(auto* Match=GetNetMode()==NM_Standalone?PC->Fog():UFogBuddy::Field(PC);Match&&Match->Ride.Showing())
        {
            const auto& Ride=Match->Ride;
            if(Ride.Age>.65f&&Ride.Age<Ride.End-.32f)
                Type(TEXT("空格  跳过"),Width-176,Height-48,145,15,FLinearColor(.82f,.85f,.81f,.8f),FogStyle::Body,1.f);
            return;
        }
    if(PC->NewsAt>=0){DrawNews(PC);return;}
    if(PC->PersonalStory&&PC->PersonalStory->Active()){PC->PersonalStory->Draw(*this,*PC);return;}
    if(PC->bStartDepot){Panel(0,0,Width,Height,FLinearColor::Black);return;}
    if(auto* Call=UFogVisit::Get(GetWorld());Call&&Call->Together(GetWorld())){Call->Draw(*this,*PC);return;}
    if(auto* Room=UFogParty::Get(GetWorld());Room&&Room->Screen(*this,*PC))return;
    if(GetNetMode()!=NM_Standalone&&PC->InFog()){SquadView(PC,Ch);return;}
    if(PC->Page==EFogPage::Resolve)
        if(auto* Match=PC->Fog();Match&&Match->ShowingLoss())
        {
            if(Match->LossAge>2.78f)ReturnBook(PC,Match);
            Buttons.Reset();
            LossTransition(Match);
            return;
        }
    if(PC->PersonalVitals&&!PC->bChangingWorld)
    {
        Left=Top=0;
        PersonalCard(PC);
        return;
    }
    if(PC->Quarters&&PC->Quarters->Inside()&&PC->Page==EFogPage::Field)
    {
        CabinUI(PC->Quarters);
        return;
    }
    if(DrawFog(PC,Ch)){}
    else if(PC->bBag&&PC->Bay&&PC->Bay->Board&&PC->Bay->Here())
    {
        PC->Bay->Board->Draw(*this,*PC);
        return;
    }
    else if(PC->bBag)BagView(PC,Ch);
    else if(PC->bMenu||PC->bHelp)Guide(PC,Ch);
    else {InField(PC,Ch);if(Ch->View!=ERidgeCamera::Front||!Ch->bClose)EnterFog(PC);}
    if(PC->AtFittingDesk()&&PC->Voyage()->DeskPack.Goal)return;
    if(PC->Page==EFogPage::Inventory||PC->Page==EFogPage::Transfer||PC->Page==EFogPage::Service)
    {
        if(auto* Match=PC->Fog();Match&&Match->bReady&&!Match->R().Runners.IsEmpty()&&
            Match->Player().Activity==EFogActivity::PackRounds)
        {
            if(PC->Page==EFogPage::Service)
            {
                const auto& Job=Match->Player();
                PackingBar(Job.Pressing,1.f-Job.ActivityLeft/Job.ActivityTime,Width*.5f-158,Height*.5f+257,316,90);
            }
            return;
        }
    }
    if(PC->bHelp||PC->bMenu)return;
    const auto* Run=PC->Fog();
    if(PC->Page==EFogPage::Field&&Run&&Run->bReady&&Run->Player().Exit>=0)return;
    const bool Carry=PC->LiveKit()||PC->Page==EFogPage::Transfer;
    const bool HasNotice=PC->MessageEnd>GetWorld()->GetRealTimeSeconds()&&!PC->Message.IsEmpty();
    FString Banner=HasNotice?PC->Message:FString();
    if(Run&&Run->bReady&&!Run->R().bEnded&&!Run->R().Runners.IsEmpty()&&
        (Carry||PC->Page==EFogPage::Field)&&!Run->Sighting())
    {
        const auto& Self=Run->Player();
        Banner=Run->FieldFeed.Banner(Run->R().Elapsed,Banner,Carry,
            Self.Activity!=EFogActivity::None||!FFogFieldFeed::Danger(Self).IsEmpty()||
            (!Carry&&!PC->FirstSteps.LastLine.IsEmpty()));
    }
    if(Banner.IsEmpty())return;
    if(PC->Page!=EFogPage::Field&&!Carry&&PC->Page!=EFogPage::District)return;
    // During a stroke the lower notice band crosses the magazine lip,
    // especially at 70 degrees. Keep the timer and stop key at the bottom.
    const bool Feeding=PC->Page==EFogPage::Field&&!PC->bBag&&Run&&
        (Ch->Pose.PackStyle>=0||Ch->Pose.PressHold>0.f);
    if(Run&&PC->Page==EFogPage::Field&&!Run->Sighting()&&(Ch->bClose||PC->RemedyOpen()))return;
    // A live notice must not cover a guide action. Both headers reserve a gap.
    const bool InGuide=IndexItem>=0;
    const float At=InGuide?Height*.5f+(SourcePath.IsEmpty()?-274.f:-255.f):Carry?Height*.5f+306:PC->Page==EFogPage::District?Height*.5f-342:
        PC->bBag?Height-57:Feeding?198.f:Run?Height-153:Height-142;
    const float W=FMath::Clamp(Banner.Len()*16.f+62.f,274.f,Carry?705.f:508.f);
    const float Start=Width*.5f-W*.5f;
    const float Band=InGuide?(SourcePath.IsEmpty()?23.f:18.f):33.f;
    Plate(Start,At,W,Band,FogStyle::Carbon,5);
    const bool Stopped=Run&&Run->bReady&&Run->FieldFeed.Stopped(Run->R().Elapsed)&&Banner==Run->FieldFeed.Stop;
    const auto Accent=Stopped?FogStyle::Alert:FogStyle::Brass;
    Panel(Start,At,3,Band,Accent);
    if(Stopped)
    {
        const float Life=ItemSignals.bReduced?0.f:FMath::SmoothStep(0.f,.23f,float(2.-Run->FieldFeed.StopUntil+Run->R().Elapsed));
        Panel(Start+W-3,At,3,Band,Accent);
        if(!ItemSignals.bReduced)Panel(Start,At+Band-2,W*(1.f-Life),2,Accent);
    }
    Type(Banner,Start+15,At+Band*.5f,W-30,16,FogStyle::Paper,FogStyle::Body,.5f);
}
bool ARidgeHUD::ShowLedge(ARidgeCharacter* Ch,float Y)
{
    if(!Ch||Ch->Transit.IsBusy()||Ch->Stance!=ERidgeStance::Standing||Ch->Reach)
    {
        HintUntil=-1;
        return false;
    }
    // Cache only the on-screen hint. Pressing Space and the authority always
    // re-evaluate the actual route and landing with the current collision scene.
    const float Now=GetWorld()->GetTimeSeconds();
    const bool Flying=Ch->GetCharacterMovement()->IsFalling();
    if(HintOwner.Get()!=Ch||Now>=HintUntil||(bHintJump&&Flying)||(HintLedge.IsClimb()&&HintLedge.bAirCatch!=Flying))
    {
        HintOwner=Ch;
        HintUntil=Now+(Flying||Ch->Sprinting()?.048f:.098f);
        bHintJump=Ch->ProbeLedge(HintLedge)==ERidgeApproach::Jump;
    }
    if(!bHintJump&&!HintLedge.IsClimb())return false;
    const TCHAR* Text=bHintJump?TEXT("空格    跳上平台"):HintLedge.bAirCatch?TEXT("再按住空格    空中抓边"):
        HintLedge.Kind==ERidgeAction::Vault?TEXT("按住空格    翻越"):TEXT("按住空格    攀上平台");
    const auto* OwnerPC=Cast<ARidgeController>(PlayerOwner);
    const FString Title=OwnerPC&&OwnerPC->Fog()?FString(Text).Replace(TEXT("空格"),*OwnerPC->KeyName(EKeys::SpaceBar)):FString(Text);
    Box(Width*.5f-116,Y,232,39,Title,EKeys::SpaceBar,true);
    return true;
}
void ARidgeHUD::InField(ARidgeController* PC,ARidgeCharacter* Ch)
{
    using namespace FogStyle;
    auto* R=Ch->Record();const auto& V=Ch->Vitals->Status;
    const bool Secured=R->Pack->Pieces(ERidgeItem::Relay)>0;
    const auto Goal=Secured?ERidgeStation::Return:ERidgeStation::Recorder;
    const FString Mode=Ch->View==ERidgeCamera::Follow?TEXT("跟随"):Ch->View==ERidgeCamera::Front?TEXT("正面"):TEXT("第一人称");
    if(Ch->View==ERidgeCamera::Front&&Ch->bClose)
    {
        Box(36,Height-68,162,36,TEXT("C   切换镜头"),EKeys::C);
        Box(204,Height-68,123,36,TEXT("J   近景"),EKeys::J,true);
        return;
    }
    Wash(0,0,Width,147,Carbon,Ghost,true);
    Wash(0,Height-152,Width,152,Ghost,Carbon,true);
    Mark(37,26,41,Brass);
    Type(TEXT("基地训练场"),92,45,189,24,Ivory,Heavy);
    Type(TEXT("06   /   北岭"),246,46,117,15,Ash);
    Type(Secured?TEXT("将记录带回起点"):R->Passed()?TEXT("到墙后领取中继记录"):TEXT("越过一个编号障碍"),
        39,86,334,17,Paper);
    for(int I=0;I<4;++I)
    {
        const bool Done=(R->LaneBits&(1<<I))!=0;
        Panel(40+I*73,109,66,4,Done?Moss:Rule);
        if(Done)Panel(40+I*73,109,5,4,Ivory);
    }
    const float T=R->StartTimeSeconds>0?Ch->Clock()-R->StartTimeSeconds:0;
    const float ClockX=Width-285;
    Glyph(Icon::Clock,ClockX,33,24,Ash);
    Type(TimeText(T),ClockX+36,45,123,33,Ivory,Dial);
    Type(FString::Printf(TEXT("第 %02d 圈"),R->Finishes+1),ClockX+161,45,87,17,Warm,Heavy,1);
    Type(R->BestSeconds>0?TEXT("最佳   ")+TimeText(R->BestSeconds):TEXT("最佳   --:--.--"),ClockX+1,83,154,15,Paper);
    Type(Mode,ClockX+150,83,98,15,Ash,Body,1);
    if(Ch->Clinical->Operational()&&Ch->Clinical->Exam.Ready())
    {
        const auto& Exam=Ch->Clinical->Exam;
        const auto& State=Ch->Clinical->Drive;
        const auto& Bag=R->Shelf->Kit;
        const float BaseY=Height-133.f;
        const FLinearColor Mono(.84f,.84f,.84f,1.f),Dim(.32f,.32f,.32f,1.f);
        if(State.Dazzle>0.f)Panel(0,0,Width,Height,Opacity(Mono,FMath::SmoothStep(0.f,1.2f,State.Dazzle)));
        if(State.Darkness>.85f)Panel(0,0,Width,Height,FLinearColor(0,0,0,.94f));
        Type(Exam.bUnknown?FString(TEXT("生命    未知")):FString::Printf(TEXT("生命    %.0f"),Exam.HP),40,BaseY,112,17,Mono,Heavy);
        if(Exam.bUnknown)
        {
            for(int I=0;I<18;++I)Ink(156+I*8,BaseY+3,160+I*8,BaseY-3,Dim,1.5f);
        }
        else Meter(157,BaseY-2,144,4,Exam.HP*.01f,Mono);
        if(Exam.Adrenaline>0.)
        {
            const auto IncomingLabel=Exam.bUnknown?TEXT("受到攻击    反引号检查"):TEXT("肾上腺素");
            Type(FString::Printf(TEXT("%s    %d 秒"),IncomingLabel,FMath::CeilToInt32(Exam.Adrenaline)),39,BaseY-27,310,16,Mono,Heavy);
        }
        else if(Exam.Bleeding()||Exam.bDead)Type(Exam.Status(),39,BaseY-27,265,16,Mono,Heavy);
        if(Bag.Profiles.IsValidIndex(State.Slot)&&Bag.Loaded.IsValidIndex(State.Slot))
        {
            const auto& Tool=Bag.Profiles[State.Slot];
            const float X=Width-362;
            const double Cycle=Ch->Clock()*1.86;
            Type(Tool.Label,X,BaseY,148,18,Mono,Heavy);
            Type(FString::Printf(TEXT("%02d   /   %02d"),Bag.Loaded[State.Slot],Tool.Capacity),X+142,BaseY,186,24,Mono,Dial,1);
            const auto Info=State.bAction?FString(State.bFast?TEXT("快速换匣"):TEXT("换匣")):
                FString::Printf(TEXT("瞄准   %.2f 秒     收回   %.2f 秒"),State.Measured,State.OutTime);
            Type(Info,X,BaseY+26,268,15,Mono);
            Meter(X,BaseY+42,266,3,State.bAction?State.Phase:State.Focus,Mono);
            for(int I=0;I<32;I++)
            {
                const float Y=BaseY+31.f;
                Ink(X+278+I*1.5f,Y-4.f*FMath::Sin(Cycle+.17*I),X+279.5f+I*1.5f,Y-4.f*FMath::Sin(Cycle+.17*(I+1)),Mono,1.35f);
            }
            Meter(X+278,BaseY+42,49,3,FMath::Min(1.f,State.Kick*2.f),Mono);
        }
    }
    const bool Reader=R->Pack->bScanner;
    if((R->Passed()||Secured||Reader)&&Ch->View!=ERidgeCamera::Front)
    {
        for(TActorIterator<ARidgeStation> It(GetWorld());It;++It)
        {
            if(It->Kind!=Goal&&!Reader)continue;
            const FVector Loc=It->GetActorLocation();
            if((Loc-Ch->GetActorLocation()).Size2D()<154)continue;
            const FVector P=Project(Loc+FVector(0,0,158));
            if(P.Z<=0||P.X/Scale<94||P.Y/Scale<125||P.X/Scale>Width-94||P.Y/Scale>Height-119)continue;
            const float X=P.X/Scale,Y=P.Y/Scale;
            const FString S=It->Kind==ERidgeStation::Recorder?TEXT("中继"):It->Kind==ERidgeStation::Return?TEXT("起点"):It->Kind==ERidgeStation::Supply?TEXT("补给"):It->Kind==ERidgeStation::Locker?TEXT("负重"):It->Kind==ERidgeStation::Depot?TEXT("基地"):TEXT("人偶");
            Plate(X-56,Y-24,112,25,Shade,5);
            Type(FString::Printf(TEXT("%s   %.0f 米"),*S,(Loc-Ch->GetActorLocation()).Size2D()*.01),X-50,Y-12,100,15,It->Kind==Goal?Warm:Paper,Body,.5f);
            Ink(X-5,Y+4,X,Y+10,Paper,2);Ink(X,Y+10,X+5,Y+4,Paper,2);
        }
    }
    const float Base=Height-102;
    const FString Status=Ch->Reach?TEXT("跨步"):Ch->Transit.IsClimb()?TEXT("攀爬"):Ch->Transit.Kind==ERidgeAction::Slide?TEXT("滑跪"):
        Ch->GetCharacterMovement()->IsFalling()?TEXT("腾空"):Ch->Stance==ERidgeStance::Prone?TEXT("趴下"):Ch->Stance==ERidgeStance::Low?TEXT("下蹲"):
        Ch->GetVelocity().Size2D()<4?TEXT("站立"):Ch->Sprinting()?TEXT("冲刺"):Ch->bWalk?TEXT("步行"):TEXT("跑步");
    Glyph(Icon::Person,39,Base+3,23,Paper);
    Type(Status,72,Base+15,64,18,Ivory,Heavy);
    Type(FString::Printf(TEXT("%.1f m/s"),Ch->GetVelocity().Size2D()*.01),148,Base+16,81,16,Paper);
    Glyph(Icon::Bolt,242,Base+6,19,Brass);
    Type(FString::FromInt(FMath::RoundToInt(V.Stamina)),258,Base+15,43,20,Ivory,Dial,1);
    Meter(39,Base+38,262,5,V.Stamina/100.f,V.Stamina<25?Warm:Moss,10);
    Type(FString::Printf(TEXT("%.1f kg       /       余 %d 格"),R->Pack->Kg(),R->Pack->Capacity-R->Pack->Occupied()),40,Base+66,256,15,Paper);
    Box(Width-362,Height-66,113,38,TEXT("Tab   背包"),EKeys::Tab,Reader);
    Box(Width-243,Height-66,96,38,TEXT("C   视角"),EKeys::C);
    Box(Width-141,Height-66,111,38,TEXT("F1   帮助"),EKeys::F1);
    if(const auto* Station=Ch->Nearest())Box(Width*.5f-142,Height-70,284,39,TEXT("F     ")+Station->Prompt(Ch),EKeys::F,true);
    else if(!ShowLedge(Ch,Height-70)&&!PC->bCaptured&&!Ch->Transit.IsBusy())
        Box(Width*.5f-122,Height-67,244,36,TEXT("L    控制或释放视角"),EKeys::L);
    if(Ch->View==ERidgeCamera::Eye&&Ch->Clinical->Drive.bHasArm)
    {
        Panel(Width*.5f-2,Height*.5f-2,4,4,Ivory);
        Ink(Width*.5f-10,Height*.5f,Width*.5f-6,Height*.5f,Carbon,2);
    }
}
void ARidgeHUD::BagView(ARidgeController* PC,ARidgeCharacter* Ch)
{
    using namespace FogStyle;
    auto* P=Ch->Record()->Pack.Get();
    const float X=(Width-1170)*.5f,Y=(Height-656)*.5f,A=X+33,B=X+590;
    PaperWindow(X,Y,1170,656,TEXT("训练背包"),TEXT("基地 06    /    独立训练装备"));
    Box(X+990,Y+19,147,40,TEXT("Tab  关闭"),EKeys::Tab);
    Glyph(Icon::Bag,A,Y+106,25,Brass);
    Type(FString::Printf(TEXT("%d / %d 格"),P->Occupied(),P->Capacity),A+38,Y+119,132,18,Ivory,Heavy);
    Meter(A+163,Y+115,171,8,float(P->Occupied())/FMath::Max(1,P->Capacity),Moss,10);
    Type(FogAmount::Load(P->Kg(),P->MaxKg),A+342,Y+119,163,18,Paper,Body,1);
    const EFogGlyph Emblems[]={Icon::Water,Icon::Repair,Icon::Patch,Icon::File,Icon::Weight,Icon::Scan};
    for(int I=0;I<6;++I)
    {
        const auto Item=ERidgeItem(I);const int N=P->Pieces(Item);
        const float T=Y+157+I*55;
        const auto InkTone=N?Ivory:Ash;
        Box(A,T,506,51,TEXT(""),EKeys::F10,I==PC->Selected);Buttons.Last().Index=I;
        Glyph(Emblems[I],A+17,T+12,27,I==PC->Selected?Warm:InkTone);
        Type(URidgePack::Label(Item),A+62,T+26,167,18,InkTone,Heavy);
        if(I==5&&P->bScanner)Type(P->bLeftHand?TEXT("左手"):TEXT("右手"),A+225,T+26,71,15,Moss);
        Type(FString::Printf(TEXT("× %d"),N),A+284,T+26,63,18,InkTone,Body,1);
        Type(FString::Printf(TEXT("%.2f kg"),URidgePack::Mass(Item)*N),A+372,T+26,112,17,InkTone,Body,1);
    }
    Type(TEXT("鼠标或上下键选择物品"),A,Y+519,496,16,Ash);
    ActionButton(A,Y+562,309,57,TEXT("Enter  使用或装配"),EKeys::Enter);
    Box(A+319,Y+562,187,57,TEXT("Del  放下"),EKeys::Delete);
    Panel(B-26,Y+105,1,515,Rule);
    Box(B,Y+102,263,44,TEXT("自身状态"),EKeys::Left,!PC->bHealth);
    Box(B+272,Y+102,276,44,TEXT("训练人偶"),EKeys::Right,PC->bHealth);
    auto* Subject=PC->bHealth?Ch->Partner():Ch;
    if(!Subject||Subject->Vitals->Status.Zones.Num()!=7)
    {
        Type(TEXT("等待人偶就位"),B,Y+340,548,20,Ash,Body,.5f);
        return;
    }
    const auto& V=Subject->Vitals->Status;
    Wash(B,Y+158,246,367,Shade,SteelPlate,true);
    HealthModel(Subject,B,Y+158,367);
    const TCHAR* Names[]={TEXT("头部"),TEXT("胸部"),TEXT("左臂"),TEXT("右臂"),TEXT("左腿"),TEXT("右腿"),TEXT("腹部")};
    const int Order[]={0,1,6,2,3,4,5};
    for(int Row=0;Row<7;++Row)
    {
        const int I=Order[Row];
        const float T=Y+171+Row*50;
        const bool Need=V.Zones[I]<80;
        const auto Tone=Need?Warm:Moss;
        Type(Names[I],B+270,T+12,65,17,Ivory,Heavy);
        Type(Need?TEXT("待处理"):TEXT("正常"),B+360,T+12,107,16,Need?Warm:Ash);
        Type(FString::FromInt(FMath::RoundToInt(float(V.Zones[I]))),B+470,T+12,71,22,Tone,Dial,1);
        Meter(B+270,T+32,271,4,V.Zones[I]*.01f,Tone,5);
    }
    StatusBand(B,Y+542,548,PC->bHealth?(V.bAssisted?FString(TEXT("训练完成")):
        FString(TEXT("在人偶旁使用训练绷带和修复贴"))):
        FString::Printf(TEXT("体力  %.0f      /      水分  %.0f"),V.Stamina,V.Hydration),V.bAssisted?Moss:Paper);
    Type(TEXT("左右键切换状态"),B,Y+610,516,16,Ash);
}
void ARidgeHUD::Guide(ARidgeController* PC,ARidgeCharacter* Ch)
{
    using namespace FogStyle;
    if(PC->bMenu)
    {
        if(PC->VideoSheet.Open()){ScreenPanel(PC);return;}
        const float X=(Width-718)*.5f,Y=(Height-493)*.5f;
        PaperWindow(X,Y,718,493,TEXT("基地设置"),TEXT("训练计时继续"));
        Controls(X+38,Y+96,642,PC);
        Panel(X+38,Y+249,642,1,Rule);
        Box(X+38,Y+270,409,52,TEXT("Esc  继续训练并释放鼠标"),EKeys::Escape,true);
        Box(X+457,Y+270,223,52,PC->bLargePrint?TEXT("T  文字    加大"):TEXT("T  文字    标准"),EKeys::T,PC->bLargePrint);
        Box(X+38,Y+333,315,45,TEXT("Home  重置本圈"),EKeys::Home);
        Box(X+365,Y+333,315,45,TEXT("F  退出游戏"),EKeys::F);
        Box(X+38,Y+391,315,42,TEXT("F4   窗口与分辨率"),EKeys::F4);
        Box(X+365,Y+391,315,42,TEXT("R   恢复常规设置…"),EKeys::R);
        Type(TEXT("调整后立即保存    /    点击空地或按 L 再次控制视角"),X+39,Y+462,641,16,Ash);
        return;
    }
    const float X=(Width-1152)*.5f,Y=(Height-650)*.5f;
    PaperWindow(X,Y,1152,650,TEXT("训练指南"),TEXT("越障    /    记录    /    返回"));
    Box(X+979,Y+20,139,39,TEXT("F1  关闭"),EKeys::F1);
    Glyph(Icon::Flag,X+34,Y+101,24,Brass);
    Type(TEXT("越过任意编号障碍，领取墙后的中继记录，再返回起点。"),X+72,Y+114,836,19,Ivory);
    const TCHAR* A[][2]={
        {TEXT("W A S D"),TEXT("移动，Ctrl 慢走")},{TEXT("Caps / 双击 W"),TEXT("冲刺")},{TEXT("Shift"),TEXT("蹲下，冲刺中滑跪")},{TEXT("Z"),TEXT("趴下，冲刺中快速卧倒")},{TEXT("点按空格"),TEXT("跳跃，可直接跳上平台")},{TEXT("按住空格"),TEXT("攀爬或翻越，空中再按抓边")},{TEXT("Q / E"),TEXT("探身，Alt 缓慢探身")},{TEXT("Alt + A / D"),TEXT("跨步与收回")},{TEXT("Z, Q / E, Space"),TEXT("趴下后侧闪")}};
    const TCHAR* B[][2]={
        {TEXT("L / Esc"),TEXT("控制视角，释放并打开设置")},{TEXT("按住中键"),TEXT("自由观察")},{TEXT("C / J"),TEXT("视角与景别")},{TEXT("F"),TEXT("与附近设施互动")},{TEXT("Tab / B"),TEXT("背包与人偶状态")},{TEXT("1 / 4 / H"),TEXT("启用、收起、换手")},{TEXT("M"),TEXT("人偶镜像动作")},{TEXT("F2 至 F5"),TEXT("在指定攀爬道起步")},{TEXT("Home"),TEXT("回到入口")}};
    for(int I=0;I<9;++I)
    {
        const float T=Y+157+I*45;
        for(int J=0;J<2;++J)
        {
            const float L=X+34+J*555;
            if(!(I%2))Panel(L,T,528,44,Shade);
            Type(J?B[I][0]:A[I][0],L+14,T+22,164,17,Warm,Heavy);
            Type(J?B[I][1]:A[I][1],L+186,T+22,327,17,Paper);
        }
    }
    Panel(X+34,Y+577,1082,1,Rule);
    Type(TEXT("换道重置本圈计时，保留装备和最佳成绩。    F7  人偶实验与重置"),X+34,Y+609,679,16,Ash);
    if(GetNetMode()==NM_Standalone)
        Type(TEXT("关闭指南后按 F6 返回行动基地"),X+753,Y+609,362,16,Paper,Body,1);
}
