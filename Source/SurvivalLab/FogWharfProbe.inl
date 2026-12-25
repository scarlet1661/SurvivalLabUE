// Road 02. Start the walk once, then observe both directions at normal walking speed.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeWharfProbe")))
{
    const auto* Options=FCommandLine::Get();
    const bool Reverse=FParse::Param(Options,TEXT("QuayHall"));
    const bool Broken=FParse::Param(Options,TEXT("WharfNoFloor"));
    const int Home=Reverse?Fog::Hall:Fog::Tiger;
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank"))&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(Options,TEXT("RenderOffscreen")),
            TEXT("fresh isolated wharf route")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Home;
        FFogLedger Fixture;
        Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(!Guard(V->Commit(Fixture)&&V->DepartureBlock(true).IsEmpty(),TEXT("real depot to wharf route")))return;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    struct FStep { FVector Point; const TCHAR* Shot; };
    const FStep Stops[]={
        {{-3760,-2370,0},TEXT("01-pier")},{{-3760,-1580,0},nullptr},{{-4630,-1500,0},nullptr},
        {{-4630,1950,0},TEXT("02-clock")},{{-4630,3310,0},nullptr},{{-4350,3500,0},TEXT("03-tiger")},
        {{-4350,4260,0},TEXT("04-river")},{{-3360,5510,0},TEXT("05-walk")},
        {{-2240,6470,0},TEXT("06-bank")},{{-2240,7800,0},TEXT("07-street")},
        {{-2240,8520,0},TEXT("08-ferry")},{{-2240,9800,0},nullptr},
        {{-1720,10800,0},TEXT("09-bureau")},{{1200,10800,0},TEXT("10-lobby")}
    };
    constexpr int Last=UE_ARRAY_COUNT(Stops)-1;
    static TWeakObjectPtr<ARidgeCharacter> Subject;
    static TWeakObjectPtr<UWorld> World;
    static int Mark=0,Frames=0;
    static double Peak=0.,Gap=0.,Dry=0.;
    static FVector Prior;
    static float Pause=0,Weight=0;
    static bool Moving=false;
    const FVector Offset=-Fog::FStreet::QuayDelta(Home);
    const FVector Here=Ch->FootPoint()-Offset;
    const auto* Move=Ch->GetCharacterMovement();
    if(!Stage)
    {
        if(!Guard(S.MapId==Home&&!S.bPractice&&V->Ledger.Expeditions==1,TEXT("correct map and live round")))return;
        Subject=Ch;World=GetWorld();
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        Weight=Run->Player().WornMass()+Ch->Pack()->Kg();
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Stops[Reverse?Last:0].Point+Offset+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-4.,180.,0.));
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.7f||(!Run->bWharfOpen&&!Run->bWharfFailed&&Elapsed<35.f))return;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(WharfSurvey),false,Ch);
        auto Blocked=[&](FVector A,FVector B)
        {
            FHitResult H;
            return GetWorld()->LineTraceSingleByChannel(H,A+Offset,B+Offset,ECC_Pawn,Q)&&Cast<ARidgeBarrier>(H.GetActor());
        };
        const FVector Gate=Reverse?FVector(-2240,7120,96):FVector(-4350,3680,96);
        if(!Guard(Run->bWharfOpen!=Broken&&Run->bWharfFailed==Broken&&
            Blocked(Gate-FVector(0,140,0),Gate+FVector(0,140,0))==Broken,TEXT("west quay safe admission")))return;
        if(Broken){EndBench();return;}
        extern bool CheckLeveeSightline(UWorld*,FVector,FVector,double);
        bool Clear=true;
        for(auto Mouth:{FVector(-4350,3680,0),FVector(-2240,7120,0)})
            for(double Across:{-112.,0.,112.})for(double Height:{84.,168.})
                Clear&=CheckLeveeSightline(GetWorld(),Mouth+Offset+FVector(Across,0,Height),FVector::RightVector,172.);
        Require(Clear,TEXT("no wall or scenery in either quay mouth"));
        Require(FString(Fog::FStreet::Sector(Home,FVector(-4530,-2360,0)+Offset)).Contains(TEXT("货站栈桥"))&&
            FString(Fog::FStreet::Sector(Home,FVector(-4590,8520,0)+Offset)).Contains(TEXT("主楼渡口"))&&
            FString(Fog::FStreet::Sector(Home,FVector(1200,10800,0)+Offset)).Contains(TEXT("值班厅")),TEXT("distinct landings and lobby"));
        Prior=Here;Advance();return;
    }
    ++Frames;
    Peak=FMath::Max(Peak,Ch->GetVelocity().Size2D());
    Gap=FMath::Max(Gap,FVector::Dist(Prior,Here));Prior=Here;
    Dry=FMath::Max(Dry,FMath::Abs(Here.Z));
    if(Elapsed>177.f||Gap>34.||Dry>33.||Subject!=Ch||World!=GetWorld()||S.bEnded||!Run->bWharfOpen||
        Run->Player().Exit!=INDEX_NONE||Run->Player().Waiting>0.f||!Move->IsMovingOnGround()||Ch->View!=ERidgeCamera::Eye)
    {
        UE_LOG(LogTemp,Display,TEXT("QUAY_BREAK mark=%d here=%s gap=%.1f floor=%.1f mode=%d time=%.2f"),
            Mark,*Here.ToString(),Gap,Dry,int(Move->MovementMode),Elapsed);
        Capture(TEXT("defect"));Guard(false,TEXT("continuous live shore crossing"));return;
    }
    if(Mark>2*Last)
    {
        UE_LOG(LogTemp,Display,TEXT("QUAY_RETURN marks=%d frames=%d total=%.1f speed=%.1f gap=%.2f floor=%.2f time=%.2f"),
            Mark,Frames,Weight,Peak,Gap,Dry,Elapsed);
        Require(FVector::Dist2D(Here,Stops[Reverse?Last:0].Point)<80.&&S.MapId==Home&&
            FMath::Abs(Run->Player().WornMass()+Ch->Pack()->Kg()-Weight)<.05f,TEXT("walked both ways with same load"));
        EndBench();return;
    }
    const int Stop=Reverse?FMath::Abs(Last-Mark):Last-FMath::Abs(Last-Mark);
    const FStep& Goal=Stops[Stop];
    const FVector Delta=Goal.Point-Here;
    if(!Pause&&Delta.Size2D()<36.)
    {
        if(Moving){Inject(EKeys::W,false);Moving=false;}
        if(!Goal.Shot){++Mark;return;}
        Pause=Elapsed+.46f;
    }
    if(Pause)
    {
        const int Step=(Reverse==(Mark>=Last))?1:-1;
        const bool Pier=Stop==0||Stop==10;
        const auto Ahead=Stops[FMath::Clamp(Stop+Step,0,Last)].Point;
        SetControlRotation({Pier?0.:-4.,Pier?180.:(Ahead-Here).Rotation().Yaw,0.});
        if(Stop==7&&Mark>Last&&Elapsed>=Pause-.2f&&Page==EFogPage::Field){Press(EKeys::M);return;}
        if(Elapsed>=Pause)
        {
            if(Goal.Shot&&Mark<2*Last)Capture(*FString::Printf(TEXT("%s-%s"),Mark>=Last?TEXT("in"):TEXT("out"),Goal.Shot));
            if(Stop==7&&Mark>Last){Require(Page!=EFogPage::Field,TEXT("map on foot"));Press(EKeys::M);}
            Pause=0;++Mark;
        }
        return;
    }
    SetControlRotation({-5.,Delta.Rotation().Yaw,0.});
    if(!Moving){Inject(EKeys::W,true);Moving=true;}
    return;
}
