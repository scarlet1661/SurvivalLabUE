#include "RidgeController.h"
#include "FogRun.h"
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
    const FLinearColor Chalk=FogStyle::Ivory,Grey=FogStyle::Ash,Mint=FogStyle::Moss,
        Orange=FogStyle::Brass,Card=FogStyle::Shade,Deep=FogStyle::Carbon,
        Border=FogStyle::Rule,PressedFill=FogStyle::SelectedInk;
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
    if(Text.IsEmpty())return;
    const float Points=FMath::Max(7.f,FMath::RoundToFloat(Scale*Size*.673f));
    // Canvas requires a live UFont, even when the Slate constructor accepts a composite font.
    const FSlateFontInfo Face(GEngine->GetLargeFont(),Points,Size>20?TEXT("Bold"):TEXT("Regular"));
    FCanvasTextItem TextRun(FVector2D(FMath::RoundToDouble(Left+X*Scale),FMath::RoundToDouble(Top+Y*Scale)),FText::FromString(Text),Face,Tint);
    TextRun.bCentreX=Centre;
    Canvas->DrawItem(TextRun);
}
void ARidgeHUD::Box(float X,float Y,float W,float H,const FString& Text,FKey Key,bool Lit)
{
    const bool Hover=CursorPos.X>=X&&CursorPos.Y>=Y&&CursorPos.X<=X+W&&CursorPos.Y<=Y+H;
    Panel(X,Y,W,H,Hover?Border:Lit?PressedFill:Card);
    if(Hover||Lit)Panel(X,Y,3,H,Hover?Chalk:Orange);
    if(!Text.IsEmpty())Label(Text,X+W*.5f,Y+H*.5f-9,17,Hover?Chalk:Lit?FogStyle::Warm:Chalk,true);
    Buttons.Add({FVector2D(X,Y),FVector2D(W,H),Key});
}
bool ARidgeHUD::DispatchClick(float X,float Y)
{
    const FVector2D Point((X-Left)/Scale,(Y-Top)/Scale);
    for(auto& B:Buttons)
    {
        const auto D=Point-B.P;
        if(D.X<0||D.Y<0||D.X>B.Size.X||D.Y>B.Size.Y)continue;
        if(auto* PC=Cast<ARidgeController>(PlayerOwner))
        {
            if(B.Key==EKeys::F8)
            {
                if(auto* Run=PC->Fog();Run&&PC->Page==EFogPage::District)
                    Run->Track(0,B.Index,true);
                return true;
            }
            if(B.Key==EKeys::F9){PC->Choice=B.Index;return true;}
            if(B.Key==EKeys::F10){PC->Selected=FMath::Clamp(int32((B.P.Y-(Height-584)*.5f-137)/48),0,5);return true;}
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
    Buttons.Reset();
    Scale=FMath::Max(.35f,FMath::Min(Canvas->SizeX/1366.f,Canvas->SizeY/768.f));
    Width=Canvas->SizeX/Scale;Height=Canvas->SizeY/Scale;
    float X,Y;
    CursorPos=PC->bShowMouseCursor&&PC->GetMousePosition(X,Y)?FVector2D(X/Scale,Y/Scale):FVector2D(-300,-300);
    if(DrawFog(PC,Ch)){}
    else if(PC->bBag)BagView(PC,Ch);
    else if(PC->bMenu||PC->bHelp)Guide(PC,Ch);
    else {InField(PC,Ch);if(Ch->View!=ERidgeCamera::Front||!Ch->bClose)EnterFog(PC);}
    if(PC->MessageEnd>GetWorld()->GetRealTimeSeconds()&&!PC->bHelp&&!PC->bMenu&&
        !(PC->Page==EFogPage::Field&&PC->Fog()&&PC->Fog()->bReady&&PC->Fog()->Player().Exit>=0))
    {
        float At=PC->Page!=EFogPage::Field?Height-52:PC->bBag?Height-59:PC->Fog()?Height-149:Height-115;
        float W=FMath::Max(292.f,PC->Message.Len()*(PC->Fog()||PC->Page!=EFogPage::Field?15.f:9.4f)+44.f);
        Panel((Width-W)*.5f,At,W,32,Card);
        Panel((Width-W)*.5f,At,3,32,Orange);
        Label(PC->Message,Width*.5f,At+7,17,Chalk,true);
    }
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
    if(HintOwner.Get()!=Ch||Now>=HintUntil||(HintLedge.IsClimb()&&HintLedge.bAirCatch!=Flying))
    {
        HintOwner=Ch;
        HintUntil=Now+(Flying||Ch->Sprinting()?.048f:.098f);
        Ch->CanTraverse(HintLedge);
    }
    if(!HintLedge.IsClimb())return false;
    const TCHAR* Text=HintLedge.bAirCatch?TEXT("再按住空格    空中抓边"):
        HintLedge.Kind==ERidgeAction::Vault?TEXT("按住空格    翻越"):TEXT("按住空格    攀上平台");
    Box(Width*.5f-116,Y,232,39,Text,EKeys::SpaceBar,true);
    return true;
}
void ARidgeHUD::InField(ARidgeController* PC,ARidgeCharacter* Ch)
{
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
    Wash(0,0,Width,158,FogStyle::Carbon,FLinearColor(.005f,.006f,.004f,0),true);
    Wash(0,Height-147,Width,147,FLinearColor(.005f,.006f,.004f,0),FogStyle::Carbon,true);
    Mark(48,30,37,Orange);
    Label(TEXT("北岭  /  06"),99,37,22,Chalk);
    Label(TEXT("基地训练场"),221,41,14,Mint);
    Ink(50,69,347,69,Border,1);
    Label(Secured?TEXT("将记录带回起点"):R->Passed()?TEXT("到墙后领取中继记录"):TEXT("向前靠近障碍，按住空格攀爬"),50,80,17,Chalk);
    for(int I=0;I<4;++I)
    {
        Panel(51+I*76,109,66,4,R->LaneBits&(1<<I)?Mint:Border);
    }
    const float T=R->StartTimeSeconds>0?Ch->Clock()-R->StartTimeSeconds:0;
    Label(TimeText(T),Width-235,34,29,Chalk);
    Label(FString::Printf(TEXT("第 %02d 圈"),R->Finishes+1),Width-114,42,15,Mint);
    Label(R->BestSeconds>0?TEXT("最佳   ")+TimeText(R->BestSeconds):TEXT("最佳   --:--.--"),Width-234,69,14,Grey);
    Label(Mode,Width-111,69,14,Grey);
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
            Panel(X-55,Y-21,110,23,Card);Label(FString::Printf(TEXT("%s  %.0fm"),*S,(Loc-Ch->GetActorLocation()).Size2D()*.01f),X,Y-17,14,It->Kind==Goal?Mint:Chalk,true);
            Ink(X-5,Y+4,X,Y+10,Chalk,2);Ink(X,Y+10,X+5,Y+4,Chalk,2);
        }
    }
    const float Base=Height-96;
    const FString Status=Ch->Transit.IsClimb()?TEXT("攀爬"):Ch->Transit.Kind==ERidgeAction::Slide?TEXT("滑行"):
        Ch->GetCharacterMovement()->IsFalling()?TEXT("腾空"):Ch->Stance==ERidgeStance::Prone?TEXT("趴下"):Ch->Stance==ERidgeStance::Low?TEXT("下蹲"):
        Ch->GetVelocity().Size2D()<4?TEXT("站立"):Ch->Sprinting()?TEXT("冲刺"):Ch->bWalk?TEXT("步行"):TEXT("跑步");
    Label(Status,46,Base+9,17,Chalk);
    Label(FString::Printf(TEXT("%.1f m/s"),Ch->GetVelocity().Size2D()*.01),136,Base+10,15,Grey);
    Label(FString::Printf(TEXT("%d"),FMath::RoundToInt(V.Stamina)),229,Base+9,16,Mint);
    Panel(46,Base+34,217,5,Border); Panel(46,Base+34,2.17f*V.Stamina,5,V.Stamina<25?Orange:Mint);
    Label(FString::Printf(TEXT("%.1f kg     /     余 %d 格"),R->Pack->Kg(),R->Pack->Capacity-R->Pack->Occupied()),46,Base+45,14,Grey);
    Box(Width-362,Height-66,113,38,TEXT("Tab   背包"),EKeys::Tab,Reader);
    Box(Width-243,Height-66,96,38,TEXT("C   视角"),EKeys::C);
    Box(Width-141,Height-66,111,38,TEXT("F1   帮助"),EKeys::F1);
    if(const auto* Station=Ch->Nearest())Box(Width*.5f-142,Height-70,284,39,TEXT("F     ")+Station->Prompt(Ch),EKeys::F,true);
    else if(!ShowLedge(Ch,Height-70)&&!PC->bCaptured&&!Ch->Transit.IsBusy())
        Box(Width*.5f-122,Height-67,244,36,TEXT("L    控制或释放视角"),EKeys::L);
    if(Ch->View==ERidgeCamera::Eye)
    {
        Panel(Width*.5f-2,Height*.5f-2,4,4,Chalk);
        Ink(Width*.5f-10,Height*.5f,Width*.5f-6,Height*.5f,Card,2);
    }
}
void ARidgeHUD::BagView(ARidgeController* PC,ARidgeCharacter* Ch)
{
    auto* R=Ch->Record();auto* P=R->Pack.Get();
    const float X=(Width-940)*.5f,Y=(Height-584)*.5f;
    Panel(0,0,Width,Height,FLinearColor(.006f,.014f,.016f,.57f));
    Panel(X,Y,940,584,Deep);Panel(X+33,Y+80,876,1,Border);
    Label(TEXT("训练背包"),X+32,Y+25,31,Chalk);
    Label(FString::Printf(TEXT("%.1f / %.0f kg     %d / %d 格"),P->Kg(),P->MaxKg,P->Occupied(),P->Capacity),X+312,Y+34,18,Grey);
    Box(X+765,Y+22,141,37,TEXT("Tab    关闭"),EKeys::Tab);
    Ink(X+32,Y+81,X+908,Y+81,Border);
    Label(TEXT("物品"),X+32,Y+100,16,Mint);
    Label(TEXT("数量          重量"),X+289,Y+100,15,Grey);
    for(int32 I=0;I<6;++I)
    {
        const ERidgeItem Item=ERidgeItem(I);const int N=P->Pieces(Item);
        const float V=Y+137+I*48;
        Box(X+32,V,401,44,TEXT(""),EKeys::F10,I==PC->Selected);
        const auto Tint=N?Chalk:Grey;
        Label(FString::Printf(TEXT("0%d"),I+1),X+45,V+13,15,Mint);
        Label(URidgePack::Label(Item),X+89,V+11,18,Tint);
        Label(FString::FromInt(N),X+300,V+11,18,Tint);
        Label(FString::Printf(TEXT("%.2f kg"),URidgePack::Mass(Item)*N),X+355,V+12,16,Tint);
        if(I==5&&P->bScanner)Label(P->bLeftHand?TEXT("[L]"):TEXT("[R]"),X+232,V+12,15,Mint);
    }
    for(int32 I=0;I<P->Capacity;++I)Panel(X+32+(I%20)*20,Y+445+(I/20)*12,17,8,I<P->Occupied()?Mint:Border);
    Box(X+32,Y+483,229,47,TEXT("Enter    使用或装配"),EKeys::Enter,true);
    Box(X+271,Y+483,162,47,TEXT("Del    放下"),EKeys::Delete);
    Label(TEXT("鼠标或方向键选择物品"),X+32,Y+544,15,Grey);
    Ink(X+464,Y+105,X+464,Y+543,Border);
    Box(X+496,Y+99,183,35,TEXT("自身状态"),EKeys::Left,!PC->bHealth);
    Box(X+688,Y+99,217,35,TEXT("训练人偶"),EKeys::Right,PC->bHealth);
    auto* D=Ch->Partner();
    auto* Subject=PC->bHealth?D:Ch;
    if(!Subject||Subject->Vitals->Status.Zones.Num()!=7){Label(TEXT("等待人偶就位"),X+530,Y+202,20,Grey);return;}
    const auto& V=Subject->Vitals->Status;
    const float A=X+596,B=Y+175;
    auto Tone=[&](int I){return V.Zones[I]<80?Orange:Mint;};
    // Original seven-region silhouette. Its table communicates state without colour.
    // Draw tapered strips from a centreline. All seven regions share the live readout.
    auto Shape=[&](int Side,int Zone,std::initializer_list<FVector> Rings)
    {
        const auto C=Tone(Zone);
        const auto Fill=FMath::Lerp(C,Deep,.33f);
        auto P=*Rings.begin();
        for(auto It=Rings.begin()+1;It!=Rings.end();++It)
        {
            const auto Q=*It;
            for(float I=P.Z;I<Q.Z;I+=1)
            {
                const auto Pt=FMath::Lerp(P,Q,(I-P.Z)/(Q.Z-P.Z));
                Panel(A+Side*Pt.X-Pt.Y,B+I,2*Pt.Y,1.15f,Fill);
            }
            for(float Edge:{-1.f,1.f})Ink(A+Side*P.X+P.Y*Edge,B+P.Z,A+Side*Q.X+Q.Y*Edge,B+Q.Z,C,1.25f);
            P=Q;
        }
    };
    Shape(1,0,{{0,4,0},{0,12,3},{0,15,10},{0,15,21},{0,12,30},{0,6,37},{0,7,43}});
    Shape(1,1,{{0,8,46},{0,26,52},{0,29,61},{0,24,83},{0,20,95}});
    Shape(1,6,{{0,20,99},{0,19,109},{0,26,126},{0,25,138},{0,15,145}});
    Ink(A,B+54,A,B+87,Card,1);
    Ink(A-16,B+105,A+16,B+105,Card,1);
    Ink(A-24,B+131,A+24,B+131,Card,2.5f);
    for(int S:{-1,1})
    {
        int I=S<0?2:3;
        Shape(S,I,{{34,3,55},{39,7,59},{41,9,68},{43,7,88},{45,5,98},{49,7,107},{55,4,131},{59,6,139},{61,5,149},{62,2,156}});
        Ink(A+S*41,B+99,A+S*50,B+97,Card,1.6f);
        Ink(A+S*51,B+130,A+S*60,B+127,Card,1.8f);
        I=S<0?4:5;
        Shape(S,I,{{16,9,145},{15,12,150},{15,12,162},{17,10,180},{17,7,202},{18,7,208},
                   {20,9,220},{21,7,234},{22,4,255},{22,5,263},{26,8,269},{29,9,275},{29,9,278}});
        Ink(A+S*10,B+203,A+S*24,B+203,Card,2);
        Ink(A+S*18,B+256,A+S*26,B+256,Card,1.5f);
    }
    const TCHAR* Names[]={TEXT("头部"),TEXT("胸部"),TEXT("左臂"),TEXT("右臂"),TEXT("左腿"),TEXT("右腿"),TEXT("腹部")};
    for(int I=0;I<7;++I)
    {
        Label(Names[I],X+694,B+I*38,17,Chalk);
        Label(V.Zones[I]<80?TEXT("待处理"):TEXT("正常"),X+849,B+I*38,16,Tone(I));
        Panel(X+694,B+23+I*38,210,2,Border);Panel(X+694,B+23+I*38,2.10f*V.Zones[I],2,Tone(I));
    }
    Ink(X+498,Y+477,X+907,Y+477,Border);
    Label(PC->bHealth?(V.bAssisted?TEXT("训练完成"):TEXT("在人偶旁使用训练绷带和修复贴")):FString::Printf(TEXT("体力  %.0f      /      水分  %.0f"),V.Stamina,V.Hydration),X+497,Y+499,18,Chalk);
    Label(TEXT("左右方向键切换状态图"),X+497,Y+544,15,Grey);
}
void ARidgeHUD::Guide(ARidgeController* PC,ARidgeCharacter* Ch)
{
    Panel(0,0,Width,Height,FogStyle::Veil);
    const float X=Width*.5f,Y=Height*.5f;
    if(PC->bMenu)
    {
        Panel(X-266,Y-232,532,464,Deep);Panel(X-266,Y-232,532,3,Orange);
        Label(TEXT("基地设置    /    06"),X-234,Y-198,26,Chalk);
        Label(TEXT("调整设置时训练场会继续运行。"),X-234,Y-153,17,Grey);
        Label(FString::Printf(TEXT("视角灵敏度     %.1f"),PC->Sensitivity),X-234,Y-88,21,Chalk);
        Box(X+92,Y-97,64,40,TEXT("-"),EKeys::Left);Box(X+167,Y-97,64,40,TEXT("+"),EKeys::Right);
        Label(FString::Printf(TEXT("游戏音量        %d%%"),FMath::RoundToInt(100*PC->Volume)),X-234,Y-26,21,Chalk);
        Box(X+92,Y-35,64,40,TEXT("-"),EKeys::Down);Box(X+167,Y-35,64,40,TEXT("+"),EKeys::Up);
        Box(X-234,Y+52,465,46,TEXT("Esc      继续训练并释放鼠标"),EKeys::Escape,true);
        Box(X-234,Y+111,220,43,TEXT("Home    重置本圈"),EKeys::Home);
        Box(X-2,Y+111,233,43,TEXT("F     退出游戏"),EKeys::F);
        Label(TEXT("点击空地或按 L 再次控制视角。"),X-234,Y+181,16,Grey);
        return;
    }
    Panel(X-490,Y-282,980,564,Deep);Panel(X-455,Y-199,907,1,Border);
    Label(TEXT("训练指南"),X-454,Y-249,32,Chalk);
    Box(X+303,Y-246,147,36,TEXT("F1    关闭"),EKeys::F1);
    Label(TEXT("越过任意编号障碍，领取墙后的中继记录，再返回起点。按 F6 回到行动基地。"),X-454,Y-190,19,Chalk);
    const TCHAR* A[][2]={
        {TEXT("W A S D"),TEXT("移动，Ctrl 慢走")},{TEXT("Caps / 双击 W"),TEXT("冲刺")},{TEXT("Shift"),TEXT("蹲下，冲刺中滑行")},{TEXT("Z"),TEXT("趴下，冲刺中快速卧倒")},{TEXT("点按空格"),TEXT("松开时起跳")},{TEXT("按住空格"),TEXT("翻越，跳起再按可抓边")},{TEXT("Q / E"),TEXT("探身，Alt 缓慢探身")},{TEXT("Alt + A / D"),TEXT("跨步与收回")},{TEXT("Z, Q / E, Space"),TEXT("趴下后侧闪")}};
    const TCHAR* B[][2]={
        {TEXT("L / Esc"),TEXT("控制视角，释放并打开设置")},{TEXT("按住中键"),TEXT("自由观察")},{TEXT("C / J"),TEXT("视角与景别")},{TEXT("F"),TEXT("与附近设施互动")},{TEXT("Tab / B"),TEXT("背包与人偶状态")},{TEXT("1 / 4 / H"),TEXT("启用、收起、换手")},{TEXT("M"),TEXT("人偶镜像动作")},{TEXT("F2 至 F5"),TEXT("在指定攀爬道起步")},{TEXT("Home"),TEXT("回到入口")}};
    for(int I=0;I<9;++I)
    {
        const float Row=Y-129+I*37;
        Label(A[I][0],X-454,Row,17,Mint); Label(A[I][1],X-295,Row,17,Chalk);
        Label(B[I][0],X+23,Row,17,Mint); Label(B[I][1],X+165,Row,17,Chalk);
    }
    Label(TEXT("换道会重置本圈计时。当前训练期间保留装备和最佳成绩。"),X-454,Y+228,17,Grey);
}
