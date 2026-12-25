// Test-only route, on the shipped district collision and the local player's real kit.
// The expected plane comes from the district profile, independently checked against
// traces down the centre of all twenty individual treads, never from the leg solver.
if(Option==TEXT("HallB")&&FParse::Param(FCommandLine::Get(),TEXT("RidgeHallSteps")))
{
    auto* Ch=Runner();
    auto* Body=Ch->GetMesh();
    auto* Travel=Ch->GetCharacterMovement();
    const bool Draw=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const bool Weighted=FParse::Param(FCommandLine::Get(),TEXT("RidgeBallast"));
    const bool Reverse=FParse::Param(FCommandLine::Get(),TEXT("RidgeUphillRest"));
    const double Lane=FParse::Param(FCommandLine::Get(),TEXT("RidgeSideLane"))?(Reverse?-181.:181.):0.;
    if(Stage==0)
    {
        if(Elapsed<.62f)return;
        if(!Proof(S.MapId==Fog::Hall&&Page==EFogPage::Field,TEXT("in hall with kit")))return;
        FCollisionQueryParams Args(SCENE_QUERY_STAT(HallStairSamples),false,Ch);
        double Worst=0.;
        for(int J=0;J<20;++J)
        {
            FVector P(2519+J*38,Lane,-16*(J+1));
            FHitResult Hit;
            if(!Proof(GetWorld()->LineTraceSingleByChannel(Hit,P+FVector(0,0,24),P-FVector(0,0,24),ECC_Visibility,Args),
                TEXT("solid hall step")))return;
            Worst=FMath::Max(Worst,FMath::Abs(Hit.ImpactPoint.Z-Fog::FStreet::Floor(P)));
        }
        UE_LOG(LogTemp,Display,TEXT("HALL_SURFACE_ERROR %.2f"),Worst);
        if(!Proof(Worst<1.,TEXT("treads agree with district profile")))return;
        if(Weighted)
        {
            if(!Proof(Ch->Pack()!=nullptr,TEXT("field pack")))return;
            const float Before=Ch->Pack()->Kg();
            for(int K:{FogStore::PlateKind(3),FogStore::Regulator,FogStore::Optics})
                while(Ch->Pack()->Kg()<Before+15.f&&Run->FitsExtra(W,K))
                {
                    W.Spares.Add(K);Run->ApplyCargo(W);
                }
            UE_LOG(LogTemp,Display,TEXT("HALL_LOAD %.2f + %.2f kg"),Ch->FieldMass,Ch->Pack()->Kg());
            if(!Proof(Ch->Pack()->Kg()>Before+5.f,TEXT("filled field pack")))return;
        }
        Ch->SetActorLocation({2325,Lane,94},false,nullptr,ETeleportType::TeleportPhysics);
        Travel->StopMovementImmediately();
        SetControlRotation(FRotator::ZeroRotator);
        Held.Add(EKeys::LeftControl);Forward=Side=0;
        if(Draw)
        {
            bAutoManageActiveCameraTarget=false;
            auto* Observe=GetWorld()->SpawnActor<ACameraActor>();
            Observe->GetCameraComponent()->SetFieldOfView(78.f);
            SetViewTarget(Observe);
            Ch->View=ERidgeCamera::Front;
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
        }
        StrideData=TEXT("t,stage,x,y,z,yaw,v,stance,eye,head,pelvis,air,load,plantL,plantR,meshL,meshR,kneeL,kneeR,cuffL,cuffR,axL,azL,axR,azR,rollL,rollR,innerL,innerR\n");
        Advance(500);return;
    }
    if(Stage<500)return;
    if(Stage==501&&Elapsed>.6f&&Elapsed<.65f)
        UE_LOG(LogTemp,Display,TEXT("HALL_START x=%.1f y=%.1f z=%.1f speed=%.1f load=%.2f"),Here.X,Here.Y,Here.Z,Ch->GetVelocity().Size2D(),Ch->Pose.GearLoad);
    if(Draw&&GetViewTarget()!=Ch&&GetViewTarget())
    {
        const double Turn=Reverse&&Stage>=502&&Stage<=505?-1.:1.;
        const auto Look=Here+FVector(-35.*Ch->Pose.Prone*Turn,0,88.-29.*Ch->Pose.Crouch-58.*Ch->Pose.Prone);
        const double Vantage=Lane<0.?1.:-1.;
        const auto Eye=Look+(Stage==503?FVector(-186*Turn,125*Vantage,49):Stage==504?FVector(48*Turn,195*Vantage,68):FVector(10,192*Vantage,20));
        GetViewTarget()->SetActorLocationAndRotation(Eye,(Look-Eye).Rotation());
    }
    TArray<FVector3f> Skin;
    if(!RidgeArticulation::ReadSurface(Body,Skin)){Proof(false,TEXT("read real boot skin"));return;}
    const auto& Points=Body->GetSkeletalMeshAsset()->GetResourceForRendering()->LODRenderData[0].StaticVertexBuffers.PositionVertexBuffer;
    const auto& ToWorld=Body->GetComponentTransform();
    double Sole[2]={1.e6,1.e6},Knee[2]={1.e6,1.e6};
    for(int32 J=0;J<Skin.Num();++J)
    {
        const auto Bind=Points.VertexPosition(J);
        const bool Pad=Bind.Z>46.f&&Bind.Z<61.f;
        if(!Pad&&Bind.Z>18.f)continue;
        const FVector P=ToWorld.TransformPosition(FVector(Skin[J]));
        auto& Lowest=(Pad?Knee:Sole)[Bind.Y>0.f?1:0];
        Lowest=FMath::Min(Lowest,P.Z-Fog::FStreet::Floor(P));
    }
    auto Joint=[&](const TCHAR* Key){return Body->GetSocketLocation(FName(Key));};
    StrideData+=FString::Printf(TEXT("%.5f,%d,%.3f,%.3f,%.3f,%.3f,%.3f,%d,%.3f,%.3f,%.3f,%d,%.3f,%d,%d,%.3f,%.3f,%.3f,%.3f"),
        Overall,Stage,Here.X,Here.Y,Here.Z,Ch->GetActorRotation().Yaw,Ch->GetVelocity().Size2D(),int(Ch->Stance),
        Ch->FieldEye().Z,Joint(TEXT("Head")).Z,Joint(TEXT("Pelvis")).Z,int(Travel->IsFalling()),Ch->Pose.GearLoad,
        int(Ch->Contact[0].bPlanted),int(Ch->Contact[1].bPlanted),Sole[0],Sole[1],Knee[0],Knee[1]);
    double Cuff[2],Pitch[2],Splay[2];
    FVector Foot[2];
    for(int J=0;J<2;++J)
    {
        const FName Name(J?TEXT("Foot_R"):TEXT("Foot_L"));
        const auto& Ref=Body->GetSkeletalMeshAsset()->GetRefSkeleton();
        const int Index=Body->GetBoneIndex(Name);
        auto Bind=Ref.GetRefBonePose()[Index];
        for(int B=Ref.GetParentIndex(Index);B>=0;B=Ref.GetParentIndex(B))Bind*=Ref.GetRefBonePose()[B];
        auto Socket=Body->GetSocketTransform(Name);
        Foot[J]=Socket.GetLocation();
        const FVector Calf=(Joint(J?TEXT("Shin_R"):TEXT("Shin_L"))-Foot[J]).GetSafeNormal();
        const FQuat Rotation=Socket.GetRotation()*Bind.GetRotation().Inverse();
        Cuff[J]=FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Calf|Rotation.GetUpVector(),-1.,1.)));
        Pitch[J]=Rotation.GetForwardVector().Rotation().Pitch;
        Splay[J]=(J?1.:-1.)*(Rotation.GetForwardVector()|Ch->GetActorRightVector());
    }
    StrideData+=FString::Printf(TEXT(",%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f,%.3f\n"),
        Cuff[0],Cuff[1],Foot[0].X,Foot[0].Z,Foot[1].X,Foot[1].Z,Pitch[0],Pitch[1],Splay[0],Splay[1]);
    if(Stage==500&&Elapsed>.65f)
    {
        Inject(EKeys::W,true);Advance();
    }
    else if(Stage==501&&Here.X>=2874.)
    {
        if(Reverse)SetControlRotation(FRotator(0,180,0));
        Inject(EKeys::W,false);Advance();
    }
    else if(Stage>=502&&Stage<=505)
    {
        if(Elapsed>1.15f&&Draw&&!bObserved)Frame(*FString::Printf(TEXT("hall-%d"),Stage));
        if(Elapsed>1.38f)
        {
            if(Stage==505)
            {
                if(Reverse){SetControlRotation(FRotator::ZeroRotator);Advance(510);}
                else {Inject(EKeys::W,true);Advance();}
                return;
            }
            const ERidgeStance Desired=Stage==502?ERidgeStance::Low:Stage==503?ERidgeStance::Prone:ERidgeStance::Standing;
            if(Proof(Ch->SetPosture(Desired,false),TEXT("posture on middle tread")))Advance();
        }
    }
    else if(Stage==510&&Elapsed>1.f){Inject(EKeys::W,true);Advance(506);}
    else if(Stage==506&&Here.X>3390.)
    {
        Inject(EKeys::W,false);SetControlRotation(FRotator(0,180,0));Advance();
    }
    else if(Stage==507&&Elapsed>.97f)
    {
        if(!Proof(Here.Z< -312.,TEXT("on B1 landing")))return;
        Inject(EKeys::W,true);Advance();
    }
    else if(Stage==508&&Here.X<2370.)
    {
        Inject(EKeys::W,false);Advance();
    }
    else if(Stage==509&&Elapsed>.69f)
    {
        if(!Proof(Here.Z> -2.,TEXT("back at upper landing on foot")))return;
        FString Group;
        if(!FParse::Value(FCommandLine::Get(),TEXT("RidgeProofGroup="),Group)||Group.IsEmpty()){Proof(false,TEXT("missing group"));return;}
        for(TCHAR C:Group)if(!FChar::IsAlnum(C)){Proof(false,TEXT("unsafe group"));return;}
        const auto Folder=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/Group.Left(48);
        IFileManager::Get().MakeDirectory(*Folder,true);
        Require(FFileHelper::SaveStringToFile(StrideData,*(Folder/TEXT("hall.csv")),FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM),
            TEXT("saved hall mesh heights, ankle bends and eye trajectory"));
        EndBench();
    }
    if(Elapsed>22.f)
    {
        UE_LOG(LogTemp,Error,TEXT("HALL_STOP %d %s"),Stage,*Here.ToCompactString());
        Proof(false,TEXT("hall foot exercise timed out"));
    }
    return;
}
