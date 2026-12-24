// Included by FogBench in non-shipping builds. Fixed cameras are independent of
// the marker overlay. A rear inspection can deliberately be outside play space.
int32 SurveyMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeExitSurvey="),SurveyMap))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.69f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Map02"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&SurveyMap>=0&&SurveyMap<Fog::FieldCount&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("fresh isolated offscreen exit survey")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=SurveyMap;
        if(V->Shift==EFogShift::Live)V->CycleShift();
        if(V->Shift==EFogShift::Night)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    if(Stage==0)
    {
        if(Elapsed<.4f)return;
        if(!Guard(S.MapId==SurveyMap&&S.bPractice&&!S.bEnded,TEXT("selected field live in rehearsal")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        auto* Camera=GetWorld()->SpawnActor<ACameraActor>();
        if(!Guard(Camera!=nullptr,TEXT("independent observation camera")))return;
        Camera->GetCameraComponent()->bConstrainAspectRatio=false;
        Camera->GetCameraComponent()->SetFieldOfView(82.f);
        Ch->View=ERidgeCamera::Follow;
        SetViewTarget(Camera);
        if(auto* Hud=GetHUD())Hud->bShowHUD=false;
        Advance();return;
    }
    const int32 Index=(Stage-1)/2;
    const int32 Regular=S.City()?8:20;
    if(Index>=Regular+(S.City()?0:2))
    {
        if(Elapsed>.5f)EndBench();
        return;
    }
    const int32 Gate=Index<Regular?Fog::West+Index/4:Fog::Train+Index-Regular;
    const int32 Look=Index<Regular?Index%4:4;
    const bool Inside=S.MapId==Fog::Lab;
    const FVector Centre=Run->Spot(Gate);
    const FVector Out=Gate==Fog::West?-FVector::ForwardVector:Gate==Fog::North?-FVector::RightVector:
        Gate==Fog::Train?FVector::RightVector:FVector::ForwardVector;
    const FVector Lateral(-Out.Y,Out.X,0.);
    auto Site=[&](double Ahead,double Across,double Height)
    {
        return Centre+Out*Ahead+Lateral*Across+FVector(0,0,Height);
    };
    FVector Eye=Site(-610,0,160),Aim=Site(0,0,135);
    if(Look==1)Eye=Inside?Site(322,0,178):Site(710,0,467);
    if(Look==2)Eye=Site(-288,Gate==Fog::Air?480:336,172);
    if(SurveyMap==Fog::Tiger&&Gate==Fog::West&&Look==2)Eye=Site(-200,190,164);
    if(Look==3){Eye=Inside?Site(-180,0,346):Site(-1060,315,1590);Aim=Site(200,0,0);}
    if(Look==3&&SurveyMap==0&&Gate==Fog::East){Eye=Site(-1610,0,2140);Aim=Site(300,0,0);}
    if(Look==4){Eye=Gate==Fog::Air?Site(-510,103,195):Site(-806,-358,191);Aim=Gate==Fog::Air?Site(0,0,714):Site(475,0,142);}
    if(Stage%2)
    {
        auto* Camera=Cast<ACameraActor>(GetViewTarget());
        if(!Guard(Camera&&Run->Node(Gate),TEXT("observer and actual exit actor")))return;
        if(Look==4)
        {
            // Visual inspection of the vehicle during a dwell, not a mission result.
            if(Gate==Fog::Train)S.TrainAt=S.Elapsed;
            else S.AirAt=S.Elapsed;
        }
        if(Look==0)
        {
            FCollisionQueryParams Params(SCENE_QUERY_STAT(ExitWalk),false,Ch);
            const auto Capsule=FCollisionShape::MakeCapsule(34.f,90.f);
            auto Sweep=[&](double A,double B,double Offset)
            {
                FHitResult Hit;
                const bool Wall=GetWorld()->SweepSingleByChannel(Hit,Site(A,Offset,92),Site(B,Offset,92),
                    FQuat::Identity,ECC_Pawn,Capsule,Params);
                return Wall?FMath::RoundToInt(Hit.Distance):-1;
            };
            if(SurveyMap==0&&Gate==Fog::East)
            {
                // At both E1/E2 openings walk across, then face the rear of 02.
                const bool Passages=Sweep(-380,850,-920)<0&&Sweep(-380,850,920)<0;
                const bool Behind=!GetWorld()->SweepTestByChannel(Site(850,-920,92),Site(850,920,92),
                    FQuat::Identity,ECC_Pawn,Capsule,Params);
                UE_LOG(LogTemp,Display,TEXT("EXIT_EAST_BYPASS %d %d"),int(Passages),int(Behind));
            }
            // -1 = clear segment. Record hit distance in cm rather than inferring
            // navigability from a doorway mesh. Probe the far floor independently.
            int Floor=0;
            for(int I=0;I<5;++I)
            {
                const double A=I*180;
                FHitResult Hit;
                if(GetWorld()->LineTraceSingleByChannel(Hit,Site(A,0,38),Site(A,0,-55),ECC_Pawn,Params)&&
                    Hit.ImpactNormal.Z>.7f&&!GetWorld()->OverlapBlockingTestByChannel(Site(A,0,92),
                    FQuat::Identity,ECC_Pawn,Capsule,Params))Floor|=1<<I;
            }
            UE_LOG(LogTemp,Display,TEXT("EXIT_WALK %d %d %.0f %.0f %.0f %d %d %d %d %d %d %s"),
                SurveyMap,Gate,Centre.X,Centre.Y,Centre.Z,Sweep(-380,0,0),Sweep(0,900,0),
                Sweep(-380,900,-440),Sweep(-380,900,440),Sweep(450,780,0),Floor,*Run->PlaceName(Gate));
        }
        Camera->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
        Advance();return;
    }
    if(Elapsed<(Look==4?.82f:.41f))return;
    if(!Guard(PlayerCameraManager&&PlayerCameraManager->GetCameraLocation().Equals(Eye,2)&&
        PlayerCameraManager->GetCameraRotation().Vector().Dot((Aim-Eye).GetSafeNormal())>.998,
        TEXT("observed position and aim match the surveyed camera")))return;
    UE_LOG(LogTemp,Display,TEXT("EXIT_VIEW %d %d %d %.0f %.0f %.0f %.0f %.0f %.0f"),
        SurveyMap,Gate,Look,Eye.X,Eye.Y,Eye.Z,Aim.X,Aim.Y,Aim.Z);
    Capture(*FString::Printf(TEXT("M%d-G%d-V%d"),SurveyMap,Gate,Look));
    Advance();return;
}
