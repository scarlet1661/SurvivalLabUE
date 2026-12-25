#include "RidgeSteps.h"
#include "FogBasin.h"

FRidgeSteps FRidgeSteps::At(const FVector& Feet,const FQuat& Facing,const FString& Map)
{
    // Same anchors and dimensions as the collision generators in
    // District/main.py and EastStreet/street.py. Uphill is negative U.
    FRidgeSteps Flight;
    auto Set=[&](double Start,double Sign,double Drop,double Run,int Count,double Z)
    {
        Flight.Down=Facing.UnrotateVector(FVector(Sign,0.,0.));
        Flight.Along=Sign*(Feet.X-Start);
        Flight.Top=Z-Feet.Z;
        Flight.Rise=Drop;Flight.Depth=Run;Flight.Extent=Run*Count;
    };
    const int Id=Fog::FieldId(Map);
    if(Id==Fog::Hall&&FMath::Abs(Feet.Y)<235.)
        Set(2500.,1.,16.,38.,20,0.);
    else if(Id==0&&FMath::Abs(Feet.Y-260.)<115.)
    {
        if(Feet.X<9600.)Set(8856.,-1.,17.,34.,18,306.);
        else Set(10344.,1.,17.,34.,18,306.);
    }
    if(!Flight.Active())return {};
    // A bent knee and its pad occupy more room than the capsule. Move
    // the body inward before the shank spreads against a stairwell wall.
    const double Offset=Feet.Y-(Id==Fog::Hall?0.:260.);
    const double Free=(Id==Fog::Hall?235.:115.)-FMath::Abs(Offset);
    Flight.Inset=Facing.UnrotateVector(FVector(0.,-FMath::Sign(Offset)*FMath::Clamp(66.-Free,0.,24.),0.));
    if(Flight.Along< -146.||Flight.Along>Flight.Extent+146.||
        FMath::Abs(Flight.Nose(Flight.Along))>40.)return {};
    return Flight;
}

void FRidgeSteps::Place(FVector& Ankle,const FVector& Anchor,double Open)const
{
    // Locate the middle of the actual outsole (the toe projects farther
    // than the heel). Translate a planted foot only along the stair run.
    // Keep the ankle away from the riser instead of floating it one level
    // higher whenever the capsule rolls over a step edge.
    const double X=U(Anchor)+5.*Down.X;
    const double K=Depth*FMath::FloorToDouble(X/Depth);
    const double Lo=K>=0.&&K<Extent?K+15.5:X-Depth;
    const double Hi=K+Depth>=0.&&K+Depth<Extent?K+Depth-10.:X+Depth;
    const double Centre=FMath::Clamp(X,FMath::Min(Lo,Hi),FMath::Max(Lo,Hi));
    const double Delta=Centre-X;
    // During swing release the slot, clear the next nose, then weight the
    // new tread. Do not let the capsule's floor correction ride up the leg.
    const double Blend=FMath::SmoothStep(0.,1.,Open);
    Ankle+=Down*(Delta*(1.-Blend));
    const double Local=Level(X);
    const double Swing=Nose(X)+.3*Rise;
    Ankle.Z+=FMath::Lerp(Local,Swing,Blend);
}
