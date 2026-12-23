// Exercise both real passages and the new elevated way before the stock test.
if(Stage==4)
{
    if(!Test(FCString::Strstr(Fog::DistrictAt({5860,-920,0},0),TEXT("E1"))&&
        FCString::Strstr(Fog::DistrictAt({5860,920,0},0),TEXT("E2"))&&
        FString(Fog::DistrictAt({9600,260,306},0))==TEXT("东桥")&&
        FString(Fog::DistrictAt({9600,260,0},0))!=TEXT("东桥")&&
        FString(Fog::DistrictAt({5860,920,0},1))==Fog::District(1,1)&&
        Fog::Area({5860,-920,0})==1,TEXT("STREET two streets and raised crossing leave old district tracking intact")))return;
    FCollisionQueryParams Query(SCENE_QUERY_STAT(StreetChecks),false,Ch);
    const auto* Cap=Ch->GetCapsuleComponent();
    const double HH=Cap->GetScaledCapsuleHalfHeight();
    const auto Shape=FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),HH);
    auto Walkable=[&](FVector A,FVector B)
    {
        const FVector Raise(0,0,HH+2);
        return !GetWorld()->SweepTestByChannel(A+Raise,B+Raise,FQuat::Identity,ECC_Pawn,Shape,Query);
    };
    if(!Test(Walkable({4910,-920,0},{8080,-920,0})&&Walkable({8080,920,0},{4910,920,0})&&
        !Walkable({5270,0,0},{5720,0,0})&&!Walkable({6700,-800,0},{6700,800,0})&&
        !Walkable({8090,1050,0},{7420,239,0}),TEXT("STREET both passages, middle fence, retail and staggered cover")))return;
    if(!Test(Walkable({9600,-670,0},{9600,1210,0})&&Walkable({8910,260,306},{10280,260,306})&&
        !Walkable({9600,260,0},{9600,260,306})&&!Walkable({11000,120,0},{11000,-870,0})&&
        !Walkable({11150,2670,0},{11150,3240,0}),TEXT("STREET deck, underpass, clock and track perimeter")))return;
    if(!Test(Walkable({9665,1300,0},{9665,1700,0})&&Walkable({9665,1700,0},{10200,1700,0})&&
        !Walkable({9760,1925,0},{9850,1925,0})&&Walkable({10200,1700,0},{10200,1925,0})&&
        Walkable({10200,1925,0},{10460,1925,0})&&!Walkable({9420,1820,0},{9620,1820,0}),
        TEXT("STREET dispatch room two openings, solid side wall")))return;
    double Distance=0;
    FVector Start(5010,-920,0);
    for(const auto Stop:{FVector(9760,-1830,0),FVector(11680,-730,0),FVector(10900,1850,0),
                         FVector(10040,1890,0),FVector(9550,1060,0),FVector(5000,920,0)})
    {
        const auto Path=Run->Path.To(Start,Stop,false,false);
        if(!Test(!Path.IsEmpty()&&FVector::Dist2D(Path.Last(),Stop)<95.,
            FString::Printf(TEXT("STREET ground route reaches %s steps=%d"),*Stop.ToString(),Path.Num())))return;
        for(auto Q:Path)
        {
            if(!Test(Walkable(Start,Q),FString::Printf(TEXT("STREET swept real route %s -> %s"),*Start.ToString(),*Q.ToString())))return;
            Distance+=FVector::Dist2D(Start,Q);
            Start=Q;
        }
    }
    if(!Test(Distance>14000.&&S.Limit==Fog::RaidLimit(0)&&S.Limit>Fog::RaidLimit(1),
        FString::Printf(TEXT("STREET circuit=%.1fm time=%.0f"),Distance*.01,S.Limit)))return;
    for(int Index=6;Index<9;++Index)
    {
        const auto* C=S.Cache(First+Index);
        const auto Way=FogRoom::Route(*Run,Start,First+Index,false);
        if(!Test(C&&!Way.IsEmpty()&&FVector::Dist2D(C->Position,Way.Last())<88,
                 TEXT("STREET approaching a real counter from the apron")))return;
    }
    Place({6180,302,0},{6304,302,141});Advance(297);return;
}
if(Stage>=297&&Stage<=299)
{
    if(!bObserved)
    {
        if(Elapsed<.63f)return;
        const TCHAR* Name=Stage==297?TEXT("station-paper"):Stage==298?TEXT("clock-passage"):TEXT("bridge-girder");
        if(!Test(Move->IsMovingOnGround()&&FMath::Abs(Ch->FootPoint().Z)<4.,
            FString::Printf(TEXT("STREET standing eye at %s"),Name)))return;
        MessageEnd=0;TakeFrame(Name);bObserved=true;return;
    }
    if(Stage==297)Place({10450,-756,0},{10670,-762,192});
    else if(Stage==298)Place({9520,-280,0},{9480,240,271});
    else Place({4980,-920,0},{6490,-785,202});
    Advance();return;
}
if(Stage>=300&&Stage<=308)
{
    if(!bObserved)
    {
        static const TCHAR* Shots[]={TEXT("street-in"),TEXT("street-row"),TEXT("street-market"),
            TEXT("street-clock"),TEXT("street-crossing"),TEXT("street-out"),TEXT("street-map"),
            TEXT("street-rise"),TEXT("street-dock")};
        if(Stage==302)
        {
            auto* FX=Run->ShotFX.Get();
            int32 Receivers=0;
            if(FX)for(const auto& Weak:FX->Surfaces)
                if(const auto* Surface=Weak.Get();Surface&&Surface->GetOwner()->ActorHasTag(TEXT("EastStreet")))++Receivers;
            if(!Test(Receivers==9,FString::Printf(TEXT("STREET impact receivers %d for clock, row, shed and street"),Receivers)))return;
            // Resolve the actual gameplay collision first, then the displayed strike on the new street mesh.
            FHitResult Impact;
            FCollisionQueryParams Trace(SCENE_QUERY_STAT(EastStrike),false,Ch);
            if(!Test(GetWorld()->LineTraceSingleByChannel(Impact,{8480,-1470,72},{8480,-1760,72},ECC_Visibility,Trace)
                &&FMath::Abs(Impact.ImpactPoint.Y+1690)<1.,TEXT("STREET trace hits loading barrier")))return;
            const int32 Index=FX->NextScar;
            FX->Contact(Impact,FVector(0,-1,0));
            if(!Test(FX->Scars.IsValidIndex(Index)&&FX->Scars[Index]->IsVisible()&&
                FX->Scars[Index]->GetAttachParent()&&FX->Scars[Index]->GetAttachParent()->GetOwner()->ActorHasTag(TEXT("EastStreet"))&&
                FX->Scars[Index]->GetComponentLocation().Equals(Impact.ImpactPoint,1.),
                TEXT("STREET strike remains on the matching concrete face")))return;
        }
        if(Stage==306&&!Test(Page==EFogPage::District,TEXT("STREET M shows the live eastern return")))return;
        MessageEnd=0;TakeFrame(Shots[Stage-300]);bObserved=true;return;
    }
    switch(Stage)
    {
    case 300:Place({5660,-400,0},{6700,-120,360});break;
    case 301:Place({8180,-1170,0},{9580,-2250,392});break;
    case 302:Place({8310,-720,0},{11015,-557,552});break;
    case 303:Place({9760,-960,0},{9350,915,196});break;
    case 304:Place({6390,916,0},{5040,917,215});break;
    case 305:Tap(EKeys::M);break;
    case 306:Tap(EKeys::M);Place({8020,260,0},{9600,260,582});break;
    case 307:Place({10790,1640,0},{9880,1770,172});break;
    case 308:
        Place({8020,260,0},{9600,260,157});KitPeak=0;Inject(EKeys::W,true);break;
    }
    Advance();return;
}
if(Stage==309)
{
    const auto Feet=Ch->FootPoint();
    if(Feet.X>9100&&Feet.X<10050&&Move->IsMovingOnGround())
    {
        KitPeak=FMath::Max(KitPeak,float(Feet.Z));
        if(!bObserved){TakeFrame(TEXT("street-over"));bObserved=true;}
    }
    if(Feet.X<11150&&Elapsed<17.f)return;
    Inject(EKeys::W,false);
    if(!Test(Feet.X>11140&&Feet.Z<10&&KitPeak>300&&KitPeak<316&&Move->IsMovingOnGround(),
        FString::Printf(TEXT("STREET continuous walk ascends and descends without jump feet=%s top=%.2f"),
                        *Feet.ToString(),KitPeak)))return;
    Place(At({-220,372,0}),S.Cache(First)->Position);Advance(5);return;
}
