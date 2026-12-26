#include "FogCabin.h"
#include "FogCabinLayout.h"
#include "GameFramework/Pawn.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "FogOrigin.h"
#include "Engine/World.h"

void AFogCabin::DrawDestinations(ARidgeHUD& H,float X,float Y,float Span)const
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    const float W=(Span-10.f)*.5f;
    const bool Locked=V->Suspended();
    const bool HasTent=V->Ledger.Camp.Pitched();
    for(int Slot=0;Slot<2;++Slot)
    {
        const float A=X+Slot*(W+10.f);
        const bool Hover=H.Over(A,Y,W,62);
        const auto Accent=Locked?Ash:Slot?SeaGlass:Brass;
        H.Plate(A,Y,W,62,Hover?SelectedInk:Opacity(Carbon,.92f),6);
        H.Panel(A,Y+1,3,60,Accent);
        H.Glyph(Locked?Icon::Pause:Slot?Icon::People:Icon::Hill,A+13,Y+19,24,Accent);
        H.Type(Slot?TEXT("多人联机"):TEXT("野外基地"),A+48,Y+19,W-92,19,Hover?Warm:Ivory,Heavy);
        H.Type(Locked?TEXT("先结束暂存行动"):Slot?TEXT("局域网 · 2 至 4 人"):
            HasTent?TEXT("返回帐篷"):FogReach::Member(*PC).IsValid()?TEXT("选址与扎营"):V->bWriteBlocked?TEXT("仅可查看地形"):TEXT("查看地形 · 船舱 K 登记"),
            A+48,Y+43,W-55,15,Locked?Warm:Paper);
        H.KeyTag(A+W-38,Y+19,26,Slot?TEXT("I"):TEXT("5"),Hover);
        H.Buttons.Add({{A,Y},{W,62},Slot?EKeys::I:EKeys::Five});
    }
}

void ARidgeHUD::CabinUI(AFogCabin* Space)
{
    using namespace FogStyle;
    const auto* PC=Space->PC.Get();
    const auto* V=PC->Voyage();
    if(!V)return;
    Left=Top=0;
    if(!DispatchFont)SetupArtwork();
    if(Space->Reach.Active()){Space->Reach.Draw(*this,*Space);return;}
    if(Space->Shore.Active())
    {
        Space->Shore.Draw(*this,Canvas);
        Box(Width*.5f-15,(Height-768)*.5f+18,162,46,V->Ledger.Camp.Pitched()?TEXT("5  返回基地"):TEXT("5  基地选址"),EKeys::Five);
        if(GetWorld()->GetTimeSeconds()<Space->MessageUntil&&!Space->Hint.IsEmpty())
        {
            Panel(Width*.5f-230,Height*.5f-32,460,64,Shade);
            Type(Space->Hint,Width*.5f-214,Height*.5f,428,19,Warm,Heavy,.5f);
        }
        return;
    }
    if(Space->DeckShift>=0){DeckUI(Space);return;}
    if(Space->Resting())
    {
        const float Curtain=Space->BerthFade();
        if(Curtain>0.f)Panel(0,0,Width,Height,Opacity(FLinearColor::Black,Curtain));
        if(Space->RestTime>.3f&&Curtain<.75f)
            Type(TEXT("Esc   跳过"),Width-176,Height-49,136,15,Opacity(Paper,.64f*(1.f-Curtain)),Body,1);
        return;
    }
    const auto Screen=Space->Panel;
    const auto& Save=V->Ledger.Cabin;
    if(Screen==ECabinPage::Window)
    {
        const float B=Height-125;
        const int Route=V->Suspended()?V->Round.MapId:V->MapId;
        const int Weather=V->Suspended()?V->Round.Level:V->Level;
        const bool Known=V->Ledger.HasNote(Route==1?FogWatch::East:FogWatch::North);
        Plate(42,B,324,81,Opacity(Carbon,.84f),8);
        Panel(42,B,3,81,Brass);
        Type(Weather==2?TEXT("栖潮湾    /    风暴预警"):Weather==1?TEXT("栖潮湾    /    涌浪"):TEXT("栖潮湾    /    轻浪"),60,B+22,276,19,Ivory,Heavy);
        const FString Signal=Fog::FieldName(Route);
        Type(Signal+(Fog::DistrictRaid(Route)?TEXT("    外围行动"):Known?TEXT("    电台已抄收"):TEXT("    等待回电")),60,B+55,290,15,Paper);
        Box(Width-338,B+39,142,41,TEXT("F4  行动台"),EKeys::F4);
        Box(Width-186,B+39,142,41,TEXT("Esc  离开"),EKeys::Escape);
        return;
    }
    if(Screen==ECabinPage::Drawer){DrawerUI(Space);return;}
    if(Screen==ECabinPage::Room)
    {
        // Fade the scene, not the controls. Esc and the clickable compass use the
        // same route whether the operator is beside the radio or across the room.
        const float Age=Space->GetGameTimeSinceCreation();
        if(Age<.5f)Panel(0,0,Width,Height,Opacity(Dark,1.f-FMath::SmoothStep(.14f,.5f,Age)));
        const bool Lit=Over(42,28,171,54);
        Plate(42,28,171,54,Lit?SelectedInk:Opacity(Carbon,.96f),6);
        Panel(42,29,3,52,Brass);
        Glyph(Icon::Compass,55,42,26,Brass);
        Type(TEXT("行动台"),90,45,72,20,Lit?Ivory:Warm,Heavy);
        Type(TEXT("整备与出击"),90,67,93,14,Paper);
        KeyTag(169,55,33,TEXT("Esc"),true);
        Buttons.Add({{42,28},{171,54},EKeys::Escape});
        // The storage doors are just behind the right shoulder at spawn.
        // Orient the hint to the real doors; Tab still works across the cabin.
        const bool OnLocker=Over(221,28,126,54);
        Plate(221,28,126,54,OnLocker?SelectedInk:Opacity(Carbon,.94f),6);
        Panel(221,29,3,52,SeaGlass);
        Type(TEXT("储物柜"),234,45,66,18,OnLocker?Warm:Ivory,Heavy);
        KeyTag(298,55,37,TEXT("Tab"),OnLocker);
        if(const APawn* PawnInCabin=PC->GetPawn())
        {
            const auto ToLocker=Space->GetActorLocation()+Cabin06::Interact[8].At-PawnInCabin->GetActorLocation();
            const double Bearing=FMath::FindDeltaAngleDegrees(PC->GetControlRotation().Yaw,ToLocker.Rotation().Yaw);
            const double AngleAbs=FMath::Abs(Bearing);
            const TCHAR* DirectionHint=AngleAbs<22.?TEXT("正前方"):AngleAbs>=158.?TEXT("正后方"):
                AngleAbs<65.?(Bearing>0?TEXT("右前方"):TEXT("左前方")):
                AngleAbs<98.?(Bearing>0?TEXT("右侧"):TEXT("左侧")):(Bearing>0?TEXT("右后方"):TEXT("左后方"));
            Type(DirectionHint,234,67,66,14,SeaGlass);
        }
        Buttons.Add({{221,28},{126,54},EKeys::Tab});
        Box(355,28,125,54,TEXT("F3  个人状态"),EKeys::F3);
        Space->DrawDestinations(*this,42,90,438);
        if(UFogOrigin::CanInvite(*PC))
            Box(Width-219,Height-114,177,37,PC->PersonalStory->Bound()?TEXT("K  补录经历"):TEXT("K  补录登记名"),EKeys::K);
        else if(!PC->PersonalStory&&V->Report==FogOrigin::ReadError)
        {
            Panel(Width*.5f-226,Height-141,452,39,Opacity(Carbon,.96f));
            Type(V->Report,Width*.5f-216,Height-121,432,17,Warm,Heavy,.5f);
        }
        Box(Width-219,Height-70,177,37,TEXT("Y  回看开场新闻"),EKeys::Y);
        if(!V->Suspended()&&PC->bDepartureHints&&!V->Ledger.Expeditions)
            Box(488,28,154,54,TEXT("O  选择起点"),EKeys::O);
        const float Intro=1.f-FMath::SmoothStep(4.f,6.f,Age);
        if(Intro>0.f)
        {
            Panel(42,Height-118,275,41,Opacity(Shade,.84f*Intro));
            Type(FString(TEXT("泊灯号   /   "))+UFogOrigin::Badge(*PC,TEXT("06"))+TEXT("  个人舱"),55,Height-98,247,18,Opacity(Ivory,Intro),Heavy);
        }
        Box(42,Height-70,PC->bCaptured?151:187,37,PC->bCaptured?TEXT("L  显示鼠标"):TEXT("L  返回视角"),EKeys::L);
        Type(Space->Hint,Width*.5f-240,Height-83,480,17,Ivory,Heavy,.5f);
        int I=Space->Target();
        if(I>=0)
        {
            const float A=Width*.5f-90,B=Height*.61f;
            Plate(A,B,180,42,Opacity(Carbon,.87f),6);
            KeyTag(A+11,B+21,26,TEXT("F"),true);
            Type(I==4?TEXT("电台 · 值班角"):Space->Title(I),A+48,B+21,122,17,Ivory,Heavy);
        }
        if(!PC->bCaptured)
            Type(TEXT("单击空白处进入视角"),240,Height-51,186,15,Ivory,Heavy);
        return;
    }
    FString Caption,Info;
    switch(Screen)
    {
        case ECabinPage::Passage:Caption=TEXT("公共区");Info=TEXT("泊灯号   /   06");break;
        case ECabinPage::Deck:Caption=TEXT("甲板调度");Info=TEXT("选择出发方式");break;
        case ECabinPage::Smith:Caption=TEXT("枪匠");Info=TEXT("装备维修与整备");break;
        case ECabinPage::Mess:Caption=TEXT("军营");Info=TEXT("值班与补给");break;
        case ECabinPage::Berth:Caption=TEXT("下铺");Info=FString::Printf(TEXT("压力   %d / 100"),Save.Stress);break;
        default:Caption=Space->Title(Space->Site);Info=TEXT("个人保管");break;
    }
    const float Arrival=Screen==ECabinPage::Passage?FMath::SmoothStep(.1f,.95f,Space->HallFocus):1.f;
    const float W=357,H=452,X=Width-W-48+32*(1.f-Arrival),Y=(Height-H)*.5f;
    Plate(X,Y,W,H,Opacity(Shade,.968f),12);
    Panel(X,Y,W,2,Brass);
    Type(Info,X+23,Y+31,W-46,15,Paper);
    Type(Caption,X+23,Y+68,W-46,29,Ivory,Heavy);
    Panel(X+22,Y+98,W-44,1,Rule);
    auto Row=[&](int N,const TCHAR* RowTitle,const TCHAR* Note,EFogGlyph Mark)
    {
        const FKey Shortcuts[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four};
        const float A=X+18,B=Y+112+N*62.f;
        const bool Lit=Over(A,B,W-36,57);
        Panel(A,B,W-36,57,Lit?SelectedInk:SteelPlate);
        Glyph(Mark,A+15,B+15,27,Lit?Warm:Paper);
        Type(RowTitle,A+57,B+18,W-152,17,Lit?Warm:Ivory,Heavy);
        Type(Note,A+57,B+39,W-152,14,Ash);
        KeyTag(A+W-81,B+28,28,FString::FromInt(N+1),Lit);
        Buttons.Add({{A,B},{W-36,57},Shortcuts[N]});
    };
    if(Screen==ECabinPage::Passage)
    {
        Row(0,TEXT("甲板"),TEXT("出发与维护"),Icon::Air);
        Row(1,TEXT("靶场"),TEXT("试射当前配枪"),Icon::Target);
        Row(2,TEXT("枪匠"),TEXT("改装与补给"),Icon::Repair);
        Row(3,TEXT("军营"),TEXT("委托与休息"),Icon::People);
    }
    else if(Screen==ECabinPage::Deck)
    {
        Row(0,TEXT("搭机"),TEXT("沉泵湾   /   高风险"),Icon::Air);
        Row(1,TEXT("乘车"),TEXT("北岭转运站   /   常规"),Icon::Freight);
        Row(2,TEXT("维护甲板"),TEXT("无风险    /    190 CR"),Icon::Repair);
        Row(3,TEXT("上岸访问"),TEXT("十七码头   /   电视台"),Icon::Radio);
    }
    else if(Screen==ECabinPage::Mess)
    {
        Row(0,TEXT("行动委托"),TEXT("查看与改接"),Icon::File);
        Row(1,TEXT("值班角"),TEXT("电台与记录"),Icon::Radio);
        Row(2,TEXT("用餐"),Save.Fed?TEXT("已补充"):TEXT("免费餐食与饮水"),Icon::Crate);
    }
    else if(Screen==ECabinPage::Smith)
    {
        Row(0,TEXT("装配"),TEXT("武器与防具"),Icon::Bench);
        Row(1,TEXT("市场"),TEXT("零件和物资"),Icon::Wallet);
        Row(2,TEXT("配装"),TEXT("穿戴与弹药"),Icon::Kit);
        Row(3,TEXT("报到"),Save.Issued==V->Ledger.Expeditions?TEXT("本次已登记"):TEXT("出击配给"),Icon::File);
    }
    else if(Screen==ECabinPage::Berth)
        Box(X+18,Y+120,W-36,49,TEXT("Enter  休息"),EKeys::Enter,true);
    Type(Space->Hint,X+21,Y+376,W-44,15,Warm);
    Box(X+18,Y+396,156,38,TEXT("F4  行动台"),EKeys::F4);
    Box(X+182,Y+396,157,38,TEXT("Esc  返回"),EKeys::Escape);
}
