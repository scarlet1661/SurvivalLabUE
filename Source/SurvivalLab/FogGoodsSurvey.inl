// Regression cameras stay in world coordinates so moving a case cannot move
// the evidence with it. Survey only offscreen practice copies of a single map.
    // Exercise each displayed article through the pawn's real aim, then
    // take one and verify the vacated position remains vacant on re-display.
    if(Stage>=90&&Stage<=93)
    {
        while(V->SampleCount<Fog::Relay&&!S.Cache(V->SampleCount)->bLabDisplay)++V->SampleCount;
        if(V->SampleCount==Fog::Relay){EndBench();return;}
        const int Id=V->SampleCount;
        auto* P=Run->Node(Id);
        auto* C=S.Cache(Id);
        if(!Guard(P&&C&&C->Exposed()&&P->ExposedItems.Num()>0&&
            P->ExposedItems.Num()==C->StockPieces(false).Num(),TEXT("reachable and accountable loose stock")))return;
        const auto Aim=P->Inserts[0]->Bounds.Origin;
        if(Stage==90)
        {
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(C->Position+P->GetActorForwardVector()*98.+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
            SetControlRotation((Aim-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==91)
        {
            for(int I=0;I<P->ExposedItems.Num();++I)
            {
                const auto Centre=P->Inserts[I]->Bounds.Origin;
                SetControlRotation((Centre-Ch->FieldEye()).Rotation());
                double Score=0.;
                const int Hit=Run->AimPiece(*P,*C,Score);
                if(Hit!=I||Run->Near(W)!=Id)
                    UE_LOG(LogTemp,Error,TEXT("STOCK_RAY %d %d %d hit=%d near=%d feet=%s at=%s"),Sector,Id,I,Hit,Run->Near(W),*Ch->FootPoint().ToString(),*Centre.ToString());
                if(!Guard(Hit==I&&Run->Near(W)==Id,TEXT("each displayed piece reachable and independently targeted")))return;
            }
            SetControlRotation((Aim-Ch->FieldEye()).Rotation());
            Advance();return;
        }
        if(Stage==92&&Photo)
        {
            Capture(*FString::Printf(TEXT("reach-%d"),Id));
            Advance();return;
        }
        const int First=Sector==Fog::Tiger?5:10;
        if(Id==First)
        {
            const int Old=P->ExposedItems.Num();
            const int Kind=P->ExposedItems[0].Kind;
            const int Before=C->StockCount(Kind);
            const bool GearBag=FogStore::IsGear(Kind)&&FogStore::SlotOf(Kind)==FogStore::Pack;
            if(!W.bHasPack&&!GearBag)
            {
                Run->Prompt();Hotkey(EKeys::F);
                if(!Guard(C->StockCount(Kind)==Before&&P->ExposedItems.Num()==Old&&Page==EFogPage::Field&&
                    W.Activity==EFogActivity::None,TEXT("empty hands cannot silently destroy a pickup")))return;
            }
            if(!W.bHasPack)
            {
                W.Worn.Rank[FogStore::Pack]=1;W.bHasPack=true;
                Run->UpdateCapacity(W);Run->ApplyCargo(W);
            }
            Run->Prompt();Hotkey(EKeys::F);
            C=S.Cache(Id);
            if(!Guard(C!=nullptr,TEXT("pick does not erase the public shelf")))return;
            UE_LOG(LogTemp,Display,TEXT("STOCK_TAKE map=%d id=%d kind=%d old=%d now=%d left=%d bag=%d page=%d"),
                Sector,Id,Kind,Old,P->ExposedItems.Num(),C->StockCount(Kind),W.bHasPack,int(Page));
            if(!Guard(Page==EFogPage::Field&&W.Activity==EFogActivity::None&&C->StockCount(Kind)==Before-1&&
                P->ExposedItems.Num()==Old-1,TEXT("one F press takes one item and no search page")))return;
            if(!Guard(P->DisplayLab(*C,S.StreetBase(),false)&&P->ExposedItems.Num()==Old-1&&
                C->StockCount(Kind)==Before-1,TEXT("rebind does not duplicate the pickup")))return;
        }
        ++V->SampleCount;Advance(90);return;
    }
    if(!Stage)
    {
        if(!Guard(S.bPractice&&S.MapId==Sector&&!S.bEnded,TEXT("live district and test slot")))return;
        for(auto& B:S.Runners)if(B.Id&&B.Pilot.IsValid())
        {B.Pilot->StopRace();B.Pilot->SetActorTickEnabled(false);B.NextPlan=1.e5f;}
        int Count=0,Total=0;
        for(const auto& C:S.Caches)
        {
            const auto* P=Run->Node(C.Serial);
            if(!Guard(P&&C.Position.Equals(P->GetActorLocation(),1.),TEXT("logical and physical stock together")))return;
            const int Pieces=C.StockPieces(false).Num();
            UE_LOG(LogTemp,Display,TEXT("STOCK_SITE %d %d %d %d %d %.0f %.0f %.0f %.0f"),C.Serial,
                int(P->Fixture),int(C.Exposed()),Pieces,C.Worth(),C.Position.X,C.Position.Y,C.Position.Z,P->GetActorRotation().Yaw);
            Count+=Pieces;Total+=C.Worth();
        }
        UE_LOG(LogTemp,Display,TEXT("STOCK_SUM %d %d %d %d %d"),Sector,S.Seed,S.Level,Count,Total);
        if(FParse::Param(FCommandLine::Get(),TEXT("StockBoxes")))
        {
            for(TActorIterator<ARidgeBarrier> It(GetWorld());It;++It)
            {
                if(!It->GetActorEnableCollision()||!It->Shape->IsCollisionEnabled())continue;
                const auto B=It->Shape->Bounds.GetBox();
                if(B.Min.Z<176&&B.Max.Z>4)
                    UE_LOG(LogTemp,Display,TEXT("STOCK_BOX %.1f %.1f %.1f %.1f %.1f %.1f"),B.Min.X,B.Min.Y,B.Min.Z,B.Max.X,B.Max.Y,B.Max.Z);
            }
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("StockHands")))
        {
            if(!Guard(Sector==Fog::Tiger||Sector==Fog::Hall||Sector==Fog::Campus,TEXT("new public stock routes")))return;
            V->SampleCount=0;Ch->View=ERidgeCamera::Eye;
            Advance(90);return;
        }
        if(!Photo)
        {
            bool AllClear=true;
            for(const auto& C:S.Caches)if(C.Serial<Fog::Relay&&!C.Exposed())
            {
                auto* P=Run->Node(C.Serial);
                if(!Guard(P->CaseWall.IsValid(),TEXT("physical collision at each closed site")))return;
                const auto Forward=P->GetActorForwardVector();
                const FVector Feet=C.Position-Forward*130.;
                FCollisionQueryParams Q(SCENE_QUERY_STAT(FogStockApproach),false,P->CaseWall.Get());
                const auto Statics=FCollisionObjectQueryParams(ECC_WorldStatic);
                const bool Clear=!GetWorld()->OverlapAnyTestByObjectType(Feet+FVector(0,0,92),
                    FQuat::Identity,Statics,FCollisionShape::MakeCapsule(35,89),Q);
                const bool Reach=!GetWorld()->LineTraceTestByObjectType(Feet+FVector(0,0,151),
                    C.Position+FVector(0,0,P->ShellHalf().Z),Statics,Q);
                const auto Free=[&](UStaticMeshComponent* Part)
                {
                    if(!Part->IsVisible())return true;
                    const auto& B=Part->Bounds;
                    return !GetWorld()->OverlapAnyTestByObjectType(B.Origin,FQuat::Identity,Statics,
                        FCollisionShape::MakeBox(B.BoxExtent*.998),Q);
                };
                bool Opens=true;
                for(int I=0;I<=12;++I)
                {
                    P->SetOpening(I/12.f);
                    Opens&=Free(P->Lid);
                    for(const auto& Panel:P->Panels)Opens&=Free(Panel.Get());
                }
                P->SetOpening(0);
                if(!Opens)UE_LOG(LogTemp,Error,TEXT("STOCK_SWEEP %d %d"),Sector,C.Serial);
                AllClear&=Opens;
                const auto Way=Run->Path.To(W.Body->FootPoint(),Feet,true,false);
                const bool Locked=Sector==Fog::Lab&&C.Position.X>320;
                const bool Walk=Locked?Way.IsEmpty():!Way.IsEmpty()&&FVector::Dist2D(Way.Last(),Feet)<=145;
                if(!Clear||!Reach||!Walk)
                    UE_LOG(LogTemp,Error,TEXT("STOCK_ACCESS %d %d clear=%d sight=%d walk=%d"),Sector,C.Serial,Clear,Reach,Walk);
                AllClear&=Clear&&Reach&&Walk;
            }
            if(!Guard(AllClear,TEXT("free approach, sight, and path to every handle or locked zone")))return;
            EndBench();return;
        }
        auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
        if(!Guard(Cam!=nullptr,TEXT("stock site camera")))return;
        Cam->GetCameraComponent()->bConstrainAspectRatio=false;
        Cam->GetCameraComponent()->SetFieldOfView(78.f);
        Ch->View=ERidgeCamera::Follow;SetViewTarget(Cam);
        if(auto* Hud=GetHUD())Hud->bShowHUD=false;
        V->SampleCount=0;Advance();return;
    }
    if(Stage==1)
    {
        static constexpr int Sites[][5]={{0,3,6,20,24},{0,6,14,20,25},{0,6,14,17,21},{0,5,6,14,25},{5,9,11,17,26},{0,5,6,17,25}};
        if(V->SampleCount==5){EndBench();return;}
        if(FParse::Param(FCommandLine::Get(),TEXT("StockBaseline")))
        {
            static constexpr double Shots[][5][5]={
                {{-4392,197,163,-16.8,-18.3},{-1075,-177,163,-16.8,-18.3},{3122,13,163,163.2,-18.3},{2472,-2417,163,163.2,-18.3},{-3642,-3323,163,-16.8,-18.3}},
                {{-4492,97,163,-16.8,-18.3},{-4022,872,163,-16.8,-18.3},{-88,-2092,163,163.2,-18.3},{397,943,163,163.2,-18.3},{3732,-3015,163,163.2,-18.3}},
                {{-4632,97,163,-16.8,-18.3},{32,3093,163,163.2,-18.3},{4822,2913,163,163.2,-18.3},{6402,1335,163,163.2,-18.3},{9872,143,163,163.2,-18.3}},
                {{-4632,97,163,-16.8,-18.3},{231,1025,163,-16.8,-18.3},{1781,-1293,163,-16.8,-18.3},{3758,-1313,163,-16.8,-18.3},{7378,-763,163,-16.8,-18.3}},
                {{-622,454,163,-16.8,-18.3},{1668,-1043,163,-16.8,-18.3},{2648,-1103,163,-16.8,-18.3},{6448,-1083,163,-16.8,-18.3},{228,-1183,163,-16.8,-18.3}},
                {{-4632,97,163,-16.8,-18.3},{-1662,-1123,163,-16.8,-18.3},{-977,-741,163,-16.8,-18.3},{6428,-1323,178,-16.8,-18.3},{5898,1637,163,-16.8,-18.3}},
            };
            const auto& A=Shots[Sector][V->SampleCount];
            GetViewTarget()->SetActorLocationAndRotation(FVector(A[0],A[1],A[2]),FRotator(A[4],A[3],0));
            Advance();return;
        }
        auto* Site=Run->Node(Sites[Sector][V->SampleCount]);
        if(!Guard(Site!=nullptr,TEXT("site in streamed district")))return;
        const FVector Aim=Site->GetActorLocation()+FVector(0,0,52);
        const FVector Eye=Aim-Site->GetActorForwardVector()*322+Site->GetActorRightVector()*97+FVector(0,0,111);
        GetViewTarget()->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        UE_LOG(LogTemp,Display,TEXT("STOCK_CAM %d %.1f %.1f %.1f %.1f %.1f"),Sites[Sector][V->SampleCount],Eye.X,Eye.Y,Eye.Z,(Aim-Eye).Rotation().Yaw,(Aim-Eye).Rotation().Pitch);
        Advance();return;
    }
    if(Stage==2)
    {
        Capture(*FString::Printf(TEXT("aisle-%d"),V->SampleCount));
        ++V->SampleCount;Advance(1);return;
    }
    return;
