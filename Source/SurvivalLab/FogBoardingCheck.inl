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
        if(!S.City())
        {
            static const TCHAR* Plates[]={TEXT("西门 01"),TEXT("东门 02"),TEXT("北线应急口 03"),TEXT("南线列车 04"),TEXT("空运坪 05")};
            for(int32 I=Fog::West;I<=Fog::Air;++I)
                Require(Run->Node(I)&&Run->PlaceName(I)==Plates[I-Fog::West],TEXT("numbered exit agrees with installed signal plate"));
            Require(Run->PlaceName(Fog::Dispatch)==TEXT("南线货单 A")&&Run->PlaceName(Fog::Receipt)==TEXT("编组回执 B"),
                TEXT("trial consignment A and B are stops, not district exits"));
        }
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        W.Cargo.Reset();W.Spares.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;W.AreaMask=0;
        W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;S.bIntroduction=true;S.Watch.bCopied=false;
        Run->UpdateCapacity(W);Run->ApplyCargo(W);Ch->DressOutfit(W.Worn,false,W.OtherMagazine);
        Stand(FVector(0,0,120));
        Require(!Run->OnBoardingPad(Gate,W)&&Run->Near(W)!=Gate,TEXT("same floor plan on a higher level does not qualify"));
        // Probe both production entry points at all of the actual level anchors, with
        // the live collision scene and a runner whose feet follow the capsule size.
        for(int Site=Fog::West;Site<=(S.City()?Fog::East:Fog::Air);++Site)
        {
            const FVector Base=Run->Spot(Site)-Centre;
            const FVector Inside=Site==Fog::West?FVector(1,0,0):Site==Fog::North?FVector(0,1,0):
                Site==Fog::Train?FVector(0,-1,0):FVector(-1,0,0);
            const FVector Cross(-Inside.Y,Inside.X,0);
            auto CheckFoot=[&](FVector Offset,bool Expected,const TCHAR* Case)
            {
                Stand(Base+Offset);
                const bool Solo=Run->OnBoardingPad(Site,W);
                const bool Crew=Site>Fog::East?Solo:FFogStock::Gate(*Run,*Ch)==Site;
                if(Solo!=Expected||Crew!=Expected)
                    UE_LOG(LogTemp,Warning,TEXT("PAD_CASE %d gate=%d %s solo=%d crew=%d expected=%d feet=%s"),BoardMap,Site,
                        Case,Solo,Crew,Expected,*Ch->FootPoint().ToCompactString());
                Require(Solo==Expected&&Crew==Expected,Case);
            };
            CheckFoot(Inside*120.,true,TEXT("front approach reaches pad"));
            CheckFoot(Inside*96.+Cross*129.,true,TEXT("approach corner inside paint"));
            CheckFoot(Inside*96.-Cross*129.,true,TEXT("opposite approach corner inside paint"));
            CheckFoot(Inside*170.,false,TEXT("outside paint"));
            CheckFoot(Inside*-115.,Site==Fog::Air,TEXT("far side of frame excluded except open apron"));
            CheckFoot(FVector(0,0,54),false,TEXT("higher ledge above pad"));
            CheckFoot(FVector(0,0,-54),false,TEXT("lower path below pad"));
            CheckFoot(FVector::ZeroVector,true,TEXT("centre of boarding pad"));
        }
        Stand(Inward*124.);
        for(auto Pose:{ERidgeStance::Low,ERidgeStance::Prone,ERidgeStance::Standing})
            Require(Ch->SetPosture(Pose,false)&&Run->OnBoardingPad(Gate,W)&&FFogStock::Gate(*Run,*Ch)==Gate,
                TEXT("crouch, prone and recovery retain the same feet"));
        auto Obstacle=[&](FVector Here,FVector Size,FRotator Tilt)
        {
            auto* Box=NewObject<UBoxComponent>(Run);
            Box->SetBoxExtent(Size);
            Box->SetWorldLocationAndRotation(Centre+Here,Tilt);
            Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Box->SetCollisionResponseToAllChannels(ECR_Ignore);
            Box->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
            Box->SetGenerateOverlapEvents(false);
            Box->RegisterComponent();return Box;
        };
        auto* Edge=Obstacle(Inward*62.+FVector(0,29,80),FVector(4,5,80),FRotator::ZeroRotator);
        Require(!Run->OnBoardingPad(Gate,W)&&FFogStock::Gate(*Run,*Ch)<0,TEXT("too narrow for the body even when centre ray is clear"));
        Edge->DestroyComponent();
        auto* Ramp=Obstacle(Inward*68.+FVector(0,0,13),FVector(76,85,4),FRotator(14.*Inward.X,0,0));
        Stand(Inward*124.+FVector(0,0,31));
        Require(Run->OnBoardingPad(Gate,W)&&FFogStock::Gate(*Run,*Ch)==Gate,TEXT("walkable slope rising into the lane"));
        Ramp->DestroyComponent();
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
            Clear()&&Run->Near(W)!=Gate&&FFogStock::Gate(*Run,*Ch)==INDEX_NONE,TEXT("blocked inside radius cannot trigger or prompt through a rail"));
        if(Rail.IsValid())Rail->DestroyComponent();
        Stand(Inward*116.);
        Advance(30);return;
    }
    if(Stage==30)
    {
        Require(Clear()&&Run->Near(W)==Gate&&Run->Prompt().Contains(TEXT("登乘返航")),
            TEXT("an open pad offers a choice without auto boarding"));
        Capture(TEXT("offer"));Press(EKeys::Tab);Advance();return;
    }
    if(Stage==31)
    {
        if(Elapsed<Run->GateTime(Gate)+.35f)return;
        Require(!S.bEnded&&Clear()&&Page==EFogPage::Inventory,TEXT("opening inventory for longer than a full dwell never extracts"));
        Capture(TEXT("rest"));Press(EKeys::Tab);Press(EKeys::M);Advance();return;
    }
    if(Stage==32)
    {
        if(Elapsed<Run->GateTime(Gate)+.35f)return;
        Require(!S.bEnded&&Clear()&&Page==EFogPage::District,TEXT("map reading is not consent to leave"));
        Press(EKeys::M);Press(EKeys::F);Advance();return;
    }
    if(Stage==33)
    {
        Require(W.Exit==Gate&&W.Waiting>0,TEXT("interact deliberately starts boarding"));
        Press(EKeys::Tab);Advance(41);return;
    }
    if(Stage==41)
    {
        Require(Page==EFogPage::Inventory&&W.Exit==Gate&&W.Waiting>.3f,TEXT("open pack while a return is armed"));
        Press(EKeys::F);Advance(42);return;
    }
    if(Stage==42)
    {
        Require(Clear()&&Page==EFogPage::Inventory&&Run->BoardingInterruption().Contains(TEXT("已取消")),
            TEXT("cancel while reading pack stays on that page"));
        Press(EKeys::Tab);Advance(34);return;
    }
    if(Stage==34)
    {
        Require(Clear(),TEXT("the pad cannot rearm after cancellation"));
        Press(EKeys::F);Advance(3);return;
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
        auto* Shutter=NewObject<UBoxComponent>(Run);
        Shutter->SetBoxExtent(FVector(6,105,87));
        Shutter->SetWorldLocation(Centre+Inward*58.+FVector(0,0,85));
        Shutter->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
        Shutter->SetCollisionResponseToAllChannels(ECR_Ignore);
        Shutter->SetCollisionResponseToChannel(ECC_Pawn,ECR_Block);
        Shutter->SetGenerateOverlapEvents(false);
        Shutter->RegisterComponent();Rail=Shutter;Advance(28);return;
    }
    if(Stage==28)
    {
        Require(Clear()&&Run->Near(W)!=Gate&&FFogStock::Gate(*Run,*Ch)<0&&Run->BoardingInterruption().Contains(TEXT("中断")),
            TEXT("closing door during boarding cancels progress for both routes"));
        if(Rail.IsValid())Rail->DestroyComponent();
        Advance(35);return;
    }
    if(Stage==35)
    {
        Require(Clear(),TEXT("reopening the lane cannot renew consent"));
        Press(EKeys::F);Advance(29);return;
    }
    if(Stage==29)
    {
        Require(W.Exit==Gate&&W.Waiting>.1f&&W.Waiting<.6f,TEXT("reopening after shutter loss starts a fresh dwell"));
        W.Cargo.Reset();Run->ApplyCargo(W);Advance(4);return;
    }
    if(Stage==4)
    {
        Require(Clear()&&!Run->GateReady(Gate,W)&&Run->BoardingInterruption().Contains(TEXT("装进背包")),TEXT("lost last item clears progress with cause"));
        Capture(TEXT("missing"));Advance(22);return;
    }
    if(Stage==22)
    {
        W.Cargo.Add(0);Run->ApplyCargo(W);Advance(36);return;
    }
    if(Stage==36)
    {
        Require(Clear(),TEXT("gaining freight while standing still never extracts"));
        Press(EKeys::F);Advance(5);return;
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
        if(BoardMap==0)
        {
            Stand(FVector(-1320,0,0));SetControlRotation(FRotator(-6,0,0));Advance(37);return;
        }
        Advance(9);return;
    }
    if(Stage==37)
    {
        Capture(TEXT("fork"));Advance(38);return;
    }
    if(Stage==38){Stand(FVector(-100,-920,0));Advance(7);return;}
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
        S.TrainAt=S.Elapsed;Advance(39);return;
    }
    if(Stage==39)
    {
        Require(Clear()&&Run->GateReady(Fog::Train,W),TEXT("arrival does not extract a bystander"));
        Press(EKeys::F);Advance(26);return;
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
    if(Stage==9){Stand(Inward*98.);Advance(40);return;}
    if(Stage==40)
    {
        Require(Clear(),TEXT("returning from another route requires consent"));
        Press(EKeys::F);Advance(10);return;
    }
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
