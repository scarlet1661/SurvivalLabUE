// Isolated replay of the labels seen at exits, including the actual interaction path.
int32 CopyMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeGateText="),CopyMap))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Copy"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&CopyMap>=0&&CopyMap<Fog::FieldCount&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated gate labels")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=CopyMap;
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    auto& W=Run->Player();
    if(Stage==0)
    {
        if(Elapsed<.4f)return;
        if(!Guard(S.MapId==CopyMap&&S.bPractice&&!S.bEnded,TEXT("gate map loaded")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        auto Expect=[&](int Gate,bool Allows,const TCHAR* Part)
        {
            const FString Detail=Run->GateNote(Gate,W);
            UE_LOG(LogTemp,Display,TEXT("GATE_LABEL %d %s"),Gate,*Detail);
            Require(Run->Open(Gate,W)==Allows&&Detail.Contains(Part),
                FString::Printf(TEXT("gate %d allowed %d expects [%s], found [%s]"),Gate,Allows,Part,*Detail));
        };
        W.Cargo.Reset();W.Spares.Reset();W.Order=0;W.bMail=W.bEcho=W.bRelayRead=false;W.AreaMask=0;
        W.bHasPack=true;S.bIntroduction=false;S.Watch.bCopied=false;
        const float OldLimit=S.Limit;
        const float OldElapsed=S.Elapsed;
        S.Elapsed=70.f;
        Expect(Fog::East,CopyMap!=Fog::Lab,CopyMap==Fog::Lab?TEXT("06"):TEXT("装进背包"));
        if(S.City())
        {
            Expect(Fog::West,true,TEXT("装进背包"));
            Require(!Run->GateReady(Fog::West,W),TEXT("no loot at an open city exit"));
            Expect(Fog::North,false,TEXT("不在此区"));
            W.Cargo.Add(0);Expect(Fog::West,true,TEXT("7 秒"));
            if(CopyMap==Fog::Lab)
            {
                S.bLabAdmit=true;S.LabTravel=.5f;Expect(Fog::East,false,TEXT("开门"));
                S.LabTravel=1;Expect(Fog::East,false,TEXT("黑匣"));
                W.Cargo.Add(7);
            }
            Expect(Fog::East,true,TEXT("4 秒"));
        }
        else
        {
            S.Freight=0;S.RelayBy=-1;S.AirAt=S.TrainAt=-1;
            Expect(Fog::West,false,TEXT("两区"));W.AreaMask=1;Expect(Fog::West,false,TEXT("另一区"));
            W.AreaMask=3;Expect(Fog::West,true,TEXT("装进背包"));
            S.Freight=1;Expect(Fog::West,false,TEXT("货单 A"));Expect(Fog::Train,false,TEXT("货单 A"));
            W.Order=1;Expect(Fog::West,false,TEXT("回执 B"));Expect(Fog::Train,false,TEXT("回执 B"));
            W.Order=2;Expect(Fog::West,true,TEXT("7 秒"));
            Require(Run->HasLoad(W),TEXT("B receipt alone counts as carrying a return"));
            S.TrainAt=S.Elapsed+24;Expect(Fog::Train,false,TEXT("到站"));
            S.TrainAt=S.Elapsed-5;Expect(Fog::Train,true,TEXT("55"));Expect(Fog::Train,true,TEXT("4 秒"));
            S.TrainAt=S.Elapsed-56;Expect(Fog::Train,true,TEXT("来不及"));
            Require(!Run->GateReady(Fog::Train,W),TEXT("train service open but no full dwell left"));
            W.Exit=Fog::Train;W.Waiting=2;Expect(Fog::Train,true,TEXT("2 秒"));
            Require(Run->GateReady(Fog::Train,W),TEXT("already waiting can still make the train"));
            W.Exit=-1;W.Waiting=0;
            S.TrainAt=S.Elapsed-60;Expect(Fog::Train,false,TEXT("离站"));
            W.Order=0;S.Freight=2;Expect(Fog::West,false,TEXT("中继"));Expect(Fog::North,false,TEXT("中继"));
            S.RelayBy=1;Expect(Fog::West,false,TEXT("中继"));W.bRelayRead=true;
            W.Cargo={7,7,2,2};Require(W.KgTenths()==80,TEXT("fixture 8 kg"));
            Expect(Fog::West,true,TEXT("7 秒"));Expect(Fog::North,true,TEXT("4 秒"));
            W.Cargo.Add(1);Expect(Fog::West,false,TEXT("8 kg"));
            W.Cargo={7,7,2,0,0,0};Require(W.KgTenths()==81,TEXT("8.1 kg fixture"));Expect(Fog::West,false,TEXT("8 kg"));
            S.Limit=S.Elapsed+90;Expect(Fog::West,true,TEXT("应急"));
            S.Limit=S.Elapsed+7;Expect(Fog::East,true,TEXT("来不及"));
            S.Limit=OldLimit;S.EchoBy=-1;S.EchoReportAt=0;
            Expect(Fog::Air,false,TEXT("回声舱"));
            S.EchoReportAt=S.Elapsed+2;Expect(Fog::Air,false,TEXT("02"));
            S.EchoReportAt=0;W.bEcho=true;Expect(Fog::Air,false,TEXT("呼叫"));
            Require(Run->GateNote(Fog::Air,W,true).StartsWith(TEXT("F  ")),TEXT("call action appears at the actual pad"));
            S.AirAt=S.Elapsed+14;Expect(Fog::Air,false,TEXT("抵达"));
            S.AirAt=S.Elapsed;Expect(Fog::Air,true,TEXT("38"));Expect(Fog::Air,true,TEXT("3 秒"));
            S.AirAt=S.Elapsed-35;Expect(Fog::Air,true,TEXT("来不及"));
            S.AirAt=S.Elapsed-38;Expect(Fog::Air,false,TEXT("离场"));
            S.Limit=S.Elapsed+6;
            Require(!Run->GateNote(Fog::Air,W).Contains(TEXT("02")),TEXT("no east fallback with less than its minimum dwell"));
            S.Limit=OldLimit;
            S.TrainAt=S.AirAt=-1;W.bEcho=false;S.Freight=1;
        }
        S.Elapsed=OldElapsed;
        W.Cargo.Reset();
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(Run->Spot(Fog::West)+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        if(!Guard(Run->Near(W)==Fog::West,TEXT("standing at west entrance")))return;
        Message.Reset();MessageEnd=0.f; // Skip the spawn notice while moving directly to the exit.
        const auto Before=Message;
        Press(EKeys::F);
        Require(Message==Before&&!Run->Prompt().IsEmpty(),TEXT("no duplicate exit toast on interact"));
        Advance();return;
    }
    if(Elapsed<.22f)return;
    if(Stage==1)
    {
        Require(!Run->Prompt().IsEmpty()&&Message!=Run->Prompt(),TEXT("live gate line remains unique after key dispatch"));
        Capture(TEXT("west"));Press(EKeys::M);Advance();return;
    }
    if(Stage==2){Capture(TEXT("routes"));Press(EKeys::M);Advance();return;}
    if(Stage==3&&!S.City())
    {
        Ch->SetActorLocation(Run->Spot(Fog::Air)+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Advance();return;
    }
    if(Stage==4)
    {
        Capture(TEXT("echo"));
        S.Elapsed=120.f;S.AirAt=84.f;W.bEcho=true;S.EchoBy=0;
        Advance();return;
    }
    if(Stage==5)
    {
        Press(EKeys::F);
        Require(W.Exit<0&&W.Waiting==0&&Run->Near(W)==Fog::Air&&!Run->GateReady(Fog::Air,W)&&Run->GateNote(Fog::Air,W).Contains(TEXT("来不及")),
            TEXT("cannot complete a new three second dwell in the last two seconds"));
        Capture(TEXT("too-late"));
    }
    EndBench();return;
}
