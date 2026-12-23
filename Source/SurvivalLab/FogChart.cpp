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
#include "Engine/Texture2D.h"

void ARidgeHUD::FogMap(ARidgeController* PC,AFogRun* Run,float X,float Y,float W,float H,bool Full)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const auto& Me=Run->Player();
    const FVector Here=Me.Body->FootPoint();
    if(S.City()){StreetPlan(PC,Run,X,Y,W,H,Full);return;}
    const bool Street=S.MapId==0;
    const float WorldSpan=Street?18260.f:11420.f;
    const float K=FMath::Min(W/WorldSpan,H/8340.f);
    const float U=K*WorldSpan,V=K*8340.f,L=X+(W-U)*.5f,T=Y+(H-V)*.5f;
    const FVector2D C(L+K*5710.f,T+K*4170.f);
    const bool Live=Full&&!S.bEnded&&PC->Page==EFogPage::District;
    const int32 Target=S.bEnded?S.ExitUsed:Run->Objective();
    auto At=[&](const FVector& P){return C+FVector2D(P)*K;};
    auto Stroke=[&](const FVector2D& A,const FVector2D& B,FLinearColor Tint,float D)
    {
        Ink(A.X,A.Y,B.X,B.Y,Opacity(Dark,.74f),D+2);
        Ink(A.X,A.Y,B.X,B.Y,Tint,D);
    };
    auto Route=[&](const TArray<FVector>& Points,FLinearColor Color,bool Connect)
    {
        if(Points.IsEmpty())return;
        auto Prev=Connect?At(Here):At(Points[0]);
        for(const auto& Point:Points)
        {
            const auto P=At(Point);
            if((P-Prev).Size()>.5)Stroke(Prev,P,Color,Full?(Connect?3.1f:1.85f):1.55f);
            Prev=P;
        }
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
        Route(S.Trail,Warm,false);
        if(Live)
        {
            // Label permanent boards, never the randomized landing location.
            static const FVector2D Offset[]={{26,-14},{-13,21},{-11,16},{-7,-18},{5,-23},{15,-13}};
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
    if(!S.bEnded)Route(Run->Hint,Moss,true);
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
        const auto P=At(Run->Spot(I));
        const bool Gate=I>=Fog::West,Open=Gate&&Run->Open(I,Me);
        const float D=Full?(Gate?28:23):7;
        const auto Color=Gate?(Open?Moss:Ash):Steel;
        Panel(P.X-D*.5-2,P.Y-D*.5-2,D+4,D+4,Dark);
        Panel(P.X-D*.5,P.Y-D*.5,D,D,Color);
        if(Full)
        {
            if(Gate&&!Open)Panel(P.X-D*.5+1,P.Y-D*.5+1,D-2,D-2,SteelPlate);
            Type(IDs[I-Fog::Relay],P.X-D*.5,P.Y,D,Gate?20:16,Gate&&!Open?Paper:Dark,Gate?Dial:Heavy,.5f);
        }
        SpotHit(P,15,I);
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
            Stroke(Z+FVector2D(D*R,0),Z+FVector2D(0,R*E),Brass,Full?2.7f:1.4f);
    }
    if(Target>=0)
    {
        auto Z=At(Run->Spot(Target));const float Radius=Full?22.f:8.f;
        const auto Tone=S.bEnded?Moss:Brass;
        for(int I=0;I<32;++I)
        {
            const float A=PI*I/16,B=PI*(I+1)/16;
            auto End=[&](float Rad){return Z+FVector2D(FMath::Cos(Rad),FMath::Sin(Rad))*Radius;};
            const auto P=End(A),Q=End(B);
            Ink(P.X,P.Y,Q.X,Q.Y,Tone,Full?2.1f:1.3f);
        }
    }
    if(!(S.bEnded&&Me.Outcome==EFogOutcome::Evacuated))
    {
        const auto Pos=At(Here);
        const double Theta=FMath::DegreesToRadians(PC->GetControlRotation().Yaw);
        const FVector2D D(FMath::Cos(Theta),FMath::Sin(Theta)),Side(-D.Y,D.X);
        const double R=Full?12.:7.;
        for(int I=0;I<=R*1.42;++I)
        {
            const auto A=Pos+D*(R-I)+Side*((I+1)*.48),B=A-Side*((I+1)*.96);
            Ink(A.X,A.Y,B.X,B.Y,Dark,5.f);
        }
        for(int I=0;I<=R*1.42;++I)
        {
            const auto A=Pos+D*(R-I)+Side*((I+1)*.48),B=A-Side*((I+1)*.96);
            Ink(A.X,A.Y,B.X,B.Y,S.bEnded?Alert:Ivory,1.85f);
        }
    }
    if(!Full)return;
    Panel(L+6,T+6,43,30,Veil);Glyph(Icon::Up,L+8,T+11,19,Ivory);
    Type(TEXT("N"),L+28,T+21,18,18,Ivory,Dial);
    const float Bar=1000*K;
    Panel(L+6,T+V-34,Bar+70,27,Veil);
    Ink(L+14,T+V-18,L+14+Bar,T+V-18,Paper,2.f);
    for(int I:{0,1})Ink(L+14+I*Bar,T+V-23,L+14+I*Bar,T+V-17,Paper,2.f);
    Type(TEXT("10 m"),L+24+Bar,T+V-21,46,15,Paper);
    if(Hover>=0)
    {
        const auto P=At(Run->Spot(Hover));
        const float TX=FMath::Clamp(float(P.X)-110.f,L+4,L+U-224);
        const float TY=P.Y-57<T?P.Y+22:P.Y-57;
        auto* Cache=S.Cache(Hover);
        FString Name=Cache&&Cache->bSupply?FString(TEXT("到站补给")):Fog::Site(Hover);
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
