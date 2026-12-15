#include "RidgeController.h"
#include "FogRun.h"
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
    const FLinearColor Chalk(.89f,.94f,.91f,1),Grey(.47f,.59f,.6f,1),Mint(.16f,.88f,.65f,1),
        Orange(1,.34f,.075f,1),Card(.013f,.027f,.038f,.91f),Deep(.009f,.018f,.025f,.97f),
        Border(.096f,.15f,.17f,.91f),Active(.087f,.245f,.226f,.99f);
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
    const float Points=FMath::Max(7.f,FMath::RoundToFloat(Scale*Size*.625f));
    // Canvas requires a live UFont, even when the Slate constructor accepts a composite font.
    const FSlateFontInfo Face(GEngine->GetLargeFont(),Points,Size>20?TEXT("Bold"):TEXT("Regular"));
    FCanvasTextItem TextRun(FVector2D(FMath::RoundToDouble(Left+X*Scale),FMath::RoundToDouble(Top+Y*Scale)),FText::FromString(Text),Face,Tint);
    TextRun.bCentreX=Centre;
    Canvas->DrawItem(TextRun);
}
void ARidgeHUD::Box(float X,float Y,float W,float H,const FString& Text,FKey Key,bool Lit)
{
    const bool Hover=CursorPos.X>=X&&CursorPos.Y>=Y&&CursorPos.X<=X+W&&CursorPos.Y<=Y+H;
    Panel(X,Y,W,H,Hover?Border:Lit?Active:Card);
    if(Hover||Lit)Panel(X,Y+H-2,W,2,Hover?Orange:Mint);
    Label(Text,X+W*.5f,Y+H*.5f-8.5f,17,Hover?Chalk:Lit?Mint:Chalk,true);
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
    if(PC->MessageEnd>GetWorld()->GetTimeSeconds()&&!PC->bHelp&&!PC->bMenu)
    {
        float At=PC->Page!=EFogPage::Field?Height-52:PC->bBag?Height-59:PC->Fog()?Height-149:Height-115;
        float W=FMath::Max(292.f,PC->Message.Len()*(PC->Fog()||PC->Page!=EFogPage::Field?15.f:9.4f)+44.f);
        Panel((Width-W)*.5f,At,W,32,Card);
        Panel((Width-W)*.5f,At,3,32,Orange);
        Label(PC->Message,Width*.5f,At+7,17,Chalk,true);
    }
}
void ARidgeHUD::InField(ARidgeController* PC,ARidgeCharacter* Ch)
{
    auto* R=Ch->Record();const auto& V=Ch->Vitals->Status;
    const bool Secured=R->Pack->Pieces(ERidgeItem::Relay)>0;
    const auto Goal=Secured?ERidgeStation::Return:ERidgeStation::Recorder;
    const FString Mode=Ch->View==ERidgeCamera::Follow?TEXT("CHASE"):Ch->View==ERidgeCamera::Front?TEXT("FRONT"):TEXT("EYES");
    if(Ch->View==ERidgeCamera::Front&&Ch->bClose)
    {
        Box(36,Height-68,162,36,TEXT("C   Change view"),EKeys::C);
        Box(204,Height-68,123,36,TEXT("J   Framing"),EKeys::J,true);
        return;
    }
    Panel(30,26,338,100,Card); Panel(30,26,4,100,Orange);
    Label(TEXT("RIDGE   /   06"),50,37,22,Chalk);
    Label(TEXT("FIELD  TRIAL"),221,41,14,Mint);
    Ink(50,69,347,69,Border,1);
    Label(Secured?TEXT("Return the log to the orange gate"):R->Passed()?TEXT("Collect the relay log beyond the walls"):TEXT("Clear any lane    /    Hold W + SPACE"),50,80,17,Chalk);
    for(int I=0;I<4;++I)
    {
        Panel(51+I*76,109,66,4,R->LaneBits&(1<<I)?Mint:Border);
    }
    const float T=R->StartTimeSeconds>0?Ch->Clock()-R->StartTimeSeconds:0;
    Panel(Width-251,26,221,68,Card);
    Label(TimeText(T),Width-235,34,29,Chalk);
    Label(FString::Printf(TEXT("LAP  %02d"),R->Finishes+1),Width-114,42,15,Mint);
    Label(R->BestSeconds>0?TEXT("BEST   ")+TimeText(R->BestSeconds):TEXT("BEST   --:--.--"),Width-234,69,14,Grey);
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
            const FString S=It->Kind==ERidgeStation::Recorder?TEXT("RELAY"):It->Kind==ERidgeStation::Return?TEXT("RETURN"):It->Kind==ERidgeStation::Supply?TEXT("SUPPLY"):It->Kind==ERidgeStation::Locker?TEXT("LOAD"):It->Kind==ERidgeStation::Depot?TEXT("DEPOT"):TEXT("DUMMY");
            Panel(X-55,Y-21,110,23,Card);Label(FString::Printf(TEXT("%s  %.0fm"),*S,(Loc-Ch->GetActorLocation()).Size2D()*.01f),X,Y-17,14,It->Kind==Goal?Mint:Chalk,true);
            Ink(X-5,Y+4,X,Y+10,Chalk,2);Ink(X,Y+10,X+5,Y+4,Chalk,2);
        }
    }
    const float Base=Height-96;
    const FString Status=Ch->Transit.IsClimb()?TEXT("TRAVERSE"):Ch->Transit.Kind==ERidgeAction::Slide?TEXT("SLIDE"):
        Ch->GetCharacterMovement()->IsFalling()?TEXT("AIR"):Ch->Stance==ERidgeStance::Prone?TEXT("PRONE"):Ch->Stance==ERidgeStance::Low?TEXT("CROUCH"):
        Ch->GetVelocity().Size2D()<4?TEXT("STAND"):Ch->Sprinting()?TEXT("SPRINT"):Ch->bWalk?TEXT("WALK"):TEXT("RUN");
    Panel(30,Base,249,68,Card);
    Label(Status,46,Base+9,17,Chalk);
    Label(FString::Printf(TEXT("%.1f m/s"),Ch->GetVelocity().Size2D()*.01),136,Base+10,15,Grey);
    Label(FString::Printf(TEXT("%d"),FMath::RoundToInt(V.Stamina)),229,Base+9,16,Mint);
    Panel(46,Base+34,217,5,Border); Panel(46,Base+34,2.17f*V.Stamina,5,V.Stamina<25?Orange:Mint);
    Label(FString::Printf(TEXT("%.1f kg     /     %d cells free"),R->Pack->Kg(),R->Pack->Capacity-R->Pack->Occupied()),46,Base+45,14,Grey);
    Box(Width-362,Height-66,113,38,TEXT("TAB   Pack"),EKeys::Tab,Reader);
    Box(Width-243,Height-66,96,38,TEXT("C   View"),EKeys::C);
    Box(Width-141,Height-66,111,38,TEXT("F1   Guide"),EKeys::F1);
    if(const auto* Station=Ch->Nearest())Box(Width*.5f-142,Height-70,284,39,TEXT("F     ")+Station->Prompt(Ch),EKeys::F,true);
    else
    {
        FRidgeTransit Plan;
        if(Ch->CanTraverse(Plan))Box(Width*.5f-109,Height-70,218,38,Plan.Kind==ERidgeAction::Vault?TEXT("Hold SPACE    /   Vault"):TEXT("Hold SPACE    /   Climb"),EKeys::SpaceBar,true);
        else if(!PC->bCaptured)Box(Width*.5f-122,Height-67,244,36,TEXT("L    /    Click to look around"),EKeys::L);
    }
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
    Panel(X,Y,940,584,Deep);Panel(X,Y,940,3,Mint);
    Label(TEXT("FIELD  /  PACK"),X+32,Y+25,31,Chalk);
    Label(FString::Printf(TEXT("%.1f / %.0f kg    |    %d / %d cells"),P->Kg(),P->MaxKg,P->Occupied(),P->Capacity),X+312,Y+34,18,Grey);
    Box(X+765,Y+22,141,37,TEXT("TAB    Close"),EKeys::Tab);
    Ink(X+32,Y+81,X+908,Y+81,Border);
    Label(TEXT("CONTENTS"),X+32,Y+100,16,Mint);
    Label(TEXT("QTY           LOAD"),X+289,Y+100,15,Grey);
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
    Box(X+32,Y+483,229,47,TEXT("ENTER    Use / equip"),EKeys::Enter,true);
    Box(X+271,Y+483,162,47,TEXT("DEL    Remove"),EKeys::Delete);
    Label(TEXT("Select a row with the mouse or arrow keys"),X+32,Y+544,15,Grey);
    Ink(X+464,Y+105,X+464,Y+543,Border);
    Box(X+496,Y+99,183,35,TEXT("Your condition"),EKeys::Left,!PC->bHealth);
    Box(X+688,Y+99,217,35,TEXT("Training dummy"),EKeys::Right,PC->bHealth);
    auto* D=Ch->Partner();
    auto* Subject=PC->bHealth?D:Ch;
    if(!Subject||Subject->Vitals->Status.Zones.Num()!=7){Label(TEXT("Waiting for partner"),X+530,Y+202,20,Grey);return;}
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
    const TCHAR* Names[]={TEXT("Head"),TEXT("Chest"),TEXT("Left arm"),TEXT("Right arm"),TEXT("Left leg"),TEXT("Right leg"),TEXT("Core")};
    for(int I=0;I<7;++I)
    {
        Label(Names[I],X+694,B+I*38,17,Chalk);
        Label(V.Zones[I]<80?TEXT("Check"):TEXT("Ready"),X+849,B+I*38,16,Tone(I));
        Panel(X+694,B+23+I*38,210,2,Border);Panel(X+694,B+23+I*38,2.10f*V.Zones[I],2,Tone(I));
    }
    Ink(X+498,Y+477,X+907,Y+477,Border);
    Label(PC->bHealth?(V.bAssisted?TEXT("Drill complete"):TEXT("Use the wrap and patch beside the dummy")):FString::Printf(TEXT("Stamina  %.0f      /      Hydration  %.0f"),V.Stamina,V.Hydration),X+497,Y+499,18,Chalk);
    Label(TEXT("Left / right   Switch health view"),X+497,Y+544,15,Grey);
}
void ARidgeHUD::Guide(ARidgeController* PC,ARidgeCharacter* Ch)
{
    Panel(0,0,Width,Height,FLinearColor(.006f,.012f,.018f,.54f));
    const float X=Width*.5f,Y=Height*.5f;
    if(PC->bMenu)
    {
        Panel(X-266,Y-232,532,464,Deep);Panel(X-266,Y-232,532,3,Orange);
        Label(TEXT("RIDGE 06    /    SETTINGS"),X-234,Y-198,26,Chalk);
        Label(TEXT("The session stays live while you adjust controls."),X-234,Y-153,17,Grey);
        Label(FString::Printf(TEXT("Look sensitivity      %.1f"),PC->Sensitivity),X-234,Y-88,21,Chalk);
        Box(X+92,Y-97,64,40,TEXT("-"),EKeys::Left);Box(X+167,Y-97,64,40,TEXT("+"),EKeys::Right);
        Label(FString::Printf(TEXT("Sound effects        %d%%"),FMath::RoundToInt(100*PC->Volume)),X-234,Y-26,21,Chalk);
        Box(X+92,Y-35,64,40,TEXT("-"),EKeys::Down);Box(X+167,Y-35,64,40,TEXT("+"),EKeys::Up);
        Box(X-234,Y+52,465,46,TEXT("ESC      Resume, cursor released"),EKeys::Escape,true);
        Box(X-234,Y+111,220,43,TEXT("HOME    Restart lap"),EKeys::Home);
        Box(X-2,Y+111,233,43,TEXT("F     Exit to desktop"),EKeys::F);
        Label(TEXT("Click the field or press L to capture again."),X-234,Y+181,16,Grey);
        return;
    }
    Panel(X-490,Y-282,980,564,Deep);Panel(X-490,Y-282,980,3,Mint);
    Label(TEXT("FIELD  GUIDE"),X-454,Y-249,32,Chalk);
    Box(X+303,Y-246,147,36,TEXT("F1    Close"),EKeys::F1);
    Label(TEXT("Climb a numbered obstacle, take the relay log on the far side and return to the orange gate."),X-454,Y-190,19,Chalk);
    const TCHAR* A[][2]={
        {TEXT("W A S D"),TEXT("Move   /   Ctrl to walk")},{TEXT("Caps / W twice"),TEXT("Sprint")},{TEXT("Shift"),TEXT("Crouch   /   Slide while sprinting")},{TEXT("Z"),TEXT("Prone   /   Sprint to drop fast")},{TEXT("Tap Space"),TEXT("Jump on release")},{TEXT("Hold Space"),TEXT("Vault or climb from a clear face")},{TEXT("Q / E"),TEXT("Lean   /   Alt for slow lean")},{TEXT("Alt + A / D"),TEXT("Step out and back")},{TEXT("Z, Q / E, Space"),TEXT("Dodge from prone")}};
    const TCHAR* B[][2]={
        {TEXT("L / Esc"),TEXT("Capture   /   Release and settings")},{TEXT("Middle drag"),TEXT("Look independently")},{TEXT("C / J"),TEXT("Change camera   /   Framing")},{TEXT("F"),TEXT("Use a nearby station")},{TEXT("Tab / B"),TEXT("Pack   /   Dummy condition")},{TEXT("1 / 4 / H"),TEXT("Reader   /   Stow   /   Change hand")},{TEXT("M"),TEXT("Mirror your pose on the dummy")},{TEXT("F2 to F5"),TEXT("Restart at a practice lane")},{TEXT("Home"),TEXT("Restart at the entrance")}};
    for(int I=0;I<9;++I)
    {
        const float Row=Y-129+I*37;
        Label(A[I][0],X-454,Row,17,Mint); Label(A[I][1],X-295,Row,17,Chalk);
        Label(B[I][0],X+23,Row,17,Mint); Label(B[I][1],X+165,Row,17,Chalk);
    }
    Label(TEXT("A lane restart ends the active lap. Equipment and best times last for this session."),X-454,Y+228,17,Grey);
}
