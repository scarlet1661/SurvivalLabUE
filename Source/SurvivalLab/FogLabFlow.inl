// Supplemental run of LabB. Keep the original card, ledger, recording,
// save/resume and exit sequence. No free clearance or position warps.
    const bool LabFlow=Lab&&East&&FParse::Param(FCommandLine::Get(),TEXT("RidgeLabFlow"));
    auto CartRoute=[&](bool Open)
    {
        // A 120 x 80 cm cart fits inside this 148 cm turning square, including
        // every heading between the swept straight segments. Ignore people only.
        FCollisionQueryParams Q(SCENE_QUERY_STAT(LabTrolley),false,Runner());
        for(const auto& Person:S.Runners)if(Person.Body.IsValid())Q.AddIgnoredActor(Person.Body.Get());
        const FVector Stops[]={{-719,72,73},{0,0,73},{391,0,73},{750,-163,73},{2140,-163,73},{3100,165,73},
            {4630,165,73},{5500,0,73},{6190,-192,73},{8068,-192,73},{8068,2010,73},{8750,2010,73}};
        for(int I=1;I<int(UE_ARRAY_COUNT(Stops));++I)
        {
            FHitResult H;
            if(GetWorld()->SweepSingleByChannel(H,Stops[I-1],Stops[I],FQuat::Identity,ECC_Pawn,FCollisionShape::MakeBox(FVector(74,74,65)),Q))
            {
                if(!Open&&I==2&&(H.GetActor()==Run->LabDoors[0]||H.GetActor()==Run->LabDoors[1]))return true;
                UE_LOG(LogTemp,Error,TEXT("TROLLEY_BLOCK %d %s at %s"),I,*GetNameSafe(H.GetActor()),*H.ImpactPoint.ToString());
                return false;
            }
        }
        return Open;
    };
    // Approach the actual cabinet from the public aisle. The wall layout
    // moved both caches farther back than the pre-fit floor marks.
    auto ApproachLabFace=[&](int Id,int Next)
    {
        auto* Desk=Run->Node(Id);
        if(!Proof(Desk!=nullptr,Id==Fog::AccessDesk?TEXT("registration counter present"):TEXT("recorder cradle present")))return;
        Navigate(Run->Spot(Id)-Desk->GetActorForwardVector()*121.,Next);
    };
    if(LabFlow&&Stage>=710&&Stage<=727)
    {
        auto AimAt=[&](FVector P){SetControlRotation((P-Runner()->FieldEye()).Rotation());};
        if(Stage==710||Stage==712||Stage==714||Stage==720||Stage==724)
        {
            if(Walk())Advance();
            return;
        }
        if(Stage==711)
        {
            AimAt({-3630,1190,157});
            if(Elapsed<.5f||Frame(TEXT("work-01-lockers")))return;
            Navigate({-3145,1814,0},712);return;
        }
        if(Stage==713)
        {
            AimAt({-2910,1430,147});
            if(Elapsed<.5f||Frame(TEXT("work-02-clean")))return;
            Navigate({-1495,1164,0},714);return;
        }
        if(Stage==715)
        {
            AimAt({-1570,534,219});
            if(Elapsed<.5f||Frame(TEXT("work-03-queue")))return;
            if(!Proof(!S.bLabAdmit&&CartRoute(false)&&Run->Path.To(Here,Run->Spot(17),true,false).IsEmpty(),
                TEXT("locked 06 blocks both the swept cart and staff detours")))return;
            ApproachLabFace(Fog::AccessDesk,40);return;
        }
        if(Stage==721)
        {
            const FVector SideBay=FVector(6933,-1180,0)-Here;
            if(Elapsed>9){Proof(false,TEXT("cannot enter the observation alcove"));return;}
            if(SideBay.Size2D()>7.)
            {
                SetControlRotation(FRotator(0,SideBay.Rotation().Yaw,0));
                Forward=FMath::Clamp(SideBay.Size2D()/160.,.12, .4);return;
            }
            Forward=0;Advance();return;
        }
        if(Stage==722)
        {
            const FVector At=Run->Spot(17);
            AimAt(At+FVector(0,0,119));
            if(Elapsed<.7f||Frame(TEXT("work-04-observe")))return;
            const FVector A(6935,-1175,153),B(6770,-1175,153);
            FHitResult F,R;
            FCollisionQueryParams Q(SCENE_QUERY_STAT(LabPane),false,Runner());
            if(!Proof(GetWorld()->LineTraceSingleByChannel(F,A,B,ECC_Visibility,Q)&&
                GetWorld()->LineTraceSingleByChannel(R,B,A,ECC_Visibility,Q)&&F.GetActor()==R.GetActor()&&
                IsValid(F.GetActor())&&F.GetActor()->ActorHasTag(TEXT("LabDivider"))&&F.ImpactNormal.X>.99&&R.ImpactNormal.X<-.99&&
                FVector::Dist2D(Here,At)<180.&&Run->Near(W)!=17&&!S.Cache(17)->bSearched&&W.Count(7)==0,
                TEXT("same physical glass from either side blocks reach inside normal search radius")))return;
            Hotkey(EKeys::F);Advance();return;
        }
        if(Stage==723)
        {
            if(Elapsed<.5f)return;
            if(!Proof(Page==EFogPage::Field&&W.Activity==EFogActivity::None&&W.Count(7)==0&&
                !S.Cache(17)->bSearched&&S.Cache(17)->Contents.Contains(7),TEXT("F behind window gives no recorder or search")))return;
            Navigate({6933,-690,0},724);return;
        }
        if(Stage==725){ApproachLabFace(Fog::CoreCase,726);return;}
        if(Stage==726){if(Walk())Advance();return;}
        if(Stage==727)
        {
            AimAt({6878,-886,150});
            if(Elapsed<.54f||Frame(TEXT("work-05-inner")))return;
            Advance(51);return;
        }
    }
