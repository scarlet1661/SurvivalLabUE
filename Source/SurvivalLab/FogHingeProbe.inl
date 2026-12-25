// Controller-driven tests in the real shed. No OS input or player save files.
int32 ShopMap=-1;
if(FParse::Value(FCommandLine::Get(),TEXT("RidgeShop="),ShopMap))
{
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.7f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank115"))&&Page==EFogPage::Depot&&V->Slot<0&&
            V->Ledger.Revision==0&&V->Selected.Empty()&&(ShopMap==0||ShopMap==1)&&
            FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated door fixture")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->MapId=ShopMap;
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady)return;
    const int I=Stage>=30;
    const int Step=Stage%30;
    auto& EntryDoor=Run->ShopDoors[I];
    const auto Frame=FTransform(FRotator(0,I?90:0,0),I?FVector(388.8,135,0):FVector(-205,-293.8,0))*FogRoom::MapFrame(ShopMap);
    auto At=[&](double X,double Y,double H){return Frame.TransformPosition({X,Y,H});};
    auto Look=[&](double X,double Y,double H){SetControlRotation((At(X,Y,H)-Ch->FieldEye()).Rotation());};
    auto Stand=[&](double X,double Y)
    {
        Ch->GetCharacterMovement()->StopMovementImmediately();
        Ch->SetActorLocation(At(X,Y,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->View=ERidgeCamera::Eye;
    };
    auto Aim=[&]()
    {
        const auto& Leaf=EntryDoor.Leaves[0];
        SetControlRotation((Leaf.Panel->GetComponentLocation()-Ch->FieldEye()).Rotation());
        if(Run->FacingShopDoor()!=I||(!Run->Prompt().Contains(TEXT("门"))&&!Run->Prompt().Contains(TEXT("反向"))))
        {
            UE_LOG(LogTemp,Display,TEXT("SHOP_AIM step=%d faced=%d prompt=%s eye=%s panel=%s"),Stage,
                Run->FacingShopDoor(),*Run->Prompt(),*Ch->FieldEye().ToString(),*Leaf.Panel->GetComponentLocation().ToString());
            return false;
        }
        return true;
    };
    auto Lane=[&](bool Open)
    {
        const FCollisionQueryParams Query(NAME_None,false,Ch);
        for(double H:{60.,154.})for(double X:{-28.,0.,28.})
            if(GetWorld()->LineTraceTestByChannel(At(X,-95,H),At(X,77,H),ECC_Visibility,Query)==Open)return false;
        const auto* Cap=Ch->GetCapsuleComponent();
        const auto Shape=FCollisionShape::MakeCapsule(Cap->GetScaledCapsuleRadius(),Cap->GetScaledCapsuleHalfHeight());
        for(double D:{-1.,1.})
            if(GetWorld()->SweepTestByChannel(At(0,-D*104,94),At(0,D*104,94),FQuat::Identity,ECC_Pawn,Shape,Query)==Open)return false;
        return true;
    };
    auto Shot=[&](const TCHAR* FrameName){Capture(*(FString(I?TEXT("side-"):TEXT("front-"))+FrameName));};
    auto Reached=[&](double Expected)
    {
        bool Valid=!EntryDoor.Moving&&FMath::IsNearlyEqual(EntryDoor.Fraction,Expected,1.e-6)&&
            FMath::IsNearlyEqual(S.Districts.FindChecked(ShopMap).ShopTravel[I],Expected,1.e-6);
        for(const auto& Leaf:EntryDoor.Leaves)
            Valid&=Leaf.Face->GetComponentTransform().Equals(Leaf.Pose(Expected),.001)&&
                FMath::IsNearlyZero(Leaf.Lever->GetRelativeRotation().Pitch,.01);
        if(!Valid)UE_LOG(LogTemp,Display,TEXT("SHOP_POSE stage=%d travel=%.3f target=%.1f moving=%d"),
            Stage,EntryDoor.Fraction,Expected,EntryDoor.Moving);
        return Valid;
    };
    static double StoppedAt=0.;
    if(Step==0)
    {
        if(Elapsed<1.2f)return;
        if(!Guard(S.MapId==ShopMap&&S.bPractice&&!S.bEnded&&EntryDoor.Leaves.Num()==(I?1:2)&&Reached(1.)&&Lane(true),
            TEXT("walkable at initial open detent")))return;
        for(auto& Peer:S.Runners)if(Peer.Id&&Peer.Pilot.IsValid()&&Peer.Body.IsValid())
        {
            Peer.Pilot->StopRace();Peer.Pilot->SetActorTickEnabled(false);Peer.NextPlan=1.e5f;
        }
        Stand(0,-226);Look(0,0,124);Advance();return;
    }
    if(Step==1)
    {
        if(Elapsed<.33f)return;
        if(!bObserved){Shot(TEXT("01-open"));bObserved=true;return;}
        if(Elapsed<.47f)return;
        Stand(0,-161);
        if(!Guard(Aim(),TEXT("outer side reachable with physical F")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Step==2)
    {
        if(Elapsed<.14f)return;
        if(!Guard(EntryDoor.Moving&&!EntryDoor.Opening,TEXT("tap to close")))return;
        Look(0,0,119);
        if(!Guard(FMath::Abs(EntryDoor.Leaves[0].Lever->GetRelativeRotation().Pitch)>6.,TEXT("lever actually depresses")))return;
        Advance();return;
    }
    if(Step==3)
    {
        if(Elapsed<.34f)return;
        if(!Guard(EntryDoor.Moving&&EntryDoor.Fraction>.2&&EntryDoor.Fraction<.9,TEXT("visible continuous swing")))return;
        Shot(TEXT("02-turn"));Advance();return;
    }
    if(Step==4)
    {
        if(Elapsed<.68f)return;
        if(!Guard(Reached(0.)&&Lane(false),TEXT("shut doors block eye and capsule from both sides")))return;
        Shot(TEXT("03-shut"));Advance();return;
    }
    if(Step==5)
    {
        if(Elapsed<.2f)return;
        Stand(0,116);Look(0,-12,113);
        if(!Guard(Ch->SetPosture(ERidgeStance::Low,false),TEXT("crouch indoors")))return;
        Advance();return;
    }
    if(Step==6)
    {
        if(Elapsed<.45f)return;
        if(!bObserved){Shot(TEXT("04-inside"));bObserved=true;return;}
        if(Elapsed<.58f)return;
        if(!Guard(Aim()&&Run->Prompt().Contains(TEXT("开门")),TEXT("crouched indoor side can pull latch")))return;
        Inject(EKeys::F,true);Advance();return;
    }
    if(Step==7)
    {
        if(Elapsed<.39f)return;
        if(!Guard(EntryDoor.Moving&&EntryDoor.Holding,TEXT("held F controls travel")))return;
        Inject(EKeys::F,false);Advance();return;
    }
    if(Step==8)
    {
        if(Elapsed<.12f)return;
        StoppedAt=EntryDoor.Fraction;
        if(!Guard(StoppedAt>.1&&StoppedAt<.8&&Reached(StoppedAt),TEXT("release stops midway")))return;
        Stand(0,48);Ch->SetPosture(ERidgeStance::Standing,false);Advance();return;
    }
    if(Step==9)
    {
        if(Elapsed<.36f)return;
        if(!Guard(Reached(StoppedAt)&&Aim(),TEXT("stopped pair can be resumed from inside")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Step==10)
    {
        if(Elapsed<1.f)return;
        if(!Guard(Reached(1.)&&Lane(true),TEXT("opens from the inside and fully clears the lane")))return;
        Stand(0,-42);Advance();return;
    }
    if(Step==11)
    {
        if(Elapsed<.27f)return;
        if(!Guard(Aim(),TEXT("reach open door on threshold")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Step==12)
    {
        if(Elapsed<1.15f)return;
        if(!Guard(!EntryDoor.Moving&&EntryDoor.Fraction>0.&&EntryDoor.Fraction<1.&&Reached(EntryDoor.Fraction)&&
            FVector::Dist2D(At(0,-42,0),Ch->FootPoint())<1.&&Ch->GetVelocity().Size()<1.,
            TEXT("capsule interrupts entire swing without displacement or launch")))return;
        Stand(0,51);Advance();return;
    }
    if(Step==13)
    {
        if(Elapsed<.21f)return;
        if(!Guard(Aim(),TEXT("stopped door can be operated again")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Step==14)
    {
        if(Elapsed<1.f)return;
        if(!Guard(Reached(1.)&&Lane(true),TEXT("can back out after obstruction")))return;
        Stand(-132,46);Look(I?-58:-88,-62,126);Advance();return;
    }
    if(Step==15)
    {
        if(Elapsed<.3f)return;
        Look(I?-58:-88,-62,126);
        if(!Guard(Run->FacingShopDoor()<0,TEXT("wall between eye and open leaf blocks F")))return;
        Press(EKeys::F);
        Advance();return;
    }
    if(Step==16)
    {
        if(Elapsed<.3f){if(Elapsed>.09f&&!bObserved){Stand(0,-158);bObserved=true;}return;}
        if(!Guard(Reached(1.),TEXT("no through-wall use")))return;
        if(!Guard(Aim(),TEXT("outdoor repeat")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Step==17)
    {
        if(Elapsed<.38f)return;
        if(!Guard(Aim(),TEXT("follow the panel while it moves")))return;
        Press(EKeys::F);
        Advance();return;
    }
    if(Step==18)
    {
        if(Elapsed<.97f)
        {
            if(Elapsed>.1f&&Elapsed<.17f&&!Guard(EntryDoor.Moving&&EntryDoor.Opening,TEXT("second press reverses swing")))return;
            return;
        }
        if(!Guard(Reached(1.)&&Lane(true),TEXT("repeat cycle stays on original hinges")))return;
        // On the long leaf a position 157 cm outside still intersects the handle arc.
        Stand(0,52);Advance();return;
    }
    if(Step==19)
    {
        if(Elapsed<.3f)return;
        if(!Guard(Aim(),TEXT("close before moving approach")))return;
        Press(EKeys::F);Advance();return;
    }
    if(Step==20)
    {
        if(Elapsed<1.1f)return;
        if(!Guard(Reached(0.),TEXT("closed again")))return;
        Stand(0,165);Look(0,-12,150);
        Advance();return;
    }
    if(Step==21)
    {
        if(Elapsed<.41f)return;
        Press(EKeys::CapsLock);Inject(EKeys::W,true);Advance();return;
    }
    if(Step==22)
    {
        Look(-12,-12,142);
        const bool Running=Ch->Sprinting()&&Ch->GetVelocity().Size2D()>90.;
        if((!Running||Run->FacingShopDoor()!=I)&&Elapsed<.54f)return;
        if(!Guard(Running&&Run->FacingShopDoor()==I,*FString::Printf(
            TEXT("sprint toward panel map=%d door=%d speed=%.0f sprint=%d face=%d pos=%s"),S.MapId,I,
            Ch->GetVelocity().Size2D(),Ch->Sprinting(),Run->FacingShopDoor(),
            *Frame.InverseTransformPosition(Ch->FootPoint()).ToString())))return;
        Press(EKeys::F);
        Inject(EKeys::W,false);Press(EKeys::CapsLock);
        Advance();return;
    }
    if(Step==23)
    {
        if(Elapsed<1.1f)
        {
            if(Elapsed>.1f&&Elapsed<.17f&&!Guard(EntryDoor.Moving&&EntryDoor.Opening,TEXT("F while sprinting opens away from player")))return;
            return;
        }
        if(!Guard(Reached(1.)&&Lane(true),TEXT("free path after sprint opening")))return;
        if(I){EndBench();return;}
        Advance(30);return;
    }
    return;
}
