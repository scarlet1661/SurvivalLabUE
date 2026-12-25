// Each endpoint in isolation. Real street walks remain in FogStreetCheck.
int PortMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeTerminal="),PortMap))
{
    const bool School=PortMap==Fog::Campus;
    const bool Dark=School&&FParse::Param(FCommandLine::Get(),TEXT("EveningPickup"));
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(School?TEXT("Test_Fog_Bank112"):TEXT("Test_Fog_Bank111"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&(PortMap==Fog::Tiger||PortMap==Fog::Hall||School)&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated city terminal")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=PortMap;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(!Dark&&V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    const bool East=FParse::Param(FCommandLine::Get(),TEXT("YardEnd"));
    const int Gate=East?Fog::East:Fog::West;
    auto& W=Run->Player();
    const auto At=Run->Spot(Gate);
    auto P=[&](double X,double Y,double Z=0.){return At+FVector(East?X:-X,East?Y:-Y,Z);};
    auto Stand=[&](FVector Start,FVector Aim)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Start+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation((Aim-Start-FVector(0,0,161)).Rotation());
    };
    auto Pad=[&](){Stand(P(-119,0),P(396,0,133));};
    auto Idle=[&](){return W.Exit<0&&W.Waiting==0&&!S.bEnded;};
    const float Need=East?4.f:7.f;
    const bool Hall=PortMap==Fog::Hall;
    if(Stage==0)
    {
        if(Elapsed<.5f)return;
        if(!Guard(S.MapId==PortMap&&S.bPractice&&!S.bEnded,TEXT("actual city district loaded")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            if(Other.Body.IsValid()){Other.Body->SetActorEnableCollision(false);Other.Body->SetActorHiddenInGame(true);}
        }
        W.Spares.Reset();W.Cargo.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;S.Watch.bCopied=false;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;Run->UpdateCapacity(W);Run->ApplyCargo(W);
        W.Cargo.Add(0);Run->ApplyCargo(W);
        Advance();return;
    }
    if(Elapsed<.26f)return;
    if(Stage==1)
    {
        const bool Joined=School?Run->bCourtOpen:Run->bWharfOpen;
        if(!Joined&&!(School?Run->bCourtFailed:Run->bWharfFailed)&&Elapsed<35)return;
        if(!Guard(Joined&&Run->GateTime(Gate)==Need,TEXT("through route loaded and original timer retained")))return;
        int Boats=0,Landings=0,Vehicle=0;
        TInlineComponentArray<UStaticMeshComponent*> Parts(Run);
        for(auto* Part:Parts)
        {
            if(!Part->IsRegistered()||!Part->IsVisible())continue;
            const auto Name=GetNameSafe(Part->GetStaticMesh());
            const auto Pos=Part->GetComponentLocation();
            if(Name==TEXT("SM_BayFerry")&&FMath::IsNearlyEqual(Pos.X,-6665.,.1))++Boats;
            if(School)
            {
                const bool Here=Pos.Equals(At,.2);
                if(Name==(East?TEXT("SM_DockPickup"):TEXT("SM_SchoolPickup"))&&Here)++Landings;
                if(Name==TEXT("SM_YardLane")&&Here&&Part->GetForwardVector().Dot(P(1,0)-At)>.99)++Vehicle;
                continue;
            }
            if(Name==(Hall?TEXT("SM_HallDock"):TEXT("SM_TigerDock"))&&Pos.Equals(Run->Spot(Fog::West),1.))++Landings;
            if(Name==(Hall?TEXT("SM_YardLane"):TEXT("SM_SouthSingle"))&&
                Pos.Equals(Run->Spot(Fog::East)+(Hall?FVector::ZeroVector:FVector(375,0,1)),.2))++Vehicle;
        }
        if(School)
        {
            if(!Guard(Boats==0&&Landings==1&&Vehicle==1&&V->Shift==(Dark?EFogShift::Night:EFogShift::Day),
                TEXT("campus patrol side, boarding sign and selected shift")))return;
            FCollisionQueryParams Query(SCENE_QUERY_STAT(PickupLane),false,Ch);
            const auto Lane=FCollisionShape::MakeBox(FVector(114,65,146));
            if(!Guard(!GetWorld()->SweepTestByChannel(P(350,-395,163),P(350,-1850,163),FQuat::Identity,
                ECC_Pawn,Lane,Query),TEXT("outgoing coach lane clear to cross street")))return;
            for(double Shoulder:{-625.,625.})for(double Depth:{-90.,180.,350.,East?653.:448.})
            {
                Stand(P(Depth,Shoulder),At);
                if(!Guard(!Run->OnBoardingPad(Gate,W)&&Run->Near(W)!=Gate&&Idle(),TEXT("no pickup from wall or shoulder")))return;
            }
        }
        else if(!Guard(Boats==2&&Landings==1&&Vehicle==1,TEXT("two boats, one active pier and correct district service")))return;
        Stand(P(-643,9),P(335,0,153));Advance();return;
    }
    if(Stage==2)
    {
        if(!Guard(Idle()&&!Run->OnBoardingPad(Gate,W),TEXT("through lane cannot board")))return;
        Capture(TEXT("01-approach"));Advance();return;
    }
    if(Stage==3)
    {
        // View the vessel, steps and vehicle from outside the normal camera.
        Ch->View=ERidgeCamera::Follow;
        auto* Eye=GetWorld()->SpawnActor<ACameraActor>();
        if(!Guard(Eye!=nullptr,TEXT("survey camera")))return;
        Eye->GetCameraComponent()->bConstrainAspectRatio=false;
        Eye->GetCameraComponent()->SetFieldOfView(80.f);SetViewTarget(Eye);
        const FVector Look=(School||East)?P(-396,-815,482):P(983,1548,697);
        Eye->SetActorLocationAndRotation(Look,(((School||East)?P(290,0,151):P(1766,0,82))-Look).Rotation());
        Advance();return;
    }
    if(Stage==4){Capture(TEXT("02-vehicle"));Advance();return;}
    if(Stage==5){SetViewTarget(Ch);Pad();Advance();return;}
    if(Stage==6)
    {
        if(!Guard(Run->Near(W)==Gate&&Run->GateReady(Gate,W)&&Idle(),TEXT("walk-in side alone is eligible")))return;
        Capture(TEXT("03-front"));Advance();return;
    }
    if(Stage==7)
    {
        auto* Panel=NewObject<UBoxComponent>(Run,NAME_None,RF_Transient);
        Panel->SetBoxExtent(FVector(3,105,135));Panel->SetWorldLocation(P(-57,0,131));
        Panel->SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Panel->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Panel->SetCanEverAffectNavigation(false);Panel->RegisterComponent();
        Hotkey(EKeys::F);
        const bool Refused=Idle()&&!Run->OnBoardingPad(Gate,W);
        Panel->DestroyComponent();
        if(!Guard(Refused&&Run->OnBoardingPad(Gate,W),TEXT("refuse through a wall; restore on clear side")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed<1.2f)return;
        if(!Guard(W.Exit==Gate&&W.Waiting>=1&&!S.bEnded,TEXT("confirm and start full timer")))return;
        Stand(P(-282,0),P(0,0,150));Advance();return;
    }
    if(Stage==9)
    {
        if(!Guard(Idle(),TEXT("leaving erases partial wait")))return;
        Stand(P(-115,0),P(-500,124,153));Advance();return;
    }
    if(Stage==10)
    {
        if(!Guard(Idle()&&Run->Near(W)==Gate,TEXT("turn back and re-enter without starting")))return;
        Capture(TEXT("04-back"));Advance();return;
    }
    if(Stage==11){Pad();Advance();return;}
    if(Stage==12){Press(EKeys::F);Advance();return;}
    if(Stage==13)
    {
        if(Elapsed<1.3f)return;
        if(!Guard(W.Exit==Gate&&W.Waiting>1&&W.Waiting<1.6f,TEXT("new ride restarts at zero")))return;
        Capture(TEXT("05-wait"));Advance();return;
    }
    if(!S.bEnded&&Elapsed<Need+1)return;
    Require(S.bEnded&&S.ExitUsed==Gate&&W.Outcome==EFogOutcome::Evacuated&&W.Waiting>=Need&&W.Waiting<Need+.1f,
        TEXT("original service duration and selected destination"));
    EndBench();return;
}
