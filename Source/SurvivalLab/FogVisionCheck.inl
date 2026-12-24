// Read the player view after camera and volume blending. A locked pose
// aligns comparisons without changing lens settings or injury progression.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeVisionAudit")))
{
    using namespace FogStore;
    struct FViewProbe final: FWorldSceneViewExtension
    {
        FViewProbe(const FAutoRegister& Registration,UWorld* WorldIn)
            :FWorldSceneViewExtension(Registration,WorldIn){}
        bool bLock=false;
        FVector FixedEye;
        FRotator FixedView;
        FVector4f Lens=FVector4f(0,0,0,0),Base=FVector4f(0,0,0,0);
        uint64 When=0;
        void SetupViewPoint(APlayerController*,FMinimalViewInfo& Info) override
        {
            if(bLock){Info.Location=FixedEye;Info.Rotation=FixedView;}
        }
        void SetupView(FSceneViewFamily&,FSceneView& Camera) override
        {
            if(Camera.bIsSceneCapture||Camera.bIsReflectionCapture)return;
            const auto& Settings=Camera.FinalPostProcessSettings;
            Lens=FVector4f(Settings.DepthOfFieldFocalDistance,Settings.DepthOfFieldFstop,
                Settings.DepthOfFieldDepthBlurRadius,Settings.DepthOfFieldDepthBlurAmount);
            When=GFrameCounter;
        }
    };
    static TSharedPtr<FViewProbe,ESPMode::ThreadSafe> Probe;
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Copy"))&&Page==EFogPage::Depot&&
            V->Slot<0&&V->Ledger.Revision==0&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
            TEXT("empty isolated vision fixture")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=0;
        for(int I=0;I<Slots;++I){V->Ledger.Equipment[Kind(I,2)-Gear]=1;V->Selected.Rank[I]=2;}
        V->Selected.Pouches={RifleFull,RifleFull,Box};
        if(!Guard(V->FitReady(),TEXT("full sight fixture")))return;
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady||Elapsed<.16f)return;
    auto& W=Run->Player();
    auto& Body=W.Condition;
    auto& Sim=Body.Sim;
    auto& Patient=Sim.S;
    auto Sync=[&]()
    {
        W.Link=float(Patient.HP);Body.Project();Ch->Clinical->ProjectMobility(Patient);
    };
    auto Rest=[&](double Time)
    {
        Patient.Gait=EClinicGait::Rest;
        for(;Time>0.;Time-=4.)Sim.Run(FMath::Min(4.,Time));
        Sync();
    };
    if(Stage==0)
    {
        if(!Guard(S.bPractice&&!S.bEnded&&Patient.bRaid&&W.bEquipped,TEXT("isolated raid patient")))return;
        for(auto& Other:S.Runners)if(Other.Id&&Other.Pilot.IsValid())
        {
            Other.Pilot->StopRace();Other.Pilot->SetActorTickEnabled(false);Other.NextPlan=1.e5f;
        }
        const int LensType=FParse::Param(FCommandLine::Get(),TEXT("RidgeVisionGlass"))?2:
            FParse::Param(FCommandLine::Get(),TEXT("RidgeVisionDot"))?1:0;
        if(LensType)
        {
            W.Worn.Details[Primary].Sight=LensType;
            Ch->DressOutfit(W.Worn,false,W.OtherMagazine);Ch->RefreshFieldProp();
            if(!Guard(W.Worn.ViewStyle()==LensType&&int((Ch->WornCode>>26)&3)==LensType,TEXT("optical assembly on active rifle")))return;
        }
        Run->PreviewHour=12.f;Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(FVector(-4770.,90.,92.),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
        SetControlRotation(FRotator(1.,13.,0.));Ch->ResetCamera();
        Probe=FSceneViewExtensions::NewExtension<FViewProbe>(GetWorld());
        Advance();return;
    }
    if(Stage==1)
    {
        if(Elapsed<1.f)return;
        const auto& Cam=PlayerCameraManager->GetCameraCacheView();
        Probe->FixedEye=Cam.Location;Probe->FixedView=Cam.Rotation;Probe->bLock=true;
        Probe->Base=Probe->Lens;
        if(!Guard(Probe->When>0&&GFrameCounter-Probe->When<4,TEXT("live player view after volume blend")))return;
        Advance();return;
    }
    const int I=(Stage-2)/2;
    static const TCHAR* Labels[]={TEXT("healthy"),TEXT("sight"),TEXT("head"),TEXT("partial"),
        TEXT("restored"),TEXT("unzoom"),TEXT("exam"),TEXT("back"),TEXT("knife"),TEXT("rifle"),
        TEXT("torso"),TEXT("healed"),TEXT("drink"),TEXT("sober"),TEXT("flash"),TEXT("clear"),
        TEXT("run"),TEXT("zoom2"),TEXT("return2"),TEXT("zoom3"),TEXT("return3"),TEXT("fresh")};
    if(Stage%2==0)
    {
        if(Elapsed<((I==13||I==15)?2.f:.96f))return;
        if(!Guard(Patient.Alive()&&!S.bEnded,TEXT("patient remains alive in the same round")))return;
        const auto& Cam=PlayerCameraManager->GetCameraCacheView();
        const auto& Lens=Cam.PostProcessSettings;
        const auto& Final=Probe->Lens;
        const auto& Drive=Ch->Clinical->Drive;
        const bool HasAny=Lens.bOverride_DepthOfFieldFocalDistance||Lens.bOverride_DepthOfFieldFstop||
            Lens.bOverride_DepthOfFieldDepthBlurAmount||Lens.bOverride_DepthOfFieldDepthBlurRadius;
        const bool Impaired=I==2||I==3||I==10||I==12||I==14;
        const bool Aiming=(I>=1&&I<=4)||I==17||I==19;
        UE_LOG(LogTemp,Display,TEXT("FOG_VISION %s hp=%.2f awareness=%.3f dizziness=%.2f alcohol=%.2f flash=%.2f blur=%.4f drive=%.4f override=%d final=%.3f/%.3f/%.4f/%.6f fov=%.3f"),
            Labels[I],Patient.HP,Patient.Awareness,Patient.Dizziness,Patient.Alcohol,Patient.Dazzle,Patient.Blur(),
            Drive.Blur,int(HasAny),Final.X,Final.Y,Final.Z,Final.W,Cam.FOV);
        Require(GFrameCounter-Probe->When<4&&Drive.bReady&&FMath::IsNearlyEqual(float(Patient.Blur()),Drive.Blur,.001f)&&
            Ch->bClose==Aiming&&((I==6)==(Page==EFogPage::Health)),TEXT("current simulation, live drive, expected sight and tab"));
        Require(Impaired!=Body.VisionHint().IsEmpty(),TEXT("only active vision states get a reason"));
        if(I==12||I==14)Require(Body.VisionHint().Contains(TEXT("秒"))&&Body.VisionHint().StartsWith(
            I==12?TEXT("饮剂"):TEXT("闪光")),TEXT("known short effects show cause and seconds"));
        else if(Impaired&&Body.Obscured())Require(Body.VisionHint()==TEXT("视野发虚"),TEXT("preserve unexamined diagnosis"));
        Require(Impaired?(HasAny&&!Final.Equals(Probe->Base,.000001f)):
            (!HasAny&&Final.Equals(Probe->Base,.000001f)&&Drive.Blur==0.f&&Drive.Dazzle==0.f),Labels[I]);
        if(I==4||I==11||I==16)Require(Patient.HP>99.99&&Patient.Awareness>70.,TEXT("full recovery or healthy exertion"));
        if(I==8)Require(Ch->HandlingKnife(),TEXT("knife actually drawn"));
        if(I==9)Require(!Ch->HandlingKnife(),TEXT("primary restored"));
        Capture(Labels[I]);
        Advance();return;
    }
    switch(I)
    {
        case 0:case 16:case 18:Key(EKeys::RightMouseButton);break;
        case 1:Body.Hit(FFogBodyState::Head,18,false);Sync();break;
        case 2:Sim.Inspect(true);Sim.RealTime(1.05,true);Sim.Inspect(false);
            Patient.Assisted=90.;Rest(1.);Require(Body.VisionHint()==TEXT("眩晕中"),TEXT("exam identifies the cause"));break;
        case 3:Rest(53.);break;
        case 4:case 17:case 19:KeyUp(EKeys::RightMouseButton);break;
        case 5:case 6:Hotkey(EKeys::B);break;
        case 7:case 8:Hotkey(EKeys::Zero);break;
        case 9:Patient.Assisted=0.;Body.Hit(FFogBodyState::Thorax,43,false);Rest(15.);break;
        case 10:Patient.Assisted=110.;Rest(90.);break;
        case 11:Patient.Alcohol=5.;break;
        case 12:Rest(Patient.Alcohol+.1);break;
        case 13:Patient.Dazzle=2.7;break;
        case 14:Rest(3.);break;
        case 15:
            Body.Bind(*Sim.Rules,113,480,false,0.);Sync();
            Patient.Gait=EClinicGait::Sprint;
            for(int N=0;N<18;++N)Sim.Run(4.);
            Sync();break;
        case 20:
        {
            bool Clean=true,Signal=true;
            FMinimalViewInfo Reused;
            for(int N=0;N<32;++N)
            {
                Body.Bind(*Sim.Rules,117+N,480,false,0.);
                Body.Hit(FFogBodyState::Head,18,false);Sync();
                Ch->CalcCamera(0.f,Reused);
                Signal&=Reused.PostProcessSettings.bOverride_DepthOfFieldFocalDistance;
                Patient.Assisted=125.;Rest(108.);
                Ch->CalcCamera(0.f,Reused);
                const auto& After=Reused.PostProcessSettings;
                Clean&=Patient.Alive()&&Patient.HP>99.99&&Ch->Clinical->Drive.Blur==0.f&&!After.bOverride_DepthOfFieldFocalDistance&&
                    !After.bOverride_DepthOfFieldFstop&&!After.bOverride_DepthOfFieldDepthBlurAmount&&
                    !After.bOverride_DepthOfFieldDepthBlurRadius;
            }
            Require(Signal&&Clean,TEXT("32 damage and treatment cycles restore a reused view"));
            Body.Bind(*Sim.Rules,298,480,false,0.);Sync();break;
        }
        default:Probe.Reset();EndBench();return;
    }
    Advance();return;
}
