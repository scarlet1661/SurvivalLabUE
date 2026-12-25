// Opt-in offscreen, fixed-scale material comparison. No dependency on the local trial pack.
if (FParse::Param(FCommandLine::Get(),TEXT("RidgeSurfaceBench")))
{
    const FVector Origin(0.,0.,22000.);
    static const TCHAR* const Frames[]={TEXT("day"),TEXT("shade"),TEXT("cabin"),TEXT("torch")};
    if (Stage==0)
    {
        if (!Check(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")) &&
                   V->SlotName(0).StartsWith(TEXT("Test_Fog_Coat")) && V->Slot<0 && !V->Ledger.Revision,
                   TEXT("offscreen surface test, blank isolated slot"))) return;
        for (TActorIterator<AActor> It(GetWorld());It;++It)
        {
            TInlineComponentArray<ULightComponentBase*> Lights(*It);
            for (auto* Light:Lights) Light->SetVisibility(false);
        }
        auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
        if (!Check(Cam!=nullptr,TEXT("surface comparison camera")))return;
        Cam->SetActorLocationAndRotation(Origin+FVector(-275,0,0),FRotator::ZeroRotator);
        Cam->GetCameraComponent()->bConstrainAspectRatio=false;
        Cam->GetCameraComponent()->SetFieldOfView(56.f);
        SetViewTarget(Cam);
        H->bShowHUD=false;
        auto* Panel=NewObject<UProceduralMeshComponent>(Cam);
        Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Panel->RegisterComponent();
        Panel->SetWorldLocation(Origin);
        const bool Compare=FParse::Param(FCommandLine::Get(),TEXT("RidgeSurfaceCompare"));
        struct FSwatch { const TCHAR* Label; double Repeat; FLinearColor Tint; };
        const FSwatch Tiles[]={
            {TEXT("Enamel"),158,{.21f,.31f,.32f}},
            {TEXT("KitSteel"),160,{.3f,.32f,.34f}},
            {TEXT("Twill"),38,{.25f,.27f,.18f}},
            {TEXT("DeckCoat"),165,{.22f,.23f,.22f}},
            {TEXT("Concrete"),287,{.34f,.33f,.30f}},
            {TEXT("Asphalt"),367,{.125f,.115f,.115f}},
            {Compare?TEXT("Wall"):TEXT("Concrete"),Compare?200.:287.,{.36f,.36f,.35f}},
            {Compare?TEXT("Floor"):TEXT("Asphalt"),Compare?200.:367.,{.17f,.16f,.15f}},
            {TEXT("Rubber"),79,{.025f,.026f,.027f}}};
        for (int Index=0;Index<UE_ARRAY_COUNT(Tiles);++Index)
        {
            const auto& Tile=Tiles[Index];
            const bool Local=Compare&&(Index==6||Index==7), Back=Index==8;
            const FString Key=FString(Local?TEXT("/Game/FoglineLocalFab/Relay/M_Relay_"):TEXT("/Game/Ridge/Materials/M_"))+Tile.Label;
            auto* Finish=LoadObject<UMaterialInterface>(nullptr,*Key);
            if (!Check(Finish&&Finish->GetMaterial(),TEXT("loaded ")+Key))return;
            TArray<FVector> P,N;
            TArray<FVector2D> UV;
            TArray<FLinearColor> Tint;
            TArray<FProcMeshTangent> Basis;
            TArray<int32> Faces;
            constexpr int Steps=24;
            const FVector Center=Back?FVector(23,0,0):FVector(0.,(Index%4-1.5)*70.,Index<4?36.:-36.);
            const double Half=Back?175.:33.;
            // Sample the edge of real puddles, not the middle of a dry stretch.
            FVector2D Phase(.42,.53);
            if (Index==3)Phase=FVector2D(.35,.20)/.39;
            if (Index==4)Phase=FVector2D(.425,.10);
            if (Index==5)Phase=FVector2D(.825,.375);
            for (int Y=0;Y<=Steps;++Y)for (int X=0;X<=Steps;++X)
            {
                const double U=2.*X/Steps-1., W=2.*Y/Steps-1.;
                const double DU=Back?0.:16.*U/Half, DW=Back?0.:10.*W/Half;
                P.Add(Center+FVector(Back?0.:8.*U*U+5.*W*W,U*Half,-W*Half));
                N.Add(FVector(-1.,DU,-DW).GetSafeNormal());
                Basis.Emplace(FVector(DU,1.,0.).GetSafeNormal(),false);
                UV.Add(Phase+FVector2D(U,W)*(Half/Tile.Repeat));
                Tint.Add(Tile.Tint);
                const int A=P.Num()-1,B=A+Steps+1;
                if (Y<Steps&&X<Steps)Faces.Append({A,B,A+1,B,B+1,A+1});
            }
            Panel->CreateMeshSection_LinearColor(Index,P,Faces,N,UV,Tint,Basis,false,false);
            if (Index<6&&FParse::Param(FCommandLine::Get(),TEXT("RidgeSurfaceVerify")))
            {
                float Depth=0,Moisture=0;
                if (!Check(Finish->GetScalarParameterValue(FMaterialParameterInfo(TEXT("ReliefScale")),Depth)&&
                    Depth>=.75f&&Depth<=1.f,TEXT("calibrated depth ")+Key))return;
                if (Index>=3)
                {
                    if (!Check(Finish->GetScalarParameterValue(FMaterialParameterInfo(TEXT("Wetness")),Moisture)&&
                               Moisture==1.f,TEXT("moisture control ")+Key))return;
                    if (FParse::Param(FCommandLine::Get(),TEXT("RidgeSurfaceDry")))
                    {
                        auto* Dry=UMaterialInstanceDynamic::Create(Finish,Panel);
                        Dry->SetScalarParameterValue(TEXT("Wetness"),0.f);
                        Finish=Dry;
                    }
                }
            }
            Panel->SetMaterial(Index,Finish);
        }
        auto* Sun=NewObject<UDirectionalLightComponent>(Cam);
        auto* Lamp=NewObject<UPointLightComponent>(Cam);
        auto* Beam=NewObject<USpotLightComponent>(Cam);
        for (auto* Light:{static_cast<ULightComponent*>(Sun),static_cast<ULightComponent*>(Lamp),static_cast<ULightComponent*>(Beam)})
        {
            Light->SetMobility(EComponentMobility::Movable);
            Light->SetCastShadows(false);
            Light->SetVisibility(false);
            Light->RegisterComponent();
        }
        Sun->SetWorldRotation(FVector(1.,.66,-.68).Rotation());
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Beam->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetWorldLocation(Origin+FVector(-148,-22,127));
        Beam->SetWorldLocation(Origin+FVector(-211,12,-12));
        Beam->SetWorldRotation(FVector(211,-12,12).Rotation());
        Beam->SetInnerConeAngle(16.f);
        Beam->SetOuterConeAngle(42.f);
        Advance();return;
    }
    if (Stage>8){EndBench();return;}
    if (Stage%2)
    {
        auto* Cam=Cast<ACameraActor>(GetViewTarget());
        if (!Check(Cam!=nullptr,TEXT("fixed camera retained")))return;
        auto* Sun=Cam->FindComponentByClass<UDirectionalLightComponent>();
        auto* Beam=Cam->FindComponentByClass<USpotLightComponent>();
        auto* Lamp=Cam->FindComponentByClass<UPointLightComponent>();
        if (!Check(Sun&&Lamp&&Beam&&Lamp!=Beam,TEXT("three comparison sources")))return;
        Sun->SetVisibility(Stage<=3);
        Sun->SetIntensity(Stage==1?4.6f:1.24f);
        Sun->SetLightColor(Stage==1?FLinearColor(1,.95f,.86f):FLinearColor(.61f,.76f,1));
        Lamp->SetVisibility(Stage==5);
        Lamp->SetLightColor({1,.69f,.39f});
        Lamp->SetIntensity(14.f);
        Beam->SetVisibility(Stage==7);
        Beam->SetLightColor({.90f,.95f,1});
        Beam->SetIntensity(19.f);
        Advance();return;
    }
    if (Elapsed<.9f)return;
    TakeFrame(Frames[Stage/2-1]);Advance();return;
}
