// FieldKitBench supplies the same input path and live slate positions as Kit.
// The shop has no author-placed loot boxes. Check both directions of transfer.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeRepair")))
{
    if(Elapsed<.23f&&!(V->Phase==783&&Stage==201))return;
    const auto Frame=FogRoom::MapFrame(S.MapId);
    auto At=[&](FVector X){return Frame.TransformPosition(X);};
    auto Place=[&](FVector Feet,FVector Aim)
    {
        Move->StopMovementImmediately();
        Ch->SetActorLocation(Feet+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2),
            false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Walking);
        const auto Look=(Aim-Feet-FVector(0,0,157)).Rotation();
        SetControlRotation(Look);
        Ch->SetActorRotation(FRotator(0,Look.Yaw,0));
    };
    auto Visible=[](const AFogPoint* Spot)
    {return Spot&&Spot->Inserts.Num()==1&&Spot->Inserts[0]->IsVisible();};
    const int First=Fog::FirstDrop;
    const int ArmId=First+FogRoom::Stocked(S.MapId)-FogRoom::WorksiteCount(S.MapId)-FogRoom::ArmCount;
    const int CargoId=ArmId-FogRoom::FreightCount;
    const int YardStart=CargoId-FogRoom::YardCount;
    auto CheckYard=[&](bool Restored)
    {
        FString Key;
        int Empty=0;
        for(int NodeId=0;NodeId<Fog::Relay;++NodeId)
        {
            const auto* Point=Run->Node(NodeId);
            if(!Point)return false;
            if(S.Cache(NodeId))
            {
                if(Point->IsHidden())return false;
                continue;
            }
            if(!Point->IsHidden()||Point->GetActorEnableCollision()||
               !Point->CaseWall.IsValid()||Point->CaseWall->GetActorEnableCollision())return false;
            Key+=FString::Printf(TEXT(" %d"),NodeId);
            ++Empty;
        }
        if(Empty!=7||!S.Cache(0)||!S.Cache(3)||!S.Cache(6)||!S.Cache(9)||
            !S.Cache(S.Line.CacheId)||!S.Cache(11)||!S.Cache(27))return false;
        for(int N=0;N<FogRoom::YardCount+FogRoom::FreightCount;++N)
        {
            const auto* Y=S.Cache(YardStart+N);
            if(!Y||Y->RoomSlot<0)return false;
            if(N==2)
            {
                if((Y->Contents.IsEmpty()||Fog::Goods(Y->Contents[0]).Value<860)&&
                    !Y->Extras.Contains(FogStore::Optics))return false;
                if(FString(FogRoom::Source(Y->RoomSlot))!=TEXT("候车区"))return false;
            }
            const auto Stand=FogRoom::StandAt(S.MapId,Y->RoomSlot);
            const auto Path=FogRoom::Route(*Run,Ch->FootPoint(),Y->Serial,false);
            if(Path.IsEmpty()||FVector::Dist2D(Stand,Path.Last())>30.)return false;
            Key+=FString::Printf(TEXT(" / %d %.0f %.0f %.1f"),Y->RoomSlot,Y->Position.X,Y->Position.Y,Y->Position.Z);
        }
        for(int N=0;N<FogRoom::ArmCount;++N)
        {
            const auto* C=S.Cache(ArmId+N);
            const bool Removed=Restored&&N==2;
            if(!C||C->RoomSlot<0||C->Extras.Num()!=(Removed?0:1))return false;
            Key+=FString::Printf(TEXT(" / A%d %s"),C->RoomSlot,*C->Position.ToString());
            if(N!=2){Key+=FString::Printf(TEXT(" k%d"),C->Extras[0]);continue;}
            // The loose rifle is taken. Require exactly the original number
            // of each grade, measured across this support plus the pack.
            for(int Grade=1;Grade<=3;++Grade)
            {
                const int K=Kind(Primary,Grade);
                int Total=C->StockCount(K);
                for(const auto& T:W.Layout)Total+=int(T.Kind==K);
                Key+=FString::Printf(TEXT(" g%d:%d"),Grade,Total);
            }
        }
        UE_LOG(LogTemp,Display,TEXT("YARD seed=%d map=%d restore=%d empty=%s"),S.Seed,S.MapId,int(Restored),*Key);
        if(!Restored)V->YardWitness=Key;
        return Key==V->YardWitness;
    };
    // The full north circuit now spans the first supply flight. Match every
    // extra serial to a real supply crate on both sides of the F6 boundary.
    auto UniqueShelfSet=[&]()
    {
        const int End=First+FogRoom::Stocked(S.MapId);
        int Goods=0,Crates=0;
        for(const auto& Cache:S.Caches)
        {
            if(Cache.RoomSlot>=0)++Goods;
            if(Cache.bSupply)
            {
                if(Cache.RoomSlot>=0||Cache.Serial<End||Cache.Serial>=S.NextSerial)return false;
                ++Crates;
            }
        }
        if(Goods!=FogRoom::Stocked(S.MapId)||S.NextSerial!=End+Crates||Crates!=S.SupplyWave)return false;
        for(int I=End;I<S.NextSerial;++I)
            if(!S.Cache(I)||!S.Cache(I)->bSupply||!Run->Node(I))return false;
        return true;
    };
    if(V->Phase==782)
    {
        if(Elapsed<.55f)return;
        if(!Test(!S.bAway&&W.Layout.Num()==V->SampleCount+1&&W.Layout.ContainsByPredicate(
            [&](const FFogTile& T){return T.Kind==V->Expected;}),TEXT("F6 restores the picked item exactly once")))return;
        if(!Test(CheckYard(true),TEXT("F6 restores outdoor positions and the same seven permeable gaps")))return;
        if(!Test(S.Line.CacheId==20&&Run->Node(20)&&Run->Node(20)->Fixture==EFogFixture::Workshop&&
            Run->Node(10)&&Run->Node(10)->Fixture==(S.Line.Leg==1?EFogFixture::Freight:EFogFixture::Luggage),
            TEXT("moving the mail never changes the original housing or the receiving cabinet on F6")))return;
        for(int Id:{6,14})
        {
            const auto* Record=S.Cache(Id);
            const auto* Housing=Run->Node(Id);
            if(!Test(Record&&Record->bSearched&&Housing&&Housing->LidOpen>.999f&&
                Housing->Fixture==(Id==6?EFogFixture::Clinic:EFogFixture::Luggage)&&
                (Record->StockPieces(false).IsEmpty()==(Id==14))&&
                Housing->Inserts.FilterByPredicate([](const auto& Mesh){return Mesh&&Mesh->IsVisible();}).Num()==Record->StockPieces(false).Num(),
                TEXT("F6 preserves a stocked open clinic and an emptied open bag with the right visible contents")))return;
        }
        TSet<int> Sites;
        for(int I=0;I<FogRoom::Stocked(S.MapId);++I)
        {
            auto* Bin=S.Cache(First+I);
            const auto* Stand=Run->Node(First+I);
            const bool Occupied=I!=0&&First+I!=YardStart&&First+I!=CargoId&&First+I!=ArmId+2;
            if(!Test(Bin&&Stand&&Bin->RoomSlot>=0&&!Sites.Contains(Bin->RoomSlot)&&
                Stand->GetActorLocation().Equals(Bin->Position,.1)&&Bin->Shelf(false).Tiles.Num()==int(Occupied)&&
                Visible(Stand)==Occupied,TEXT("F6 shelf position and content agree after leaving")))return;
            Sites.Add(Bin->RoomSlot);
        }
        if(!Test(S.Cache(First)->Position.Equals(V->Sample,.1)&&S.NextSerial==int(V->CheckClock)&&UniqueShelfSet(),
            FString::Printf(TEXT("F6 restores exactly the same shelves and supplies serial=%d/%d wave=%d"),
                S.NextSerial,int(V->CheckClock),S.SupplyWave)))return;
        V->Phase=783;Advance(200);return;
    }
    if(V->Phase==783)
    {
        auto& Peer=S.Runners[2];
        auto* Driver=Peer.Pilot.Get();
        auto* PeerBody=Peer.Body.Get();
        const int AimId=First+4; // the seat has a clear approach, the parcel underneath is separate
        auto* Site=S.Cache(AimId);
        if(Stage==200)
        {
            if(!Test(Driver&&PeerBody&&Peer.IsActive()&&Peer.bHasPack&&Site&&Site->Shelf(false).Tiles.Num()==1,
                TEXT("live rival has space to search the room")))return;
            for(auto& Other:S.Runners)if(Other.Pilot.IsValid()&&Other.Id!=2)
            {
                Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
            }
            // The live pilot, capsule, route planner, reach check and inventory remain active.
            const FVector Start=At(S.MapId?FVector(528,135,0):FVector(-205,-442,0));
            const auto Route=FogRoom::Route(*Run,Start,AimId,false);
            if(!Test(!Route.IsEmpty(),TEXT("seat has a walkable route from outdoors")))return;
            Driver->StopRace();
            PeerBody->SetActorLocation(Start+FVector(0,0,95),false,nullptr,ETeleportType::TeleportPhysics);
            PeerBody->GetCharacterMovement()->StopMovementImmediately();
            PeerBody->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
            Driver->SightRadius=0.f;
            Driver->SetControlRotation((Route[0]-Start).Rotation());
            Peer.Target=AimId;Peer.Visited.Remove(AimId);
            Peer.NextPlan=S.Elapsed+12.f;Peer.GoalStart=Peer.LastMoved=S.Elapsed;
            // Keep the independent dispatch bid outside the 11s measured walk.
            // A longer prior inspection can otherwise trigger a courier reassignment.
            S.Line.NextBid=FMath::Max(S.Line.NextBid,Peer.NextPlan);
            V->Expected=Site->Shelf(false).Tiles[0].Kind;
            V->SampleCount=Peer.Layout.Num();
            if(!Test(Run->Near(Peer)!=AimId,TEXT("rival cannot take from outside the workshop")))return;
            Place(At({-225,6,0}),At({120,-212,70}));
            Driver->SetRoute(Route,false,S.Seed+2);
            Driver->SetInteractionStops({Route.Num()-1});
            KitMin=1.e4f;KitPeak=0.f;
            Advance(201);return;
        }
        if(Elapsed<11.f&&!Peer.Visited.Contains(AimId))
        {
            if(Peer.Activity==EFogActivity::PickShelf&&Peer.Body->Pose.DeskReach>.7f)
            {
                const auto* Shelf=Run->Node(AimId);
                if(!Visible(Shelf)||Peer.Layout.Num()!=V->SampleCount)
                {Test(false,TEXT("no early grant while the rival is reaching"));return;}
                const auto ParcelBounds=Shelf->Inserts[0]->Bounds.GetBox();
                for(const TCHAR* Bone:{TEXT("Middle_02_L"),TEXT("Middle_02_R"),TEXT("Hand_L"),TEXT("Hand_R")})
                {
                    const auto Hand=PeerBody->GetMesh()->GetSocketLocation(Bone);
                    KitMin=FMath::Min(KitMin,float(FVector::Dist(Hand,ParcelBounds.GetClosestPointTo(Hand))));
                }
                if(KitPeak<.995f&&Peer.Body->Pose.DeskReach>=.995f)
                {
                    const FVector BoxCentre=ParcelBounds.GetCenter(),FeetAt=PeerBody->FootPoint();
                    const auto* ParcelRig=PeerBody->GetMesh();
                    UE_LOG(LogTemp,Display,TEXT("ROOM_REACH target=%s L=%s R=%s shoulder=%s aim=%s"),
                        *(BoxCentre-FeetAt).ToString(),*(ParcelRig->GetSocketLocation(TEXT("Hand_L"))-FeetAt).ToString(),
                        *(ParcelRig->GetSocketLocation(TEXT("Hand_R"))-FeetAt).ToString(),
                        *(ParcelRig->GetSocketLocation(TEXT("Arm_L"))-FeetAt).ToString(),*PeerBody->Pose.DeskPalm.ToString());
                    MessageEnd=0;TakeFrame(TEXT("room-reach"));
                }
                KitPeak=FMath::Max(KitPeak,Peer.Body->Pose.DeskReach);
            }
            return;
        }
        const auto Feet=Frame.InverseTransformPosition(PeerBody->FootPoint());
        const double Reach=FVector::Dist2D(PeerBody->FootPoint(),Site->Position);
        if(!Test(Feet.Y>-298.&&Feet.Y<-90.&&Feet.X>0.&&Feet.X<315.&&Reach<124.&&
            Peer.Visited.Contains(AimId)&&Peer.Layout.Num()==V->SampleCount+1&&
            Peer.Layout.ContainsByPredicate([&](const FFogTile& T){return T.Kind==V->Expected;})&&
            Site->Shelf(false).Tiles.IsEmpty()&&!Visible(Run->Node(AimId))&&Visible(Run->Node(First+5)),
            FString::Printf(TEXT("rival walks inside and loots only one item feet=%s reach=%.1f near=%d visited=%d bag=%d expected=%d route=%d"),
            *Feet.ToString(),Reach,Run->Near(Peer),int(Peer.Visited.Contains(AimId)),Peer.Layout.Num(),V->SampleCount+1,Driver->GetRouteIndex())))return;
        MessageEnd=0;TakeFrame(TEXT("room-rival"));
        if(!Test(KitMin<6.f&&KitPeak>.99f&&PeerBody->Stance==ERidgeStance::Low,
            FString::Printf(TEXT("hand reaches seat parcel before collection gap=%.2fcm extension=%.3f"),KitMin,KitPeak)))return;
        V->Phase=784;Advance(202);return;
    }
    if(V->Phase==784)
    {
        if(Elapsed<.58f)return;
        const auto& Peer=S.Runners[2];
        if(!Test(Peer.Activity!=EFogActivity::PickShelf&&Peer.Body->Pose.DeskReach<.01f&&
            !Peer.Body->Pose.bShelfReach&&Peer.Layout.Num()==V->SampleCount+1,
            TEXT("rival releases the item pose and receives no second grant")))return;
        if(!Test(Peer.Body->Stance==ERidgeStance::Standing&&Peer.Body->Pose.Crouch<.65f,
            TEXT("rival stands up between the two low reaches")))return;
        // In the basin the independent under-seat parcel is already in range.
        if(S.MapId==1&&Run->Near(Peer)==First+5)
        {
            if(!Test(Visible(Run->Node(First+5))&&!Peer.Visited.Contains(First+5),
                TEXT("the next supply stays available throughout the rise")))return;
            const auto Under=S.Cache(First+5)->Shelf(false);
            if(!Test(Under.Tiles.Num()==1&&FogStore::IsCare(Under.Tiles[0].Kind),
                TEXT("under-seat shelf has a single medical supply")))return;
            V->Expected=Under.Tiles[0].Kind;
            V->SampleCount=Peer.AvailableCare(V->Expected);
            V->Phase=785;Advance(203);return;
        }
        EndBench();return;
    }
    if(V->Phase==785)
    {
        const auto& Peer=S.Runners[2];
        if(!Peer.Visited.Contains(First+5)&&Elapsed<4.f)return;
        // Dressings go in rig pockets first, unlike the ordinary seat parcel.
        const auto Total=Peer.AvailableCare(V->Expected);
        if(!Test(Peer.Visited.Contains(First+5)&&Total==V->SampleCount+1&&
            !Visible(Run->Node(First+4))&&!Visible(Run->Node(First+5))&&
            S.Cache(First+5)->Shelf(false).Tiles.IsEmpty(),
            FString::Printf(TEXT("the second reach still collects the other parcel exactly once kind=%d start=%d now=%d bag=%d"),
                V->Expected,V->SampleCount,Total,Peer.BagPieces(V->Expected))))return;
        EndBench();return;
    }
    if(Stage==0)
    {
        if(Elapsed<.75f)return;
        if(!Test(S.bPractice&&Page==EFogPage::Field&&FogRoom::CheckMap(*Run)&&S.Runners.Num()>=4,
            FString::Printf(TEXT("repair room on live map %d with %d separate models"),S.MapId,FogRoom::Stocked(S.MapId))))return;
        for(auto& Peer:S.Runners)if(Peer.Id&&Peer.Pilot.IsValid()&&Peer.Body.IsValid())
        {
            Peer.Pilot->StopRace();Peer.Pilot->SetActorTickEnabled(false);
            Peer.NextPlan=1.e5f;
            Peer.Body->GetCharacterMovement()->DisableMovement();
            Peer.Body->AddActorWorldOffset({0,0,20000},false,nullptr,ETeleportType::TeleportPhysics);
        }
        const auto* Cap=Ch->GetCapsuleComponent();
        const double Half=Cap->GetScaledCapsuleHalfHeight();
        const auto Sweep=FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),Half);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(RepairSweep),false,Ch);
        auto Clear=[&](FVector A,FVector B)
        {
            const FVector Centre(0,0,Half+2);
            return !GetWorld()->SweepTestByChannel(At(A)+Centre,At(B)+Centre,FQuat::Identity,ECC_Pawn,Sweep,Query);
        };
        if(!Test(Clear({-205,-401,0},{-205,-153,0})&&Clear({245,135,0},{485,135,0})&&
            !Clear({-465,165,0},{-335,165,0})&&!Clear({-217,140,0},{-217,321,0}),
            TEXT("both doorways clear, barred window and worktop block the player")))return;
        const auto Way=Run->Path.To(At({-205,-406,0}),At({490,135,0}),false,false);
        if(!Test(!Way.IsEmpty()&&FVector::Dist2D(Way.Last(),At({490,135,0}))<=106.,
            TEXT("rival navigation connects both approaches")))return;
        if(!Test(CheckYard(false),TEXT("YARD seven absent cases clear from map and collision, four reachable outdoor goods")))return;
        const auto* Mount=S.Cache(First+2);
        if(!Test(Mount&&FogRoom::Width(Mount->RoomSlot)==4,TEXT("one long mount inside rack")))return;
        int Compatible=0;
        for(int Grade=1;Grade<=3;++Grade)for(int Sight=0;Sight<=2;++Sight)for(int Mod=0;Mod<=2;++Mod)
        {
            FFogSpec Equipped;Equipped.Sight=Sight;Equipped.Mod=Mod;
            Compatible+=int(FogRoom::Fit(Mount->RoomSlot,Kind(Primary,Grade),Equipped));
        }
        if(!Test(Compatible==27&&!FogRoom::Fit(Mount->RoomSlot,Kind(Pack,1),{})&&
            !FogRoom::Fit(S.Cache(First)->RoomSlot,Kind(Primary,1),{}),
            FString::Printf(TEXT("rack fits all %d of 27 rifle variants and rejects bags"),Compatible)))return;
        Place(At({-248,-522,0}),At({-148,-125,139}));Advance();return;
    }
    if(Stage<5&&!bObserved)
    {
        static const TCHAR* Views[]={TEXT("room-door"),TEXT("room-work"),TEXT("room-rack"),TEXT("room-seat")};
        MessageEnd=0;TakeFrame(Views[Stage-1]);bObserved=true;return;
    }
    if(Stage==1)
    {
        Place(At({-291,76,0}),At({-217,216,89}));Advance();return;
    }
    if(Stage==2)
    {
        Place(At({175,61,0}),At({-20,151,88}));Advance();return;
    }
    if(Stage==3)
    {
        Place(At({-27,-75,0}),At({129,-222,56}));Advance();return;
    }
    if(!S.MapId)
    {
        #include "FogStreetCheck.inl"
    }
    if(Stage==4)
    {
        Place(At({-220,372,0}),S.Cache(First)->Position);Advance();return;
    }
    if(Stage==5)
    {
        if(!Test(Run->Near(W)!=First,TEXT("cannot reach the worktop through the outside wall")))return;
        const auto* LowerSite=S.Cache(First+1);
        Place(FogRoom::StandAt(S.MapId,LowerSite->RoomSlot),Run->Node(First+1)->Inserts[0]->Bounds.Origin);
        Advance();return;
    }
    if(Stage==6)
    {
        const FVector Surface=Run->Node(First+1)->Inserts[0]->Bounds.Origin;
        if(!Test(GetWorld()->LineTraceTestByChannel(Ch->FieldEye(),Surface,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(RepairOccluded),false,Ch))&&Run->Near(W)!=First+1,
            TEXT("looking down at the worktop cannot select stock hidden on the lower shelf")))return;
        Advance(400);return;
    }
    if((Stage>=400&&Stage<410)||(Stage>=416&&Stage<=422))
    {
        #include "FogFreightCheck.inl"
    }
    if(Stage>=410&&Stage<=415)
    {
        #include "FogLockupCheck.inl"
    }
    const int I=Stage/10-1,Step=Stage%10;
    if(I>=FogRoom::Stocked(S.MapId))
    {
        if(Stage==(FogRoom::Stocked(S.MapId)+1)*10)
        {
            if(!Test(UniqueShelfSet(),FString::Printf(TEXT("count physical shelves and supplies before F6 serial=%d wave=%d t=%.2f"),
                S.NextSerial,S.SupplyWave,S.Elapsed)))return;
            // Leave one searched, stocked clinic and one looted bag in the same trip.
            for(int Id:{6,14})
            {
                auto* Record=S.Cache(Id);
                auto* Housing=Run->Node(Id);
                if(!Test(Record&&Housing&&!Record->StockPieces(false).IsEmpty(),TEXT("stocked before return")))return;
                if(Id==14)
                {
                    Record->Contents.Reset();Record->Equipment=0;Record->Extras.Reset();
                    Record->ExtraDetails.Reset();Record->Placement.Reset();
                }
                Record->bSearched=true;Record->Opening=1.f;
                Housing->SetOpening(1.f);Housing->ShowStock(*Record,false,true);
            }
            // Model a transfer of the consignment to an existing workshop cabinet.
            if(!Test(S.Cache(20)&&Run->Node(20)&&Run->Node(20)->Fixture==EFogFixture::Workshop&&
                Run->Node(10)&&Run->Node(10)->Fixture==(S.Line.Leg==1?EFogFixture::Freight:EFogFixture::Luggage),
                TEXT("initial delivery point and workshop before handover")))return;
            S.Line.CacheId=20;S.Line.Echo=S.Cache(20)->Position;
            V->CheckClock=float(S.NextSerial);
            V->Phase=781;
            V->Expected=Subtest;V->Sample=S.Cache(First)->Position;
            Tap(EKeys::F6);Advance();return;
        }
        if(Elapsed>3.f)Test(false,TEXT("F6 failed to leave the room"));
        return;
    }
    const int Id=First+(I+1)%FogRoom::Stocked(S.MapId); // leave the counter item in the bag
    auto* Bin=S.Cache(Id);
    auto* Stand=Run->Node(Id);
    if(!Test(Bin&&Stand&&Bin->RoomSlot>=0,TEXT("fixture remains addressable")))return;
    if(Step==0)
    {
        if(!Test(Visible(Stand),TEXT("stock visible at its actual location")))return;
        const FVector Face=FogRoom::StandAt(S.MapId,Bin->RoomSlot);
        const FVector Direction=(Face-Bin->Position).GetSafeNormal2D();
        const double Height=Bin->Position.Z-Face.Z;
        const auto Level=Height<32.?ERidgeStance::Prone:Height<89.?ERidgeStance::Low:ERidgeStance::Standing;
        if(!Test(Ch->SetPosture(Level,false),TEXT("clearance for actual inspection stance")))return;
        Place(Face+Direction*(Level==ERidgeStance::Prone?44.:24.),Stand->Inserts[0]->Bounds.Origin);Advance();return;
    }
    if(Step==1)
    {
        if(Elapsed<.67f)return;
        SetControlRotation((Stand->Inserts[0]->Bounds.Origin-Ch->FieldEye()).Rotation());Advance();return;
    }
    if(Step==2)
    {
        if(!Test(Move->IsMovingOnGround()&&Run->Near(W)==Id,
            FString::Printf(TEXT("aim at one exposed item slot=%d id=%d near=%d feet=%s at=%s view=%s"),
            Bin->RoomSlot,Id,Run->Near(W),*Ch->FootPoint().ToString(),*Stand->Inserts[0]->Bounds.Origin.ToString(),
            *Ch->AimHeading().ToString())))return;
        if(!Test(Ch->LinkProp&&Ch->LinkProp->IsVisible()&&Ch->LinkProp->GetStaticMesh()&&Ch->MagazineProp,
            TEXT("inspection retains a visible primary and magazine component")))return;
        const auto WeaponAt=Ch->LinkProp->GetComponentTransform();
        const auto RifleBox=Ch->LinkProp->GetStaticMesh()->GetBoundingBox();
        const auto LocalEye=WeaponAt.InverseTransformPosition(Ch->LastCam);
        const auto LocalRef=WeaponAt.InverseTransformPosition(Stand->Inserts[0]->Bounds.Origin);
        const bool Covered=FMath::LineBoxIntersection(RifleBox,LocalEye,LocalRef,LocalRef-LocalEye);
        const double Clearance=FMath::Min(Ch->LinkProp->Bounds.GetBox().Min.Z,Ch->MagazineProp->Bounds.GetBox().Min.Z)-Ch->FootPoint().Z;
        const bool Obstructed=GetWorld()->SweepTestByChannel(WeaponAt.GetLocation(),Ch->SignalPoint(),FQuat::Identity,
            ECC_Visibility,FCollisionShape::MakeSphere(2.f),FCollisionQueryParams(SCENE_QUERY_STAT(RepairCarry),false,Ch));
        if(Covered||Obstructed||Clearance<=0.)
        {
            UE_LOG(LogTemp,Display,TEXT("YARD VIEW local eye %s ray %s box %s"),*LocalEye.ToString(),*LocalRef.ToString(),*RifleBox.ToString());
            TakeFrame(TEXT("shelf-obstruction"));
        }
        if(!Test(!Covered&&!Obstructed&&Clearance>0.,
            FString::Printf(TEXT("ROOM_VIEW %d rifle clears pickup, furniture and floor close=%.3f Z=%.1f covered=%d hit=%d"),
                I,P.Crowded,Clearance,int(Covered),int(Obstructed))))return;
        MessageEnd=0;TakeFrame(FString::Printf(TEXT("room-view-%d"),I));Advance();return;
    }
    if(Step==3)
    {
        if(Id==First&&FParse::Param(FCommandLine::Get(),TEXT("RidgePickupReturn")))
        {
            if(!Test(Stand->ExposedItems.Num()==1&&Run->Prompt().Contains(TEXT("拾取")),TEXT("item prompt at workbench")))return;
            V->SampleCount=W.Layout.Num();Subtest=Stand->ExposedItems[0].Kind;
            Tap(EKeys::F);Advance(Stage+5);return;
        }
        Tap(EKeys::G);Advance();return;
    }
    if(Step==8)
    {
        if(!Test(Page==EFogPage::Field&&W.Activity==EFogActivity::None&&W.Layout.Num()==V->SampleCount+1&&
            Bin->StockCount(Subtest)==0&&!Visible(Stand)&&W.Layout.ContainsByPredicate([&](const FFogTile& T){return T.Kind==Subtest;}),
            TEXT("F takes exactly one exposed counter object with no transfer screen")))return;
        Advance((FogRoom::Stocked(S.MapId)+1)*10);return;
    }
    if(Step==4)
    {
        if(!Test(Page==EFogPage::Transfer&&SearchId==Id&&H->SearchBoard.Tiles.Num()==1&&
            H->SearchBoard.Width==FogRoom::Width(Bin->RoomSlot)&&
            H->SearchBoard.Capacity==2*H->SearchBoard.Width&&Visible(Stand),
            TEXT("G opens only the visible object and does not take it")))return;
        Subtest=H->SearchBoard.Tiles[0].Kind;V->SampleCount=W.Layout.Num();
        if(I<2)TakeFrame(FString::Printf(TEXT("room-grid-%d"),I));
        Advance();return;
    }
    if(Step==5)
    {
        // Manual drag retains the initial orientation. Automatic grid insert
        // can choose a vertical 2x4 before a horizontal 4x2 further down.
        const auto& Grid=H->Board;
        auto Candidate=H->SearchBoard.Tiles[0];
        for(Candidate.Cell=0;Candidate.Cell<Grid.Capacity&&!Grid.Fits(Candidate);++Candidate.Cell){}
        if(!Test(Candidate.Cell<Grid.Capacity,FString::Printf(TEXT("room article fits in available bag space kind=%d used=%d/%d"),
            Subtest,Grid.Used(),Grid.Capacity)))return;
        V->Expected=Candidate.Cell;
        if(!Test(Drag(ShelfCell(H->SearchBoard.Tiles[0].Cell),Cell(V->Expected)),TEXT("drag actual article into pack")))return;
        Advance();return;
    }
    if(Step==6)
    {
        const int Item=H->Board.At(V->Expected);
        if(!Test(Page==EFogPage::Transfer&&SearchId==Id&&H->SearchBoard.Tiles.IsEmpty()&&
            !Visible(Stand)&&W.Layout.Num()==V->SampleCount+1&&H->Board.Tiles.IsValidIndex(Item)&&
            H->Board.Tiles[Item].Kind==Subtest,TEXT("taking article clears the 3D shelf and adds one piece")))return;
        if(Id==First){Tap(EKeys::G);Advance((FogRoom::Stocked(S.MapId)+1)*10);return;}
        if(Id==YardStart||Id==CargoId||Id==ArmId+2){Tap(EKeys::G);Advance((I+2)*10);return;}
        if(!Test(Drag(Cell(V->Expected),ShelfCell(0)),TEXT("drag article from pack back to support")))return;
        Advance();return;
    }
    if(!Test(H->SearchBoard.Tiles.Num()==1&&H->SearchBoard.Tiles[0].Kind==Subtest&&
        H->Board.At(V->Expected)==INDEX_NONE&&Visible(Stand)&&W.Layout.Num()==V->SampleCount,
        FString::Printf(TEXT("deposit restores one model and returns the original pack count: shelf=%d world=%d visible=%d bag=%d prior=%d near=%d picked=%d k=%d dest=%d msg=%s"),
        H->SearchBoard.Tiles.Num(),Bin->Contents.Num()+Bin->Extras.Num(),int(Visible(Stand)),W.Layout.Num(),
        V->SampleCount,Run->Near(W),BagPick,Subtest,V->Expected,*Message)))return;
    Tap(EKeys::G);Advance((I+2)*10);return;
}
