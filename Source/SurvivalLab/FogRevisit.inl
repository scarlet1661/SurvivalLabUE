// One expedition, two yard approaches. Normal movement and interaction after
// the initial placement. No writes to the visited room's stock or flags here.
if(FParse::Param(Cmd,TEXT("FreightRevisit"))&&Stage>=2)
{
    struct FVisitProbe
    {
        int CaseId=-1,GroundId=-1,FallenId=-1,Opponent=2,FirstTag=0;
        int BeforeCount=0,HomeVisitor=-1;
        bool LoggedHome=false;
        bool Walking=false;
        FVector DropPoint=FVector::ZeroVector,RestPoint=FVector::ZeroVector;
        FVector Landing=FVector::ZeroVector;
        TArray<int> East,Leftovers,FallenStock,PriorCargo;
        TWeakObjectPtr<AFogPoint> Original;
        TWeakObjectPtr<AActor> Shell;
        TWeakObjectPtr<ULevel> Section;
    };
    static FVisitProbe Trial;
    const bool KeepLoaded=FParse::Param(Cmd,TEXT("FreightControl"));
    const bool Broken=FParse::Param(Cmd,TEXT("FreightBreak"));
    auto& Me=Run->Player();
    // Keep the same controlled population in both runs, including the
    // normal reinforcement who arrives after the initial group at t=68.
    const bool LiveVisit=FParse::Param(Cmd,TEXT("FreightLiveVisitors"));
    if(!LiveVisit)
        for(auto& Guest:S.Runners)
            if(Guest.Flight&&Guest.Pilot.IsValid()&&Guest.Pilot->IsActorTickEnabled())
            {
                Guest.Pilot->StopRace();Guest.Pilot->SetActorTickEnabled(false);Guest.NextPlan=1.e5f;
                UE_LOG(LogTemp,Display,TEXT("REVISIT_VISITOR id=%d flight=%d"),Guest.Id,Guest.Flight);
            }
    if(Trial.CaseId>=0)
        if(const auto* Home=S.Cache(1))
        {
            if(Home->ClaimedBy>=0&&Trial.HomeVisitor!=Home->ClaimedBy)
            {
                Trial.HomeVisitor=Home->ClaimedBy;
                Trial.PriorCargo=S.Runners[Trial.HomeVisitor].Cargo;
            }
            if(Trial.East!=Home->Contents&&!Trial.LoggedHome)
            {
                UE_LOG(LogTemp,Display,TEXT("REVISIT_HOME time=%.3f claimer=%d before=%d now=%d"),
                    S.Elapsed,Trial.HomeVisitor,Trial.East.Num(),Home->Contents.Num());
                if(!Guard(LiveVisit&&Trial.HomeVisitor>0&&Trial.East.Num()==2&&Home->Contents.IsEmpty(),
                    TEXT("home transfer must be a live two-piece claim")))return;
                const auto& VisitorCrew=S.Runners[Trial.HomeVisitor];
                auto Taken=VisitorCrew.Cargo;
                auto Expected=Trial.PriorCargo;Expected.Append(Trial.East);
                Expected.Sort();Taken.Sort();
                if(!Guard(VisitorCrew.Flight==1&&VisitorCrew.Visited.Contains(1)&&Taken==Expected,
                    TEXT("each missing home item was actually acquired by the incoming runner")))return;
                Trial.LoggedHome=true;
            }
        }
    const FVector Eye=Ch->FieldEye();
    auto AbortTest=[&](const TCHAR* Title)
    {
        UE_LOG(LogTemp,Display,TEXT("REVISIT_FAIL stage=%d feet=%s page=%d near=%d hint=%s elapsed=%.2f"),
            int(Stage),*Feet.ToString(),int(Page),Run->Near(Me),*Run->Prompt(),Elapsed);
        Guard(false,Title);
    };
    if(Elapsed>35.f||Bridge.IsFailed()||FVector::Dist(Feet,P.Last)>41.||
       Feet.Z < -5.||Feet.Z>21.||Ch->GetCharacterMovement()->IsFalling())
    {AbortTest(TEXT("continuous return route on supported floors"));return;}
    P.Last=Feet;
    auto Walk=[&](double X,double Y)
    {
        FVector Dir=FVector(X,Y,Feet.Z)-Feet;
        if(Dir.Size2D()<=22.)
        {
            Inject(EKeys::W,false);Trial.Walking=false;Advance();return;
        }
        SetControlRotation(Dir.Rotation());
        if(!Trial.Walking){Inject(EKeys::W,true);Trial.Walking=true;}
    };
    auto See=[&](FVector Where)
    {
        SetControlRotation((Where-Eye).Rotation());
        return Elapsed>.5f;
    };
    auto FindRoom=[&]()->AActor*
    {
        for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
            if(It->ActorHasTag(TEXT("TigerTransfer")))return *It;
        return nullptr;
    };
    auto Leaf=[&](bool Far,bool Swung)
    {
        const FVector Base=Far?FVector(16600,-1200,0):FVector(2580,1540,0);
        const auto D=Swung?FVector(-384,-71,129):FVector(-365,-181,129);
        const auto E=Swung?FVector(-384,-170,129):FVector(-265,-181,129);
        return GetWorld()->LineTraceTestByChannel(Base+D,Base+E,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(YardWing),false,Ch));
    };
    auto VisitCase=[&](){return S.Cache(Trial.CaseId);};
    auto Receiver=[&](AActor* Room)->FVector
    {
        TInlineComponentArray<UBoxComponent*> Boxes(Room);
        for(auto* Box:Boxes)
            if(Box->GetRelativeLocation().Y>118.&&Box->GetRelativeLocation().Z>68.&&
                FMath::Abs(Box->GetRelativeLocation().X+80.)<28.)return Box->GetComponentLocation();
        return FVector::ZeroVector;
    };
    switch(Stage)
    {
    case 2:Walk(15800,0);return;
    case 3:
    {
        if(Elapsed<.4f)return;
        const auto* Far=S.Caches.FindByPredicate([](const FFogCache& Bin){
            return FVector::Dist2D(Bin.Position,FVector(16780,-1200,0))<5.;
        });
        if(!Guard(Far&&Far->Serial!=1&&Run->Node(Far->Serial)&&S.Cache(1)&&Run->Node(1),
            TEXT("Tiger field case 01 exists independently from North field case 01")))return;
        auto* Room=FindRoom();
        if(!Guard(Room&&Room->GetLevel()!=GetWorld()->PersistentLevel&&Bridge.IsOpen()&&
            !Far->bSearched&&Far->Contents.Num()==4&&Leaf(true,false)&&Leaf(false,false)&&
            !Leaf(true,true)&&!S.Districts.FindChecked(Fog::Tiger).bReceiverOn&&
            !S.Districts.FindChecked(Fog::Tiger).bReceiverBroken,
            TEXT("fresh district starts with full supply, separate open doors and unbroken receiver")))return;
        Trial.CaseId=Far->Serial;Trial.East=S.Cache(1)->Contents;
        Trial.Shell=Room;Trial.Section=Room->GetLevel();Trial.Original=Run->Node(Trial.CaseId);
        // Station an existing opponent in the room's yard, then use the normal hit and loss path.
        auto& Rival=S.Runners[Trial.Opponent];
        if(!Guard(Rival.IsActive()&&Rival.Body.IsValid()&&Rival.Id==Trial.Opponent,
            TEXT("unique expedition identity before the encounter")))return;
        Rival.Body->SetActorLocation({15950,-682,92},false,nullptr,ETeleportType::TeleportPhysics);
        Trial.FirstTag=Me.Tags;
        Advance();return;
    }
    case 4:
    {
        if(Elapsed<.5f)return;
        auto& Rival=S.Runners[Trial.Opponent];
        for(int N=0;N<14&&Rival.IsActive();++N)Run->Tag(Trial.Opponent,0,EFogZone::Front);
        const auto* Fallen=S.Caches.FindByPredicate([&](const auto& C){return C.FallenId==Trial.Opponent;});
        if(!Guard(!Rival.IsActive()&&Fallen&&Run->Node(Fallen->Serial)&&Me.Tags==Trial.FirstTag+1,
            TEXT("one opponent down, one physical body")))return;
        Trial.FallenId=Fallen->Serial;
        Trial.FallenStock=Fallen->Contents;
        Advance();return;
    }
    case 5:Walk(15742,-1360);return;
    case 6:Walk(16144,-1380);return;
    case 7:
        if(!See({16291,-1380,157}))return;
        if(!Run->Prompt().Contains(TEXT("半掩货柜门"))){AbortTest(TEXT("first hinge interaction"));return;}
        UE_LOG(LogTemp,Display,TEXT("REVISIT_HINGE feet=%s"),*Feet.ToString());
        Press(EKeys::F);
        // Step clear of the arc as soon as the handle is released.
        Inject(EKeys::S,true);Advance();return;
    case 8:
        if(Elapsed>.28f)Inject(EKeys::S,false);
        if(Elapsed<1.1f)return;
        UE_LOG(LogTemp,Display,TEXT("REVISIT_SWING feet=%s west=%d/%d east=%d/%d hint=%s"),
            *Feet.ToString(),Leaf(true,true),Leaf(true,false),Leaf(false,true),Leaf(false,false),*Run->Prompt());
        if(!Guard(Leaf(true,true)&&!Leaf(true,false)&&Leaf(false,false)&&!Leaf(false,true),
            TEXT("only the intended west hinge moved")))return;
        Capture(TEXT("revisit-door"));Advance();return;
    case 9:Walk(16130,-1200);return;
    case 10:Walk(16653,-1200);return;
    case 11:
        if(!See({16780,-1200,54}))return;
        if(Run->Near(Me)!=Trial.CaseId){AbortTest(TEXT("walk up to Tiger case"));return;}
        Press(EKeys::F);Advance();return;
    case 12:
        if(!VisitCase()||!VisitCase()->bSearched||VisitCase()->Opening<.999f)return;
        if(Page!=EFogPage::Transfer||Run->Near(Me)!=Trial.CaseId)
        {AbortTest(TEXT("supply search reached player inventory"));return;}
        Trial.BeforeCount=Me.Cargo.Num();
        if(!Run->TakeOne(Me,0)||!Run->TakeOne(Me,1)||VisitCase()->Contents.Num()!=2||
            Me.Cargo.Num()!=Trial.BeforeCount+2){AbortTest(TEXT("take half the searched stock"));return;}
        Trial.Leftovers=VisitCase()->Contents;
        Capture(TEXT("revisit-case"));Advance();return;
    case 13:
        if(Elapsed<.25f)return;
        ViewPage(EFogPage::Field);Advance();return;
    case 14:Walk(16350,-1200);return;
    case 15:
        if(Elapsed<.5f)return;
        Trial.GroundId=S.NextSerial;Run->Remove(0);
        if(!Guard(S.Cache(Trial.GroundId)&&Run->Node(Trial.GroundId)&&
            S.Cache(Trial.GroundId)->Contents==TArray<int>{0}&&Me.Cargo.Num()==Trial.BeforeCount+1,
            TEXT("one of the two taken pieces is on the warehouse floor")))return;
        Trial.DropPoint=S.Cache(Trial.GroundId)->Position;Advance();return;
    case 16:Walk(16073,-1200);return;
    case 17:Walk(16073,-819);return;
    case 18:Walk(16520,-912);return;
    case 19:
    {
        const FVector AimAt=Receiver(Trial.Shell.Get());
        if(!See(AimAt))return;
        if(!Run->FacingReceiver()||!Run->Prompt().Contains(TEXT("接通货场电台")))
        {AbortTest(TEXT("receiver face reachable independently of the door and case"));return;}
        Press(EKeys::F);Advance();return;
    }
    case 20:
        if(Elapsed<.6f)return;
        if(!Guard(Run->Prompt().Contains(TEXT("关闭货场电台")),TEXT("yard radio is powered after F")))return;
        Capture(TEXT("revisit-radio"));
        Advance(Broken?37:21);return;
    case 37:
        if(!Trial.Shell.IsValid()){AbortTest(TEXT("missing receiver housing"));return;}
        SetControlRotation((Receiver(Trial.Shell.Get())-Eye).Rotation());
        if(Elapsed<.4f){Inject(EKeys::S,true);return;}
        Inject(EKeys::S,false);
        if(Elapsed<1.25f)return;
        if(!Run->Pulse(0))
        {
            UE_LOG(LogTemp,Display,TEXT("REVISIT_WEAPON pieces=%d carry=%.2f crowded=%.2f"),
                Ch->Pack()->Pieces(ERidgeItem::Scanner),Ch->Pose.Carry,Ch->Pose.Crowded);
            AbortTest(TEXT("live shot at receiver"));return;
        }
        Advance(21);return;
    case 21:
        if(Elapsed<1.1f)return;
        if(!Guard(S.Districts.FindChecked(Fog::Tiger).bReceiverBroken==Broken&&
            S.Districts.FindChecked(Fog::Tiger).bReceiverOn!=Broken,
            TEXT("power switch and physical damage are distinct states")))return;
        if(Broken)Capture(TEXT("revisit-impact"));
        if(!Run->Node(Trial.FallenId)||!Run->Node(Trial.FallenId)->Rest)
        {AbortTest(TEXT("fallen opponent has settled on the floor"));return;}
        Trial.RestPoint=S.Cache(Trial.FallenId)->Position;
        Advance();return;
    case 22:Walk(16140,-853);return;
    case 23:Walk(16140,-117);return;
    case 24:Walk(11500,-58);return;
    case 25:Walk(KeepLoaded?11380.:8022.,0);return;
    case 26:
    {
        if(Elapsed<1.25f)return;
        // Wait for UWorld to remove the old level, not just the weak stream pointer.
        if(!KeepLoaded&&Trial.Section.IsValid()&&GetWorld()->GetLevels().Contains(Trial.Section.Get()))return;
        const auto& Vst=S.Districts.FindChecked(Fog::Tiger);
        if(!Guard(KeepLoaded?(Bridge.HasChunk()&&Trial.Shell.IsValid()&&Trial.Original.IsValid()&&Vst.Away.IsEmpty()):
            (!Bridge.HasChunk()&&!Run->InFreightYard()&&!FindRoom()&&!Trial.Shell.IsValid()&&!Trial.Original.IsValid()&&
            Vst.Away.Num()==3&&!S.Cache(Trial.GroundId)&&!S.Cache(Trial.FallenId)&&!VisitCase()&&
            !Run->Node(Trial.CaseId)&&!Run->Node(Trial.GroundId)&&!Run->Node(Trial.FallenId)),
            TEXT("resident control or verified release of room, case, body and ground object")))return;
        UE_LOG(LogTemp,Display,TEXT("REVISIT_AWAY kept=%d requests=%d parked=%d x=%.2f"),
            KeepLoaded,Bridge.Requests,Vst.Away.Num(),Feet.X);
        Advance();return;
    }
    case 27:Walk(11546,168);return;
    case 28:Walk(15900,188);return;
    case 29:Walk(15746,-212);return;
    case 30:Walk(15746,-1425);return;
    case 31:Walk(16063,-1425);return;
    case 32:
    {
        if(!See({16500,-1200,120}))return;
        const auto* Rest=S.Cache(Trial.FallenId);
        const auto* Ground=S.Cache(Trial.GroundId);
        const auto* Room=FindRoom();
        const auto* Bin=VisitCase();
        if(!Guard(Room&&Bridge.Requests==(KeepLoaded?1:2)&&
            (KeepLoaded?Room==Trial.Shell.Get():Room->GetLevel()!=Trial.Section.Get())&&
            S.Districts.FindChecked(Fog::Tiger).Away.IsEmpty()&&
            S.Districts.FindChecked(Fog::Tiger).Cases.FindChecked(1)==Trial.CaseId,
            TEXT("correct physical district generation and same stable serial")))return;
        UE_LOG(LogTemp,Display,TEXT("REVISIT_COMPARE ids=%d/%d lid=%.3f searched=%d same=%d stock=%d/%d east=%d pack=%d/%d"),
            Trial.CaseId,Bin?Bin->Serial:-1,Run->Node(Trial.CaseId)?Run->Node(Trial.CaseId)->LidOpen:-1.f,
            Bin&&Bin->bSearched,Bin&&Bin->Contents==Trial.Leftovers,
            Bin&&Bin->Contents.Num()?Bin->Contents[0]:-1,Bin&&Bin->Contents.Num()>1?Bin->Contents[1]:-1,
            S.Cache(1)&&S.Cache(1)->Contents==Trial.East,Me.Cargo.Num(),Trial.BeforeCount);
        if(!Guard(Bin&&Run->Node(Trial.CaseId)&&Run->Node(Trial.CaseId)->LidOpen>.99f&&Bin->bSearched&&
            Bin->Contents==Trial.Leftovers&&Bin->Contents==TArray<int>{2,3}&&
            Me.Cargo.Num()==Trial.BeforeCount+1,
            TEXT("same two items and open lid, player keeps only one unit")))return;
        if(LiveVisit)
        {
            if(!Guard(Trial.LoggedHome&&S.Cache(1)&&S.Cache(1)->Contents.IsEmpty(),
                TEXT("separate visitor transfer remains final across district return")))return;
        }
        else if(!Guard(S.Cache(1)&&S.Cache(1)->Contents==Trial.East&&!Trial.LoggedHome,
            TEXT("home counterpart unchanged for the entire controlled round")))return;
        if(!Guard(Ground&&Ground->Position.Equals(Trial.DropPoint,.01)&&Ground->Contents==TArray<int>{0}&&
            Ground->Returned==TArray<int>{0}&&Run->Node(Trial.GroundId)&&Run->Node(Trial.GroundId)->ExposedItems.Num()==1,
            TEXT("same physical floor position, unit and ownership on return")))return;
        if(!Guard(Rest&&Rest->Position.Equals(Trial.RestPoint,1.)&&!Rest->RestBones.IsEmpty()&&
            Rest->FallenId==Trial.Opponent&&Rest->Contents==Trial.FallenStock&&
            Run->Node(Trial.FallenId)&&Run->Node(Trial.FallenId)->Rest&&!S.Runners[Trial.Opponent].IsActive()&&
            !S.Runners[Trial.Opponent].Body.IsValid()&&Me.Tags==Trial.FirstTag+1&&
            S.Caches.FilterByPredicate([&](const auto& C){return C.FallenId==Trial.Opponent;}).Num()==1,
            TEXT("exactly one body, no restart, contents and final pose present")))return;
        if(!Guard(Leaf(true,true)&&!Leaf(true,false)&&Leaf(false,false)&&!Leaf(false,true),
            TEXT("separate physical hinges after returning via the second lane")))return;
        Capture(TEXT("revisit-return"));Advance();return;
    }
    case 33:Walk(16075,-812);return;
    case 34:Walk(16520,-912);return;
    case 35:
    {
        auto* Room=FindRoom();
        if(!Room){AbortTest(TEXT("room survived return approach"));return;}
        if(!See(Receiver(Room)))return;
        const auto& Vst=S.Districts.FindChecked(Fog::Tiger);
        if(!Guard(Run->FacingReceiver()&&Vst.bReceiverOn!=Broken&&Vst.bReceiverBroken==Broken&&
            Run->Prompt().Contains(Broken?TEXT("已损坏"):TEXT("关闭货场电台")),
            TEXT("returning player sees the last working or damaged state")))return;
        Capture(TEXT("revisit-state"));
        Press(EKeys::F);Advance();return;
    }
    case 36:
    {
        if(Elapsed<.36f)return;
        const auto& Vst=S.Districts.FindChecked(Fog::Tiger);
        if(!Guard(!Vst.bReceiverOn&&Vst.bReceiverBroken==Broken,
            TEXT("only working receivers accept input")))return;
        UE_LOG(LogTemp,Display,TEXT("REVISIT_END control=%d broken=%d case=%d stock=2 ground=%d fallen=%d tags=%d requests=%d"),
            KeepLoaded,Broken,Trial.CaseId,Trial.GroundId,Trial.FallenId,Me.Tags,Bridge.Requests);
        if(FParse::Param(Cmd,TEXT("FreightStay")))
        {
            Trial.Landing=Feet;V->Phase=798;Press(EKeys::F6);return;
        }
        EndBench();return;
    }
    case 38:
    {
        if(Elapsed<.58f)return;
        const auto* Box=VisitCase();
        const auto& Vst=S.Districts.FindChecked(Fog::Tiger);
        UE_LOG(LogTemp,Display,TEXT("REVISIT_RESUME feet=%s error=%.2f tilt=%.1f/%.1f"),
            *Feet.ToString(),FVector::Dist(Feet,Trial.Landing),Vst.Wings[0].Angle,Vst.Wings[1].Angle);
        if(!Guard(FVector::Dist(Feet,Trial.Landing)<4.&&Ch->GetCharacterMovement()->IsMovingOnGround()&&
            Leaf(true,true)&&!Leaf(true,false)&&Leaf(false,false)&&!Leaf(false,true)&&
            !Vst.bReceiverOn&&Vst.bReceiverBroken==Broken,
            TEXT("direct cabin return to the saved floor, two hinges and damaged state")))return;
        if(!Guard(Box&&Box->Contents==Trial.Leftovers&&Run->Node(Trial.CaseId)&&
            S.Cache(Trial.GroundId)&&Run->Node(Trial.GroundId)&&S.Cache(Trial.GroundId)->Position.Equals(Trial.DropPoint,.01)&&
            S.Cache(Trial.FallenId)&&Run->Node(Trial.FallenId)&&!S.Runners[Trial.Opponent].IsActive()&&
            Me.Cargo.Num()==Trial.BeforeCount+1,TEXT("F6 restored the same carried, parked and fallen stock")))return;
        EndBench();return;
    }
    default:AbortTest(TEXT("invalid return stage"));return;
    }
}
