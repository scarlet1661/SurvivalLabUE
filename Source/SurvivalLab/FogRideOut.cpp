#include "FogRun.h"
#include "FogSun.h"
#include "Components/PointLightComponent.h"
#include "FogBuddy.h"
#include "FogDistrict.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "Camera/CameraTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Kismet/GameplayStatics.h"

namespace FogRide
{
    // Each curve starts with zero velocity. After the first half second the
    // engine picks up load; the vehicle is still under way when the report opens.
    static float S(float A,float B,float T){return FMath::SmoothStep(A,B,T);}
    static float Ramp(float T){return T*T*(1.55f-.55f*T);}

    static FVector Roll(const FFogVehicle& Stop,float Cm)
    {
        // Local +X points out of the entry. Port and quay share the same
        // world heading, the shuttle and rail services leave to station left.
        if(Stop.Kind==FFogVehicle::Ferry)
            return FVector(FMath::Min(240.f,Cm*.75f),Cm*.91f,0);
        return FVector(0,-Cm,0);
    }
}

void AFogRun::BeginRide(int32 Gate)
{
    if(!Local||!Local->Runner()||Ride.Index!=INDEX_NONE||Gate<Fog::West||Gate>Fog::Train)return;
    const int I=Gate-Fog::West;
    auto& Place=Ride.Stops[I];
    if(!Place.Body.IsValid()||!Place.Door[0].IsValid()||!Place.Door[1].IsValid())return;
    auto& D=Ride;
    auto* Ch=Local->Runner();
    // The authority has already committed an outcome. Never infer acceptance
    // from getting close to the station, a client timer or an empty lobby.
    if(SharedRound)
    {
        if(!Ch->Buddy||Ch->Buddy->Mark.Outcome!=uint8(EFogOutcome::Evacuated))return;
    }
    else if(!R().bEnded||Player().Outcome!=EFogOutcome::Evacuated||R().ExitUsed!=Gate||
        Player().Waiting+.001f<GateTime(Gate))return;
    const bool Ferry=Place.Kind==FFogVehicle::Ferry;
    if(Ferry&&(!Place.Chain.IsValid()||!Place.Bridge.IsValid()))return;
    const bool Road=Place.Kind==FFogVehicle::Coach;
    D.Index=I;
    D.Station=FTransform(FRotator(0,Gate==Fog::West?180.:Gate==Fog::Train?90.:0.,0),Spot(Gate));
    D.Vehicle=Place.Body->GetComponentTransform();
    D.Start=D.Station.InverseTransformPosition(Ch->LastCam);
    const auto Foot=D.Station.InverseTransformPosition(Ch->FootPoint());
    if((D.Start-Foot).Size2D()>74.||D.Start.Z<25.||D.Start.Z>211.)D.Start=Foot+FVector(0,0,154);
    D.Facing=(Ch->LastHeading-D.Station.Rotator()).GetNormalized();
    // The same passenger compartment is docked at three sill heights.
    // The two rail services have an independent transverse bench.
    const float C=float(D.Station.InverseTransformPosition(D.Vehicle.GetLocation()).X);
    D.Seat=Place.IsTrain()?FVector(C+64,41,223):
        Ferry?FVector(C+76,31,116):Road?FVector(411,31,176):FVector(294,31,124);
    // The shroud and light strips are geometry. The reading light needs to
    // stay in the car when the fixed platform lights fall behind at night.
    float Hour=Voyage->CoastHour();
#if !UE_BUILD_SHIPPING
    if(PreviewHour>=0.f)Hour=PreviewHour;
#endif
    const float Night=1.f-FFogSun(Hour).Day;
    if(Night>.02f)
    {
        const FVector Ceiling=Place.IsTrain()?FVector(C-44,0,265):
            Ferry?FVector(C-44,0,176):Road?FVector(342,0,214):FVector(255,0,194);
        auto* SaloonLight=NewObject<UPointLightComponent>(this,NAME_None,RF_Transient);
        SaloonLight->SetupAttachment(Place.Body.Get());
        SaloonLight->SetMobility(EComponentMobility::Movable);
        SaloonLight->SetRelativeLocation(D.Vehicle.InverseTransformPosition(D.Station.TransformPosition(Ceiling)));
        SaloonLight->SetCastShadows(false);
        SaloonLight->SetAttenuationRadius(Place.IsTrain()?267.f:260.f);
        SaloonLight->SetSourceRadius(14.f);
        SaloonLight->SetLightColor(FLinearColor(1.f,.89f,.7f));
        SaloonLight->SetIntensity((Place.IsTrain()?760.f:Road?1490.f:Ferry?1530.f:872.f)*Night);
        SaloonLight->RegisterComponent();
    }
    D.Walk=FMath::Clamp(float(FVector::Dist2D(D.Start,D.Seat))/(Ferry?382.f:234.f)+.32f,1.02f,6.64f);
    D.DoorTime=D.Walk+.35f;
    D.PullTime=D.DoorTime+(Ferry?1.48f:.93f);
    D.End=D.PullTime+(Ferry?3.55f:Road?3.24f:3.02f);
    if(Frames.IsValidIndex(I)&&Frames[I])Frames[I]->SetVisibility(false);
    if(Place.Kind==FFogVehicle::Platform&&Leaves.IsValidIndex(I*2+1))
        for(int Side=0;Side<2;++Side)if(Leaves[I*2+Side])Leaves[I*2+Side]->SetVisibility(false);
    if(Gate==Fog::Train)for(auto& Part:TrainLeaves)if(Part)Part->SetVisibility(false);
    if(!SharedRound)Ch->SetActorHiddenInGame(true);
    // Hide intersecting bystanders only in the departing player's camera.
    // A listen server must not hide, relocate or pause the second player.
    for(const auto& W:R().Runners)if(auto* Other=W.Body.Get();Other&&Other!=Ch)
    {
        const auto P=D.Station.InverseTransformPosition(Other->FootPoint());
        if(P.X>-220.&&P.X<D.Seat.X+140.&&FMath::Abs(P.Y)<220.&&!Local->HiddenActors.Contains(Other))
        {
            Local->HiddenActors.Add(Other);D.Occluders.Add(Other);
        }
    }
    Local->bShowMouseCursor=false;
    UE_LOG(LogTemp,Display,TEXT("RIDE_BOARD map=%d gate=%d shared=%d start=%s seat=%s secs=%.2f"),R().MapId,Gate,
        bool(SharedRound),*D.Start.ToString(),*D.Seat.ToString(),D.End);
    TickRide(0.f);
}

void AFogRun::TickRide(float Dt)
{
    using namespace FogRide;
    auto& D=Ride;
    if(SharedRound&&D.Index==INDEX_NONE&&Local&&Local->Runner())
    {
        const auto* Crew=Local->Runner()->Buddy.Get();
        if(Crew&&Crew->Mark.Outcome==uint8(EFogOutcome::Evacuated))BeginRide(Crew->Info.Gate);
    }
    if(!D.Showing())return;
    auto& Stop=D.Stops[D.Index];
    auto* Base=Stop.Body.Get();
    if(!Base||!Local||!Local->Runner()){FinishRide();return;}
    const bool Ferry=Stop.Kind==FFogVehicle::Ferry, Road=Stop.Kind==FFogVehicle::Coach, Rail=Stop.IsTrain();
    const float Before=D.Age;
    D.Age=FMath::Min(D.End,Before+FMath::Max(0.f,Dt));
    const float T=D.Age;
    const float Close=S(D.DoorTime,D.DoorTime+.68f,T);
    if(Before<D.DoorTime&&T>=D.DoorTime)FieldCue(TEXT("door"),.35f,.91f);
    if(Before<D.PullTime&&T>=D.PullTime)FieldCue(Ferry?TEXT("tidewall"):Rail?TEXT("rail"):TEXT("loader"),.25f,Road?.86f:1.f);
    if(Ferry)
    {
        const double Y=D.Vehicle.GetLocation().Y;
        const float Recover=S(D.DoorTime+.06f,D.PullTime-.12f,T);
        if(auto* Chain=Stop.Chain.Get())
            Chain->SetWorldLocation(FVector(-5100,Y,-126.*S(0,.5f,T)*(1.-S(D.Walk-.5f,D.Walk,T))));
        if(auto* Bridge=Stop.Bridge.Get())
            Bridge->SetWorldLocation(FVector(-6192.+255.*Recover,Y,-31.*Recover));
    }
    // The split doors seal only after the eye has passed the threshold and
    // the passenger has turned round. Their pivots stay parented to the car.
    for(int K=0;K<2;++K)if(auto* Door=Stop.Door[K].Get())
    {
        const double Side=K?1.:-1.;
        const double Gap=(1.-Close)*(Rail?80.:85.);
        if(Rail)
        {
            Door->SetRelativeLocationAndRotation(FVector(Side*(39.+Gap),-169.,104.),FRotator(0,90,0));
            Door->SetRelativeScale3D(FVector(.65,78./110.,.746));
        }
        else
        {
            Door->SetRelativeLocationAndRotation(FVector(Ferry?37.:Road?226.:181.,Side*(55.+Gap),Ferry?-7.6:Road?63.:0.),
                FRotator(0,Ferry?180.:0.,0));
            Door->SetRelativeScale3D(FVector(1,1,Road?.78:1.));
        }
        Door->SetVisibility(true);
    }

    const float U=FMath::Clamp((T-D.PullTime)/(D.End-D.PullTime),0.f,1.f);
    const float Cm=Ramp(U)*(Ferry?940.f:Road?1450.f:Rail?(D.Index==3?2070.f:777.f):1040.f);
    D.Stroke=Close;D.Metres=Cm*.01f;
    const float Signed=D.Index==3?-Cm:Cm;
    const auto Delta=D.Station.TransformVectorNoScale(Roll(Stop,Signed));
    const float Wake=S(0,.4f,U);
    FTransform Motion=D.Vehicle;
    Motion.AddToTranslation(Delta);
    if(Ferry)
    {
        Motion.AddToTranslation(FVector(0,0,Wake*3.1*FMath::Sin(U*7.f)));
        Motion.SetRotation(FRotator(Wake*.67*FMath::Sin(U*6.f),-7.*S(.15f,.95f,U),Wake*.78*FMath::Sin(U*8.f)).Quaternion());
    }
    Base->SetWorldTransform(Motion);
    const double Radius=Rail?44.:Road?46.:30.;
    for(auto& Ref:Stop.Wheels)if(auto* Wheel=Ref.Get())
    {
        const auto Pos=Wheel->GetRelativeLocation();
        const double Side=(Rail?Pos.Y:Pos.X-(Road?350.:255.))>0.?1.:-1.;
        const FQuat Mount=FRotator(0,Rail?Side*90.:Side<0?180.:0.,0).Quaternion();
        Wheel->SetRelativeRotation(Mount*FQuat(FVector::ForwardVector,Side*Signed/Radius));
    }

    // Advance to the real centreline before crossing the jambs. A passenger
    // who walked through during the countdown never backs out to restart.
    const float W=FMath::Clamp(T/D.Walk,0.f,1.f);
    const float Stride=W-FMath::Sin(2.f*PI*W)*.114f;
    // Pivot through the aisle, then ease back to the bench. At mid-turn leave
    // room between the passenger and the route board, including low cabins.
    const float Turn=S(FMath::Max(.04f,D.Walk-(Ferry?.89f:Road?1.07f:.97f)),D.Walk+.14f,T);
    const double Arc=FMath::Clamp((D.Seat.X-D.Start.X)*.12,0.,31.);
    const double X=FMath::Lerp(D.Start.X,D.Seat.X,double(Stride))-Arc*FMath::Sin(PI*Turn);
    const float Step=float(X);
    const float C=float(D.Station.InverseTransformPosition(D.Vehicle.GetLocation()).X);
    const float Sit=S(D.Walk-.19f,D.Walk+.31f,T);
    const float Entry=S(0.f,FMath::Min(.49f,D.Walk*.32f),T);
    const float Pace=FMath::Sin(PI*W);
    const float Phase=float(X-D.Start.X)*(.048f);
    float Floor=0;
    if(Rail||Road)
    {
        int Count=Road?3:6;
        for(int N=0;N<Count;++N)
        {
            const float Toe=(D.Index==3?125.f:58.f)+N*(Road?37.f:D.Index==3?26.f:23.f);
            Floor+=(Road?21.f:104.f/6.f)*S(Toe-21,Toe+17,Step);
        }
    }
    if(Ferry)Floor=-19.f*S(430.f,605.f,Step)+12.f*S(C-495.f,C-185.f,Step);
    const float Feet=FMath::Lerp(float(D.Start.Z),Floor+(Road?148.f:154.f),Entry);
    const float Z=FMath::Lerp(Feet,float(D.Seat.Z),Sit)+2.6f*FMath::Sin(2*Phase)*Pace
        -.87f*FMath::Sin(PI*Sit)+Wake*.63f*FMath::Sin(Cm*.033f);
    const float Side=S(D.Walk-.53f,D.Walk+.21f,T);
    const float Centre=S(0.f,FMath::Min(.54f,D.Walk*.42f),T);
    const FVector Track(X,D.Start.Y*(1.-Centre)+D.Seat.Y*Side+Pace*1.6*FMath::Sin(Phase),Z);
    const auto StaticEye=D.Station.TransformPosition(Track);
    D.Eye=Motion.TransformPosition(D.Vehicle.InverseTransformPosition(StaticEye));
    const float Tilt=FMath::Lerp(float(D.Facing.Pitch),-6.f,Entry)-8.f*FMath::Sin(Turn*PI)
        +4.f*Sit+Pace*.56f*FMath::Cos(2.f*Phase);
    const float Pan=FMath::Lerp(float(D.Facing.Yaw),0.f,Entry);
    const float Look=Pan+184.f*Turn+(D.Index==3?18.f:-18.f)*S(0,.89f,U);
    D.Gaze=(D.Station.Rotator()+FRotator(Tilt,Look,.72f*Pace*FMath::Sin(Phase)+1.3f*FMath::Sin(Turn*PI))+
        (Motion.Rotator()-D.Vehicle.Rotator())).GetNormalized();
    if(T>=D.End)FinishRide();
}

void AFogRun::FinishRide()
{
    if(Ride.Index==INDEX_NONE)return;
    const bool Skip=Ride.Age<Ride.End;
    UE_LOG(LogTemp,Display,TEXT("RIDE_END map=%d gate=%d skip=%d travelled=%.2f age=%.2f"),
        R().MapId,Ride.Index+Fog::West,Skip,Ride.Metres,Ride.Age);
    Ride.Age=Ride.End;
    if(!Local)return;
    for(auto& Actor:Ride.Occluders)if(Actor.IsValid())Local->HiddenActors.Remove(Actor.Get());
    Ride.Occluders.Reset();
    if(!SharedRound)
    {
        BookStart=GetWorld()->GetRealTimeSeconds();
        Local->SetCapture(false);
        UGameplayStatics::SetGamePaused(this,true);
    }
}

bool AFogRun::RideCamera(FMinimalViewInfo& View)const
{
    if(!Ride.Showing()||!Local)return false;
    View.Location=Ride.Eye;View.Rotation=Ride.Gaze;
    View.FOV=Local->LensDegrees(80.f);
    View.bConstrainAspectRatio=false;
    return true;
}
