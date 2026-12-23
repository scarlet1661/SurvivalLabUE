// Both openings are walked at normal scale, without a vault. Check reach
// from the rear before taking anything from the front.
const auto Store=FogRoom::LockupFrame(S.MapId);
auto Here=[&](FVector Spot){return Store.TransformPosition(Spot);};
const FVector Feet=Store.InverseTransformPosition(Ch->FootPoint());
if(Stage==410)
{
    if(!Test(Ch->SetPosture(ERidgeStance::Standing,false),TEXT("standing before armoury pass")))return;
    const auto* Cap=Ch->GetCapsuleComponent();
    const double Half=Cap->GetScaledCapsuleHalfHeight();
    const auto Shape=FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),Half);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(ArmourySweep),false,Ch);
    auto Open=[&](FVector From,FVector To)
    {
        const FVector Raise(0,0,Half+2);
        return !GetWorld()->SweepTestByChannel(Here(From+Raise),Here(To+Raise),FQuat::Identity,ECC_Pawn,Shape,Query);
    };
    const auto SideGate=Here({502,135,0});
    const auto Front=Here({-205,-434,0});
    if(!Test(Open({-205,-434,0},{-205,-125,0})&&Open({502,135,0},{250,135,0})&&
        !Open({120,70,0},{120,310,0})&&!Open({-205,100,0},{-205,310,0})&&
        !Run->Path.To(Front,SideGate,false,false).IsEmpty(),TEXT("ARMOURY doors and route clear, both supports solid")))return;
    for(int N=0;N<FogRoom::ArmCount;++N)
    {
        const auto* Cache=S.Cache(ArmId+N);
        const auto* DisplayAt=Run->Node(ArmId+N);
        if(!Test(Cache&&Visible(DisplayAt)&&DisplayAt->Inserts[0]->GetComponentScale().Equals(FVector::OneVector,.001)&&
            Cache->Extras.Num()==1&&Cache->Contents.IsEmpty()&&Cache->bSearched&&
            FString(FogRoom::Source(Cache->RoomSlot)).StartsWith(TEXT("武器库")),
            TEXT("ARMOURY visible stock is a single full-size item")))return;
        const bool Pistol=N==1;
        const auto Where=DisplayAt->Inserts[0]->GetComponentRotation().Vector();
        const auto Path=FogRoom::Route(*Run,N==2?Front:SideGate,ArmId+N,false);
        const int K=Cache->Extras[0];
        if(!Test(!Path.IsEmpty()&&FVector::Dist2D(Path.Last(),FogRoom::StandAt(S.MapId,Cache->RoomSlot))<22.&&
            (Pistol?K==ShoreSidearm(S.MapId):IsGear(K)&&SlotOf(K)==Primary)&&
            (N==0?Where.Z>.99:FMath::Abs(Where.Z)<.01),
            FString::Printf(TEXT("ARMOURY route to %d pose %s item=%d slot=%d"),N,*Where.ToString(),K,Cache->RoomSlot)))return;
        int Rifles=0;
        for(int Grade=1;Grade<=3;++Grade)for(int Sight=0;Sight<=2;++Sight)for(int Mod=0;Mod<=2;++Mod)
        {
            FFogSpec Spec;Spec.Sight=Sight;Spec.Mod=Mod;
            Rifles+=int(FogRoom::Fit(Cache->RoomSlot,Kind(Primary,Grade),Spec));
        }
        if(!Test(Rifles==(Pistol?0:27)&&FogRoom::Fit(Cache->RoomSlot,Sidearms,{})==Pistol&&
            FogRoom::Fit(Cache->RoomSlot,Sidearms+1,{})==Pistol&&!FogRoom::Fit(Cache->RoomSlot,Cloth,{}),
            TEXT("ARMOURY both sidearms and all 27 rifle configurations fit only the intended support")))return;
    }
    FVector Outside=Store.InverseTransformPosition(S.Cache(ArmId)->Position);
    Outside.Y=352;Outside.Z=0;
    Place(Here(Outside),Run->Node(ArmId)->Inserts[0]->Bounds.Origin);Advance();return;
}
if(Stage==411)
{
    const auto Target=Run->Node(ArmId)->Inserts[0]->Bounds.Origin;
    if(!Test(FVector::Dist2D(Target,Ch->FootPoint())<123.&&Run->Near(W)!=ArmId&&
        GetWorld()->LineTraceTestByChannel(Ch->FieldEye(),Target,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(ArmouryWall),false,Ch)),TEXT("ARMOURY rear wall denies pickup within reach")))return;
    Place(Here({-240,-527,0}),Here({-176,-250,210}));Advance();return;
}
if(Stage==412)
{
    if(!bObserved){MessageEnd=0;TakeFrame(TEXT("armoury-door"));bObserved=true;return;}
    Place(Here({-228,-426,0}),Here({-228,236,157}));
    Inject(EKeys::W,true);Advance();return;
}
if(Stage==413)
{
    if(Feet.Y<68&&Elapsed<6.f)return;
    Inject(EKeys::W,false);
    if(!Test(Feet.Y>=68&&Feet.Y<181&&Feet.Z<6&&Move->IsMovingOnGround(),
        FString::Printf(TEXT("ARMOURY walk through front entrance %s"),*Feet.ToString())))return;
    Place(Here({185,-155,0}),Here({107,220,116}));Advance();return;
}
if(Stage==414)
{
    if(!bObserved){MessageEnd=0;TakeFrame(TEXT("armoury-aisle"));bObserved=true;return;}
    Place(Here({180,135,0}),Here({590,135,157}));
    Inject(EKeys::W,true);Advance();return;
}
if(Feet.X<490&&Elapsed<5.f)return;
Inject(EKeys::W,false);
if(!Test(Feet.X>=490&&Feet.Z<6&&Move->IsMovingOnGround(),
    FString::Printf(TEXT("ARMOURY walk out side entrance %s"),*Feet.ToString())))return;
Advance(10);return;
