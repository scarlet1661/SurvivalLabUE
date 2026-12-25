#include "RidgeController.h"
#include "FogOrigin.h"
#include "RidgeCharacter.h"
#include "FogRecord.h"
#include "FogCabin.h"
#include "ClinicRules.h"
#include "Engine/World.h"

bool ARidgeController::PersonalKey(FKey K)
{
    if(PersonalVitals)
    {
        if(K==EKeys::F3||K==EKeys::Escape||K==EKeys::RightMouseButton)
        {
            PersonalVitals.Reset();
            if(bPersonalCapture)SetCapture(true);
            bPersonalCapture=false;
        }
        else if(K==EKeys::LeftMouseButton)OnClick();
        return true; // no trade, equip, movement or navigation behind the card
    }
    return K==EKeys::F3&&OpenPersonal();
}

bool ARidgeController::OpenPersonal()
{
    if(PersonalVitals||bChangingWorld||InFog())return false;
    const bool Room=Page==EFogPage::Field&&Quarters&&Quarters->Inside();
    if(!Room&&Page!=EFogPage::Depot&&!AtFittingDesk()&&Page!=EFogPage::Market&&Page!=EFogPage::Bench&&
        Page!=EFogPage::Presets&&Page!=EFogPage::Contracts&&Page!=EFogPage::LinePlan&&Page!=EFogPage::Workshop&&
        Page!=EFogPage::Fabricate&&Page!=EFogPage::Watch)return false;
    if(Room&&(Quarters->Resting()||Quarters->DeckShift>=0||Quarters->CarryFrom>=0))return false;
    auto* V=Voyage();
    auto* H=Cast<ARidgeHUD>(GetHUD());
    if(!V||!H||H->IndexItem>=0||H->ItemMenu.Open()||H->Dragging()||bFitDrag||V->DeskPack.Goal)return true;
    if(V->Suspended())
    {
        if(V->Round.Runners.IsEmpty())return true;
        PersonalVitals=MakeShared<FFogBodyState>(V->Round.Runners[0].Condition);
        PersonalVitals->Sim.Inspect(true);
        PersonalVitals->LastReal=GetWorld()->GetRealTimeSeconds();
    }
    else
    {
        // No expedition patient exists in the cabin. Project real deployment defaults
        // on a detached patient, without consuming lunch, advancing RNG or starting a round.
        const auto* Rules=GetWorld()->GetSubsystem<UClinicRules>();
        if(!Rules||!Rules->bReady){Notice(TEXT("健康记录暂不可用"));return true;}
        PersonalVitals=MakeShared<FFogBodyState>();
        PersonalVitals->Bind(Rules->Data,1,0,false,0.);
        PersonalVitals->ApplyDeparture(V->Ledger.Cabin.Fed!=0,V->Ledger.Cabin.Stress);
    }
    bPersonalCapture=bCaptured;
    if(Room){ResetHeld();SetCapture(false);}
    return true;
}

void ARidgeHUD::PersonalCard(ARidgeController* PC)
{
    using namespace FogStyle;
    using namespace FogStore;
    const auto* V=PC->Voyage();
    if(!V||!PC->PersonalVitals)return;
    if(!DispatchFont)SetupArtwork();
    const auto* Away=V->Suspended()&&V->Round.Runners.Num()?&V->Round.Runners[0]:nullptr;
    const auto& GearNow=Away?Away->Worn:V->Selected;
    auto& State=*PC->PersonalVitals;
    if(Away&&State.Obscured())
    {
        // Inspect a detached copy only. Keep the match clock, reveal deadline,
        // adrenaline and actual patient's inspection progress frozen.
        const double Now=GetWorld()->GetRealTimeSeconds();
        State.Sim.RealTime(FMath::Max(0.,Now-State.LastReal),true);
        State.LastReal=Now;
    }
    const auto& S=State.Sim.S;
    const float X=Width*.5f-631,Y=(Height-706)*.5f,A=X+26,C=X+624,R=X+814,T=Y+99;
    PaperWindow(X,Y,1262,706,TEXT("个人状态"),Away?TEXT("行动中    /    离开时的记录"):TEXT("出发状态    /    当前配装"));
    Box(X+1094,Y+18,141,41,TEXT("Esc   返回"),EKeys::Escape);
    Panel(X+421,T,1,580,Rule);
    Panel(R-22,T,1,580,Rule);
    Glyph(Icon::Kit,A,T,22,Brass);
    Type(TEXT("穿戴装备"),A+32,T+11,175,21,Ivory,Heavy);
    Type(GearNow.Borrowed()?TEXT("借用装备"):GearNow.Empty()?TEXT("未穿戴"):TEXT("随身装备"),A+220,T+12,151,16,Ash,Body,1);
    const int Order[]={GearNow.PrimaryAt(0),GearNow.PrimaryAt(1),SideSlot,Helmet,Headset,Mask,Vest,Rig,Pack,Safe};
    static_assert(UE_ARRAY_COUNT(Order)==WearSlots);
    for(int I=0;I<WearSlots;++I)
    {
        const float B=T+36+I*48;
        const int Slot=Order[I],Tier=GearNow.Rank[Slot],Family=FamilySlot(Slot);
        const auto& Piece=GearNow.Details[Slot];
        Panel(A,B,372,44,Tier?Shade:Dark);
        if(Tier)Model(OutfitModel(Family,Tier,Piece.Mod,Piece.Sight),A+3,B+1,42);
        Type(I==0?TEXT("主武器 1"):I==1?TEXT("主武器 2"):FogStore::Name(Slot),A+50,B+22,76,15,Ash);
        Type(Tier?Variant(Family,Tier):FString(TEXT("空")),A+128,B+22,150,17,Tier?Ivory:Ash,Heavy);
        FString Value;
        if(Tier&&(Family==Primary||Slot==SideSlot))
        {
            const int AttachedId=Away&&Family==Primary?Away->MountedSupply(Slot):GearNow.Attached(Slot);
            if(IsMag(AttachedId))Value=FString::Printf(TEXT("%d / %d"),Rounds(AttachedId),ClipSize(AttachedId));
            else if(AttachedId==INDEX_NONE)Value=TEXT("无弹匣");
        }
        else if(Tier>0&&(Slot==Vest||Slot==Helmet))
            Value=FString::Printf(TEXT("%d / %d"),GearNow.Shell(Slot),Endurance(Kind(Slot,Tier)));
        else if(Slot==Rig)Value=FString::Printf(TEXT("%d / %d 格"),GearNow.Used(),RigCells(Tier));
        else if(Slot==Pack&&Tier)Value=FString::Printf(TEXT("%d 格"),V->Ledger.BagSpace(Tier));
        Type(Value,A+280,B+22,82,16,Paper,Body,1);
    }
    const auto& Carrier=GearNow.Details[Vest];
    auto Insert=[&](float U,const TCHAR* Name,const FFogInsert& BoardNow)
    {
        Type(Name,U,T+552,60,16,Ash);
        Type(BoardNow.Rank?FString::Printf(TEXT("%d级   %d / %d"),Effective(PlateKind(BoardNow.Rank),BoardNow.Wear),
             BoardNow.Left(),BoardNow.Max()):FString(TEXT("空")),U+58,T+552,117,16,BoardNow.Rank?Paper:Ash,Heavy);
    };
    Insert(A,TEXT("前板"),Carrier.Front);Insert(A+197,TEXT("后板"),Carrier.Back);

    if(PC->Page!=EFogPage::Field)
    {
        FVector2D Pins[WearSlots]{};
        OutfitSubject(PC,C,T+276,530,Pins);
    }
    else
    {
        // No dressed preview mesh in free walking mode. Display only real assigned contents.
        Type(TEXT("胸挂快取"),C-160,T+41,320,19,Paper,Heavy,.5f);
        const auto Pockets=GearNow.PocketGrid();
        if(Pockets.Width>0)DrawGrid(PC,Pockets,C-18*Pockets.Width,T+71,36,INDEX_NONE,Brass,false);
        Type(TEXT("背包"),C-160,T+205,320,19,Paper,Heavy,.5f);
        const auto& Packed=Away?Away->Layout:GearNow.Packed;
        FFogGrid Bag(BagWidth,V->Ledger.BagSpace(GearNow.Rank[Pack]));
        if(Bag.Capacity&&Bag.Restore(Packed))DrawGrid(PC,Bag,C-15*BagWidth,T+234,30,INDEX_NONE,Steel,false);
        else Type(Packed.IsEmpty()?TEXT("空"):TEXT("返回行动查看"),C-160,T+310,320,16,Ash,Body,.5f);
    }
    Type(PC->PersonalStory&&PC->PersonalStory->Signed()?
        PC->PersonalStory->Signal()+TEXT("    /    ")+FogOrigin::Names[PC->PersonalStory->Path]+
        (PC->PersonalStory->Port?FString(TEXT("  "))+FogOrigin::Ports[PC->PersonalStory->Port]:FString()):
        FString(PC->Runner()->IsSilver()?TEXT("SILVER H"):TEXT("06    /    行动员")),C-156,T+552,312,17,Paper,Heavy,.5f);

    Glyph(Icon::Pulse,R,T,23,Moss);
    Type(TEXT("健康"),R+33,T+11,130,21,Ivory,Heavy);
    if(!S.Ready())
    {
        Type(TEXT("返回行动后检查伤情"),R,T+70,420,18,Warm,Heavy);
        return;
    }
    if(State.Obscured())
    {
        Type(S.bInspecting?TEXT("本人 · 检查中"):TEXT("本人 · 伤情未知"),R,T+196,420,25,Paper,Heavy);
        Meter(R,T+229,420,5,float(S.Inspection),Brass);
        Type(S.bInspecting?TEXT("伤情未知 · 离开会中断检查"):TEXT("等待检查"),R,T+264,420,17,Ash);
        return;
    }
    Type(Away?TEXT("行动记录"):V->Ledger.Cabin.Fed?TEXT("已进食"):TEXT("出发时"),R+203,T+11,218,16,Ash,Body,1);
    const TCHAR* Labels[]={TEXT("健康"),TEXT("水分"),TEXT("饱腹"),TEXT("紧张")};
    const float Values[]={Away?Away->Link:float(S.HP),float(S.Water),State.Food,State.Stress};
    for(int I=0;I<4;++I)
    {
        const float B=T+53+I/2*52,U=R+(I%2)*222;
        const bool Warn=I==3?Values[I]>=50:Values[I]<40;
        const auto Tone=Warn?Warm:I==3?Ash:Moss;
        Type(Labels[I],U,B,94,16,Paper);
        Type(LexToString(FMath::RoundToInt(Values[I])),U+97,B,102,24,Warn?Warm:Ivory,Dial,1);
        Meter(U,B+18,199,4,Values[I]*.01f,Tone);
    }
    Type(TEXT("伤情记录"),R,T+163,176,17,Paper,Heavy);
    for(int I=0;I<FFogBodyState::Count;++I)
    {
        const auto& Part=State.Injuries[I];
        const float B=T+201+40*I;
        const auto Tone=Part.Major||Part.Disabled()?Alert:Part.Present()?Warm:Moss;
        Panel(R,B-20,421,1,Rule);
        Type(FFogBodyState::Name(I),R+4,B,80,17,Ivory,Heavy);
        Type(Part.StateText(),R+87,B,232,16,Part.Present()?Tone:Ash);
        Meter(R+329,B-2,91,4,1.f-.01f*Part.LocalHarm,Tone,5);
    }
    Type(Away?TEXT("返回行动后按 ")+PC->KeyName(EKeys::B)+TEXT(" 查看伤情和治疗"):TEXT("行动中     ")+PC->KeyName(EKeys::Tab)+TEXT("  背包    /    ")+PC->KeyName(EKeys::B)+TEXT("  健康"),R,T+572,421,15,Ash);
}
