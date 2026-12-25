// Focus on freight custody changes here. LabA/B cover normal acquisition and
// settlement, and RidgeB1Walk covers the continuous approach from the hall.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeLiftCheck")))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank113"))&&Page==EFogPage::Depot&&V->Slot<0&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("isolated shaft fixture")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=Fog::Lab;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    const int Gate=Fog::East;
    auto Stand=[&](double X,double Y,double Height=0)
    {
        const auto Origin=Run->Spot(Gate);
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Origin+FVector(X,Y,Height+92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-1,(FVector(-X,-Y,0)).Rotation().Yaw,0));
    };
    auto Signal=[&](int Index)
    {
        if(Run->ShaftSignal!=Index)return false;
        for(int I=0;I<4;++I)
            if(!Run->ShaftSignals[I]||Run->ShaftSignals[I]->IsVisible()!=(I==Index))return false;
        return true;
    };
    auto Sill=[&](bool Clear)
    {
        for(int I=0;I<2;++I)
        {
            const auto* Door=Run->ShaftDoors[I].Get();
            if(!Door||!Door->GetComponentLocation().Equals(Run->Spot(Gate)+FVector(0,0,Clear?(I?110.:-110.):0.),.5))return false;
        }
        for(double Height:{65.,171.})
        {
            const auto Ray=Run->Spot(Gate)+FVector(0,0,Height);
            if(GetWorld()->LineTraceTestByChannel(Ray,Ray+FVector(173,0,0),ECC_Pawn,FCollisionQueryParams(NAME_None,false,Ch))==Clear)return false;
        }
        return true;
    };
    auto Idle=[&](){return !S.bEnded&&W.Waiting==0&&W.Exit<0;};
    if(Stage==0)
    {
        if(Elapsed<.55f)return;
        if(!Guard(S.bPractice&&S.MapId==Fog::Lab&&!S.bLabAdmit&&S.LabTravel==0&&Run->ShaftDoors[0]&&Run->ShaftDoors[1],
            TEXT("lab has independent panels")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            if(Other.Body.IsValid()){Other.Body->SetActorEnableCollision(false);Other.Body->SetActorHiddenInGame(true);}
        }
        W.Spares.Reset();W.Cargo={0};W.Vault.Reset();W.Protected=-1;W.Order=0;W.bMail=W.bEcho=false;
        W.Worn.Rank[FogStore::Pack]=1;W.Worn.Rank[FogStore::Safe]=3;W.bHasPack=true;
        Run->UpdateCapacity(W);Run->ApplyCargo(W);
        Stand(-610,0);Advance();return;
    }
    if(Elapsed<.29f)return;
    if(Stage==1)
    {
        if(!Guard(Run->Open(Fog::West,W)&&!Run->Open(Gate,W)&&Signal(0)&&Sill(false),TEXT("06 still locked, return stair remains free")))return;
        Capture(TEXT("01-lock"));Advance();return;
    }
    if(Stage==2)
    {
        Stand(-127,0);W.Cargo.Add(7);Run->ApplyCargo(W);
        if(!Guard(W.Count(7)==1&&!Run->Open(Gate,W)&&Run->Near(W)==Gate,TEXT("recorder alone never bypasses 06")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Stage==3)
    {
        if(!Guard(Idle()&&Signal(0),TEXT("no countdown before admission")))return;
        W.Cargo.RemoveSingle(7);Run->ApplyCargo(W);S.bLabAdmit=true;Advance();return;
    }
    if(Stage==4)
    {
        if(!Guard(S.LabTravel>0&&S.LabTravel<1&&!Run->Open(Gate,W)&&Signal(0),TEXT("06 is still moving")))return;
        Advance();return;
    }
    if(Stage==5)
    {
        if(Elapsed<1.7f)return;
        if(!Guard(S.LabTravel==1&&!Run->Open(Gate,W)&&Signal(1)&&Sill(false)&&
            Run->GateNote(Gate,W)==TEXT("把核心区黑匣装进背包"),TEXT("need bag recorder after admission")))return;
        Capture(TEXT("02-empty"));Advance();return;
    }
    if(Stage==6){W.Cargo.Add(7);Run->ApplyCargo(W);Advance();return;}
    if(Stage==7)
    {
        if(!Guard(Signal(2)&&Run->ShaftGap>0&&Run->ShaftGap<1&&Run->GateReady(Gate,W),TEXT("two leaves part only when eligible")))return;
        Capture(TEXT("03-opening"));Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed<.77f)return;
        if(!Guard(Sill(true)&&Run->OnBoardingPad(Gate,W)&&Idle(),TEXT("upper and lower paths clear but player has not confirmed")))return;
        Capture(TEXT("04-car"));Press(EKeys::F);Advance();return;
    }
    if(Stage==9)
    {
        if(Elapsed<1.1f)return;
        if(!Guard(W.Exit==Gate&&W.Waiting>=1.f&&Run->Protect(7)&&W.Count(7)==1&&W.Vault.Num()==1&&
            !Run->Open(Gate,W),TEXT("real safe transfer locks freight even with cargo total unchanged")))return;
        Advance();return;
    }
    if(Stage==10)
    {
        if(Elapsed<1.f)return;
        if(!Guard(Idle()&&Signal(1)&&Sill(false)&&!Run->GateReady(Gate,W),TEXT("safe interrupts timer, relocks both panels")))return;
        Capture(TEXT("05-safe"));Press(EKeys::F);Advance();return;
    }
    if(Stage==11)
    {
        if(!Guard(Idle()&&Run->Protect(7,true)&&W.Vault.IsEmpty()&&W.Count(7)==1&&Run->Open(Gate,W),
            TEXT("withdraw back into pack without duplication")))return;
        for(double Height:{-416.,416.})
        {
            Stand(-107,0,Height);
            if(!Guard(!Run->OnBoardingPad(Gate,W)&&Run->Near(W)!=Gate,TEXT("no pickup from a different floor")))return;
        }
        Stand(-119,0);Advance();return;
    }
    if(Stage==12)
    {
        if(Elapsed<1)return;
        if(!Guard(Idle()&&Sill(true)&&Signal(2),TEXT("reopened without restoring previous wait")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Stage==13)
    {
        if(Elapsed<1.f)return;
        if(!Guard(W.Exit==Gate&&W.Waiting>.84f&&W.Waiting<1.2f,TEXT("new timer starts at zero")))return;
        Capture(TEXT("06-board"));Advance();return;
    }
    if(!S.bEnded&&Elapsed<4.5f)return;
    Require(S.bEnded&&S.ExitUsed==Gate&&W.Outcome==EFogOutcome::Evacuated&&W.Waiting>=4.f&&W.Waiting<4.1f,
        TEXT("exactly one freight evacuation after four seconds"));
    EndBench();return;
}
