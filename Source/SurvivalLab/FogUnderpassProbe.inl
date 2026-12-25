// One origin per process. The only placement is at the start of the measured walk.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeB1Walk")))
{
    const auto* Options=FCommandLine::Get();
    const bool Reverse=FParse::Param(Options,TEXT("B1Return"));
    const bool Broken=FParse::Param(Options,TEXT("B1MissingFloor"));
    const bool Freight=FParse::Param(Options,TEXT("B1Freight"));
    const bool NoKey=FParse::Param(Options,TEXT("B1Locked"));
    const bool Slip=FParse::Param(Options,TEXT("B1Slip"));
    const int Home=Reverse?Fog::Lab:Fog::Hall;
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(Page==EFogPage::Depot&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank"))&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(Options,TEXT("RenderOffscreen")),
            TEXT("fresh isolated underpass route")))return;
        V->bPractice=false;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Home;
        FFogLedger Fixture;
        Fixture.Stock[0]=1;Fixture.Cabin.Issued=0;
        if(Freight)Fixture.GrantStock();
        if(!Guard(V->Commit(Fixture)&&(!Freight||V->Choose(FogStore::Pack,1))&&V->DepartureBlock(true).IsEmpty(),TEXT("real depot to underpass route")))return;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    static TWeakObjectPtr<ARidgeCharacter> Subject;
    static TWeakObjectPtr<UWorld> World;
    static TWeakObjectPtr<AFogPoint> Entry,Desk;
    static int Mark=0,Frames=0,Trips=0;
    static double Gap=0.;
    static FVector Prior;
    static float Wait=0,Clock=0;
    static int Checked=0;
    static TArray<int32> Stamp;
    const FVector Offset=Reverse?FVector(-15600.,0.,416.):FVector::ZeroVector;
    const auto Here=Ch->FootPoint()-Offset;
    const auto* Move=Ch->GetCharacterMovement();
    if(!Stage)
    {
        if(!Guard(S.MapId==Home&&V->Ledger.Expeditions==1&&!S.bPractice&&(!Freight||W.bHasPack),TEXT("fresh single sortie")))return;
        World=GetWorld();Subject=Ch;Entry=Run->Node(5);Stamp=S.Cache(5)->Contents;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation((Reverse?FVector(11600,-170,-416):FVector(2150,0,0))+Offset+FVector(0,0,92),
            false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-6,Reverse?180:0,0));
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<.68f||(!Run->bWalkOpen&&!Run->bWalkFault&&Elapsed<60))return;
        const double X=Reverse?10570:5178;
        const double Z=Reverse?-288:-185;
        FCollisionQueryParams Q(SCENE_QUERY_STAT(B1Walk),false,Ch);
        const bool Wall=GetWorld()->LineTraceTestByChannel(Offset+FVector(X-135,0,Z),Offset+FVector(X+135,0,Z),ECC_Pawn,Q);
        if(!Guard(Run->bWalkOpen!=Broken&&Run->bWalkFault==Broken&&Wall==Broken,TEXT("entry remains blocked unless the corridor exists")))return;
        if(Broken){EndBench();return;}
        if(Slip)
        {
            Ch->SetActorLocation(Offset+FVector(7300,0,-684),false,nullptr,ETeleportType::TeleportPhysics);
            Advance(23);return;
        }
        Prior=Here;Clock=S.Elapsed;
        Advance();return;
    }
    if(Stage==23)
    {
        if(Elapsed<.6f)return;
        Require(S.MapId==Home&&Move->IsMovingOnGround()&&FVector::Dist(Here,Reverse?FVector(10950,0,-416):FVector(4820,0,-320))<10.&&
            S.Cache(5)->Contents==Stamp&&!S.bLabAdmit&&!V->CrossingReady(),TEXT("lost support rolls back only to departure side"));
        EndBench();return;
    }
    ++Frames;
    Gap=FMath::Max(Gap,FVector::Dist(Here,Prior));
    Prior=Here;
    if(Elapsed>123||Subject!=Ch||World!=GetWorld()||S.bEnded||Gap>46.||S.Elapsed<Clock||V->CrossingReady()||
        S.Caches.Num()!=Fog::Relay||!Run->bWalkOpen||W.Exit>=0||bChangingWorld||!Move->IsMovingOnGround())
    {
        UE_LOG(LogTemp,Display,TEXT("B1_BREAK stage=%d mark=%d here=%s gap=%.1f floor=%d time=%.1f caches=%d"),
            Stage,Mark,*Here.ToString(),Gap,int(Move->MovementMode),Elapsed,S.Caches.Num());
        Capture(TEXT("defect"));Guard(false,TEXT("walk on supported steps with one live inventory and one clock"));return;
    }
    Clock=S.Elapsed;
    auto Go=[&](FVector Delta)
    {
        SetControlRotation(FRotator(-6.,Delta.Rotation().Yaw,0.));
        Side=0;Forward=FMath::Clamp(Delta.Size2D()/84.,.24,1.);
    };
    if(Stage==2)
    {
        struct FStop { double X,Y;const TCHAR* Name; };
        const FStop Stops[]={{2110,0,TEXT("01-hall")},{2460,0,TEXT("02-stairs")},{3620,0,TEXT("03-landing")},
            {4890,0,TEXT("04-door")},{5590,0,TEXT("05-risers")},{6340,0,TEXT("06-ante")},
            {7370,0,TEXT("07-lock")},{8230,0,TEXT("08-plan")},{9900,0,TEXT("09-lab")},
            {10790,0,TEXT("10-threshold")},{11600,-170,TEXT("11-cases")}};
        constexpr int Last=UE_ARRAY_COUNT(Stops)-1;
        const bool East=(Trips%2==0)!=Reverse;
        if(Mark>Last)
        {
            if(!Guard(S.MapId==(East?Fog::Lab:Fog::Hall)&&S.EntryMap()==Home&&
                Run->Spot(0).Equals(Offset+(East?FVector(11210,454,-416):FVector(-4306,345,0)),1.)&&
                (!East||(S.Cache(0)&&S.Cache(0)->bLabDisplay&&Run->Node(0)->LabFixture.IsValid()))&&
                ((!East&&FMath::Abs(Here.Z)<5)||(East&&FMath::Abs(Here.Z+416)<5)),TEXT("correct district, layer and cases at the actual door")))return;
            UE_LOG(LogTemp,Display,TEXT("B1_TRIP pass=%d frames=%d step=%.2f time=%.2f case=%d cargo=%d"),Trips,Frames,Gap,S.Elapsed,S.Cache(5)->bSearched,W.Count(7));
            ++Trips;Mark=0;
            if(Trips==2)
            {
                if(!Guard(Entry==Run->Node(5)&&S.Cache(5)->Contents==Stamp&&V->Ledger.Expeditions==1&&!V->Ledger.Returns&&
                    (!Freight||W.Count(7)==1),TEXT("original points, same goods, no redeploy or cashout")))return;
                if(!Freight){EndBench();return;}
            }
            if(East&&Trips==3)
            {
                Require(Desk==Run->Node(5)&&S.Cache(5)->bSearched&&S.LabTravel==1.f&&W.Count(7)==1&&
                    !S.Cache(17)->Contents.Contains(7)&&Run->Open(Fog::East,W),TEXT("unlocked 06 and unique black box survive re-entry"));
                EndBench();return;
            }
            if(East)
            {
                if(!Guard(!S.bLabAdmit&&!Run->Open(Fog::East,W)&&Run->Open(Fog::West,W)&&
                    Run->Path.To(Ch->FootPoint(),Run->Spot(17),true,false).IsEmpty()&&S.Cache(17)->Contents.Contains(7)&&
                    GetWorld()->LineTraceTestByChannel(Offset+FVector(15770,0,-302),Offset+FVector(16100,0,-302),ECC_Visibility),
                    TEXT("approach remains outside 06, no shortcut to core")))return;
                if(!NoKey)
                {
                    Desk=Run->Node(5);
                    StreetSteps=Run->Path.To(Ch->FootPoint(),Run->Spot(5),true,false);
                    if(!Guard(!StreetSteps.IsEmpty(),TEXT("reach access cabinet from walk")))return;
                    Advance(3);return;
                }
            }
            Advance(2);return;
        }
        const int Index=East?Mark:Last-Mark;
        const auto Stop=Stops[Index];
        auto Delta=FVector(Stop.X,Stop.Y,Here.Z)-Here;
        if(!Wait&&Delta.Size2D()>26.)
        {
            Go(Delta);return;
        }
        Forward=Side=0;
        if(!Wait)Wait=Elapsed+.39f;
        SetControlRotation(FRotator(Index==1&&East?-17.:Index==4&&East?-9.:-2.,East?0.:180.,0.));
        if(Index==3&&Trips==0&&!Reverse&&Elapsed>Wait-.2f&&Checked<2)
        {
            UE_LOG(LogTemp,Display,TEXT("B1_FKEY at=%s page=%d activity=%d access=%d history=%d focus=%d near=%d"),
                *Here.ToString(),int(Page),int(W.Activity),Run->AtLabAccess(),Run->HasWalkHistory(),Run->PassageFocused(),Run->Near(W));
            if(!Checked){Press(EKeys::F);Checked=1;return;}
            if(!Guard(Run->bLabChoice&&!bChangingWorld,TEXT("old F choice still cancellable before any crossing")))return;
            Press(EKeys::Escape);Checked=2;Wait=Elapsed+.12f;
        }
        if(Trips==0&&Index==7&&Elapsed>Wait-.2f&&Page==EFogPage::Field){Press(EKeys::M);return;}
        if(Elapsed<Wait)return;
        if(Trips<2)Capture(*FString::Printf(TEXT("%s-%s"),East?TEXT("east"):TEXT("west"),Stop.Name));
        if(Page==EFogPage::District)Press(EKeys::M);
        ++Mark;Wait=0;return;
    }
    const int Id=Stage<=5?5:17;
    if(Stage==3||Stage==6||Stage==9)
    {
        while(!StreetSteps.IsEmpty()&&FVector::Dist2D(StreetSteps[0],Ch->FootPoint())<21.)StreetSteps.RemoveAt(0);
        if(!StreetSteps.IsEmpty()){Go(StreetSteps[0]-Ch->FootPoint());return;}
        Forward=Side=0;
        if(Stage==9){Advance(2);return;}
        SetControlRotation((Run->Spot(Id)+FVector(0,0,55)-Ch->FieldEye()).Rotation());Advance();return;
    }
    if(Stage==4||Stage==7)
    {
        if(Elapsed<.4f)return;
        if(!Guard(Run->Near(W)==Id,TEXT("aiming at real desk or core")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Stage==5||Stage==8)
    {
        if(!S.Cache(Id)->bSearched&&Elapsed<19)return;
        if(!Guard(Page==EFogPage::Transfer&&SearchId==Id&&S.Cache(Id)->bSearched,TEXT("searched case using normal interaction")))return;
        if(Id==17)
        {
            const auto Shelf=S.Cache(Id)->Shelf(false);
            const int I=Shelf.Tiles.IndexOfByPredicate([](const auto& Tile){return Tile.Kind==7;});
            if(!Guard(I>=0,TEXT("black box in original core cabinet")))return;
            PickRow(7);SearchPick=I;Press(EKeys::Three);
            Advance(12);return;
        }
        Press(EKeys::G);
        SetControlRotation(FRotator(0,0,0));Advance(10);return;
    }
    if(Stage==12)
    {
        if(Elapsed<.11f)return;
        UE_LOG(LogTemp,Display,TEXT("B1_FREIGHT pack=%d tiles=%d count=%d core=%d gate=%d"),W.bHasPack,W.Layout.Num(),W.Count(7),S.Cache(17)->Contents.Contains(7),Run->Open(Fog::East,W));
        if(!Guard(W.Count(7)==1&&!S.Cache(17)->Contents.Contains(7)&&Run->Open(Fog::East,W),TEXT("freight requires actual article")))return;
        Press(EKeys::G);Advance(11);return;
    }
    if(Stage==10)
    {
        if(S.LabTravel<1&&Elapsed<3)return;
        if(!Guard(S.bLabAdmit&&S.LabTravel==1&&!Run->Open(Fog::East,W),TEXT("open door without black box does not open freight")))return;
        Capture(TEXT("06-open"));
        if(Freight)
        {
            StreetSteps=Run->Path.To(Ch->FootPoint(),Run->Spot(17),true,false);
            if(!Guard(!StreetSteps.IsEmpty(),TEXT("admission connects core cabinet")))return;
            Advance(6);return;
        }
        Advance(11);return;
    }
    if(Stage==11)
    {
        StreetSteps=Run->Path.To(Ch->FootPoint(),Offset+FVector(11600,-170,-416),false,false);
        if(!Guard(!StreetSteps.IsEmpty(),TEXT("back through the 06 checkpoint to the same hall")))return;
        Advance(9);return;
    }
    return;
}
