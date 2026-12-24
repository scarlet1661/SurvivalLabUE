// Practice-only replay. Leave the real movement, gate, live menus and outcome ticks running.
int32 BoardMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeBoarding="),BoardMap))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Copy"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&BoardMap>=0&&BoardMap<Fog::FieldCount&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated boarding replay")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=BoardMap;
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    const int Gate=S.City()?Fog::West:Fog::East;
    const FVector Centre=Run->Spot(Gate);
    const FVector Inward=S.City()?FVector::ForwardVector:-FVector::ForwardVector;
    auto Stand=[&](FVector Offset)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Centre+Offset+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
    };
    auto Clear=[&](){return W.Exit==INDEX_NONE&&W.Waiting==0.f;};
    static TWeakObjectPtr<UBoxComponent> Rail;
    if(Stage==0)
    {
        if(Elapsed<.4f)return;
        if(!Guard(S.MapId==BoardMap&&S.bPractice&&!S.bEnded,TEXT("gate map loaded")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        W.Cargo.Reset();W.Spares.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;W.AreaMask=0;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;S.bIntroduction=true;S.Watch.bCopied=false;
        Run->UpdateCapacity(W);Run->ApplyCargo(W);Ch->DressOutfit(W.Worn,false,W.OtherMagazine);
        Stand(FVector(0,0,120));
        Require(!Run->OnBoardingPad(Gate,W)&&Run->Near(W)!=Gate,TEXT("same floor plan on a higher level does not qualify"));
        Stand(Inward*124.);
        Message.Reset();MessageEnd=0.f;
        Advance();return;
    }
    if(Elapsed<.32f)return;
    if(Stage==1)
    {
        Require(Clear()&&Run->Near(W)==Gate&&!Run->GateReady(Gate,W)&&
            Run->GateNote(Gate,W,true).Contains(TEXT("装进背包")),TEXT("empty pack gets an instruction, not a countdown"));
        if(!S.City())
        {
            const int I=Gate-Fog::West;
            Require(Run->Passes.IsValidIndex(I)&&Run->Passes[I]&&Run->Holds[I]&&
                !Run->Passes[I]->IsVisible()&&Run->Holds[I]->IsVisible(),TEXT("empty pack gets hold light at the physical gate"));
        }
        Capture(TEXT("empty"));Advance(21);return;
    }
    if(Stage==21)
    {
        W.Cargo.Add(0);Run->ApplyCargo(W);
        auto* Block=NewObject<UBoxComponent>(Run);
        Block->SetBoxExtent(FVector(6,110,74));
        Block->SetWorldLocation(Centre+Inward*64.+FVector(0,0,72));
        Block->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Block->SetCollisionResponseToAllChannels(ECR_Ignore);
        Block->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        Block->SetGenerateOverlapEvents(false);
        Block->RegisterComponent();Rail=Block;
        Advance(2);return;
    }
    if(Stage==2)
    {
        Require(Rail.IsValid()&&Run->GateReady(Gate,W)&&FVector::Dist2D(Ch->FootPoint(),Centre)<168.&&
            Clear()&&Run->Near(W)!=Gate,TEXT("blocked inside radius cannot trigger or prompt through a rail"));
        if(Rail.IsValid())Rail->DestroyComponent();
        Stand(Inward*116.);
        Advance();return;
    }
    if(Stage==3)
    {
        Require(W.Exit==Gate&&W.Waiting>.1f&&Run->Near(W)==Gate,TEXT("same spot is available after rail removed"));
        if(!S.City())
        {
            const int I=Gate-Fog::West;
            Require(Run->Passes.IsValidIndex(I)&&Run->Passes[I]&&Run->Holds[I]&&
                Run->Passes[I]->IsVisible()&&!Run->Holds[I]->IsVisible(),TEXT("clear gate and loaded bag light up together"));
        }
        W.Cargo.Reset();Run->ApplyCargo(W);Advance();return;
    }
    if(Stage==4)
    {
        Require(Clear()&&!Run->GateReady(Gate,W)&&Run->BoardingInterruption().Contains(TEXT("装进背包")),TEXT("lost last item clears progress with cause"));
        Capture(TEXT("missing"));Advance(22);return;
    }
    if(Stage==22)
    {
        W.Cargo.Add(0);Run->ApplyCargo(W);Advance(5);return;
    }
    if(Stage==5)
    {
        Require(W.Exit==Gate&&W.Waiting>.1f&&W.Waiting<.6f,TEXT("load restored begins a fresh countdown"));
        Stand(Inward*340.);Advance();return;
    }
    if(Stage==6)
    {
        Require(Clear()&&Run->Near(W)!=Gate&&Run->BoardingInterruption().Contains(TEXT("离开")),TEXT("leaving clears progress with cause"));
        Capture(TEXT("left"));Advance(23);return;
    }
    if(Stage==23)
    {
        if(BoardMap==0){Stand(FVector(-100,-920,0));Advance(7);return;}
        Advance(9);return;
    }
    if(Stage==7||Stage==8)
    {
        Require(Clear(),TEXT("through road does not start extraction"));
        if(Stage==7){Stand(FVector(-100,920,0));Advance();return;}
        S.TrainAt=S.Elapsed+12.f;Stand(Run->Spot(Fog::Train)-Centre);
        Advance(24);return;
    }
    if(Stage==24)
    {
        Require(Clear()&&Run->Near(W)==Fog::Train&&Run->GateNote(Fog::Train,W,true).Contains(TEXT("货单 A")),
            TEXT("arrival time cannot bypass registration"));
        W.Order=2;Advance();return;
    }
    if(Stage==25)
    {
        Require(Clear()&&Run->GateNote(Fog::Train,W,true).Contains(TEXT("到站")),TEXT("signed, no boarding before arrival"));
        S.TrainAt=S.Elapsed;Advance();return;
    }
    if(Stage==26)
    {
        Require(W.Exit==Fog::Train&&W.Waiting>.1f&&Run->GateReady(Fog::Train,W),TEXT("train starts on platform at arrival"));
        S.Elapsed=S.TrainAt+59.f;Advance();return;
    }
    if(Stage==27)
    {
        Require(W.Waiting==0&&!Run->GateReady(Fog::Train,W)&&Run->BoardingInterruption().Contains(TEXT("来不及")),
            TEXT("a shortened service window stops the progress immediately"));
        W.Order=0;S.TrainAt=-1;Advance(9);return;
    }
    if(Stage==9){Stand(Inward*98.);Advance();return;}
    if(Stage==10)
    {
        Require(W.Exit==Gate&&W.Waiting>.1f&&W.Waiting<.6f&&Run->BoardingInterruption().IsEmpty(),TEXT("returning starts over without stale notice"));
        Capture(TEXT("ready"));Advance();return;
    }
    if(Stage==11){Press(EKeys::Tab);Advance();return;}
    if(Stage==12)
    {
        Require(Page==EFogPage::Inventory&&LiveExpedition()&&W.Waiting>.7f,TEXT("pack stays live while boarding"));
        Capture(TEXT("pack"));Advance();return;
    }
    if(Stage==13){Press(EKeys::Tab);Press(EKeys::M);Advance();return;}
    if(Stage==14)
    {
        Require(Page==EFogPage::District&&W.Waiting>1.3f,TEXT("map stays live while boarding"));
        Capture(TEXT("map"));Advance();return;
    }
    if(Stage==15){Press(EKeys::M);Advance();return;}
    if(!S.bEnded&&Elapsed<9.f)return;
    Require(S.bEnded&&Page==EFogPage::Resolve&&S.ExitUsed==Gate&&W.Outcome==EFogOutcome::Evacuated&&
        W.Waiting>=Run->GateTime(Gate),TEXT("valid uninterrupted dwell ends at the selected gate"));
    EndBench();return;
}
