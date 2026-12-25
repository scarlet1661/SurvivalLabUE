// Real character movement on isolated training surfaces. The same input
// programme runs twice, with an empty pack and with the practice weights.
if(Grid&&Stage<50)
{
    if(Stage==1)
    {
        if(Elapsed<.7f)return;
        auto* Bag=Ch->Pack();
        if(!Bag){Require(false,TEXT("no training pack"));EndBench();return;}
        const bool Weighted=FParse::Param(FCommandLine::Get(),TEXT("RidgeBallast"));
        if(Weighted&&!Bag->Change(ERidgeItem::Weight,3))
        {Require(false,TEXT("no space for 15 kg"));EndBench();return;}
        Require(Bag->Pieces(ERidgeItem::Weight)==(Weighted?3:0),TEXT("training load matches case"));
        auto* Slab=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
        if(!Slab){Require(false,TEXT("no practice surface"));EndBench();return;}
        for(int Index=0;Index<2;++Index)
        {
            const FRotator Tilt(Index?11.:0.,0,0);
            const FVector Origin(Index?6000.:0.,0,2600.);
            auto* Floor=GetWorld()->SpawnActor<AStaticMeshActor>(Origin-Tilt.RotateVector({0,0,20}),Tilt);
            if(!Floor){Require(false,TEXT("surface spawn failed"));EndBench();return;}
            auto* Surface=Floor->GetStaticMeshComponent();
            Surface->SetMobility(EComponentMobility::Movable);
            Surface->SetStaticMesh(Slab);
            Surface->SetWorldScale3D({42.,42.,.4});
            Surface->SetCollisionProfileName(TEXT("BlockAll"));
        }
        M->StopMovementImmediately();
        Ch->SetActorLocation({0,0,2692},false,nullptr,ETeleportType::TeleportPhysics);
        Subtest=0;Advance();return;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBootTurns")))
    {
        // Repeat the full transfer on a planar floor and on the solid
        // 11 degree grade. One observer changes sides, never the input.
        if(Stage==2||Stage==15)
        {
            if(Elapsed<.65f)return;
            Require(M->IsMovingOnGround()&&(Stage==2?FMath::Abs(Feet.Z-2600.)<4.:
                M->CurrentFloor.HitResult.ImpactNormal.X<-.18),TEXT("support plane ready"));
            Advance();return;
        }
        const int Phase=Stage>=16?Stage-16:Stage-3;
        const int View=Phase/4,Posture=Phase%4;
        const FVector Target=Feet+FVector(-28.*Ch->Pose.Prone,0,86.-30.*Ch->Pose.Crouch-63.*Ch->Pose.Prone);
        const FVector Observer=Target+(View==0?FVector(208,65,59):View==1?FVector(0,250,37):FVector(-220,60,65));
        if(Cam&&Cam!=Ch)Cam->SetActorLocationAndRotation(Observer,(Target-Observer).Rotation());
        if(Draw&&!bObserved&&Elapsed>1.08f)
        {
            TakeFrame(FString::Printf(TEXT("feet-%02d"),Stage));bObserved=true;
        }
        if(Elapsed<1.27f)return;
        if(Phase==11)
        {
            if(Stage<15)
            {
                Ch->SetActorLocation({6000,0,2693},false,nullptr,ETeleportType::TeleportPhysics);
                Advance(15);
            }
            else
            {
                if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBallast")))
                    Require(Ch->Pack()->Change(ERidgeItem::Weight,-3),TEXT("return practice load"));
                Advance(50);
            }
            return;
        }
        const ERidgeStance PoseNext=Posture==0?ERidgeStance::Low:Posture==1?ERidgeStance::Prone:ERidgeStance::Standing;
        Require(Ch->SetPosture(PoseNext,false),TEXT("stand crouch prone rise"));
        Advance();return;
    }
    auto Axes=[&](int Index,bool On)
    {
        static const int Axis[][2]={{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}};
        if(Axis[Index][0])Inject(Axis[Index][0]>0?EKeys::W:EKeys::S,On);
        if(Axis[Index][1])Inject(Axis[Index][1]>0?EKeys::D:EKeys::A,On);
    };
    if(Stage==2)
    {
        if(Elapsed<.68f)return;
        Require(M->IsMovingOnGround()&&FMath::Abs(Feet.Z-2600.)<4.,TEXT("on flat surface"));
        Down(EKeys::LeftControl);Axes(0,true);Advance();return;
    }
    if(Stage>=3&&Stage<=10)
    {
        if(Elapsed>=1.27f&&!bObserved){Axes(Stage-3,false);bObserved=true;}
        if(Elapsed>=2.f)
        {
            Require(Vel.Size2D()<1.,TEXT("full stop between directions"));
            if(Stage<10)Axes(Stage-2,true);
            else {Up(EKeys::LeftControl);Down(EKeys::W);}
            Advance();
        }
        return;
    }
    if(Stage==11)
    {
        if(Elapsed>1.22f){Up(EKeys::W);Down(EKeys::S);Advance();}
        return;
    }
    if(Stage==12)
    {
        if(Elapsed>1.2f&&!bObserved){Up(EKeys::S);bObserved=true;}
        if(Elapsed>2.f)Advance();
        return;
    }
    if(Stage==13||Stage==14)
    {
        const bool Running=Stage==14;
        const float T=FMath::SmoothStep(0.f,.66f,Elapsed-(Running?.81f:.28f));
        SetControlRotation(FRotator(0,180.*(Running?1.-T:T),0));
        if(Draw&&((!Running&&Elapsed>.28f&&Elapsed<1.24f)||(Running&&Elapsed>.78f&&Elapsed<1.74f)))
        {
            const int Sample=FMath::FloorToInt(Elapsed*10);
            if(Sample!=Subtest)
            {TakeFrame(FString::Printf(TEXT("pivot-%d-%02d"),Stage,Sample));Subtest=Sample;}
        }
        if(Running&&Elapsed>2.2f&&!bObserved){Up(EKeys::W);bObserved=true;}
        if(Elapsed>(Running?2.98f:1.75f))
        {
            Require(FMath::Abs(FRotator::NormalizeAxis(Ch->GetActorRotation().Yaw-(Running?0.:180.)))<3.,
                TEXT("complete 180 degree pivot"));
            if(!Running)Down(EKeys::W);
            else
            {
                M->StopMovementImmediately();
                Ch->SetActorLocation({6000,0,2693},false,nullptr,ETeleportType::TeleportPhysics);
            }
            Advance();
        }
        return;
    }
    if(Stage==15&&Elapsed>.74f)
    {
        Require(M->IsMovingOnGround()&&M->CurrentFloor.HitResult.ImpactNormal.X<-.18,TEXT("11 degree surface"));
        Down(EKeys::LeftControl);Down(EKeys::W);Advance();
    }
    else if(Stage==16&&Elapsed>1.66f){Up(EKeys::W);Down(EKeys::S);Advance();}
    else if(Stage==17)
    {
        if(Elapsed>1.75f&&!bObserved){Up(EKeys::S);Up(EKeys::LeftControl);bObserved=true;}
        if(Elapsed>2.56f)
        {
            Require(M->IsMovingOnGround()&&Vel.Size2D()<1.,TEXT("slope stop"));
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBallast")))
                Require(Ch->Pack()->Change(ERidgeItem::Weight,-3),TEXT("return practice load"));
            Advance(50);
        }
    }
    return;
}
