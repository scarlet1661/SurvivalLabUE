// Survey one real service; vary paperwork and skip only uneventful clock ranges.
// Never write a user's slot. The final full dwell uses a separate arrival fixture.
int StopMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeTrainStop="),StopMap))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank109"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&(StopMap==0||StopMap==1)&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated train check")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=StopMap;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    const int Gate=Fog::Train;
    auto& W=Run->Player();
    const auto At=Run->Spot(Gate);
    auto P=[&](double X,double Y,double Z=0.){return At+FVector(X,Y,Z);};
    auto Stand=[&](FVector Start,FVector Aim)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Start+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation((Aim-Start-FVector(0,0,161)).Rotation());
    };
    auto* Car=Run->Node(Fog::Shuttle);
    auto Doors=[&](float X,bool Open)
    {
        if(!Car||!Car->Frame||!Car->GetActorLocation().Equals(P(X,760,0),.1))return false;
        for(int I=0;I<2;++I)
        {
            auto* Leaf=Run->TrainLeaves[I].Get();
            if(!Leaf||Leaf->GetAttachParent()!=Car->Frame||
               !Leaf->GetComponentLocation().Equals(P(X+(I?1.:-1.)*(Open?119.:39.),591,0),.1))return false;
        }
        return true;
    };
    auto Clear=[&](){return W.Exit<0&&W.Waiting==0&&!S.bEnded;};
    auto Pad=[&](){Stand(P(0,-123),P(0,563,176));};
    if(Stage==0)
    {
        if(Elapsed<.5f)return;
        if(!Guard(S.MapId==StopMap&&S.bPractice&&!S.bEnded,TEXT("actual south line district loaded")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            if(Other.Body.IsValid()){Other.Body->SetActorEnableCollision(false);Other.Body->SetActorHiddenInGame(true);}
        }
        W.Spares.Reset();W.Cargo.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;S.Watch.bCopied=false;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;Run->UpdateCapacity(W);Run->ApplyCargo(W);
        W.Cargo.Add(0);Run->ApplyCargo(W);
        S.TrainAt=30.f;S.Elapsed=S.TrainAt-12.f;
        Pad();Advance();return;
    }
    if(Elapsed<.14f)return;
    if(Stage==1)
    {
        if(Elapsed<.55f)return;
        if(!Guard(Clear()&&Doors(12800,false)&&Run->Near(W)==Gate,TEXT("stand on platform and find no train before approach")))return;
        Capture(TEXT("01-empty"));Advance(41);return;
    }
    // The screenshot is consumed at end-of-frame. Do not move its clock or observer early.
    if(Stage==41){S.Elapsed=S.TrainAt-5.f;Advance(2);return;}
    if(Stage==42){S.Elapsed=S.TrainAt+.1f;Pad();Advance(6);return;}
    if(Stage==43){W.Order=0;Advance(7);return;}
    if(Stage==44){Pad();W.Order=0;Advance(14);return;}
    if(Stage==45)
    {
        W.Order=0;Pad();S.Elapsed=S.TrainAt+70;Advance(20);return;
    }
    if(Stage==2)
    {
        if(!Guard(Car&&Car->GetActorLocation().X>2600&&Doors(Car->GetActorLocation().X,false),TEXT("closed carriage arriving from east")))return;
        W.Order=0;Advance();return;
    }
    if(Stage==3||Stage==7||Stage==16||Stage==20)
    {
        const float Clock=S.Elapsed-S.TrainAt;
        const bool Now=Stage==7;
        const bool Late=Stage==16;
        const bool Signed=W.Order==2;
        const auto Note=Run->GateNote(Gate,W,true);
        UE_LOG(LogTemp,Display,TEXT("STOP_CASE map=%d order=%d t=%.2f ready=%d note=%s"),
            S.MapId,W.Order,Clock,Run->GateReady(Gate,W),*Note);
        const bool Text=Stage==20?Note.Contains(TEXT("离站"))&&Note.Contains(TEXT("02 东门")):
            Late?Note.Contains(TEXT("来不及"))&&Note.Contains(TEXT("02 东门")):
            !Signed?Note.Contains(W.Order?TEXT("回执 B"):TEXT("货单 A")):
            Note.Contains(Now?TEXT("4 秒"):TEXT("到站"));
        if(!Guard(Text&&Clear()&&Run->Near(W)==Gate&&Run->GateReady(Gate,W)==(Now&&Signed)&&
            (!Late||(Clock>=59.f&&Clock<60.f)),TEXT("eligibility and way out match time, position and paperwork")))return;
        if(Now&&Signed)Capture(TEXT("04-signed"));
        if(Late&&Signed)Capture(TEXT("06-late"));
        if(Stage==20&&Signed)Capture(TEXT("08-missed"));
        Press(EKeys::F);Advance();return;
    }
    if(Stage==4||Stage==8||Stage==17||Stage==21)
    {
        if(Stage==8&&W.Order==2)
        {
            if(!Guard(W.Exit==Gate&&W.Waiting>0&&W.Waiting<1&&Doors(0,true),TEXT("only B plus F starts a four-second check")))return;
            Stand(P(630,-344),P(0,620,159));Advance();return;
        }
        if(!Guard(Clear(),TEXT("rejected attempt consumes no time or trip")))return;
        if(W.Order<2){++W.Order;Advance(Stage-1);return;}
        if(Stage==4)
        {
            Stand(P(-622,-131),P(540,670,170));S.Elapsed=S.TrainAt-2.25f;Advance(5);return;
        }
        if(Stage==17){Advance(18);return;}
        S.TrainAt=S.Elapsed-54.5f;Advance(22);return;
    }
    if(Stage==5)
    {
        if(Elapsed<.67f)return;
        if(!Guard(Car->GetActorLocation().X>0&&Doors(Car->GetActorLocation().X,false),TEXT("leaves follow the decelerating car")))return;
        Capture(TEXT("02-approach"));Advance(42);return;
    }
    if(Stage==6)
    {
        if(Elapsed<.9f)return;
        if(!Guard(Doors(0,true)&&Clear()&&Run->GateReady(Gate,W),TEXT("centre aligned, bystander not boarded")))return;
        Capture(TEXT("03-open"));Advance(43);return;
    }
    if(Stage==9)
    {
        if(!Guard(Clear()&&!Run->OnBoardingPad(Gate,W),TEXT("walking away resets progress")))return;
        Stand(P(0,1080),P(0,0,165));Advance();return;
    }
    if(Stage==10)
    {
        if(!Guard(Run->GateReady(Gate,W)&&!Run->OnBoardingPad(Gate,W)&&Run->Near(W)!=Gate,TEXT("far rail is not the platform")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Stage==11)
    {
        if(!Guard(Clear(),TEXT("F across rails does not depart")))return;
        Stand({-5000,StopMap?-1670.:2140.,0},FVector(-5450,0,130));Advance();return;
    }
    if(Stage==12)
    {
        if(!Run->bLeveeOpen&&!Run->bLeveeFailed&&Elapsed<35.f)return;
        if(!Guard(Run->bLeveeOpen&&Clear(),TEXT("adjacent layer admitted")))return;
        Stand(P(-237,-379),P(0,577,169));Advance();return;
    }
    if(Stage==13)
    {
        if(Elapsed<.6f)return;
        if(!Guard(Clear()&&Doors(0,true),TEXT("return keeps one train and its open doors")))return;
        Capture(TEXT("05-linked"));Advance(44);return;
    }
    if(Stage==14){S.Elapsed=S.TrainAt+58.81f;Advance();return;}
    if(Stage==15){Advance();return;}
    if(Stage==18)
    {
        if(S.Elapsed<S.TrainAt+60.7f)return;
        if(!Guard(!Run->Open(Gate,W)&&Doors(Car->GetActorLocation().X,false)&&Clear(),TEXT("closed before pulling out")))return;
        S.Elapsed=S.TrainAt+64.12f;Stand(P(-1450,-110),P(-2700,760,163));Advance();return;
    }
    if(Stage==19)
    {
        if(Elapsed<.64f)return;
        if(!Guard(Car->GetActorLocation().X<-2400&&Doors(Car->GetActorLocation().X,false),TEXT("closed doors move with outbound car to west")))return;
        Capture(TEXT("07-west"));Advance(45);return;
    }
    if(Stage==22)
    {
        if(!Guard(Clear()&&Doors(0,true)&&Run->GateReady(Gate,W),TEXT("enough time for a valid late departure")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Stage==23)
    {
        if(Elapsed<3.2f)return;
        if(!Guard(!S.bEnded&&W.Exit==Gate&&W.Waiting>=3&&W.Waiting<4&&Run->GateReady(Gate,W),
            TEXT("no short dwell or loss of partial credit in the final four seconds")))return;
        Capture(TEXT("09-boarding"));Advance();return;
    }
    if(!S.bEnded&&Elapsed<2.f)return;
    Require(S.bEnded&&S.ExitUsed==Gate&&W.Outcome==EFogOutcome::Evacuated&&W.Waiting>=4&&W.Waiting<4.1f,
        TEXT("departure after full dwell before clock expires"));
    EndBench();return;
}
