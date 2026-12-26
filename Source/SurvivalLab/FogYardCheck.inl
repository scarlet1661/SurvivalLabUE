#if WITH_EDITOR
// Trial-only mounts keep Fab source packages out of the public game and its cook.
if (FParse::Param(FCommandLine::Get(),TEXT("RidgeYardWalk")))
{
    auto& S=Run->R();
    const bool Upgraded=FParse::Param(FCommandLine::Get(),TEXT("RidgeYardFab"));
    const bool Sample=FParse::Param(FCommandLine::Get(),TEXT("RidgeYardSample"));
    const bool Bare=FParse::Param(FCommandLine::Get(),TEXT("RidgeYardBare"));
    const bool Survey=FParse::Param(FCommandLine::Get(),TEXT("RidgeYardMeasure"));
    auto Catalog=[](bool Prop,const FString& Name)
    {
        const FString Key=FString(Prop?TEXT("/Game/IndustryPropsPack6/Meshes/SM_"):TEXT("/Game/Meshes/SM_"))+Name;
        return LoadObject<UStaticMesh>(nullptr,*Key);
    };
    constexpr int Parcel=10;
    struct FYardRun
    {
        TWeakObjectPtr<ARidgeCharacter> Pawn;
        TWeakObjectPtr<UStaticMeshComponent> Leaves[2];
        FVector Closed[2]={},Last=FVector::ZeroVector;
        double Gap=0,Time=0,Travel=0,Longest=0;
        int Props=0,Kind=-1,Count=-1,Inside=-1;
        TArray<double> Times;
        bool Walking=false,Passed=false,Shut=false,Boarded=false;
    };
    static FYardRun Trial;
    auto* Bin=S.Cache(Parcel);
    auto& Person=Run->Player();
    const auto Feet=Ch->FootPoint();
    const bool Metrics=FParse::Param(FCommandLine::Get(),TEXT("RidgeYardTiming"));
    auto Photo=[&](const TCHAR* Name)
    {
        if (!Metrics)TakeFrame(Name);
        UE_LOG(LogTemp,Display,TEXT("YARD_SHOT %s feet=%s view=%s"),Name,*Feet.ToString(),*GetControlRotation().ToString());
    };
    auto Clear=[&](const FVector& A,const FVector& B)
    {
        const auto* Cap=Ch->GetCapsuleComponent();
        const double HH=Cap->GetScaledCapsuleHalfHeight();
        const FVector Rise(0,0,HH+2);
        return !GetWorld()->SweepTestByChannel(A+Rise,B+Rise,FQuat::Identity,ECC_Pawn,
            FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),HH),FCollisionQueryParams(SCENE_QUERY_STAT(YardWalk),false,Ch));
    };
    auto Mouth=[&](){return Clear({9665,1210,0},{9665,1700,0});};
    if (Stage==0)
    {
        if (Elapsed<.4f)return;
        if (!Test(V->bPractice&&S.bPractice&&S.MapId==0&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Yard"))&&
                  GetWorld()->GetNetMode()==NM_Standalone&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
                  TEXT("local yard comparison, no career slot")))return;
        if(!Test((int(Sample)+int(Bare)+int(Upgraded))<=1,TEXT("one yard comparison at a time")))return;
        if (Survey||Upgraded||Sample)
        {
            const FString Packs=FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir()/TEXT("FabTrial/FabInbox/FreePacks"));
            for (const FString Folder:{TEXT("Materials"),TEXT("Textures"),TEXT("Meshes"),TEXT("IndustryPropsPack6")})
            {
                const FString Source=Packs/(Folder==TEXT("IndustryPropsPack6")?TEXT("IndustryProps6"):TEXT("FactoryCollection"))/
                                     TEXT("Content")/Folder/TEXT("");
                auto& FS=IFileManager::Get();
                if (!Test(FS.DirectoryExists(*Source)&&!FS.DirectoryExists(*(FPaths::ProjectContentDir()/Folder)),
                          TEXT("separate unused mount ")+Folder))return;
                const FString Root=TEXT("/Game/")+Folder+TEXT("/");
                if (!Test(FPackageName::RegisterMountPoint(Root,Source).IsValid(),TEXT("temporary static library ")+Folder))return;
            }
        }
        if(Survey)
        {
            if (!Test(Run->Node(Fog::East)!=nullptr,TEXT("East terminus available")))return;
            UE_LOG(LogTemp,Display,TEXT("YARD_EXIT east=%s forward=%s"),*Run->Spot(Fog::East).ToString(),
                *Run->Node(Fog::East)->GetActorForwardVector().ToString());
            for (const auto& Case:S.Caches)if(Case.Position.X>3900)
                UE_LOG(LogTemp,Display,TEXT("YARD_CRATE id=%d room=%d p=%s searched=%d"),Case.Serial,Case.RoomSlot,*Case.Position.ToString(),Case.bSearched);
            for (bool Prop:{false,true})
            {
                TArray<FString> Names;
                const FString Query=Prop?TEXT("Rack01 Rack02 Pallet01 Barrel01 Barrel04 Box02 CartonBox03 Tarp01 WaterTank01 Hose01"):
                    TEXT("Container01_01 Container01_02 ContainerP4_01 ContainerEngine EngineWithContainer WaterContainer01 WaterContainer02 ConcreteWall FrontWall01 MetalWallPart_01 MetalWallPart_02 MetalWallPart_03 WallPart_01 Door_A_01 Door_A_02 Door_A_03 Door_A_04 Door_A_05 Door_A_06 Door_A_07 Door_A_08 GateDoor01 GateLeft02 GateRight02 MetalBeam01 MetalBeam02 MetalBeam03 MetalBeam04 MetalBeam05 MetalBeam12 MetalBeam17 MetalBeam18 RoofFrame01 RoofFrame02 ConcretePillar01 Column_02 Column_04 Platform_01 PlatformRailing_01 PlatformRailingSign_01");
                Query.ParseIntoArrayWS(Names);
                for (const FString& Name:Names)
                {
                    auto* Model=Catalog(Prop,Name);
                    if (!Test(IsValid(Model)&&Model->GetRenderData()&&Model->GetRenderData()->LODResources.Num()>0,TEXT("SM_")+Name))return;
                    auto* Body=Model->GetBodySetup();
                    const auto ExtentBounds=Model->GetBoundingBox();
                    UE_LOG(LogTemp,Display,TEXT("YARD_MESH %s %.1f %.1f %.1f center=%.1f,%.1f,%.1f tris=%u sections=%d simple=%d"),
                        *Name,ExtentBounds.GetSize().X,ExtentBounds.GetSize().Y,ExtentBounds.GetSize().Z,ExtentBounds.GetCenter().X,ExtentBounds.GetCenter().Y,ExtentBounds.GetCenter().Z,
                        Model->GetRenderData()->LODResources[0].GetNumTriangles(),Model->GetStaticMaterials().Num(),Body?Body->AggGeom.GetElementCount():-1);
                }
            }
            EndBench();return;
        }
        Trial=FYardRun{};
        Trial.Pawn=Ch;
        for (auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        if (!Test(Mouth()&&Clear({10200,1883,0},{10460,1883,0})&&!Clear({9380,1820,0},{9620,1820,0}),
                  TEXT("original shed has two real doors and a solid back wall")))return;
        // Move an existing physical case with its blocker into the same location in both passes.
        auto* Site=Run->Node(Parcel);
        if (!Test(Site&&Bin&&!Bin->bSearched&&!Run->MailAt(Parcel)&&Bin->ClaimedBy<0&&
                  Site->MoveCase(*Bin,{9582,1665,0},FQuat(FRotator(0,180,0)))&&Mouth(),
                  TEXT("one real untouched shipping case, aisle stays clear")))return;
        if (Upgraded||Sample)
        {
            if(Upgraded)
            {
                // Same two moving leaves and station timer. Only the east gate gets the cutaway
                // and the recessed boarding platform from our original station source.
                int Trim=0,Shutters=0;
                TArray<UStaticMeshComponent*> GateMeshes;
                Run->GetComponents(GateMeshes);
                for(auto* Part:GateMeshes)
                {
                    if(!Part->GetStaticMesh())continue;
                    const auto Offset=Part->GetComponentLocation()-Run->Spot(Fog::East);
                    if(FMath::Abs(Offset.Y)>180.||Offset.X<-.5||Offset.X>261.)continue;
                    const FString SourceName=Part->GetStaticMesh()->GetName();
                    const bool IsCoach=SourceName==TEXT("SM_ReturnCabin");
                    if(!IsCoach&&SourceName!=TEXT("SM_CabinLeaf"))continue;
                    const FString TrialName=IsCoach?TEXT("SM_ReturnCar"):TEXT("SM_RailLeaf");
                    const FString Key=TEXT("/Game/FoglineLocalFab/Yard/")+TrialName+TEXT(".")+TrialName;
                    auto* CoachPart=LoadObject<UStaticMesh>(nullptr,*Key);
                    if(!Test(CoachPart&&Part->SetStaticMesh(CoachPart)&&!Part->IsCollisionEnabled()&&
                        CoachPart->GetBoundingBox().Max.X<339.,TEXT("east platform keeps its own pivot and clears rail")))return;
                    if(IsCoach)++Trim;else ++Shutters;
                }
                if(!Test(Trim==1&&Shutters==2,TEXT("one east carriage and two independently animated leaves")))return;
            }
            auto Place=[&](bool Prop,const TCHAR* Key,FVector Mid,FRotator Facing=FRotator::ZeroRotator,
                           FVector Size=FVector::OneVector)->UStaticMeshComponent*
            {
                auto* Model=Catalog(Prop,Key);
                if (!Model||!Model->GetRenderData()||!Model->GetBodySetup()||
                    !Model->GetBodySetup()->AggGeom.GetElementCount())return nullptr;
                auto* Part=NewObject<UStaticMeshComponent>(Run,NAME_None,RF_Transient);
                Part->SetMobility(EComponentMobility::Movable);
                Part->SetGenerateOverlapEvents(false);
                Part->SetStaticMesh(Model);
                Part->SetCollisionProfileName(TEXT("BlockAllDynamic"));
                Part->SetWorldTransform(FTransform(Facing,Mid-Facing.RotateVector(Model->GetBoundingBox().GetCenter()*Size),Size));
                Part->RegisterComponent();
                if (!Part->GetStaticMesh()||!Part->IsCollisionEnabled()||!Part->Bounds.Origin.Equals(Mid,.25))return nullptr;
                ++Trial.Props;
                return Part;
            };
            if(Sample)
            {
                // Only the delivery stack is from the two locally licensed packs.
                // It stays outside the jambs and never doubles the shutter or its switch.
                if(!Test(Place(true,TEXT("Pallet01"),{10060,1403,7.3},{0,-4,0})&&
                         Place(true,TEXT("Barrel01"),{10027,1405,60.4},{0,27,0})&&
                         Place(true,TEXT("Barrel01"),{10089,1401,60.4},{0,-19,0})&&
                         Place(true,TEXT("WaterTank01"),{10262,1380,73.},{0,4,0})&&
                         Place(true,TEXT("Hose01"),{10247,1260,19.},{0,-18,0})&&
                         Place(true,TEXT("CartonBox03"),{9331,1393,32.3},{0,6,0})&&
                         Place(true,TEXT("Box02"),{9247,1256,47.2},{0,-7,0}),
                         TEXT("local delivery supplies tucked against shed, controls stay clear")))return;
                if(!Test(Trial.Props==7&&Mouth()&&Clear({9783,1190,0},{9783,1400,0})&&
                    Clear({10200,1883,0},{10460,1883,0}),TEXT("sample preserves control reach and both entries")))return;
            }
            else
            {
                // Rail-mounted leaves slide clear of the 190 cm opening. Cut steel sections
                // to length along their stock axis. Front supports sit behind the road marking.
                for(int Sign:{-1,1})
                {
                    const int LeafIndex=Sign>0;
                    auto* Leaf=Place(false,TEXT("GateDoor01"),{9665.+Sign*62.6,1456,124},FRotator(0,LeafIndex?180:0,0));
                    if (!Test(Leaf&&Place(false,TEXT("MetalBeam04"),{9665.+Sign*188.,1240.,146.},{0,90,0},{1,1,.365}),
                              TEXT("door guide and post installed")))return;
                    Trial.Leaves[LeafIndex]=Leaf;Trial.Closed[LeafIndex]=Leaf->GetComponentLocation();
                }
                if (!Test(Place(false,TEXT("MetalBeam04"),{9665,1240,309},{90,0,0},{1,1,.53})&&
                    Place(false,TEXT("MetalBeam04"),{9665,1456,269},{90,0,0},{.72,.82,.645})&&
                    Place(false,TEXT("MetalWallPart_01"),{9665,1413,335},{90,90,0})&&
                    Place(false,TEXT("MetalWallPart_01"),{9665,1288,335},{90,90,0})&&
                    Place(false,TEXT("ConcreteWall"),{9220,1456,100})&&
                    Place(true,TEXT("Pallet01"),{9220,1361,7.3})&&
                    Place(true,TEXT("Barrel01"),{9191,1354,60.4})&&
                    Place(true,TEXT("Barrel01"),{9249,1368,60.4})&&
                    Place(true,TEXT("WaterTank01"),{8940,1433,73.})&&
                    Place(true,TEXT("Hose01"),{8936,1318,19.})&&
                    Place(true,TEXT("Box02"),{10100,1370,47.2},{0,-3,0})&&
                    Place(true,TEXT("CartonBox03"),{10012,1597,32.3},{0,3,0})&&
                    Place(false,TEXT("PlatformRailing_01"),{4775,288,63.5},{0,90,0})&&
                    Place(false,TEXT("PlatformRailing_01"),{4775,-288,63.5},{0,-90,0}),
                    TEXT("shelter, loading bay, separated waiting area with measured parts")))return;
                if (!Test(!Mouth()&&Clear({10200,1883,0},{10460,1883,0})&&!Clear({9380,1820,0},{9620,1820,0}),
                          TEXT("closed leaf blocks entry, side exit and window unchanged")))return;
            }
        }
        if (!Test(Clear({4910,-920,0},{8080,-920,0})&&Clear({4910,920,0},{8080,920,0})&&
            !Clear({5270,0,0},{5720,0,0})&&!Clear({6700,-800,0},{6700,800,0})&&
            Clear({4290,0,0},{5010,0,0})&&Clear({9560,1040,0},{10500,1040,0})&&
            Clear({9665,1730,0},{10170,1730,0})&&!Clear({9760,1925,0},{9850,1925,0}),
            TEXT("E1 E2 lanes, dividing rail, hall, service counter and exit walkable as before")))return;
        int32 Porches=0;
        for(TObjectIterator<UStaticMeshComponent> It;It;++It)
            if(It->GetWorld()==GetWorld()&&It->IsRegistered()&&It->ComponentHasTag(TEXT("ParcelCanopy"))&&
               It->GetStaticMesh()&&!It->IsCollisionEnabled()&&
               It->GetComponentLocation().Equals(FVector(9665,1496.2,0),.1))++Porches;
        if(!Test(Porches==((Bare||Upgraded)?0:1),TEXT("one native canopy and no extra threshold blocker")))return;
        if(!Bare&&!Upgraded)
        {
            int32 Loads=0,Racks=0;
            for(TObjectIterator<UStaticMeshComponent> It;It;++It)
                if(It->GetWorld()==GetWorld()&&It->IsRegistered()&&It->ComponentHasTag(TEXT("ParcelFreight"))&&
                   It->GetStaticMesh()&&It->GetStaticMesh()->GetFName()==TEXT("SM_ParcelLoads")&&!It->IsCollisionEnabled()&&
                   It->GetComponentLocation().Equals(FVector(9665,1496.2,0),.1))++Loads;
            for(TObjectIterator<UBoxComponent> It;It;++It)
                if(It->GetWorld()==GetWorld()&&It->IsRegistered()&&It->ComponentHasTag(TEXT("ParcelLot"))&&
                   It->GetCollisionResponseToChannel(ECC_Pawn)==ECR_Block)++Racks;
            if(!Test(Loads==1&&Racks==4,TEXT("one freight group, four backed loads, no duplicate volumes")))return;
            for(const double X:{9953.,10092.})
                if(!Test(!Clear({X,1220,0},{X,1382,0})&&!Clear({X,1710,0},{X,1610,0}),
                       TEXT("solid bay and covered pile at each occupied pallet")))return;
            if(!Test(Clear({9410,1140,0},{10214,1140,0})&&Clear({9580,1200,0},{9770,1200,0})&&
                     Clear({9665,1700,0},{10200,1700,0})&&Clear({10200,1700,0},{10200,1883,0})&&
                     Clear({10200,1883,0},{10460,1883,0}),TEXT("main aisle, turn and side doorway unblocked by freight")))return;
        }
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation({4700.,950.,92.},false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-3.,0.,0.));
        Advance();return;
    }
    if((Trial.Pawn.Get()!=Ch||!Bin||Elapsed>=30.f)&&!Test(false,FString::Printf(TEXT("yard stage %d near %d feet %s"),Stage,Run->Near(Person),*Feet.ToString())))return;
    if(Upgraded)
    {
        const bool CloseToSill=FMath::Abs(Feet.X-9665.)<152 && Feet.Y>1100 && Feet.Y<1800;
        Trial.Gap=FMath::FInterpConstantTo(Trial.Gap,CloseToSill?112.:0.,1./30.,132.);
        for(int I=0;I<2;++I)
        {
            if(!Trial.Leaves[I].IsValid()){Test(false,TEXT("lost trial door"));return;}
            Trial.Leaves[I]->SetWorldLocation(Trial.Closed[I]+FVector(I?Trial.Gap:-Trial.Gap,0,0));
        }
    }
    const double Now=FPlatformTime::Seconds();
    if(Trial.Walking)
    {
        const double Step=FVector::Dist2D(Feet,Trial.Last);
        Trial.Longest=FMath::Max(Step,Trial.Longest);
        Trial.Travel+=Step;
        Trial.Times.Add((Now-Trial.Time)*1000.);
    }
    Trial.Time=Now;Trial.Last=Feet;
    auto Walk=[&](double X,double Y)
    {
        FVector Towards=FVector(X,Y,Feet.Z)-Feet;
        if(Towards.Size2D()<14.)return true;
        SetControlRotation(FRotator(-4.,Towards.Rotation().Yaw,0.));
        Ch->AddMovementInput(Towards.GetSafeNormal2D(),float(FMath::Clamp(Towards.Size2D()/60.,.27,1.)));
        return false;
    };
    auto PoseHere=[&](double PitchAngle,double Heading,double Wait,const TCHAR* Name)
    {
        SetControlRotation({PitchAngle,Heading,0});
        if(Elapsed<Wait)return false;
        Photo(Name);Advance();return true;
    };
    if(!bObserved)
    {
        UE_LOG(LogTemp,Display,TEXT("YARD_LEG %d feet=%s near=%d"),Stage,*Feet.ToString(),Run->Near(Person));
        bObserved=true;
    }
    switch(Stage)
    {
    case 1:
        if(PoseHere(-3.,0.,1.6,TEXT("01-east-lane")))Trial.Walking=true;
        break;
    case 2:if(Walk(8070,930))Advance();break;
    case 3:if(Walk(8790,1020))Advance();break;
    case 4:PoseHere(-3.,24.,.56,TEXT("02-loading"));break;
    case 5:if(Walk(9665,1020))Advance();break;
    case 6:PoseHere(-2.,90.,.63,TEXT("03-shut"));break;
    case 7:if(Walk(9665,1240))Advance();break;
    case 8:
        SetControlRotation({-4.,90.,0});
        if(Elapsed<1.)return;
        if(!Test(Mouth()&&(!Upgraded||Trial.Gap>=111.9),TEXT("full player sweep crosses the open sill")))return;
        Photo(TEXT("04-open"));Advance();break;
    case 9:if(Walk(9665,1655))Advance();break;
    case 10:
    {
        const auto Look=(Bin->Position+FVector(0,0,53)-Ch->GetPawnViewLocation()).Rotation();
        SetControlRotation(Look);
        if(Elapsed<.7f)return;
        if(!Test(Run->Near(Person)==Parcel&&Feet.Y>1600&&Ch->GetCharacterMovement()->IsMovingOnGround(),
            TEXT("walked into shed and faced the real container")))return;
        Photo(TEXT("05-case"));Advance();break;
    }
    case 11:if(Elapsed>.3f){Tap(EKeys::F);Advance();}break;
    case 12:
    {
        if(Elapsed<.4f||(!Bin->bSearched&&Elapsed<12.f))return;
        if(!Test(Page==EFogPage::Transfer&&Bin->bSearched&&SearchId==Parcel,TEXT("F opened and searched the correct crate")))return;
        const auto List=Bin->SearchList(Bin->SeenShelf(Run->MailAt(Parcel)));
        const int At=List.IndexOfByPredicate([](const FFogTile& T){return T.Kind>=0&&T.Kind<Fog::Slots;});
        if(!Test(At!=INDEX_NONE,TEXT("crate has a loose item")))return;
        Trial.Kind=List[At].Kind;Trial.Count=Bin->StockCount(Trial.Kind);Trial.Inside=Person.Count(Trial.Kind);
        PickRow(Trial.Kind);SearchPick=At;
        Photo(TEXT("06-search"));Advance();break;
    }
    case 13:
        if(Elapsed<.4f)return;
        Tap(EKeys::Enter);Advance(30);break;
    case 30:
        if(Elapsed<.23f)return;
        if(!Test(Bin->StockCount(Trial.Kind)==Trial.Count-1&&Person.Count(Trial.Kind)==Trial.Inside+1,
                 FString::Printf(TEXT("take kind %d case %d to %d and bag %d to %d"),Trial.Kind,Trial.Count,
                     Bin->StockCount(Trial.Kind),Trial.Inside,Person.Count(Trial.Kind))))return;
        Tap(EKeys::G);Advance(14);break;
    case 14:
        if(Elapsed<.25f)return;
        if(Page!=EFogPage::Field){Test(false,TEXT("field control not restored after leaving crate"));return;}
        if(Walk(9665,1710))Advance();
        break;
    case 15:if(Walk(10180,1710))Advance();break;
    case 16:
        if(Elapsed<1.05f)return;
        if(!Test((!Upgraded||(!Mouth()&&Trial.Gap==0))&&Clear({10200,1883,0},{10460,1883,0}),TEXT("door closed safely behind visitor with side passage available")))return;
        Trial.Shut=true;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeYardInterior")))Advance(48);
        else Advance();
        break;
    case 48:
        SetControlRotation({-1.,-158.,0});
        if(Elapsed<1.)return;
        Photo(TEXT("06-return"));Advance(17);break;
    case 17:if(Walk(10180,1883))Advance();break;
    case 18:PoseHere(-4.,0.,.42,TEXT("07-service"));break;
    case 19:if(Walk(10460,1883)){Trial.Passed=true;Advance();}break;
    case 20:if(Walk(10460,1010))Advance();break;
    case 21:if(Walk(8030,968))Advance();break;
    case 22:if(Walk(4310,950))Advance();break;
    case 23:if(Walk(4310,0))Advance();break;
    case 24:PoseHere(-3.,0.,.75,TEXT("08-boarding"));break;
    case 25:if(Walk(4970,0))Advance();break;
    case 26:
        SetControlRotation({-4.,0.,0});
        if(Elapsed<.47f)return;
        if(!Test(Run->Near(Person)==Fog::East&&Run->Open(Fog::East,Person),TEXT("arrived in the correct boarding zone")))return;
        Tap(EKeys::F);Advance();break;
    case 27:
        if(!Trial.Boarded&&Person.Exit==Fog::East&&Person.Waiting>Run->GateTime(Fog::East)*.87f)
        {Trial.Boarded=true;Photo(TEXT("09-depart"));}
        if(!S.bEnded&&Elapsed<12.f)return;
        Trial.Walking=false;
        if(!Test(Trial.Shut&&Trial.Passed&&Trial.Boarded&&Trial.Travel>12000.&&Trial.Longest<40.&&
            S.bEnded&&Person.Outcome==EFogOutcome::Evacuated&&S.ExitUsed==Fog::East&&Page==EFogPage::Resolve&&
            V->Ledger.Revision==0&&Trial.Times.Num()>600,TEXT("continuous return on foot, full east wait, practice settlement")))return;
        Trial.Times.Sort();
        {
            const int N=Trial.Times.Num();
            const auto CVar=[](const TCHAR* Name){auto* C=IConsoleManager::Get().FindConsoleVariable(Name);return C?C->GetInt():-1;};
            const auto Slow=Trial.Times.FilterByPredicate([](double Ms){return Ms>33.33;});
            UE_LOG(LogTemp,Display,TEXT("YARD_PROFILE sample=%d porch=%d GI=%d AA=%d PoolMB=%d scaling=%d DF=%d Nanite=%d slow=%d"),
                Sample,!Bare&&!Upgraded,CVar(TEXT("r.DynamicGlobalIlluminationMethod")),CVar(TEXT("r.AntiAliasingMethod")),
                CVar(TEXT("r.Streaming.PoolSize")),CVar(TEXT("r.ScreenPercentage")),CVar(TEXT("r.GenerateMeshDistanceFields")),
                CVar(TEXT("r.Nanite.ProjectEnabled")),Slow.Num());
            double Sum=0.;
            for(double FrameMs:Trial.Times)Sum+=FrameMs;
            UE_LOG(LogTemp,Display,TEXT("YARD_DONE fab=%d parts=%d distance_cm=%.1f peakstep=%.1f item=%d frames=%d mean_ms=%.3f p50=%.3f p95=%.3f peak=%.3f"),
                Upgraded,Trial.Props,Trial.Travel,Trial.Longest,Trial.Kind,N,Sum/N,Trial.Times[N/2],Trial.Times[N*95/100],Trial.Times.Last());
        }
        Advance();break;
    case 28:if(Run->ReportAge()>.55f){Photo(TEXT("10-home"));Advance();}break;
    case 29:if(Elapsed>.45f)EndBench();break;
    default:Test(false,TEXT("unexpected yard stage"));break;
    }
    return;
}
#endif
