    // Pause the normal exchange at reproducible points for the external camera.
    // Live, uninterrupted hand/trade coverage stays in AmmoBench.
    case 330:case 331:case 332:case 333:case 334:case 335:case 336:case 337:
    case 338:case 339:case 340:case 341:case 342:case 343:case 344:case 345:
    {
        auto& Peer=S.Runners[1];
        auto* Body=Peer.Body.Get();
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Check(Body&&Body->LinkProp&&Lens,TEXT("magazine inspection rig")))return;
        auto Orbit=[&](FVector Point,FVector Offset)
        {
            const auto F=Body->LinkProp->GetComponentTransform();
            auto Eye=F.TransformVectorNoScale(Offset);
            Lens->SetActorLocationAndRotation(F.TransformPosition(Point)+Eye,(-Eye).Rotation());
        };
        auto Photo=[&](const TCHAR* Name)
        {
            TakeFrame(FString::Printf(TEXT("mount-%d-%s"),Subtest,Name));
        };
        if(Stage==330)
        {
            // This isolated rig is manually stepped. Stop its pilot from
            // starting a second reload when phase .55 opens the well.
            Peer.Pilot.Reset();
            Peer.bLoanMagazine=false;Peer.bMagazine=true;Peer.LoadedType=0;Peer.LoadedLayers=0;
            Peer.Charge=RifleSize;Peer.ActiveCapacity=RifleSize;
            Peer.Worn.PocketCells.Reset();Peer.Worn.Pouches.Reset();Peer.Worn.PocketLayers.Reset();
            if(!Check(Peer.Worn.PutPocket(Full)&&Run->PrepareSwap(Peer,0)&&
                Peer.MagPass.Was==Rifle(0)&&Peer.MagPass.Source==Full,TEXT("long to short swap uses two real items")))return;
            Orbit({8,0,-6},{-11,51,-34});
            Advance();return;
        }
        if(Elapsed<.18f)return;
        auto* Out=Body->MagazineProp.Get();
        auto* In=Body->HandMagazine.Get();
        const auto Well=Body->LinkProp->GetComponentTransform().TransformPosition(FRidgePose::MagazineHome());
        if(Stage%2)UE_LOG(LogTemp,Display,TEXT("SOCKET family=%d stage=%d phase=%.3f from=%d to=%d old=%s/%d new=%s/%d S=%s offset=%.3f"),
            Subtest,Stage,Body->Pose.ReloadPhase,Body->Pose.ExchangeOld,Body->Pose.ExchangeNew,
            *GetNameSafe(Out?Out->GetStaticMesh():nullptr),Out&&Out->IsVisible(),*GetNameSafe(In?In->GetStaticMesh():nullptr),In&&In->IsVisible(),
            In?*In->GetComponentScale().ToString():TEXT("none"),In?FVector::Dist(In->GetComponentLocation(),Well):-1.);
        auto Visible=[](const UStaticMeshComponent* Piece){return Piece&&Piece->IsVisible()&&Piece->GetStaticMesh();};
        auto Fits=[&](const UStaticMeshComponent* Piece,const TCHAR* Name)
        {
            return Visible(Piece)&&Piece->GetStaticMesh()->GetName()==Name&&
                Piece->GetComponentScale().Equals(FVector::OneVector,.001);
        };
        if(Stage==331)
        {
            if(!Check(Fits(Out,TEXT("SM_LongCase"))&&!Visible(In)&&Out->GetComponentLocation().Equals(Well,.08),
                TEXT("only one long magazine correctly seated at original scale")))return;
            Photo(TEXT("bottom"));
        }
        if(Stage==332||Stage==334||Stage==336||Stage==338||Stage==340)
        {
            const float Phases[]={.338f,.55f,.676f,.805f,.934f};
            if(!Check(Run->StepSwap(Peer,Phases[(Stage-332)/2]),TEXT("real exchange stage reached")))return;
            if(Stage==332||Stage==336)Orbit({7,0,-10},{-6,81,-18});
            if(Stage==334)Orbit({8,0,-1},{2,27,-40});
            if(Stage==338)Orbit({8,0,-3},{3,49,-23});
            if(Stage==340)Orbit({12,0,3},{5,145,12});
        }
        if(Stage==333)
        {
            if(!Check(Fits(Out,TEXT("SM_LongCase"))&&!Visible(In)&&FVector::Dist(Out->GetComponentLocation(),Well)>5.,
                      TEXT("outgoing magazine stays long outside the well")))return;
            Photo(TEXT("out"));
        }
        if(Stage==335)
        {
            if(!Check(!Peer.bMagazine&&(!Visible(Out)||FVector::Dist(Out->GetComponentLocation(),Well)>10.)&&
                      (!Visible(In)||FVector::Dist(In->GetComponentLocation(),Well)>10.),TEXT("empty socket, no phantom shell")))return;
            Photo(TEXT("open"));
        }
        if(Stage==337)
        {
            if(!Check(Fits(In,TEXT("SM_Magazine"))&&!Visible(Out)&&FVector::Dist(In->GetComponentLocation(),Well)>5.,
                      TEXT("incoming short magazine in hand at original scale")))return;
            Photo(TEXT("in"));
        }
        if(Stage==339)
        {
            if(!Check(Fits(In,TEXT("SM_Magazine"))&&!Visible(Out)&&In->GetComponentLocation().Equals(Well,.08),
                      TEXT("short magazine at the seat before hand releases")))return;
            Photo(TEXT("seat"));
        }
        if(Stage==341)
        {
            if(!Check(Fits(Out,TEXT("SM_Magazine"))&&!Visible(In)&&Out->GetComponentLocation().Equals(Well,.08)&&
                      Peer.MountedSupply(Primary)==Full&&Peer.Worn.Pouches.Contains(Rifle(0)),
                      TEXT("exactly one short magazine after release, long preserved in rig")))return;
            Photo(TEXT("short"));
        }
        if(Stage==342)
        {
            Body->Pose.ReloadPhase=-1;
            auto* Drop=GetWorld()->SpawnActor<AFogPoint>();
            if(!Check(Drop!=nullptr,TEXT("loose display actor spawned")))return;
            const auto Spot=Body->FootPoint()+FVector(155,0,1);
            Drop->SetActorLocation(Spot);Drop->SetLifeSpan(.85f);
            FFogCache Cache;
            Cache.Equipment=1<<Primary;
            Cache.Rating.Rank[Primary]=Subtest;
            const int32 SupplyIds[]={Rifle(0),Full,INDEX_NONE,Rifle(0)};
            for(int SupplyId:SupplyIds)
            {
                Cache.Rating.Details[Primary].Seated=SupplyId;
                Drop->ShowStock(Cache,true);
                if(!Check(Drop->Inserts.Num()==1&&Drop->ExposedItems.Num()==1,TEXT("one pickup for the entire assembly")))return;
                const auto* Gun=Drop->Inserts[0].Get();
                const auto& ShellChildren=Gun->GetAttachChildren();
                const auto* Shell=ShellChildren.Num()==1?Cast<UStaticMeshComponent>(ShellChildren[0]):nullptr;
                if(!Check(Gun->GetStaticMesh()==Body->LinkProp->GetStaticMesh()&&Gun->GetComponentScale().Equals(FVector::OneVector,.001)&&
                    (SupplyId<0?ShellChildren.Num()==0:Fits(Shell,SupplyId==Full?TEXT("SM_Magazine"):TEXT("SM_LongCase"))&&
                    Shell->GetRelativeLocation().Equals(FRidgePose::MagazineHome(),.01)&&Shell->GetCollisionEnabled()==ECollisionEnabled::NoCollision),
                    TEXT("loose mesh, full scale, no extra interactable")))return;
            }
            const auto V=FVector(12.,-54.,122.);
            Lens->SetActorLocationAndRotation(Spot+V,(-V).Rotation());
        }
        if(Stage==343)Photo(TEXT("floor"));
        if(Stage==344)Orbit({12,0,3},{5,742,12});
        if(Stage==345)
        {
            Photo(TEXT("far"));
            Advance(346);return;
        }
        Advance();return;
    }
    case 346:
    {
        if(Elapsed<.15f)return;
        auto* Lens=Cast<ACameraActor>(GetViewTarget());
        if(!Check(Lens!=nullptr,TEXT("inspection view intact")))return;
        SetViewTarget(Ch);Lens->Destroy();
        if(++Subtest<=3){Advance(320);return;}
        EndBench();return;
    }
