#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"

// New entrants arrive through playable approaches, never at a pickup.
// They have their own names, packs and routes. Retired runners remain retired.
int32 AFogRun::Seats()const
{
    const auto& S=R();
    return FMath::Clamp(Fog::Skill(S.Level).Count+1-S.Active(),0,S.Level==2?3:2);
}
void AFogRun::Admit()
{
    auto& S=R();
    if(S.SupplyWave>=3||S.CalledIn>S.SupplyWave||!S.bAnnounced||S.SupplyAt-S.Elapsed>12.f)return;
    S.CalledIn=S.SupplyWave+1;
    // A ticket belongs to one aircraft only. A resumed or skipped flight is
    // never caught up behind the player in the middle of a later flight.
    if(S.SupplyAt-S.Elapsed<5.f)return;
    const int SeatsAvailable=Seats();
    if(!SeatsAvailable)return;
    const auto* Me=Player().Body.Get();
    if(!Me)return;
    const auto Pad=SupplyLocation();
    const auto MyPosition=Me->FootPoint();
    const FVector Entries[]={
        FVector(-4820,0,0),FVector(4820,100,0),FVector(0,-3525,0),FVector(0,3525,0),
        FVector(4810,3140,0),FVector(-4310,2860,0),FVector(3950,-3180,0)};
    const int Before=S.Runners.Num();
    FString Names;
    for(int N=0;N<SeatsAvailable;++N)
    {
        FVector Selected=FVector::ZeroVector;
        double Best=DBL_MAX;
        for(const auto& At:Entries)
        {
            const double Dist=FVector::Dist2D(At,MyPosition);
            if(Dist<2020.||FVector::Dist2D(At,Pad)<1150.)continue;
            bool Taken=false;
            for(const auto& Other:S.Runners)if(Other.IsActive()&&Other.Body.IsValid()&&
                FVector::DistSquared2D(Other.Body->FootPoint(),At)<1200.*1200.){Taken=true;break;}
            if(Taken)continue;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(ArrivalPad),false);
            if(GetWorld()->OverlapBlockingTestByChannel(At+FVector(0,0,94),FQuat::Identity,
                ECC_Pawn,FCollisionShape::MakeCapsule(36,90),Query))continue;
            // Prefer an approach screened from the local camera. This only
            // selects an entrance and never feeds the human position to AI.
            const bool Covered=GetWorld()->LineTraceTestByChannel(MyPosition+FVector(0,0,152),
                At+FVector(0,0,133),ECC_Visibility,FCollisionQueryParams(SCENE_QUERY_STAT(ArrivalView),false,Me));
            double Cost=FVector::Dist2D(Pad,At)+FMath::Max(0.,3300.-Dist)+(Covered?0.:2100.);
            if(Cost>=Best||Path.To(At,Pad,true,false).IsEmpty())continue;
            Best=Cost;Selected=At;
        }
        if(Best==DBL_MAX)break;
        int Id=S.Runners.AddDefaulted();
        auto& New=S.Runners[Id];New.Id=Id;
        New.Flight=S.CalledIn;New.Landing=Selected;
        RestorePilot(Id,false);
        if(!New.Body.IsValid()||!New.Pilot.IsValid())continue;
        if(!Names.IsEmpty())Names+=TEXT("、");
        Names+=S.NameOf(Id);
        UE_LOG(LogTemp,Display,TEXT("FOG_ENTRY wave=%d actor=%d at=%.1f range=%.1f pad=%.1f skill=%d"),
            New.Flight,Id,S.Elapsed,FVector::Dist2D(MyPosition,Selected),FVector::Dist2D(Pad,Selected),New.Pilot->SkillRank);
    }
    if(!Names.IsEmpty())
    {
        S.News(Names+TEXT(" 随运输班次进场"));
        Notify(0,FString::Printf(TEXT("%d 名新对手进场    /    公共补给即将落地"),S.Runners.Num()-Before));
        FieldCue(TEXT("ping"),.26f,.84f);
    }
}
int32 AFogRun::SupplyBid(const FFogRunner& W,float Reserve)const
{
    if(W.Flight<=0||W.bMail||W.Link+W.SafetyMargin()<39||W.Switches>=3||Reserve<32)return -1;
    const auto& S=R();
    if(S.bAnnounced&&S.SupplyWave+1==W.Flight)return Fog::Forecast;
    if(S.SupplyWave==W.Flight)
    {
        const auto* Stock=S.Cache(S.NextFocus);
        if(Stock&&Stock->bSupply&&!Stock->Contents.IsEmpty()&&!W.Visited.Contains(S.NextFocus)&&
            W.Body.IsValid()&&W.Body->Pack()->Occupied()<=W.Body->Pack()->Capacity-2)return S.NextFocus;
    }
    return -1;
}
void AFogRun::ChooseCourier()
{
    auto& S=R();auto& L=S.Line;
    if(S.Elapsed<L.NextBid||S.Elapsed<L.ReviewAt||L.bGone||TimeLeft()<28.f)return;
    L.ReviewAt=S.Elapsed+1.5f;
    const bool Available=L.CacheId>=0;
    if(!Available&&(Fog::Quiet(S)||S.Elapsed-L.LastPing>10.f))return;
    const FVector PublicPosition=Available?Spot(L.CacheId):L.Echo;
    double Choice=DBL_MAX;int Best=-1;
    for(auto& W:S.Runners)
    {
        if(!W.Id||!W.IsActive()||!W.Body.IsValid()||W.Exit>=0||W.bMail||W.Decision==0||
            W.Switches>=5||W.Link+W.SafetyMargin()<38||!HasCargoSpace(W)||SupplyBid(W,TimeLeft())>=0)continue;
        const int Wanted=RestockKind(W);
        if(Wanted>=0&&W.Count(Wanted)>0)continue;
        const double Distance=FVector::Dist2D(W.Body->FootPoint(),PublicPosition);
        if(!Available&&Distance<=350.)W.HeardAt=L.LastPing;
        if(!Available&&W.HeardAt>=L.LastPing)continue;
        const double Score=Distance+(W.Order==2||W.bEcho?1240.:0.)+W.Value()*.15-
            (W.Id==L.OperatorId?1450.:0.)-(W.Id==S.Visitor?410.:0.);
        if(Score<Choice){Choice=Score;Best=W.Id;}
    }
    if(L.OperatorId==Best)return;
    L.OperatorId=Best;
    if(Best>0)
    {
        S.Runners[Best].NextPlan=0;
        UE_LOG(LogTemp,Display,TEXT("FOG_BID rival=%d sample=%d at=%.2f"),Best,Available?L.CacheId:Fog::Broadcast,S.Elapsed);
    }
}
