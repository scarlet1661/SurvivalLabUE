// Continuous walk through the door in both directions. Verify the back wall
// at hand distance with a direct visibility trace, not just an angle check.
const auto Cabin=FogRoom::FreightFrame(S.MapId);
auto Here=[&](FVector P){return Cabin.TransformPosition(P);};
if(Stage<=401)
{
    const auto* Site=S.Cache(CargoId);
    const auto* Cargo=Run->Node(CargoId);
    if(!Test(Site&&Site->RoomSlot>=0&&Visible(Cargo)&&
        FString(FogRoom::Source(Site->RoomSlot))==TEXT("货箱工作台"),TEXT("independent freight stock")))return;
    const auto Target=Cargo->Inserts[0]->Bounds.Origin;
    if(Stage==400)
    {
        if(!Test(Ch->SetPosture(ERidgeStance::Standing,false),TEXT("stand before freight pass")))return;
        Place(Here({340,0,0}),Target);Advance();return;
    }
    const auto* Cap=Ch->GetCapsuleComponent();
    const auto Shape=FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),Cap->GetScaledCapsuleHalfHeight());
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FreightTrace),false,Ch);
    auto Blocked=[&](FVector P,FVector Q)
    {
        return GetWorld()->SweepTestByChannel(Here(P),Here(Q),FQuat::Identity,ECC_Pawn,Shape,Query);
    };
    if(!Test(FVector::Dist2D(Ch->FootPoint(),Target)<123.&&Run->Near(W)!=CargoId&&
        GetWorld()->LineTraceTestByChannel(Ch->FieldEye(),Target,ECC_Visibility,Query),
        TEXT("FREIGHT rear blocks pickup at hand distance"))||
       !Test(Blocked({0,0,111},{0,190,111})&&Blocked({0,0,111},{0,-190,111}),
        TEXT("FREIGHT sides stop capsule"))||
       !Test(Blocked({0,0,111},{0,0,245}),TEXT("FREIGHT roof blocks standing jump"))||
       !Test(Blocked({0,0,111},{275,0,111}),TEXT("FREIGHT table blocks passage"))||
       !Test(!Blocked({-510,0,111},{100,0,111}),TEXT("FREIGHT doorway and aisle clear")))return;
    Place(Here({-725,218,0}),Here({-160,0,136}));Advance();return;
}
if(Stage==402)
{
    if(!bObserved){MessageEnd=0;TakeFrame(TEXT("freight-outside"));bObserved=true;return;}
    Place(Here({-532,0,0}),Here({0,0,157}));Inject(EKeys::W,true);Advance();return;
}
const auto Feet=Cabin.InverseTransformPosition(Ch->FootPoint());
if(Stage==403)
{
    if(Feet.X>-256&&!bObserved){TakeFrame(TEXT("freight-entry"));bObserved=true;}
    if(Feet.X<38&&Elapsed<8.f)return;
    Inject(EKeys::W,false);
    if(!Test(Feet.X>=38&&Feet.X<180&&Feet.Z>14.&&Feet.Z<20&&Move->IsMovingOnGround(),
        FString::Printf(TEXT("FREIGHT walk in over sill feet=%s"),*Feet.ToString())))return;
    Advance();return;
}
if(Stage==404)
{
    if(!bObserved){MessageEnd=0;TakeFrame(TEXT("freight-table"));bObserved=true;return;}
    Inject(EKeys::S,true);Advance();return;
}
if(Feet.X>-480&&Elapsed<9.f)return;
Inject(EKeys::S,false);
if(!Test(Feet.X<=-480&&Feet.Z<6&&Move->IsMovingOnGround(),
    FString::Printf(TEXT("FREIGHT walk out without vault feet=%s"),*Feet.ToString())))return;
Advance(410);return;
