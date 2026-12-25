// Real console interaction and departure. Only travel between survey stations is staged.
int RelayMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeRelayWalk="),RelayMap))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank108"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&(RelayMap==0||RelayMap==1)&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated relay check")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=RelayMap;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    const int Gate=Fog::North;
    auto& W=Run->Player();
    const auto At=Run->Spot(Gate),Desk=Run->Spot(Fog::Relay);
    auto P=[&](double X,double Y,double Z=0.){return At+FVector(Y,-X,Z);};
    auto Stand=[&](FVector Start,FVector Aim)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Start+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation((Aim-Start-FVector(0,0,161)).Rotation());
    };
    auto Lamp=[&](bool Lit)
    {
        for(int I=0;I<2;++I)
        {
            auto* Part=Run->RelaySigns[I].Get();
            if(!Part||Part->IsVisible()!=(I==int(Lit))||Part->GetNumChildrenComponents()!=2||
               !Part->GetComponentLocation().Equals(P(34,0,556),.5))return false;
            for(int Face=0;Face<2;++Face)
            {
                auto* Copy=Part->GetChildComponent(Face);
                if(!Copy||Copy->IsVisible()!=(I==int(Lit))||
                   !Copy->GetComponentLocation().Equals(Desk+FVector(Face?32.:-32.,0,257),.5))return false;
            }
        }
        return true;
    };
    auto Wall=[&](double A,double B,double C,double D)
    {
        FCollisionQueryParams Q(SCENE_QUERY_STAT(RelayWalk),false,Ch);
        for(const auto& Rider:S.Runners)if(Rider.Body.IsValid())Q.AddIgnoredActor(Rider.Body.Get());
        return GetWorld()->SweepTestByChannel(P(A,B,92),P(C,D,92),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34.,88.),Q);
    };
    auto Sealed=[&]()
    {
        return Wall(-120,346,186,346)&&Wall(196,-400,196,0)&&Wall(197,950,197,446)&&
            Wall(480,0,185,0)&&Wall(261,572,446,572)&&
            !Wall(-146,0,0,0)&&!Wall(197,0,197,663);
    };
    auto ViewRelay=[&](){Stand(Desk+FVector(170,0,0),Desk+FVector(0,0,224));};
    auto ViewApproach=[&](){Stand(P(-622,0),P(64,0,239));};
    if(Stage==0)
    {
        if(Elapsed<.5f)return;
        if(!Guard(S.MapId==RelayMap&&S.bPractice&&!S.bEnded,TEXT("actual relay district loaded")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            if(Other.Body.IsValid()){Other.Body->SetActorEnableCollision(false);Other.Body->SetActorHiddenInGame(true);}
        }
        W.Spares.Reset();W.Cargo.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;S.Watch.bCopied=false;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;Run->UpdateCapacity(W);Run->ApplyCargo(W);
        ViewApproach();Advance();return;
    }
    if(Elapsed<.55f)return;
    if(Stage==1)
    {
        UE_LOG(LogTemp,Display,TEXT("RELAY_OFF station=%s open=%d sign=%d gap=%.1f blocked=%d closed=%d"),
            *Desk.ToString(),Run->Open(Gate,W),Lamp(false),Run->DoorGap[2],Wall(0,0,201,0),Sealed());
        if(!Guard(!Run->Open(Gate,W)&&Lamp(false)&&Run->DoorGap[2]==0.f&&Wall(0,0,201,0)&&Sealed(),
            TEXT("unpowered, both repeaters off, shutter blocks, no side or rear bypass")))return;
        Capture(TEXT("01-closed"));Advance();return;
    }
    if(Stage==2){ViewRelay();Advance();return;}
    if(Stage==3)
    {
        if(!Guard(Run->Near(W)==Fog::Relay&&Run->Prompt().Contains(TEXT("中继")),TEXT("at live R control")))return;
        Capture(TEXT("02-switch"));Advance();return;
    }
    if(Stage==4){Press(EKeys::F);Advance();return;}
    if(Stage==5)
    {
        if(Elapsed<1.2f)return;
        UE_LOG(LogTemp,Display,TEXT("RELAY_OPEN id=%d ready=%d lamp=%d gap=%.1f free=%d"),S.RelayBy,Run->GateReady(Gate,W),Lamp(true),Run->DoorGap[2],!Wall(0,0,201,0));
        if(!Guard(S.RelayBy==W.Id&&W.bRelayRead&&Lamp(true)&&Run->Open(Gate,W)&&!Run->GateReady(Gate,W)&&
            !Wall(0,0,201,0)&&Sealed()&&Run->DoorGap[2]==85.f,TEXT("R opens the passage even before picking up loot")))return;
        Capture(TEXT("03-powered"));Advance();return;
    }
    if(Stage==6){Stand(Desk+FVector(122,0,0),P(38,0,416));Advance();return;}
    if(Stage==7){Capture(TEXT("04-far"));Advance();return;}
    if(Stage==8){ViewApproach();Advance();return;}
    if(Stage==9){Capture(TEXT("05-unlocked"));Advance();return;}
    if(Stage==10){Stand(P(-87,0),P(250,0,160));Advance();return;}
    if(Stage==11)
    {
        if(!Guard(Run->Near(W)==Gate&&W.Exit<0&&!Run->Passes[2]->IsVisible()&&Run->Holds[2]->IsVisible(),
            TEXT("open lane with empty pack still holds traveler")))return;
        Capture(TEXT("06-turn"));Advance();return;
    }
    if(Stage==12)
    {
        W.Cargo.Add(0);Run->ApplyCargo(W);
        Stand(P(195,11),P(195,741,134));Advance();return;
    }
    if(Stage==13)
    {
        if(!Guard(!Run->OnBoardingPad(Gate,W)&&Run->Near(W)!=Gate&&Run->GateReady(Gate,W),TEXT("inside bend cannot trigger through the doorway")))return;
        Press(EKeys::F);Capture(TEXT("07-lift"));Advance();return;
    }
    if(Stage==14)
    {
        if(!Guard(W.Exit<0&&W.Waiting==0,TEXT("no countdown from reverse side")))return;
        Stand({-5000,RelayMap?-1670.:2140.,0},FVector(-5450,0,130));Advance();return;
    }
    if(Stage==15)
    {
        if(!Run->bLeveeOpen&&!Run->bLeveeFailed&&Elapsed<35.f)return;
        if(!Guard(Run->bLeveeOpen&&S.RelayBy==0&&W.Exit<0,TEXT("activate adjoining stream without reset")))return;
        Stand(P(-124,0),P(253,7,164));Advance();return;
    }
    if(Stage==16)
    {
        if(!Guard(Run->Near(W)==Gate&&W.Exit<0&&Lamp(true)&&!Wall(0,0,201,0)&&Sealed()&&Run->Passes[2]->IsVisible(),
            TEXT("return to legal face, corridor and both lamps remain powered")))return;
        Capture(TEXT("08-return"));Press(EKeys::F);Advance();return;
    }
    if(Stage==17)
    {
        if(!Guard(W.Exit==Gate&&W.Waiting>.3f&&W.Waiting<1.f,TEXT("four-second dwell at the inside face")))return;
        Capture(TEXT("09-depart"));Advance();return;
    }
    if(!S.bEnded&&Elapsed<5.f)return;
    Require(S.bEnded&&S.ExitUsed==Gate&&W.Outcome==EFogOutcome::Evacuated&&W.Waiting>=4&&W.Waiting<4.1f,
        TEXT("successful departure via 03 only"));
    EndBench();return;
}
