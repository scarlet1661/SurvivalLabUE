// Exercise real pad consent, sliding collision, boarding and cancellation on the same runner.
int32 CoachMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeCoach="),CoachMap))
{
    const bool West=FParse::Param(FCommandLine::Get(),TEXT("CoachWest"));
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank107"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&(CoachMap==0||CoachMap==1)&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("fresh coach slot")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=CoachMap;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    const int Gate=West?Fog::West:Fog::East;
    const int I=Gate-Fog::West;
    const auto Base=Run->Spot(Gate);
    const FVector Out(West?-1.:1.,0.,0.);
    const double X=(Ch->FootPoint()-Base).Dot(Out);
    auto Clear=[&](){return W.Exit<0&&W.Waiting==0.f;};
    auto Signal=[&](bool Live)
    {
        return Run->Passes.IsValidIndex(I)&&Run->Passes[I]&&Run->Holds[I]&&
            Run->Passes[I]->IsVisible()==Live&&Run->Holds[I]->IsVisible()!=Live&&
            Run->Passes[I]->GetStaticMesh()->GetName()==TEXT("SM_CabinPass");
    };
    auto Block=[&](double A,double B,double EdgeA=0.,double EdgeB=0.)
    {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(FogCoach),false,Ch);
        for(const auto& Rider:S.Runners)if(Rider.Body.IsValid())Q.AddIgnoredActor(Rider.Body.Get());
        return GetWorld()->SweepTestByChannel(Base+Out*A+FVector(0,EdgeA,92),Base+Out*B+FVector(0,EdgeB,92),
            FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34.f,89.f),Q);
    };
    auto Load=[&](bool Have){W.Cargo.Reset();if(Have)W.Cargo.Add(0);Run->ApplyCargo(W);};
    if(Stage==0)
    {
        if(Elapsed<.5f)return;
        if(!Guard(S.MapId==CoachMap&&S.bPractice&&!S.bEnded,TEXT("field in rehearsal")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            Other.Body->SetActorEnableCollision(false);Other.Body->SetActorHiddenInGame(true);
        }
        S.bIntroduction=false;S.Freight=0;S.Watch.bCopied=false;
        W.Spares.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;W.AreaMask=0;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;Run->UpdateCapacity(W);Load(false);
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Base-Out*124.+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;SetControlRotation(FRotator(-2,West?180:0,0));Advance();return;
    }
    if(Elapsed<.36f&&Stage!=6&&Stage!=8&&Stage!=11)return;
    if(Stage==1)
    {
        if(!Guard(Run->Near(W)==Gate&&!Run->GateReady(Gate,W)&&Signal(false)&&Clear()&&Block(0,245),
            TEXT("empty pack, hold bar, two shut leaves")))return;
        Require(!Block(-380,0)&&Block(270,470)&&Block(800,300)&&Block(118,118,0,356)&&Block(118,118,0,-356),
            TEXT("clear approach, sealed sides, rear and fence"));
        if(!CoachMap&&!West)Require(!Block(-380,850,-920,-920)&&!Block(-380,850,920,920)&&!Block(850,850,-920,920),
            TEXT("E1 and E2 pass behind the departure, not through it"));
        Capture(TEXT("01-wait"));Press(EKeys::F);Advance();return;
    }
    if(Stage==2)
    {
        Require(Clear()&&Run->Open(Gate,W)==!West,TEXT("east open still needs cargo, west contract locked"));
        Load(true);Advance();return;
    }
    if(Stage==3)
    {
        Require(Clear()&&Signal(!West)&&Block(0,245)&&Run->GateReady(Gate,W)==!West,TEXT("load alone does not authorize departure"));
        if(West){Press(EKeys::F);Advance(16);return;}
        Advance();return;
    }
    if(Stage==16)
    {
        if(!Guard(Clear()&&!Signal(true)&&!Run->Open(Gate,W),TEXT("unqualified west attempt rejected after input")))return;
        W.AreaMask=3;Advance();return;
    }
    if(Stage==17)
    {
        Require(Clear()&&Signal(true)&&Run->GateReady(Gate,W)&&Block(0,245),TEXT("normal two-area west clearance"));
        W.AreaMask=0;Advance();return;
    }
    if(Stage==18)
    {
        Require(Clear()&&Signal(false)&&!Run->GateReady(Gate,W)&&Block(0,245),TEXT("west signal locks again before emergency"));
        S.Limit=S.Elapsed+90.f;Advance(4);return;
    }
    if(Stage==4)
    {
        UE_LOG(LogTemp,Display,TEXT("COACH_READY west=%d armed=%d lamp=%d ok=%d left=%.2f"),West,W.Exit,Signal(true),Run->GateReady(Gate,W),Run->TimeLeft());
        if(!Guard(Run->GateReady(Gate,W)&&Signal(true)&&Block(0,245)&&Clear(),TEXT("approved or emergency access needs explicit interaction")))return;
        Capture(TEXT("02-consent"));Press(EKeys::F);Advance();return;
    }
    if(Stage==5||Stage==10)
    {
        if(W.Waiting<2.8f&&Elapsed<3.4f)return;
        UE_LOG(LogTemp,Display,TEXT("COACH_OPEN step=%d x=%.2f wait=%.2f gap=%.2f"),Stage,X,W.Waiting,Run->DoorGap[I]);
        if(!Guard(W.Exit==Gate&&W.Waiting>2.55f&&Signal(true)&&!Block(0,246)&&Block(226,419),
            TEXT("the scanner and two moving collision leaves open onto the seat and rear bulkhead")))return;
        Capture(Stage==5?TEXT("03-open"):TEXT("05-reopened"));Advance();return;
    }
    if(Stage==6||Stage==11)
    {
        if(X<217&&Elapsed<2.8f){Forward=FMath::Clamp((231.-X)/88.,.24,1.);return;}
        Forward=0;
        UE_LOG(LogTemp,Display,TEXT("COACH_INSIDE step=%d x=%.2f wait=%.2f gap=%.2f grounded=%d"),Stage,X,W.Waiting,Run->DoorGap[I],Ch->GetCharacterMovement()->IsMovingOnGround());
        if(!Guard(X>=217&&X<290&&W.Exit==Gate&&W.Waiting>3.f&&Ch->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("walk beyond both panels without stopping the clock")))return;
        if(Stage==6){Press(EKeys::F);Advance();return;}
        SetControlRotation(FRotator(0,West?110:70,0));Advance();return;
    }
    if(Stage==7)
    {
        if(!Guard(Clear()&&!Run->OnBoardingPad(Gate,W)&&!Block(0,246),TEXT("cancel in car keeps escape path unpinched")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Stage==8)
    {
        if(X>-65.&&Elapsed<3.f){Forward=-FMath::Clamp((X+77.)/77.,.23,1.);return;}
        Forward=0;
        if(!Guard(X<=-65&&Clear(),TEXT("cannot start in car, walk back safely")))return;
        Load(false);Advance();return;
    }
    if(Stage==9)
    {
        if(Elapsed<1.2f)return;
        Require(Block(0,245)&&!Run->GateReady(Gate,W)&&Signal(false)&&Clear(),TEXT("empty dock relocks after retreat"));
        Capture(TEXT("04-reset"));Load(true);Advance(15);return;
    }
    if(Stage==15){Press(EKeys::F);Advance(10);return;}
    if(Stage==12){Capture(TEXT("06-inside"));Advance();return;}
    if(!S.bEnded&&Elapsed<8.f)return;
    Require(S.bEnded&&Page==EFogPage::Resolve&&S.ExitUsed==Gate&&W.Outcome==EFogOutcome::Evacuated&&
        W.Waiting>=Run->GateTime(Gate),TEXT("one uninterrupted boarding reaches the correct result"));
    EndBench();return;
}
