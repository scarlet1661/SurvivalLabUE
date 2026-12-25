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
if(Stage==405)
{
    if(Feet.X>-480&&Elapsed<9.f)return;
    Inject(EKeys::S,false);
    if(!Test(Feet.X<=-480&&Feet.Z<6&&Move->IsMovingOnGround(),
        FString::Printf(TEXT("FREIGHT walk out without vault feet=%s"),*Feet.ToString())))return;
    Place(Here({-390,-191,0}),Here({-309,-178,157}));Advance();return;
}
FCollisionQueryParams WingQuery(SCENE_QUERY_STAT(FreightSwing),false,Ch);
auto TraceLeaf=[&](FVector From,FVector To)
{
    return GetWorld()->LineTraceTestByChannel(Here(From),Here(To),ECC_Visibility,WingQuery);
};
auto CrossLeaf=[&](FVector From,FVector To)
{
    auto* Cap=Ch->GetCapsuleComponent();
    const auto Size=FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),Cap->GetScaledCapsuleHalfHeight());
    return GetWorld()->SweepTestByChannel(Here(From),Here(To),FQuat::Identity,ECC_Pawn,Size,WingQuery);
};
auto Toggle=[&](const TCHAR* Action,int Next)
{
    const auto Hint=Run->Prompt();
    if(!Test(Hint.Contains(Action),FString::Printf(TEXT("FREIGHT context %s [%s]"),Action,*Hint)))return;
    Tap(EKeys::F);Advance(Next);
};
if(Stage==406){Toggle(TEXT("半掩货柜门"),407);return;}
if(Stage==407)
{
    if(Elapsed<1.13f)return;
    FHitResult Hit;
    const bool Stops=GetWorld()->LineTraceSingleByChannel(Hit,Here({-390,-191,157}),Here({-309,-178,157}),
        ECC_Visibility,WingQuery);
    const auto Normal=Cabin.InverseTransformVector(Hit.ImpactNormal);
    if(!Test(Stops&&FMath::Abs(Normal.Y)>.08&&FMath::Abs(Normal.X)>.30&&
        FVector::Dist2D(Feet,FVector(-390,-191,0))<2.,FString::Printf(
            TEXT("FREIGHT wing stops safely against occupied arc %s feet=%s"),*Normal.ToString(),*Feet.ToString())))return;
    Place(Here({-467,-184,0}),Hit.ImpactPoint);Advance();return;
}
if(Stage==408){Toggle(TEXT("展开货柜门"),409);return;}
if(Stage==409)
{
    if(Elapsed<1.13f)return;
    if(!Test(TraceLeaf({-365,-181,129},{-265,-181,129})&&
        !TraceLeaf({-384,-71,129},{-384,-170,129}),TEXT("FREIGHT reverse after obstruction clears swing")))return;
    Place(Here({-467,-180,0}),Here({-309,-180,157}));Advance(416);return;
}
if(Stage==416)
{
    if(!bObserved){MessageEnd=0;TakeFrame(TEXT("freight-control"));bObserved=true;return;}
    Toggle(TEXT("半掩货柜门"),417);return;
}
if(Stage==417)
{
    if(Elapsed<1.13f)return;
    if(!Test(!TraceLeaf({-365,-181,129},{-265,-181,129})&&TraceLeaf({-365,181,129},{-265,181,129})&&
        TraceLeaf({-384,-71,129},{-384,-170,129})&&!TraceLeaf({-384,71,129},{-384,170,129})&&
        CrossLeaf({-384,-56,111},{-384,-202,111})&&!CrossLeaf({-384,56,111},{-384,202,111})&&
        !CrossLeaf({-412,-192,111},{-201,-192,111}),TEXT("FREIGHT left visibility and capsule pivot independently")))return;
    Place(Here({-467,180,0}),Here({-309,180,157}));Advance();return;
}
if(Stage==418){Toggle(TEXT("半掩货柜门"),419);return;}
if(Stage==419)
{
    if(Elapsed<1.13f)return;
    if(!Test(CrossLeaf({-384,56,111},{-384,202,111})&&!CrossLeaf({-412,192,111},{-201,192,111})&&
        !CrossLeaf({-530,0,111},{60,0,111}),TEXT("FREIGHT both half-open leaves clear centre and old positions")))return;
    Place(Here({-704,166,0}),Here({-165,0,133}));Advance();return;
}
if(Stage==420)
{
    if(!bObserved){MessageEnd=0;TakeFrame(TEXT("freight-half"));bObserved=true;return;}
    Place(Here({-521,0,0}),Here({0,0,157}));Inject(EKeys::W,true);Advance();return;
}
if(Stage==421)
{
    if(Feet.X<10&&Elapsed<8.f)return;
    Inject(EKeys::W,false);
    if(!Test(Feet.X>=10&&Feet.Z>=14.&&Move->IsMovingOnGround(),TEXT("FREIGHT walk in at half swing")))return;
    Inject(EKeys::S,true);Advance();return;
}
if(Feet.X>-480&&Elapsed<9.f)return;
Inject(EKeys::S,false);
if(!Test(Feet.X<=-480&&Feet.Z<6&&Move->IsMovingOnGround(),TEXT("FREIGHT walk out at half swing")))return;
Advance(410);return;
