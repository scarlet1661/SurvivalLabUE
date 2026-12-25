// Opt-in local cooked sample. The public game must be able to run with no Fab library.
if (FParse::Param(FCommandLine::Get(),TEXT("RidgeFabTrial")))
{
    if (!Check(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")) &&
               V->SlotName(0).StartsWith(TEXT("Test_Fog_Fab_")) && V->Slot<0 && !V->Ledger.Revision,
               TEXT("offscreen, empty isolated Fab slot"))) return;
    const FString Prefix=TEXT("/Game/FoglineLocalFab/Relay/");
    const FVector Anchor(0.,0.,22000.);
    const FVector Hinge=Anchor+FVector(-16.3716,4.3382,140.);
    const FVector SwitchPin=Anchor+FVector(4.4414,1.6033,128.3873);
    if (Stage==0)
    {
        const bool Base=FParse::Param(FCommandLine::Get(),TEXT("RidgeFabBase"));
        const auto* GI=IConsoleManager::Get().FindConsoleVariable(TEXT("r.DynamicGlobalIlluminationMethod"));
        const auto* Nanite=IConsoleManager::Get().FindConsoleVariable(TEXT("r.Nanite.ProjectEnabled"));
        if (!Check(GetWorld()->GetFeatureLevel()==ERHIFeatureLevel::SM5 && GI && !GI->GetInt() &&
                   Nanite && !Nanite->GetInt(),TEXT("SM5 conventional geometry and lighting"))) return;
        struct FPart { const TCHAR* Name; FVector Offset,Size; };
        for (const auto& P : {FPart{TEXT("Floor"),{0,173,0},{360,360,20}},
                              FPart{TEXT("Wall"),{0,-4.748,0},{360,32,600}},
                              FPart{TEXT("Cabinet"),{0,0,140},{34.551,9.451,50.314}},
                              FPart{TEXT("Door"),Hinge-Anchor,{33.224,1.975,48.706}},
                              FPart{TEXT("Breaker"),SwitchPin-Anchor,{8.644,1.051,2.412}}})
        {
            const FString Key=FString(TEXT("SM_Relay_"))+P.Name;
            const FString Package=Prefix+Key;
            if (Base)
            {
                if (!Check(!FPackageName::DoesPackageExist(Package),TEXT("base cook excludes ")+Key))return;
                continue;
            }
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,*(Package+TEXT(".")+Key));
            if (!Check(Mesh && Mesh->GetRenderData() && Mesh->GetBoundingBox().GetSize().Equals(P.Size,.08) &&
                       Mesh->GetBodySetup() && Mesh->GetBodySetup()->AggGeom.ConvexElems.Num()==1,
                       TEXT("centimetres Z up and one original convex body ")+Key)) return;
            const bool Hinged=Key.EndsWith(TEXT("_Door")) || Key.EndsWith(TEXT("_Breaker"));
            auto* Material=Mesh->GetMaterial(0);
            if (!Check(Material && Material->GetPathName().StartsWith(Prefix+TEXT("M_Relay_")+
                         (Hinged?TEXT("Cabinet"):P.Name)+TEXT(".")),TEXT("cooked material ")+Key))return;
            TArray<UTexture*> Maps;
            Material->GetUsedTextures(Maps);
            int32 Flags=0;
            for (auto* Map:Maps)
            {
                if (!Map || !Map->GetPathName().StartsWith(Prefix))continue;
                const auto Label=Map->GetName();
                if (Label.EndsWith(TEXT("_Base")) && Map->SRGB) Flags|=1;
                if (Label.EndsWith(TEXT("_Normal")) && !Map->SRGB && Map->CompressionSettings==TC_Normalmap) Flags|=2;
                if (Label.EndsWith(TEXT("_ORM")) && !Map->SRGB && Map->CompressionSettings==TC_Masks) Flags|=4;
            }
            if (!Check(Flags==7,TEXT("base normal and linear masks ")+Key))return;
            auto* Piece=GetWorld()->SpawnActor<AStaticMeshActor>(Anchor+P.Offset,FRotator::ZeroRotator);
            if (!Check(Piece!=nullptr,TEXT("fixture actor")))return;
            auto* Panel=Piece->GetStaticMeshComponent();
            Panel->SetMobility(EComponentMobility::Movable);
            Panel->SetStaticMesh(Mesh);
            Panel->SetCollisionProfileName(TEXT("BlockAllDynamic"));
            if (!Hinged) Panel->SetMobility(EComponentMobility::Static);
            // The plinth and deck have bevels. Tuck a few cm under the wall, as on a real slab.
            if (Key.EndsWith(TEXT("_Wall")))
            {
                for (const int WallSign:{-1,1})
                {
                    auto* Corner=GetWorld()->SpawnActor<AStaticMeshActor>(
                        Anchor+FVector(179.*WallSign,173,0),FRotator(0,90.*WallSign,0));
                    if (!Check(Corner!=nullptr,TEXT("module return")))return;
                    auto* Face=Corner->GetStaticMeshComponent();
                    Face->SetMobility(EComponentMobility::Movable);
                    Face->SetStaticMesh(Mesh);
                    Face->SetCollisionProfileName(TEXT("BlockAll"));
                    Face->SetMobility(EComponentMobility::Static);
                }
            }
        }
        if (Base)
        {
            UE_LOG(LogTemp,Display,TEXT("Relay_NO_SAMPLE base cook independent"));
            TakeFrame(TEXT("baseline"));Advance(6020);return;
        }
        auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
        auto* Light=GetWorld()->SpawnActor<APointLight>();
        if (!Check(Cam && Light,TEXT("sample rig")))return;
        Cam->SetActorLocationAndRotation(Anchor+FVector(12,102,151),FVector(-12,-102,-11).Rotation());
        Cam->GetCameraComponent()->bConstrainAspectRatio=false;
        Cam->GetCameraComponent()->SetFieldOfView(73.f);
        Light->GetLightComponent()->SetMobility(EComponentMobility::Movable);
        Light->SetActorLocation(Anchor+FVector(68,104,205));
        Light->GetLightComponent()->SetIntensity(1150.f);
        Light->GetLightComponent()->SetLightColor(FLinearColor(.96f,.90f,.79f));
        SetViewTarget(Cam);
        H->bShowHUD=false;
        Advance();return;
    }
    if (Stage==6020){EndBench();return;}
    auto Trace=[&](FVector A,FVector B,const TCHAR* Label)
    {
        FHitResult Hit;
        const bool Found=GetWorld()->LineTraceSingleByChannel(Hit,Anchor+A,Anchor+B,ECC_Visibility);
        auto* C=Cast<UStaticMeshComponent>(Hit.GetComponent());
        const FString Name=C && C->GetStaticMesh()?C->GetStaticMesh()->GetName():TEXT("missing");
        if (!Check(Found && Name==FString(TEXT("SM_Relay_"))+Label,
                    FString::Printf(TEXT("UCX expected %s got %s"),Label,*Name)))return (UStaticMeshComponent*)nullptr;
        return C;
    };
    if (Stage==1)
    {
        if (Elapsed<1.2f)return;
        auto* Door=Trace({0,105,148},{0,-60,148},TEXT("Door"));
        if (!Door || !Trace({122,115,112},{122,-75,112},TEXT("Wall")) ||
            !Trace({97,124,112},{97,124,-50},TEXT("Floor")))return;
        for (const int WallSign:{-1,1})
        {
            if (!Trace({0,123,130},{250.*WallSign,123,130},TEXT("Wall")))return;
        }
        if (!Check(Door->GetComponentLocation().Equals(Hinge,.04),TEXT("hinge grounded")))return;
        uint64 Resident=0,All=0;
        for (const TCHAR* Kind:{TEXT("Cabinet"),TEXT("Wall"),TEXT("Floor")})
            for (const TCHAR* Map:{TEXT("Base"),TEXT("Normal"),TEXT("ORM")})
            {
                FString Key=FString(TEXT("T_Relay_"))+Kind+TEXT("_")+Map;
                auto* Tex=LoadObject<UTexture2D>(nullptr,*(Prefix+Key+TEXT(".")+Key));
                if (!Check(Tex && Tex->GetResource() && Tex->GetSizeX()==2048 && Tex->GetSizeY()==2048,
                            TEXT("texture resource ")+Key))return;
                Resident+=Tex->CalcTextureMemorySizeEnum(TMC_ResidentMips);
                All+=Tex->CalcTextureMemorySizeEnum(TMC_AllMips);
            }
        UE_LOG(LogTemp,Display,TEXT("Relay_TEXTURE_BYTES resident=%llu all=%llu"),Resident,All);
        if (!Check(Resident>0 && Resident<=All && All<=36u*1024u*1024u,TEXT("fixture texture budget")))return;
        TakeFrame(TEXT("cabinet-closed"));Advance();return;
    }
    if (Stage==2 || Stage==4)
    {
        for (TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
        {
            auto* Leaf=It->GetStaticMeshComponent();
            if (!Leaf->GetStaticMesh() || Leaf->GetStaticMesh()->GetName()!=TEXT("SM_Relay_Door"))continue;
            float T=FMath::SmoothStep(.18f,.86f,Elapsed);
            Leaf->SetWorldRotation(FRotator(0,102.*(Stage==2?T:1.-T),0));
            if (!Check(Leaf->GetComponentLocation().Equals(Hinge,.04),TEXT("hinge stays fixed")))return;
            if (T>=1.f)Advance();
            return;
        }
        Check(false,TEXT("movable cabinet door missing"));return;
    }
    if (Stage==3)
    {
        if (!Trace({0,105,148},{0,-60,148},TEXT("Cabinet")) ||
            !Trace({10,24,148},{-55,24,148},TEXT("Door")))return;
        for (TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
        {
            auto* Switch=It->GetStaticMeshComponent();
            if (!Switch->GetStaticMesh() || Switch->GetStaticMesh()->GetName()!=TEXT("SM_Relay_Breaker"))continue;
            const float Tilt=34.f*FMath::SmoothStep(.2f,.48f,Elapsed);
            Switch->SetWorldRotation(FRotator(0.,0.,Tilt));
            if (!Check(Switch->GetComponentLocation().Equals(SwitchPin,.035) &&
                       FMath::Abs(Switch->GetComponentRotation().Roll-Tilt)<.05f,TEXT("independent switch axis")))return;
            if (Elapsed>=.85f){TakeFrame(TEXT("cabinet-open"));Advance();}
            return;
        }
        Check(false,TEXT("rigged breaker missing"));return;
    }
    if (Stage==5)
    {
        if (!Trace({0,105,148},{0,-60,148},TEXT("Door")))return;
        TakeFrame(TEXT("cabinet-return"));Advance(6020);
    }
    return;
}
