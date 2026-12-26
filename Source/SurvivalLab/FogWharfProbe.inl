// Roads 02 and 03. Place once, then walk both ways using normal input.
const bool TigerReturn=V->Phase==3&&FParse::Param(FCommandLine::Get(),TEXT("RidgeTigerWork"))&&
    FParse::Param(FCommandLine::Get(),TEXT("TigerCarry"));
if(TigerReturn||FParse::Param(FCommandLine::Get(),TEXT("RidgeWharfProbe"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeCourtProbe")))
{
    const auto* Options=FCommandLine::Get();
    const bool School=FParse::Param(Options,TEXT("RidgeCourtProbe"));
    const bool Reverse=FParse::Param(Options,School?TEXT("CourtCampus"):TEXT("QuayHall"));
    const bool Broken=FParse::Param(Options,School?TEXT("CourtNoFloor"):TEXT("WharfNoFloor"));
    const bool Drizzle=School&&FParse::Param(Options,TEXT("CourtRain"));
    const bool NoBus=School&&!Reverse&&FParse::Param(Options,TEXT("CourtNoBus"));
    const int Home=School?(Reverse?Fog::Campus:Fog::Hall):(Reverse?Fog::Hall:Fog::Tiger);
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
        if(!Drizzle&&V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    struct FStep { FVector Point; const TCHAR* Shot; };
    const FStep Coast[]={
        {{-3760,-2370,0},TEXT("01-pier")},{{-3760,-1580,0},nullptr},{{-4630,-1500,0},nullptr},
        {{-4630,1950,0},TEXT("02-clock")},{{-4630,3310,0},nullptr},{{-4350,3500,0},TEXT("03-tiger")},
        {{-4350,4260,0},TEXT("04-river")},{{-3360,5510,0},TEXT("05-walk")},
        {{-2240,6470,0},TEXT("06-bank")},{{-2240,7800,0},TEXT("07-street")},
        {{-2240,8520,0},TEXT("08-ferry")},{{-2240,9800,0},nullptr},
        {{-1720,10800,0},TEXT("09-bureau")},{{1200,10800,0},TEXT("10-lobby")}
    };
    const FStep Yard[]={
        {{5470,1980,0},TEXT("01-records")},{{6652,1980,0},TEXT("02-junction")},
        {{6652,3170,0},TEXT("03-court")},{{6652,4180,0},TEXT("04-lane")},
        {{6652,5180,0},TEXT("05-centre")},{{6652,6070,0},TEXT("06-north")},
        {{6652,7280,0},TEXT("07-store")},{{6652,9240,0},nullptr},{{6652,10020,0},TEXT("08-yard")}
    };
    const FStep* Stops=School?Yard:Coast;
    const int Last=int(School?UE_ARRAY_COUNT(Yard):UE_ARRAY_COUNT(Coast))-1;
    static TWeakObjectPtr<ARidgeCharacter> Subject;
    static TWeakObjectPtr<UWorld> World;
    static int Mark=0,Frames=0;
    static double Peak=0.,Gap=0.,Dry=0.;
    static FVector Prior;
    static float Pause=0,Weight=0;
    static bool Moving=false;
    const FVector Offset=School?-Fog::FStreet::CourtDelta(Home):-Fog::FStreet::QuayDelta(Home);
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
        const bool Open=School?Run->bCourtOpen:Run->bWharfOpen;
        const bool Closed=School?Run->bCourtFailed:Run->bWharfFailed;
        if(Elapsed<.7f||(!Open&&!Closed&&Elapsed<64.f))return;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(WharfSurvey),false,Ch);
        auto Blocked=[&](FVector A,FVector B)
        {
            FHitResult H;
            return GetWorld()->LineTraceSingleByChannel(H,A+Offset,B+Offset,ECC_Pawn,Q)&&Cast<ARidgeBarrier>(H.GetActor());
        };
        if(School)
        {
            const FVector Gate=FVector(6652,Reverse?6620:3680,96);
            if(!Guard(Open!=Broken&&Closed==Broken&&Blocked(Gate-FVector(0,140,0),Gate+FVector(0,140,0))==Broken,
                TEXT("court route admits only a complete lane")))return;
            if(Broken){EndBench();return;}
            if(NoBus)
            {
                if(!Guard(Run->Open(Fog::East,Run->Player()),TEXT("normal rear pickup present")))return;
                Run->Points.Remove(Fog::East);
                if(!Guard(!Run->Open(Fog::East,Run->Player()),TEXT("pickup withdrawn before crossing")))return;
            }
            extern bool CheckLeveeSightline(UWorld*,FVector,FVector,double);
            bool Clear=true,Sealed=true;
            for(double Y:{3680.,6620.})
            {
                for(double X:{6594.,6652.,6709.})for(double Z:{85.,167.})
                    Clear&=CheckLeveeSightline(GetWorld(),FVector(X,Y,Z)+Offset,FVector::RightVector,132.);
                for(double X:{6490.,7110.})
                    Sealed&=Blocked({X,Y-120,80},{X,Y+120,80});
            }
            for(double Y:{3715.,4680.,6000.,6585.})
            {
                Sealed&=Blocked({6652,Y,85},{6400,Y,85})&&Blocked({6652,Y,85},{6870,Y,85})&&Blocked({6900,Y,85},{7160,Y,85});
            }
            Require(Clear&&Sealed,TEXT("both fence returns closed and pedestrian lane clear"));
            Require((V->Shift==EFogShift::Night)==Drizzle,TEXT("tested actual shift"));
        }
        else
        {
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
        }
        Prior=Here;Advance();return;
    }
    ++Frames;
    // A reproducible visibility stress test, only in this editor probe. No weather state in player saves.
    if(Drizzle&&!FParse::Param(Options,TEXT("RidgeNoFrames")))
    {
        FRandomStream Drops(7309);
        for(int I=0;I<1050;++I)
        {
            const FVector Top=Ch->GetActorLocation()+FVector(Drops.FRandRange(-670,670),Drops.FRandRange(-670,670),
                FMath::Fmod(Drops.FRandRange(0,590)-Elapsed*678+170000.f,590.f)-329);
            DrawDebugLine(GetWorld(),Top,Top+FVector(3,1,-17),FColor(88,111,124),false,0.f,0,.35f);
        }
    }
    Peak=FMath::Max(Peak,Ch->GetVelocity().Size2D());
    Gap=FMath::Max(Gap,FVector::Dist(Prior,Here));Prior=Here;
    Dry=FMath::Max(Dry,FMath::Abs(Here.Z));
    if(Elapsed>177.f||Gap>34.||Dry>33.||Subject!=Ch||World!=GetWorld()||S.bEnded||!(School?Run->bCourtOpen:Run->bWharfOpen)||(NoBus&&Run->Open(Fog::East,Run->Player()))||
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
        if(TigerReturn){V->Phase=4;Advance(0);return;}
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
        const bool Pier=!School&&(Stop==0||Stop==10);
        const auto Ahead=Stops[FMath::Clamp(Stop+Step,0,Last)].Point;
        SetControlRotation({Pier||School?0.:-4.,Pier?180.:(Ahead-Here).Rotation().Yaw,0.});
        if(Stop==(School?4:7)&&Mark>Last&&Elapsed>=Pause-.2f&&Page==EFogPage::Field){Press(EKeys::M);return;}
        if(Elapsed>=Pause)
        {
            if(Goal.Shot&&Mark<2*Last)Capture(*FString::Printf(TEXT("%s-%s"),Mark>=Last?TEXT("in"):TEXT("out"),Goal.Shot));
            if(Stop==(School?4:7)&&Mark>Last){Require(Page!=EFogPage::Field,TEXT("map on foot"));Press(EKeys::M);}
            Pause=0;++Mark;
        }
        return;
    }
    SetControlRotation({-5.,Delta.Rotation().Yaw,0.});
    if(!Moving){Inject(EKeys::W,true);Moving=true;}
    return;
}
