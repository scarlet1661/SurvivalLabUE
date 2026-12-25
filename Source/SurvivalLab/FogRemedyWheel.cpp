#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogInk.h"
#include "FogRun.h"

namespace
{
    // Keep inventory names qualified across Unreal unity translation units.
    // Fixed directions: losing the last dose must not move another drug under the pointer.
    constexpr int Remedies[]={FogStore::Patch,FogStore::CareSeal,FogStore::CareGauze,FogStore::CareBrace,FogStore::CareFlush,FogStore::CareRelief,
        FogStore::CareAntibiotic,FogStore::CareTonic,FogStore::CareTobacco,FogStore::CareSpirit,FogStore::CareRation,FogStore::Water};
    constexpr int Slices=UE_ARRAY_COUNT(Remedies);
    static_assert(Slices==FogStore::EndCare-FogStore::FirstCare);
    constexpr double Sector=2.*UE_DOUBLE_PI/Slices;
    FVector2D Radial(double Theta){return {FMath::Sin(Theta),-FMath::Cos(Theta)};}
    bool HasTarget(const AFogRun* Run)
    {
        return Run&&Run->bReady&&!Run->R().bEnded&&!Run->R().bAway&&!Run->R().Runners.IsEmpty()&&
            Run->R().Runners[0].IsActive()&&Run->R().Runners[0].Activity==EFogActivity::None;
    }
}

bool ARidgeController::RemedyOpen()const
{
    return RemedyDown>=0.&&Page==EFogPage::Field&&!bChangingWorld&&HasTarget(Fog())&&
        GetWorld()->GetRealTimeSeconds()-RemedyDown>=.20;
}

void ARidgeController::TrackRemedy(FVector2D Counts,int32 Scroll)
{
    auto* Run=Fog();
    if(!HasTarget(Run)||Page!=EFogPage::Field||bChangingWorld){EndRemedy(false);return;}
    if(!RemedyOpen())return;
    if(Scroll)
    {
        int I=0;
        while(I<Slices&&Remedies[I]!=RemedyItem)++I;
        if(I==Slices)I=Scroll>0?-1:0;
        for(int Try=0;Try<Slices;++Try)
        {
            I=(I+Scroll+Slices)%Slices;
            if(Run->Player().AvailableCare(Remedies[I]))
            {
                RemedyItem=Remedies[I];
                RemedyOffset=Radial(I*Sector)*51.;
                return;
            }
        }
    }
    if(Counts.IsNearlyZero())return;
    RemedyOffset+=FVector2D(Counts.X,-Counts.Y);
    RemedyOffset=RemedyOffset.GetClampedToMaxSize(68.);
    const double Theta=FMath::Atan2(RemedyOffset.X,-RemedyOffset.Y);
    const int I=(FMath::RoundToInt(Theta/Sector)+Slices)%Slices;
    RemedyItem=RemedyOffset.SizeSquared()>=16.*16.?Remedies[I]:INDEX_NONE;
}

void ARidgeController::EndRemedy(bool Use)
{
    if(RemedyDown<0.)return;
    const int Item=RemedyItem;
    const bool HeldOpen=RemedyOpen();
    RemedyDown=-1.;RemedyItem=INDEX_NONE;
    RemedyOffset=MouseAccum=RemainingLook=FVector2D::ZeroVector;
    auto* Run=Fog();
    if(!Use||Page!=EFogPage::Field||bChangingWorld||!HasTarget(Run))return;
    if(!HeldOpen)Run->Action(0,EFogActivity::Mend);
    else if(Item>=0)
    {
        if(Run->Player().Condition.Obscured()){Notice(KeyName(EKeys::B)+TEXT("  检查伤势"));return;}
        Run->BeginCare(0,INDEX_NONE,Item);
    }
}

void ARidgeHUD::DrawRemedies(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    using B=FFogBodyState;
    const auto& W=Run->Player();
    const auto& State=W.Condition;
    const int K=PC->RemedyItem;
    const bool Hidden=State.Obscured(),Have=K>=0&&W.AvailableCare(K)>0;
    const int Site=Hidden||!Have?INDEX_NONE:W.QuickCareSite(K);
    const bool Localised=Site>=0&&(K==FogStore::Patch||K==FogStore::CareSeal||K==FogStore::CareGauze||K==FogStore::CareBrace||K==FogStore::CareFlush);
    const float X=Width*.5f,Y=Height*.5f-9;
    const FVector2D Centre(X,Y);
    Panel(0,0,Width,Height,Opacity(Dark,.37f));
    Vignette(X,Y,344,343,Opacity(Carbon,.90f));
    FogInk::FFieldInk Ink(*this,*Canvas);
    auto Pixel=[&](FVector2D P){return FVector2D(Left,Top)+(Centre+P)*double(Scale);};
    auto Arc=[&](float Inner,float Outer,double Start,double End,FLinearColor From,FLinearColor To)
    {
        const int Steps=FMath::CeilToInt((End-Start)*24.);
        auto P=Radial(Start);
        for(int I=1;I<=Steps;++I)
        {
            const auto Q=Radial(FMath::Lerp(Start,End,double(I)/Steps));
            Ink.Quad(Pixel(P*Inner),Pixel(Q*Inner),Pixel(Q*Outer),Pixel(P*Outer),From,To);
            P=Q;
        }
    };
    Arc(0,148,0,Sector*Slices,Opacity(Shade,.95f),Opacity(Carbon,.93f));
    for(int I=0;I<Slices;++I)
    {
        const int Item=Remedies[I];
        const bool On=K==Item,Stored=W.AvailableCare(Item)>0;
        const double Start=(I-.49)*Sector,End=(I+.49)*Sector;
        const auto Edge=On?Warm:Stored?Opacity(Steel,.8f):Rule;
        Arc(151,263,Start,End,On?SelectedInk:Opacity(Carbon,.87f),
            On?Opacity(Brass,.42f):Stored?Opacity(TabFill,.91f):Opacity(Shade,.84f));
        Arc(263,On?267:264,Start,End,Edge,Edge);
        if(On)
        {
            Arc(146,150,Start,End,Warm,Warm);
            const auto Tip=Radial(I*Sector)*137.;
            Ink.Quad(Pixel(Tip),Pixel(Radial(I*Sector-.056)*148.),Pixel(Radial(I*Sector+.056)*148.),Pixel(Tip),Warm,Warm);
        }
    }
    // Frontal injury chart. In-game left is screen right here. Each band belongs
    // to one of the same nine regions as the health panel.
    struct FBand{float Y0,Inner,Outer;};
    auto Part=[&](int Zone,float Side,std::initializer_list<FBand> Rows)
    {
        const auto& Injury=State.Injuries[Zone];
        const bool Hurt=!Hidden&&Injury.Present(),Focused=Localised&&Site==Zone;
        const auto Tint=Hidden?Rule:Focused?Warm:Hurt?Alert:FLinearColor(.23f,.295f,.275f);
        const auto Outer=Opacity(Tint*.64f,Tint.A);
        auto Prev=*Rows.begin();
        for(auto It=Rows.begin()+1;It!=Rows.end();++It)
        {
            const auto Row=*It;
            const FVector2D A(Prev.Inner*Side,Prev.Y0),D(Prev.Outer*Side,Prev.Y0),
                Btm(Row.Inner*Side,Row.Y0),C(Row.Outer*Side,Row.Y0);
            Ink.Quad(Pixel(A),Pixel(Btm),Pixel(C),Pixel(D),Tint,Outer);
            if(Focused)Ink.Line(X+D.X,Y+D.Y,X+C.X,Y+C.Y,Ivory,1.8f);
            Prev=Row;
        }
    };
    for(float Side:{-1.f,1.f})
    {
        Part(B::Head,Side,{{-119,0,3},{-117,0,7},{-113,0,9},{-106,0,9},{-105,0,10},{-101,0,9},
            {-100,0,8},{-95,0,6},{-93,0,4},{-90,0,5}});
        Part(B::Thorax,Side,{{-88,0,6},{-84,0,18},{-77,0,20},{-68,0,18},{-56,0,14}});
        Part(B::Abdomen,Side,{{-54,0,14},{-47,0,13},{-35,0,17},{-31,0,16},{-25,0,4}});
        const int Arm=Side<0?B::ArmR:B::ArmL;
        Part(Arm,Side,{{-83,20,21},{-80,21,26},{-76,22,28},{-64,22,30},{-55,25,32},
            {-50,26,35},{-44,27,36},{-33,32,38},{-30,33,38},{-25,34,41},{-17,38,41},{-15,39,40}});
        Part(Arm,Side,{{-30,34,35},{-26,31,34},{-23,31,32}});
        Part(Side<0?B::ThighR:B::ThighL,Side,{{-30,16,17},{-23,1,18},{-16,1,19},{-6,3,18},{8,5,15},{12,5,15}});
        Part(Side<0?B::ShinR:B::ShinL,Side,{{14,5,15},{20,6,16},{27,5,17},{33,6,16},
            {48,9,15},{53,9,14},{58,8,19},{61,8,20}});
        for(int I=-3;I<=3;++I)
            Ink.Line(X+100*Side,Y-26+I*18,X+(I?104:111)*Side,Y-26+I*18,Opacity(Ash,I?.28f:.56f),1.15f);
    }
    Ink.Render();
    for(int I=0;I<Slices;++I)
    {
        const int Item=Remedies[I],N=W.AvailableCare(Item);
        const bool On=Item==K;
        const auto At=Centre+Radial(I*Sector)*207.;
        if(N>0)
        {
            Model(FogStore::Model(Item),At.X-28,At.Y-36,51);
            Type(LexToString(N),At.X+14,At.Y-18,24,18,On?Warm:Ivory,Dial,.5f);
        }
        else Glyph(Icon::Close,At.X-8,At.Y-15,16,Opacity(Ash,.48f));
        Type(FogStore::Label(Item),At.X-41,At.Y+(N?26:16),82,16,On?Ivory:N?Paper:Opacity(Ash,.68f),On?Heavy:Body,.5f);
    }
    const int Focus=K<0&&!Hidden?W.QuickCareSite():Site;
    const bool Hurt=Focus>=0&&State.Injuries[Focus].Present();
    const FString Headline=K>=0?FogStore::Label(K):Hurt?FString(B::Name(Focus)):FString(TEXT("随身急救"));
    FString Detail;
    if(K>=0&&!Have)Detail=TEXT("未携带");
    else if(Hidden)Detail=PC->KeyName(EKeys::B)+TEXT("   检查伤势");
    else if(K<0)Detail=Hurt?State.Injuries[Focus].StateText():TEXT("移动鼠标选择");
    else if(Site<0)Detail=TEXT("当前不适用");
    else Detail=FString::Printf(TEXT("%s    %.1f 秒"),Localised?B::Name(Site):FogStore::Product(K).Action,
        FogStore::Product(K).Time*(W.Worn.Pouches.Contains(K)?.83f:1.f));
    Type(Headline,X-97,Y+84,194,21,K>=0?Ivory:Hurt?Warm:Paper,Heavy,.5f);
    Type(Detail,X-82,Y+109,164,16,Site>=0?Moss:Hurt?Warm:Ash,Body,.5f);
    Vignette(X,Y+302,307,32,Opacity(Dark,.88f));
    const FString Source=Site<0?FString(TEXT("本人  ·  选择补给")):
        FString(W.Worn.Pouches.Contains(K)?TEXT("本人  ·  快取 ×1"):TEXT("本人  ·  背包 ×1"));
    Type(Source+(Site<0?FString():TEXT("    /    松开 ")+PC->KeyName(EKeys::Four)+TEXT(" 使用"))+
        TEXT("    /    ")+PC->KeyName(EKeys::RightMouseButton)+TEXT(" 取消"),X-248,Y+302,496,17,Ivory,Body,.5f);
}
