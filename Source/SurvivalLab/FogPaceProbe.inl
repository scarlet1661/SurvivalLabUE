// Fixed-seed lab flow trace. Observe real runners, movement, damage and gates.
// The controller owns only the local pawn. Never inject a kill, revive or pickup.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeLabPace")))
{
    const auto* Args=FCommandLine::Get();
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.6f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank129"))&&Page==EFogPage::Depot&&V->Slot<0&&
            !V->Ledger.Revision&&V->Selected.Empty()&&FParse::Param(Args,TEXT("RenderOffscreen")),
            TEXT("isolated and unmodified lab fixture")))return;
        if(!Guard(V->ChooseSet()&&V->FitReady(),TEXT("fit starter weapon from physical locker")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=2;V->Level=Grade;V->MapId=Fog::Lab;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    int Style=0,Until=120;
    FParse::Value(Args,TEXT("RidgePlay="),Style);
    FParse::Value(Args,TEXT("RidgeUntil="),Until);
    auto& Me=Run->Player();
    const int Step=FMath::FloorToInt(S.Elapsed);
    if(Stage==0)
    {
        if(!Guard(S.MapId==Fog::Lab&&S.bPractice&&S.Level==Grade&&S.Runners.Num()==Fog::Skill(Grade).Count+1,
            TEXT("real lab roster and skill band")))return;
        UE_LOG(LogTemp,Display,TEXT("LAB_BEGIN %d %d %d %d"),S.Seed,Grade,Style,S.Visitor);
        for(const auto& C:S.Caches)UE_LOG(LogTemp,Display,TEXT("LAB_STOCK %d %.0f %.0f"),C.Serial,C.Position.X,C.Position.Y);
        if(!Guard(Me.bEquipped&&Me.Charge==30,TEXT("armed player with full original magazine")))return;
        if(Style==1||Style==2||Style==3||Style==4)
        {
            StreetSteps=Style==4?Run->Path.To(Ch->FootPoint(),Run->Spot(Fog::AccessDesk),true,false):
                Run->Path.To(Ch->FootPoint(),Style==1?FVector(-1980,1810,0):
                    Style==2?FVector(-780,40,0):FVector(-4870,-371,0),false,false);
            if(!Guard(!StreetSteps.IsEmpty(),TEXT("walkable route from normal entry")))return;
        }
        V->Expected=-1;
        Advance();
    }
    if(S.bLabAdmit&&S.LabTravel>=1.f&&Stage==4)
    {
        UE_LOG(LogTemp,Display,TEXT("LAB_ACCESS %.2f"),S.Elapsed);
        Advance();
    }
    if(S.bEnded||V->Expected!=Step)
    {
        V->Expected=Step;
        for(const auto& W:S.Runners)
        {
            const auto P=W.Body.IsValid()?W.Body->FootPoint():W.LastSafe;
            UE_LOG(LogTemp,Display,TEXT("LAB_T %d %d %d %.0f %.0f %d %d %.0f %d %d %d %d %d %d"),
                Step,W.Id,int(W.Outcome),P.X,P.Y,W.Target,W.Decision,W.Link,W.Condition.LastSource,
                W.Tags,W.Exit,W.Collected,W.Flight,W.Charge);
        }
        if(S.Elapsed>=2.f&&Step==2)Capture(TEXT("lab-opening"));
        if(S.Elapsed>=20.f&&Step==20)Capture(TEXT("lab-mid"));
    }
    if(S.bEnded||Step>=Until)
    {
        Require(!S.CalledIn&&S.Runners.Num()==Fog::Skill(Grade).Count+1,TEXT("lab never replenishes fallen runners"));
        Require(S.Elapsed>0&&Me.Id==0,TEXT("reached the observation limit or real player outcome"));
        UE_LOG(LogTemp,Display,TEXT("LAB_END %.3f %d %d"),S.Elapsed,int(Me.Outcome),S.Active());
        EndBench();return;
    }
    if(Style&&Me.IsActive())
    {
        const auto P=Ch->FootPoint();
        while(!StreetSteps.IsEmpty()&&FVector::Dist2D(P,StreetSteps[0])<24.)StreetSteps.RemoveAt(0);
        if(!StreetSteps.IsEmpty())
        {
            const auto D=StreetSteps[0]-P;
            SetControlRotation(FRotator(0,D.Rotation().Yaw,0));
            Ch->AddMovementInput(D.GetSafeNormal2D(),FMath::Clamp(D.Size2D()/135.,.28,.96));
        }
        else if(Stage==1)
        {
            UE_LOG(LogTemp,Display,TEXT("LAB_POSITION %.2f %.0f %.0f"),S.Elapsed,P.X,P.Y);
            if(Style==3){SetControlRotation(FRotator(0,0,0));Hotkey(EKeys::Z);}
            if(Style==4)SetControlRotation((Run->Spot(Fog::AccessDesk)+FVector(0,0,55)-Ch->FieldEye()).Rotation());
            Advance();
        }
        else if(Style==4&&Stage==2&&Elapsed>.5f){Hotkey(EKeys::F);Advance();}
        else if(Style==4&&Stage==3&&S.bLabAdmit){Hotkey(EKeys::G);Advance();}
        if(Style==2||(Style==4&&Stage==1))
        {
            const FVector Eye=Ch->FieldEye();double Best=3200.;
            ARidgeCharacter* Seen=nullptr;
            for(const auto& W:S.Runners)if(W.Id&&W.IsActive()&&W.Body.IsValid())
            {
                const auto At=W.Body->FootPoint()+FVector(0,0,116);
                const double Dist=FVector::Dist2D(P,At);
                if(Dist>=Best)continue;
                FHitResult Hit;
                if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,At,ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(LabPlay),false,Ch))&&Hit.GetActor()!=W.Body.Get())continue;
                Seen=W.Body.Get();Best=Dist;
            }
            if(Seen)
            {
                SetControlRotation((Seen->FootPoint()+FVector(0,0,116)-Eye).Rotation());
                if(Me.Charge>0)Run->Pulse(0);
                else if(Me.Activity==EFogActivity::None)Run->Reload(Me);
            }
        }
    }
    return;
}
