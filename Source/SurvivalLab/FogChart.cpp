#include "FogService.h"
#include "FogRoom.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogWatch.h"
#include "FogWorkshop.h"
#include "FogCareer.h"
#include "FogBasin.h"
#include "Engine/Canvas.h"
#include "Engine/World.h"

#include "FogStyle.h"
#include "FogChartMarks.h"
#include "Engine/Texture2D.h"

// North is the top of the survey. The game compass points east at UE yaw 0.
void ARidgeHUD::ChartMargin(AFogRun* Run,float X,float Y,float W,float Gap,float Bottom,float K)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto* Walker=Run->Player().Body.Get();
    const bool Space=Gap>=36.f;
    const float Ruler=1000*K;
    const float A=Space?Y+Gap*.50f:Y+21;
    const float B=Space?Bottom+Gap*.50f:Bottom-21;
    if(Space)
    {
        Wash(X,Y,W,Gap,SeaInk,Carbon);
        Wash(X,Bottom,W,Gap,Shade,SeaInk);
        Panel(X,Y+Gap-1,W,1,Faint);
        Panel(X,Bottom,W,1,Faint);
        if(!S.bEnded)
        {
            auto Degrees=[](float Yaw)
            {
                return FMath::RoundToInt(FRotator::ClampAxis(Yaw+90.f))%360;
            };
            const float Mid=X+W*.5f;
            const int32 Facing=Degrees(Walker->AimHeading().Yaw);
            Type(FString::Printf(TEXT("朝向   %03d°"),Facing),X+72,A,135,16,Ivory,Heavy);
            float PathLength=0.f;
            auto Prev=Walker->FootPoint();
            int32 To=INDEX_NONE;
            for(const auto& Bend:Run->Hint)
            {
                PathLength+=FVector::Dist2D(Prev,Bend)*.01f;
                Prev=Bend;
            }
            if(!Run->R().bRouteMuted&&Run->NextTurn.IsSet())
                To=Degrees((Run->NextTurn.GetValue()-Walker->FootPoint()).Rotation().Yaw);
            if(To>=0)
            {
                Glyph(Icon::Pin,X+W-163,A-10,20,Moss);
                Type(FString::Printf(TEXT("前往   %03d°"),To),X+W-136,A,118,16,Moss,Heavy,1);
                Type(FString::Printf(TEXT("沿路线约   %.0f m"),PathLength),X+W-212,B,194,16,Moss,Heavy,1);
            }
            // A full turn, always north up. The lower tick is the next segment
            // of the traced path. It can point away from the final destination.
            const float Tick=(W-416)/360.f;
            for(int I=0;I<=36;++I)
            {
                const float P=X+208+I*Tick*10;
                const float R=I%9==0?7:I%3==0?5:2;
                Panel(P,A-R,1,2*R,I%9==0?Paper:Faint);
            }
            Panel(X+208+Facing*Tick-1.5f,A-11,3,14,Ivory);
            if(To>=0)Panel(X+208+To*Tick-2,A+3,4,9,Moss);
            if(Gap>80)
            {
                for(int I=0;I<=4;++I)
                {
                    const TCHAR* Names[]={TEXT("N"),TEXT("E"),TEXT("S"),TEXT("W"),TEXT("N")};
                    Type(Names[I],Mid+(I-2)*90*Tick-13,A-24,26,14,Paper,Dial,.5f);
                }
            }
        }
        else
        {
            Type(Fog::FieldName(S.MapId),X+65,A,W-90,17,Ivory,Heavy);
        }
        Type(FString::Printf(TEXT("已行   %.0f m"),S.Trip),X+W*.5f-84,B,168,16,Warm,Heavy,.5f);
    }
    else
    {
        Panel(X+6,A-15,43,30,Veil);
        Panel(X+6,B-13,Ruler+70,27,Veil);
    }
    Glyph(Icon::Up,X+9,A-10,19,Ivory);
    Type(TEXT("N"),X+29,A,18,18,Ivory,Dial);
    Panel(X+14,B-1,Ruler,2,Paper);
    for(int I=0;I<=4;++I)Panel(X+14+I*Ruler*.25f,B-(I%2==0?5:3),1.3f,I%2==0?8:5,Paper);
    Type(TEXT("10 m"),X+24+Ruler,B,46,15,Paper);
}

void ARidgeHUD::ChartPath(const TArray<FVector>& Path,FVector2D Centre,float K,FVector Here,bool Planned,bool Full)
{
    using namespace FogStyle;
    if(Path.IsEmpty())return;
    const auto At=[&](const FVector& P){return Centre+K*FVector2D(P);};
    const float Stroke=Full?(Planned?3.1f:1.85f):1.55f;
    auto Prev=At(Planned?Here:Path[0]);
    // Render the underlay in one pass. Separate outlining of every tiny
    // segment used to puncture the already painted trail on the next step.
    for(const auto& Point:Path)
    {
        const auto P=At(Point);
        if((P-Prev).SizeSquared()>.25)Ink(Prev.X,Prev.Y,P.X,P.Y,Dark,Stroke+2);
        Prev=P;
    }
    Prev=At(Planned?Here:Path[0]);
    float Station=30.f;
    for(const auto& Point:Path)
    {
        const auto P=At(Point);
        const float Span=(P-Prev).Size();
        if(Span>.5f)
        {
            Ink(Prev.X,Prev.Y,P.X,P.Y,Planned?Moss:Warm,Stroke);
            // Repeated arrowheads distinguish the forecast from the recorded
            // trail even on a monochrome display. Continue across short legs.
            if(Full&&Planned)
            {
                const auto D=(P-Prev)/Span;
                const FVector2D N(-D.Y,D.X);
                while(Station<Span)
                {
                    const auto Nose=Prev+D*Station;
                    for(int Sign:{-1,1})
                    {
                        const auto Tail=Nose-D*6.+N*(4.5*Sign);
                        Ink(Tail.X,Tail.Y,Nose.X,Nose.Y,Dark,4);
                        Ink(Tail.X,Tail.Y,Nose.X,Nose.Y,Ivory,2);
                    }
                    Station+=51;
                }
                Station-=Span;
            }
        }
        Prev=P;
    }
}

void ARidgeHUD::ChartBeacon(FVector2D P,bool Full,bool Arrived)
{
    using namespace FogStyle;
    const float Radius=Full?22.f:8.f;
    const auto Tone=Arrived?Moss:Brass;
    for(int I=0;I<32;++I)
    {
        if(Full&&I%8==4)continue;
        auto Offset=[&](float Rad){return P+FVector2D(FMath::Cos(Rad),FMath::Sin(Rad))*Radius;};
        const auto A=Offset(PI*I/16),B=Offset(PI*(I+1)/16);
        Ink(A.X,A.Y,B.X,B.Y,Tone,Full?2.1f:1.35f);
    }
}

void ARidgeHUD::FogMap(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool Full)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto& Me=Run->Player();
    const FVector Here=Me.Body->FootPoint();
    // All six districts share a survey datum, including the B1 spur. Never
    // clamp an out-of-bounds player to a fabricated point on the home map.
    if(Run->Circuit.Ready&&!S.bEnded)
    {
        const int Home=S.EntryMap();
        const FVector Location=Here+FFogCircuit::Origin(Home);
        const int Area=FFogCircuit::Region(Location);
        if(Area!=S.MapId&&!S.BetweenWards(Here))
        {
            Panel(X,Y,W,H,Shade);
            const float K0=FMath::Min(W/58700.f,(H-(Full?78:24))/32500.f);
            auto Point=[&](double U,double V){return FVector2D(X+W*.5+(U-18100.)*K0,Y+H*.5+(V-10550.)*K0);};
            const FVector2D Centres[]={{3450,0},{0,18700},{23000,0},{23000,10800},{38100,10800},{20400,21100}};
            auto Road=[&](FVector2D A,FVector2D B,bool Below=false)
            {
                const auto U=Point(A.X,A.Y),V=Point(B.X,B.Y);
                Ink(U.X,U.Y,V.X,V.Y,Below?Brass:Steel,Full?4.f:2.f);
            };
            Road({-7660,2140},{-7660,17030});Road({-7660,2140},{0,2140});Road({-7660,17030},{0,17030});
            Road({11970,0},{16150,0});Road({16150,3300},{18260,7600});Road({27152,14000},{27152,17900});
            Road({26600,10800},{31400,10800},true);Road({4900,20916},{13300,20916});
            for(int I=0;I<6;++I)
            {
                FVector2D C0=Point(Centres[I].X,Centres[I].Y);
                const double J=(I==0?8820:I==1?5370:7500)*K0,L0=(I==4?2700:3650)*K0;
                const auto Col=I==Home?Brass:I==Area?Moss:Steel;
                Panel(C0.X-J,C0.Y-L0,2*J,2*L0,Opacity(Col,I==Area?.46f:.18f));
                Panel(C0.X-J,C0.Y-L0,2*J,Full?3:1.5,Col);
                if(Full||W>310)
                {
                    const float TY=C0.Y+(I==0||I==2?-L0-13:L0+13);
                    Type(Fog::FieldName(I),C0.X-70,TY,140,Full?18:14,Ivory,Heavy,.5f);
                }
                else Type(FString::FromInt(I+1),C0.X-10,C0.Y,20,13,Ivory,Dial,.5f);
            }
            if(Full)
            {
                Type(FString(TEXT("六区路线    /    "))+ (Area<0?TEXT("连接通道"):Fog::FieldName(Area)),X+20,Y+25,W-40,19,Ivory,Heavy);
                Type(FString(TEXT("出发区    /    "))+Fog::FieldName(Home),X+20,Y+H-24,W-40,17,Brass,Heavy);
                Type(TEXT("B1   地下通道"),X+W-198,Y+H-24,178,16,Brass,Heavy,1);
            }
            ChartArrow(Point(Location.X,Location.Y),Me.Body->AimHeading().Yaw,Full,false);
            return;
        }
    }
    if(S.City()){StreetPlan(PC,Run,X,Y,W,H,Full);return;}
    const bool Street=S.MapId==0;
    const float WorldSpan=Street?18260.f:11420.f;
    const float K=FMath::Min(W/WorldSpan,H/8340.f);
    const float U=K*WorldSpan,V=K*8340.f,L=X+(W-U)*.5f,T=Y+(H-V)*.5f;
    const FVector2D C(L+K*5710.f,T+K*4170.f);
    const bool Live=Full&&!S.bEnded&&PC->Page==EFogPage::District;
    const int32 Target=S.bEnded?S.ExitUsed:S.bRouteMuted?INDEX_NONE:Run->Objective();
    auto At=[&](const FVector& P){return C+FVector2D(P)*K;};
    auto Stroke=[&](const FVector2D& A,const FVector2D& B,FLinearColor Tint,float D)
    {
        Ink(A.X,A.Y,B.X,B.Y,Opacity(Dark,.74f),D+2);
        Ink(A.X,A.Y,B.X,B.Y,Tint,D);
    };
    Panel(X,Y,W,H,Shade);
    auto* Survey=S.MapId==1?BasinPlan.Get():RidgePlan.Get();
    if(Survey)
    {
        DrawTexture(Survey,Left+L*Scale,Top+T*Scale,U*Scale,V*Scale,0,0,1,1,
            Full?FLinearColor(.57f,.68f,.75f):FLinearColor(.35f,.45f,.52f));
        Panel(L,T,U,V,Opacity(SteelPlate,Full?.14f:.26f));
    }
    if(Street)
    {
        // Distinguish E1 from E2 on the same orthophoto as the station.
        for(int Sign:{-1,1})
        {
            const auto Tint=Sign<0?Moss:Brass;
            Panel(C.X+7910*K,C.Y+(Sign<0?-2890:260)*K,4290*K,(Sign<0?3150:2630)*K,Opacity(Tint,.14f));
            Panel(C.X+4950*K,C.Y+(Sign*920-122)*K,3640*K,244*K,Opacity(Tint,.46f));
        }
    }
    if(S.MapId==1)
    {
        for(int I=0;I<2;++I)
        {
            const float Bank=C.X+Fog::Basin::X(I)*K;
            const float Flow=Fog::Basin::Flow(I,S.Elapsed);
            const FLinearColor Tint(.025f,.16f+.12f*Flow,.26f+.28f*Flow,.33f+.39f*Flow);
            Panel(Bank-Fog::Basin::HalfWidth*K,C.Y-Fog::Basin::HalfLength*K,
                2*Fog::Basin::HalfWidth*K,2*Fog::Basin::HalfLength*K,Tint);
            for(int J=-1;J<=1;++J)
            {
                const float Half=Fog::Basin::HalfDeck(J)*K;
                const float KY=C.Y+J*Fog::Basin::OuterDeck*K;
                const float DX=Fog::Basin::Board*K;
                Panel(Bank-DX,KY-Half,2*DX,2*Half,Opacity(SteelPlate,.85f));
                for(int End:{-1,1})Ink(Bank-DX,KY+End*Half,Bank+DX,KY+End*Half,Paper,1.3f);
            }
        }
    }
    // The survey is photographic. The live collision footprint remains the
    // reliable source for a closed path or a traversable low barrier.
    for(const auto& Block:Run->Path.Blocks)
    {
        const auto Q=C+(Block.Centre-Block.Half)*K;
        const auto Size=Block.Half*(2*K);
        if(Size.X<2&&Size.Y<2&&!Full)continue;
        auto Col=Block.bVault?Opacity(Warm,.45f):Opacity(Dark,.44f);
        if(!Survey)Col=Block.bVault?SelectedInk:Rule;
        Panel(Q.X,Q.Y,FMath::Max(1.,Size.X),FMath::Max(1.,Size.Y),Col);
    }
    if(Full)
    {
        const auto Grid=Opacity(Paper,.112f);
        for(int I=-5;I<=(Street?12:5);++I)Panel(C.X+I*1000*K,T,.8f,V,Grid);
        for(int I=-3;I<=3;++I)Panel(L,C.Y+I*1000*K,U,.8f,Grid);
        if(Street)
        {
            Panel(C.X+8280*K,C.Y+148*K,2640*K,224*K,Opacity(Paper,.5f));
            for(int Sign:{-1,1})
            {
                const float AX=C.X+9530*K,AY=C.Y+Sign*2540*K;
                Panel(AX-38,AY-11,76,22,Carbon);
                Type(Sign<0?TEXT("E1 市场"):TEXT("E2 货场"),AX-38,AY,76,15,Sign<0?Moss:Brass,Heavy,.5f);
            }
        }
        // A permanent landmark. Do not reveal the seed, stock or the looter.
        if(Live)
        {
            const auto P=At(FogRoom::LockupFrame(S.MapId).TransformPosition({0,-180,0}));
            Panel(P.X-29,P.Y-10,58,20,Opacity(Carbon,.90f));
            Type(TEXT("武器库"),P.X-29,P.Y,58,14,Brass,Heavy,.5f);
        }
        ChartPath(S.Trail,C,K,Here,false,Full);
        if(Live)
        {
            // Label permanent boards, never the randomized landing location.
            static const FVector2D Offset[]={{26,-14},{-13,21},{-23,27},{-7,-18},{5,-23},{15,-13}};
            for(int I=0;I<3;++I)
            {
                const auto& Stop=FogWatch::Stop(S.MapId,I);
                const auto P=At(Stop.Board)+Offset[S.MapId*3+I];
                const float Span=FString(Stop.Title).Len()*15+16;
                Panel(P.X-Span*.5f,P.Y-10,Span,21,Opacity(Carbon,.84f));
                Type(Stop.Title,P.X-Span*.5f,P.Y,Span,14,Paper,Body,.5f);
            }
        }
    }
    if(!S.bEnded)ChartPath(Run->Hint,C,K,Here,true,Full);
    double Best=1.e12;
    int Hover=-1;
    auto SpotHit=[&](const FVector2D& P,float R,int Id)
    {
        if(!Live)return;
        Buttons.Add({P-FVector2D(R,R),{2*R,2*R},EKeys::F8,Id});
        auto Delta=P-CursorPos;
        if(FMath::Abs(Delta.X)<R&&FMath::Abs(Delta.Y)<R&&Delta.SizeSquared()<Best)
        {
            Best=Delta.SizeSquared();Hover=Id;
        }
    };
    const auto& Storage=PC->Voyage()->Ledger;
    bool LookingFor[FogStore::Device]={};
    if(Live&&Storage.Recipe>=0)
        for(int Material=0;Material<FogStore::Device;++Material)
            LookingFor[Material]=FogWorks::Need(Storage,Material,&Me)>FogWorks::Held(Storage,Material,&Me);
    for(const auto& Boxed:S.Caches)
    {
        if(!S.bEnded&&!Boxed.ChartedFor(Me)&&!PC->DebugField())continue;
        const int Known=FogWorks::Specialty(Boxed.Serial);
        const bool Prospect=Known>=0&&LookingFor[Known]&&!Me.Visited.Contains(Boxed.Serial);
        const bool Unknown=Boxed.Serial<Fog::Relay&&!Me.Visited.Contains(Boxed.Serial);
        if(!Prospect&&!Unknown&&Boxed.Contents.IsEmpty()&&Boxed.Extras.IsEmpty()&&!Run->MailAt(Boxed.Serial)&&!(Boxed.Equipment&Me.MissingGear()))continue;
        const auto P=At(Boxed.Position);
        const float D=Full?(Boxed.Serial==Target?10.f:7.5f):3.f;
        SpotHit(P,12,Boxed.Serial);
        const auto Tone=Boxed.Serial==Target?Brass:Boxed.bSupply?RareTint:!Unknown&&Boxed.bSearched?Moss:Paper;
        Panel(P.X-D*.5f-2,P.Y-D*.5f-2,D+4,D+4,Dark);
        Panel(P.X-D*.5f,P.Y-D*.5f,D,D,Tone);
        if(Full&&!Unknown&&Boxed.bSearched)Panel(P.X-2,P.Y-2,4,4,Dark);
        if(Prospect)
        {
            // Historical manifest only. Do not reveal a sealed case's rolls.
            Glyph(Icon::Module,P.X-11,P.Y-23,16,Warm);
            for(int Side:{-1,1})Stroke(P+FVector2D(8*Side,-6),P+FVector2D(8*Side,6),Warm,1.8f);
        }
    }
    static const TCHAR* IDs[]={TEXT("R"),TEXT("A"),TEXT("B"),TEXT("E"),TEXT(""),TEXT("01"),TEXT("02"),TEXT("03"),TEXT("04"),TEXT("05")};
    for(int I=Fog::Relay;I<=Fog::Air;++I)
    {
        if(I==39)continue;
        const auto Anchor=At(Run->Spot(I));
        auto P=Anchor;
        const bool Gate=I>=Fog::West,Open=Gate&&Run->Open(I,Me);
        const float D=Full?(Gate?28:23):7;
        const auto Color=Gate?(Run->GateReady(I,Me)?Moss:Open?Brass:Ash):Steel;
        if(Full&&Gate&&(!S.bEnded||Me.Outcome!=EFogOutcome::Evacuated)&&
            (Anchor-At(Here)).SizeSquared()<FMath::Square(32.))
        {
            // Fan the numbered placard away from the player. The physical
            // gate and its original click target never move.
            P.Y+=Anchor.Y<T+70||((Anchor.Y<T+V-70)&&Anchor.Y>At(Here).Y)?39:-39;
            Stroke(P,Anchor,Color,1.5f);
            SpotHit(Anchor,15,I);
        }
        if(Gate)
        {
            FogMarks::Exit(*this,P,IDs[I-Fog::Relay],Color,!Open,Me.Exit==I&&Me.Waiting>0,Full);
            SpotHit(P,15,I);
            continue;
        }
        Panel(P.X-D*.5-2,P.Y-D*.5-2,D+4,D+4,Dark);
        Panel(P.X-D*.5,P.Y-D*.5,D,D,Color);
        if(Full)
        {
            Type(IDs[I-Fog::Relay],P.X-D*.5,P.Y,D,16,Dark,Heavy,.5f);
        }
        SpotHit(P,15,I);
    }
    if(Street&&Full)
    {
        for(int Sign:{-1,1})
        {
            const auto Link=At(FVector(6640,Sign*920,0));
            FogMarks::Passage(*this,Link,false,true);
        }
    }
    if(Live&&FogWatch::CanMark(S,PC->Voyage()->Ledger))
    {
        const auto& D=FogWatch::Desk(S.MapId);
        const FVector2D P=At(D.Point());
        Panel(P.X-13,P.Y-13,26,26,Carbon);
        Glyph(Icon::Radio,P.X-10,P.Y-10,20,Warm);
        SpotHit(P,13,D.Node);
    }
    if(!S.bEnded&&!S.Line.bGone&&!Me.bMail)
    {
        const auto Z=At(Run->Spot(Run->LineTarget(Me)));
        const float R=Full?15:6;
        for(float D:{-1.f,1.f})for(float E:{-1.f,1.f})
        {
            const FVector2D Corner=Z+FVector2D(D*R,E*R);
            Stroke(Corner,Corner-FVector2D(D*R*.72,0),Brass,Full?2.7f:1.4f);
            Stroke(Corner,Corner-FVector2D(0,E*R*.72),Brass,Full?2.7f:1.4f);
        }
    }
    if(Target>=0)ChartBeacon(At(Run->Spot(Target)),Full,S.bEnded);
    if(!S.bEnded||Me.Outcome!=EFogOutcome::Evacuated)
        ChartArrow(At(Here),Me.Body->AimHeading().Yaw,Full,S.bEnded);
    if(!Full)return;
    ChartMargin(Run,L,Y,U,T-Y,T+V,K);
    if(Hover>=0)
    {
        const auto P=At(Run->Spot(Hover));
        const float TX=FMath::Clamp(float(P.X)-110.f,L+4,L+U-224);
        const float TY=P.Y-57<T?P.Y+22:P.Y-57;
        auto* Cache=S.Cache(Hover);
        FString Name=Cache&&Cache->bSupply?FString(TEXT("到站补给")):Run->PlaceName(Hover);
        const int Known=FogWorks::Specialty(Hover);
        if(Known>=0&&LookingFor[Known]&&!Me.Visited.Contains(Hover))Name=FString::Printf(TEXT("%02d  常见 %s"),Hover+1,*FogStore::Label(Known));
        const auto Listed=Me.Visited.Contains(Hover)?FString():FogService::Listing(S,Hover);
        const float Offset=Listed.IsEmpty()?0.f:TY+56>T+V?-23.f:0.f;
        Plate(TX,TY+Offset,220,Listed.IsEmpty()?34:55,Carbon,6);
        if(!Listed.IsEmpty())Type(FString(TEXT("常备   "))+Listed,TX+12,TY+Offset+40,196,14,Steel);
        Glyph(Icon::Pin,TX+8,TY+Offset+7,20,Brass);
        Type(Name,TX+34,TY+Offset+17,122,15,Ivory,Heavy);
        Type(FString::Printf(TEXT("%.0f m"),.01*FVector::Dist2D(Here,Run->Spot(Hover))),TX+156,TY+Offset+17,54,15,Brass,Body,1);
    }
}
