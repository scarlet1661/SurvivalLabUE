#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "RidgeGloveCheck.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Engine/GameViewportClient.h"
#include "Components/StaticMeshComponent.h"
#include "Components/CapsuleComponent.h"
#include "InputKeyEventArgs.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
// Controller-level event replay only. No injection into the host OS, no Slate cursor movement.
void ARidgeController::Inject(FKey K,bool Down)
{
    FViewport* V=GetWorld()->GetGameViewport()?GetWorld()->GetGameViewport()->Viewport:nullptr;
    InputKey(FInputKeyEventArgs(V,FInputDeviceId::CreateFromInternalId(0),K,Down?IE_Pressed:IE_Released,Down?1.f:0.f,false,FPlatformTime::Cycles64()));
}
void ARidgeController::InjectLook(float X,float Y,int32 Samples)
{
    FViewport* V=GetWorld()->GetGameViewport()?GetWorld()->GetGameViewport()->Viewport:nullptr;
    auto Axis=[&](FKey K,float Value)
    {
        InputKey(FInputKeyEventArgs(V,FInputDeviceId::CreateFromInternalId(0),K,Value,1.f/60,Samples,FPlatformTime::Cycles64()));
    };
    Axis(EKeys::MouseX,X);Axis(EKeys::MouseY,Y);
}
void ARidgeController::InputBench()
{
    const auto* Ch=Runner();const auto Pos=Ch->GetActorLocation();
    if(Stage==0)
    {
        if(Elapsed<.7)return;
        ProbeOrigin=Pos;Inject(EKeys::W,true);Advance();
    }
    else if(Stage==1&&Elapsed>.64)
    {
        Require(Pos.X-ProbeOrigin.X>76&&Ch->GetVelocity().X>260,FString::Printf(TEXT("mapped W %.2f cm"),Pos.X-ProbeOrigin.X));
        Inject(EKeys::W,false);Inject(EKeys::LeftAlt,true);Inject(EKeys::D,true);Advance();
    }
    else if(Stage==2&&Elapsed>.48)
    {
        Require(Ch->Pose.Reach>.86f&&Ch->GetVelocity().Size2D()<1,TEXT("Alt+D step locks feet"));
        Inject(EKeys::LeftShift,true);Advance();
    }
    else if(Stage==3&&Elapsed>.43)
    {
        Require(Ch->Stance==ERidgeStance::Low&&Ch->Pose.Reach>.94,TEXT("Shift during step"));
        Inject(EKeys::D,false);Inject(EKeys::LeftAlt,false);Inject(EKeys::LeftShift,false);Advance();
    }
    else if(Stage==4&&Elapsed>.25)
    {Inject(EKeys::Tab,true);Advance();}
    else if(Stage==5&&Elapsed>.12)
    {
        Require(bBag&&!bCaptured,TEXT("mapped Tab"));Inject(EKeys::Tab,false);Inject(EKeys::Escape,true);Advance();
    }
    else if(Stage==6&&Elapsed>.14)
    {
        Require(!bBag&&!bMenu&&!bCaptured,TEXT("escape pack"));Inject(EKeys::Escape,false);Inject(EKeys::C,true);Advance();
    }
    else if(Stage==7&&Elapsed>.1)
    {
        Require(Ch->View==ERidgeCamera::Eye,TEXT("mapped camera"));
        Inject(EKeys::C,false);Inject(EKeys::Z,true);Advance();
    }
    else if(Stage==8&&Elapsed>1.18)
    {
        Require(Ch->Stance==ERidgeStance::Prone&&Ch->Pose.Prone>.97,TEXT("mapped prone"));
        Inject(EKeys::Z,false);Inject(EKeys::E,true);Advance();
    }
    else if(Stage==9&&Elapsed>.2)
    {
        Require(Ch->Lean==1,TEXT("mapped lean"));Inject(EKeys::E,false);Inject(EKeys::F2,true);Advance();
    }
    else if(Stage==10&&Elapsed>.4)
    {
        Require(Ch->Stance==ERidgeStance::Standing&&FMath::Abs(Pos.Y+424)<2,TEXT("mapped lane restart"));
        Inject(EKeys::F2,false);Inject(EKeys::SpaceBar,true);Advance();
    }
    else if(Stage==11&&Elapsed>.055)
    {ProbeOrigin=Pos;Inject(EKeys::SpaceBar,false);Advance();}
    else if(Stage==12)
    {
        MaxZ=FMath::Max(MaxZ,float(Pos.Z-ProbeOrigin.Z));
        if(Elapsed>.93){Require(MaxZ>56&&MaxZ<65&&Ch->GetCharacterMovement()->IsMovingOnGround(),TEXT("mapped jump and land"));Advance();}
    }
    else if(Stage==13&&Elapsed>.3)
    {
        const auto Yaw=GetControlRotation().Yaw;
        bCaptured=true;CaptureTime=GetWorld()->GetTimeSeconds();
        InjectLook(1600,400);Advance();MaxZ=Yaw;
    }
    else if(Stage==14&&Elapsed>.18)
    {
        Require(FMath::Abs(FMath::FindDeltaAngleDegrees(float(GetControlRotation().Yaw),MaxZ))<.001,TEXT("first capture delta discarded"));
        InjectLook(7,4);Advance();
    }
    else if(Stage==15&&Elapsed>.12)
    {
        const float D=FMath::FindDeltaAngleDegrees(MaxZ,float(GetControlRotation().Yaw));
        Require(D>.25f&&D<1.6f,FString::Printf(TEXT("small turn %.3f degrees"),D));
        const double P=GetControlRotation().GetNormalized().Pitch;
        Require(P>.18&&P<1,FString::Printf(TEXT("mapped upwards %.3f degrees"),P));
        MaxZ=GetControlRotation().Yaw;InjectLook(970,0);Advance();
    }
    else if(Stage==16&&Elapsed>.09)
    {
        Require(FMath::Abs(FMath::FindDeltaAngleDegrees(float(GetControlRotation().Yaw),MaxZ))<.002,TEXT("warp rejected after lock"));
        Inject(EKeys::MiddleMouseButton,true);Advance();
    }
    else if(Stage==17&&Elapsed>.085)
    {
        InjectLook(-44,21);Advance();
    }
    else if(Stage==18&&Elapsed>.16)
    {
        Require(Ch->FreeYaw<-2&&Ch->FreePitch>1&&FMath::Abs(FMath::FindDeltaAngleDegrees(float(GetControlRotation().Yaw),MaxZ))<.002,TEXT("independent look keeps heading"));
        Inject(EKeys::MiddleMouseButton,false);Advance();
    }
    else if(Stage==19&&Elapsed>.68)
    {
        Require(FMath::Abs(Ch->FreeYaw)<.05&&FMath::Abs(Ch->FreePitch)<.05,TEXT("freelook release eases to heading"));
        // The same travel can arrive as one high-DPI event or many coalesced samples.
        // It must survive both cases, including immediately after capture.
        CaptureTime=GetWorld()->GetTimeSeconds();
        InjectLook(640,90,16);KitMin=MaxZ;KitPeak=0;Advance(22);
    }
    else if(Stage==22||Stage==23)
    {
        const float Current=float(GetControlRotation().Yaw);
        KitPeak=FMath::Max(KitPeak,FMath::Abs(FMath::FindDeltaAngleDegrees(KitMin,Current)));
        KitMin=Current;
        if(Elapsed<.27)return;
        const float Angle=FMath::FindDeltaAngleDegrees(MaxZ,Current);
        const float Limit=FMath::Min(36.05f,780.f*GetWorld()->GetDeltaSeconds()+.05f);
        Require(FMath::Abs(Angle-(Stage==22?69.76f:0.f))<.06f&&KitPeak<=Limit&&RemainingLook.IsNearlyZero(),
            FString::Printf(TEXT("fast sweep %d heading %.3f max step %.3f limit %.3f"),Stage,Angle,KitPeak,Limit));
        if(Stage==22)
        {
            Require(FMath::Abs(GetControlRotation().GetNormalized().Pitch-10.246)<.06,TEXT("diagonal pitch retained independently"));
            InjectLook(-640,-90);KitPeak=0;Advance();
        }
        else {InjectLook(1100,0);Advance();}
    }
    else if(Stage==24)
    {
        const float Angle=FMath::FindDeltaAngleDegrees(MaxZ,float(GetControlRotation().Yaw));
        if(Angle<=.1f&&Elapsed<.08)return;
        Require(Angle>0&&Angle<=36.05f&&RemainingLook.X>0,TEXT("1100 counts turn starts immediately within neck limits"));
        KitMin=float(GetControlRotation().Yaw);InjectLook(-56,0);Advance();
    }
    else if(Stage==25&&Elapsed>.115)
    {
        const float Reverse=FMath::FindDeltaAngleDegrees(KitMin,float(GetControlRotation().Yaw));
        Require(FMath::Abs(Reverse+6.104f)<.06f&&RemainingLook.IsNearlyZero(),
            FString::Printf(TEXT("instant counterturn %.3f without residual spin"),Reverse));
        InjectLook(760,0);Advance();
    }
    else if(Stage==26)
    {
        if(RemainingLook.X<=0&&Elapsed<.06)return;
        Require(RemainingLook.X>0,TEXT("menu test interrupts active turn"));
        MaxZ=GetControlRotation().Yaw;
        Inject(EKeys::Escape,true);Advance(20);
    }
    else if(Stage==20&&Elapsed>.08)
    {
        InjectLook(-20,5);Advance();
    }
    else if(Stage==21&&Elapsed>.12)
    {
        Require(!bCaptured&&bMenu&&FMath::Abs(FMath::FindDeltaAngleDegrees(float(GetControlRotation().Yaw),MaxZ))<.002,TEXT("menu blocks view deltas"));
        Inject(EKeys::Escape,false);EndBench();
    }
}
void ARidgeController::RouteBench(bool Profile)
{
    const double Now=FPlatformTime::Seconds();
    if(Profile&&Stage>0&&ClockProbe>0)FrameTimes.Add(float(1000*(Now-ClockProbe)));
    ClockProbe=Now;
    auto* Ch=Runner();const auto P=Ch->GetActorLocation();auto* R=Ch->Record();
    const bool ShowDesk=!Profile&&FParse::Param(FCommandLine::Get(),TEXT("RidgeQuay"));
    auto CheckDesk=[&](bool bOpen)
    {
        auto* Place=Ch->Nearest();
        if(!Place||Place->Kind!=ERidgeStation::Recorder){Require(false,TEXT("relay cabinet within reach"));return;}
        int32 Pieces=0;
        TInlineComponentArray<UStaticMeshComponent*> Parts(Place);
        for(auto* Part:Parts)
        {
            const FString Name=Part->GetName();
            if(!Name.StartsWith(TEXT("SM_Quay")))continue;
            const bool Right=Name.EndsWith(TEXT("R"));
            const FRotator Move=Part->GetRelativeRotation();
            const bool Door=Name.Contains(TEXT("Leaf")),Lever=Name.Contains(TEXT("Turn"));
            const int32 Side=Right?1:-1;
            const float Depth=Place->GetActorTransform().InverseTransformPosition(Ch->FootPoint()).X;
            const float Reach=FMath::Clamp(float((-Depth-Ch->GetCapsuleComponent()->GetScaledCapsuleRadius()-38.1)/48.),0.f,1.f);
            const bool Seat=Door?Part->GetRelativeLocation().Equals(FVector(-32.46,Side*48.1,48.19),.01):
                Lever?Part->GetAttachParent()->GetName().Contains(TEXT("Leaf")):Part->GetRelativeLocation().IsNearlyZero();
            const double Angle=FMath::Abs(Move.Yaw);
            const bool Motion=bOpen?Door?(-Side*Move.Yaw>5.&&Angle<=76.1&&FMath::Sin(FMath::DegreesToRadians(Angle))<=Reach+.004):
                Lever?FMath::Abs(Side*Move.Roll-78.)<.5:Move.IsNearlyZero():Move.IsNearlyZero(.2);
            Require(Part->GetStaticMesh()&&Part->IsVisible()&&!Part->IsCollisionEnabled()&&Seat&&Motion,
                FString::Printf(TEXT("QUAY %s open=%d gap=%.1f yaw=%.1f roll=%.1f"),*Name,bOpen,-Depth,Move.Yaw,Move.Roll));
            ++Pieces;
        }
        Require(Pieces==5,bOpen?TEXT("two moving leaves plus two catches"):TEXT("station returned to rest"));
    };
    auto Mark=[&](const TCHAR* S)
    {
        UE_LOG(LogTemp,Display,TEXT("RIDGE_ROUTE %d %s t=%.2f at=%s"),Stage,S,Overall,*P.ToString());
        if(!Profile)TakeFrame(S);
    };
    if(Elapsed>10)
    {
        Require(false,FString::Printf(TEXT("route stalled stage %d, %s speed %.1f"),Stage,*P.ToString(),Ch->GetVelocity().Size2D()));EndBench();return;
    }
    switch(Stage)
    {
    case 0:
        if(Elapsed<3.4f)break;
        Require(R->Finishes==0&&Ch->Pack()->Occupied()==0&&P.X< -780,TEXT("start from default entry, empty"));
        Mark(TEXT("tour-01-start"));Inject(EKeys::W,true);Advance();break;
    case 1:
        // An ordinary jump from spawn is not a buffered grip eight metres
        // later. Approach the actual 95 cm face before holding Space.
        if(P.X>=-78.&&!bObserved){Inject(EKeys::SpaceBar,true);bObserved=true;}
        if(Ch->Transit.IsClimb()){Inject(EKeys::SpaceBar,false);Advance();}
        break;
    case 2:
        if(Elapsed>.51&&!bObserved){Mark(TEXT("tour-02-lift"));bObserved=true;}
        if(P.X>252)
        {
            Require(R->LaneBits==2,TEXT("forward traversal without teleport"));
            Mark(TEXT("tour-03-relay"));Advance();
        }break;
    case 3:
        if(P.X>620){Inject(EKeys::W,false);Advance();}break;
    case 4:
        if(Elapsed>.55)
        {
            Require(Ch->Nearest()&&Ch->Nearest()->Kind==ERidgeStation::Recorder,TEXT("approach relay"));
            Mark(TEXT("tour-04-interact"));Inject(EKeys::F,true);Advance();
            if(ShowDesk)
            {
                Subtest=0;
                auto* Lens=GetWorld()->SpawnActor<ACameraActor>();
                if(!Lens){Require(false,TEXT("kiosk observer"));EndBench();return;}
                Lens->GetCameraComponent()->bConstrainAspectRatio=false;
                Lens->GetCameraComponent()->SetFieldOfView(48);
                const FVector Aim=Ch->FootPoint()+FVector(49.,0.,100.);
                const FVector Eye=Aim+FVector(27.,223.,37.);
                Lens->SetActorLocationAndRotation(Eye,(Aim-Eye).Rotation());
                SetViewTarget(Lens);
            }
        }break;
    case 5:
        if(ShowDesk&&Elapsed>.3f&&Subtest==0)
        {
            Mark(TEXT("tour-04-touch"));++Subtest;
#if WITH_EDITOR
            // The reader senses the hand above the glass. Use the animated
            // glove, not a target position from the pose solver.
            auto* Place=Ch->Nearest();auto* Body=Ch->GetMesh();
            TArray<FVector3f> Vertices;
            TArray<int8> Labels;
            if(Place&&RidgeTest::GloveSurface(Body,false,Vertices,Labels))
            {
                const FTransform Frame=Body->GetComponentTransform().GetRelativeTransform(Place->GetActorTransform());
                int32 Seen=0;
                double Gap=1.e6,Low=1.e6,Far=-1.e6;
                for(int J=0;J<Labels.Num();++J)
                {
                    const int D=Labels[J];if(D<0||D>5)continue;
                    const auto V=Frame.TransformPosition(FVector(Vertices[J]));
                    Far=FMath::Max(Far,V.X);
                    Low=FMath::Min(Low,V.Z);
                    if(FMath::Abs(V.X+27.39)>4.75||FMath::Abs(V.Y-11.)>9.57)continue;
                    Gap=FMath::Min(Gap,V.Z-93.78);
                    Seen|=1<<D;
                }
                Require((Seen&12)==12&&Low>93.94&&Gap>=.16&&Gap<6.&&Far< -21.4,
                    FString::Printf(TEXT("QUAY_SCAN digits=%d gap=%.2f cm clear=%.2f edge=%.2f"),Seen,Gap,Low-93.94,-21.4-Far));
            }
            else Require(false,TEXT("unavailable reader glove"));
#endif
        }
        if(ShowDesk&&Elapsed>.6f&&!bObserved)
        {
            CheckDesk(true);Mark(TEXT("tour-04-drawer"));bObserved=true;
        }
        if(Elapsed>(ShowDesk?.73:.24))
        {
            if(ShowDesk)if(auto* Lens=Cast<ACameraActor>(GetViewTarget())){SetViewTarget(Ch);Lens->Destroy();}
            Inject(EKeys::F,false);
            Require(Ch->Pack()->Pieces(ERidgeItem::Relay)==1,TEXT("F collects measured relay"));
            Inject(EKeys::Tab,true);Advance();
        }break;
    case 6:
        if(Elapsed>.4)
        {
            Require(bBag,TEXT("inspect carried log"));Inject(EKeys::Tab,false);Mark(TEXT("tour-05-pack"));Advance();
        }break;
    case 7:
        if(Elapsed>.69){Inject(EKeys::Tab,true);Advance();}
        break;
    case 8:
        if(Elapsed>.23)
        {
            if(ShowDesk)CheckDesk(false);
            Inject(EKeys::Tab,false);MaxZ=0;Advance();
        }
        break;
    case 9:
        // Set view only, like a 180-degree turn. All travel goes through real key bindings and collision.
        SetControlRotation(FRotator(0,180*FMath::SmoothStep(0.f,.85f,Elapsed),0));
        if(Elapsed>1.04)
        {
            if(ShowDesk)
            {
                if(auto* Place=Ch->Nearest())
                {
                    // Chest-to-eye ray across the front edge of the canopy.
                    const FTransform Frame=Place->GetActorTransform();
                    const auto Eye=Frame.InverseTransformPosition(Ch->LastCam);
                    const auto Aim=Frame.InverseTransformPosition(Ch->FootPoint()+FVector::UpVector*127.);
                    const double Cross=FMath::Lerp(Aim.Z,Eye.Z,(5.5-Aim.X)/FMath::Max(1.,Eye.X-Aim.X));
                    Require(Eye.X>22.&&Cross>163.&&FMath::Abs(GetControlRotation().Pitch)<.05,
                        FString::Printf(TEXT("QUAY_CAMERA clear=%.2f pitch=%.2f"),Cross-160.53,Ch->LastHeading.Pitch));
                }
                else Require(false,TEXT("return view by the relay"));
            }
            Mark(TEXT("tour-06-return"));Inject(EKeys::W,true);Advance();
        }break;
    case 10:
        if(P.X<=126.&&!bObserved){Inject(EKeys::SpaceBar,true);bObserved=true;}
        if(Ch->Transit.IsClimb()){Mark(TEXT("tour-07-west"));Inject(EKeys::SpaceBar,false);Advance();}
        break;
    case 11:
        if(P.X< -132)
        {
            Require(Ch->Pack()->Pieces(ERidgeItem::Relay)==1&&R->Finishes==0,TEXT("relay retained during return climb"));Advance();
        }break;
    case 12:
        if(P.X< -478){Mark(TEXT("tour-08-gate"));Advance();}break;
    case 13:
        if(P.X< -937){Inject(EKeys::W,false);Inject(EKeys::A,true);Advance();}
        break;
    case 14:
        if(P.Y>160){Inject(EKeys::A,false);Advance();}break;
    case 15:
        if(Elapsed>.52)
        {
            Require(Ch->Nearest()&&Ch->Nearest()->Kind==ERidgeStation::Return,TEXT("walk to return gate"));
            Mark(TEXT("tour-09-finish"));Inject(EKeys::F,true);Advance();
        }break;
    case 16:
        if(Elapsed>.52)
        {
            Inject(EKeys::F,false);
            Require(R->Finishes==1&&!Ch->Pack()->Pieces(ERidgeItem::Relay)&&R->BestSeconds>9&&R->Passed()==0,TEXT("full controller round trip settled"));
            Mark(TEXT("tour-10-score"));Advance();
        }break;
    case 17:
        if(Elapsed<.54)break;
        if(Profile&&FrameTimes.Num()>15)
        {
            FrameTimes.Sort();
            double Total=0;int Hitches=0;
            for(float Ms:FrameTimes){Total+=Ms;Hitches+=Ms>33.33f;}
            const int N=FrameTimes.Num();
            UE_LOG(LogTemp,Display,TEXT("RIDGE_PERF frames %d mean %.2fms median %.2fms p95 %.2fms p99 %.2fms max %.2fms over33 %d fps %.2f"),N,
              Total/N,FrameTimes[N/2],FrameTimes[int(N*.95)],FrameTimes[int(N*.99)],FrameTimes.Last(),Hitches,N*1000./Total);
        }
        EndBench();break;
    }
}
#endif
