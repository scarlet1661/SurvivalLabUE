#pragma once
#include "CoreMinimal.h"
#include "RidgeTypes.generated.h"

UENUM(BlueprintType)
enum class ERidgeStance : uint8 { Standing, Low, Prone };

UENUM(BlueprintType)
enum class ERidgeAction : uint8 { Free, Slide, DodgeLeft, DodgeRight, Vault, Climb };

UENUM(BlueprintType)
enum class ERidgeCamera : uint8 { Follow, Eye, Front };

UENUM(BlueprintType,meta=(ScriptName="RidgeStationKind"))
enum class ERidgeStation : uint8 { Supply, Recorder, Return, Mannequin, Locker, Depot };

UENUM(BlueprintType)
enum class ERidgeItem : uint8 { Canteen, Wrap, Patch, Relay, Weight, Scanner, Count UMETA(Hidden) };

USTRUCT(BlueprintType)
struct FRidgeMovementSpec
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float StandingHeight=180;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Radius=34;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float CrouchHalfHeight=55;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float ProneHalfHeight=35;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Walk=150;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Run=300;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Sprint=550;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Crouched=130;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Crawl=60;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Acceleration=600;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Braking=800;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Friction=8;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float JumpVelocity=350;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float AirControl=.15f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float StepHeight=35;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxSlope=40;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Mass=80;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Backward=.65f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float Strafe=.85f;
    UPROPERTY(EditAnywhere, BlueprintReadWrite) float MaxClimb=163;
};

USTRUCT(BlueprintType)
struct FRidgeTransit
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) ERidgeAction Kind=ERidgeAction::Free;
    UPROPERTY(BlueprintReadOnly) FVector Start=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FVector Destination=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) FVector Lip=FVector::ZeroVector;
    UPROPERTY(BlueprintReadOnly) float StartTime=0.f;
    UPROPERTY(BlueprintReadOnly) float Duration=0.f;
    UPROPERTY(BlueprintReadOnly) int32 Lane=-1;
    UPROPERTY(BlueprintReadOnly) float GripSpan=19;
    UPROPERTY(BlueprintReadOnly) bool bAirCatch=false;
    bool IsClimb()const{return Kind==ERidgeAction::Climb||Kind==ERidgeAction::Vault;}
    bool IsBusy()const{return Kind!=ERidgeAction::Free;}
};

USTRUCT(BlueprintType)
struct FRidgeCondition
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) float Stamina=100.f;
    UPROPERTY(BlueprintReadOnly) float Hydration=100.f;
    UPROPERTY(BlueprintReadOnly) TArray<uint8> Zones={100,100,100,100,100,100,100};
    UPROPERTY(BlueprintReadOnly) bool bDrill=false;
    UPROPERTY(BlueprintReadOnly) bool bAssisted=false;
};

// Limb goals expressed in the ledge frame. The animation proxy owns a copy.
struct FSilverLedge
{
    FVector Hip=FVector::ZeroVector, Lip=FVector::ZeroVector;
    FVector Ankle[2]{};
    float Pitch[2]{},Knee[2]{},Grip[2]{};
    float Align=0,Weight=0,Bend=0,Twist=0,Span=0;
};

USTRUCT(BlueprintType)
struct FRidgePose
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) float Phase=0;
    UPROPERTY(BlueprintReadOnly) float Stride=0;
    UPROPERTY(BlueprintReadOnly) float Pace=0;
    FSilverLedge Ledge;
    float Run=0,Impulse=0,Support=.6f,Arc=0;
    FVector Ankle[2]={FVector(0,-12.4,6.62),FVector(0,12.4,6.62)};
    float FootYaw[2]{};
    float FootPitch[2]{};
    UPROPERTY(BlueprintReadOnly) float Forward=1;
    UPROPERTY(BlueprintReadOnly) float Right=0;
    UPROPERTY(BlueprintReadOnly) float Crouch=0;
    UPROPERTY(BlueprintReadOnly) float Prone=0;
    UPROPERTY(BlueprintReadOnly) float Airborne=0;
    UPROPERTY(BlueprintReadOnly) float Landing=0;
    UPROPERTY(BlueprintReadOnly) float Lean=0;
    UPROPERTY(BlueprintReadOnly) float Reach=0;
    UPROPERTY(BlueprintReadOnly) float Slide=0;
    UPROPERTY(BlueprintReadOnly) float Dodge=0;
    UPROPERTY(BlueprintReadOnly) float Pivot=0;
    UPROPERTY(BlueprintReadOnly) float LookYaw=0;
    UPROPERTY(BlueprintReadOnly) float LookPitch=0;
    UPROPERTY(BlueprintReadOnly) float IdleTime=0;
    UPROPERTY(BlueprintReadOnly) float Carry=0;
    UPROPERTY(BlueprintReadOnly) float HandSide=1;
    UPROPERTY(BlueprintReadOnly) float Interact=0;
    UPROPERTY(BlueprintReadOnly) float Guard=0;
    UPROPERTY(BlueprintReadOnly) float Emit=0;
    UPROPERTY(BlueprintReadOnly) bool bFirst=false;
    UPROPERTY(BlueprintReadOnly) bool bPack=false;
    bool bField=false;
    // Local, unreplicated hand target for a single-player station. No camera or root motion.
    FVector DeskPalm=FVector::ZeroVector;
    float DeskReach=0,DeskTurn=0;
    float Focus=0,SwitchHands=0;
    float Single=0,Crowded=0,Cast=0,Turn=0,EyeLevel=159;
    float GripSide()const{return HandSide*(1.f-2.f*FMath::SmoothStep(0.f,1.f,SwitchHands));}
    // Authored local coordinates of the kit meshes. Also used by the preview camera.
    static constexpr float DisplayHeight=14.85f,ViewReach=16.3f,HandLead=7.9f,HandSideGap=3.78f,HandRise=-.96f;
    FVector HandOffset()const{return FVector(HandLead,-HandSideGap*GripSide(),-HandRise);}
    float LowerLook=0;
    // The glove targets live in model space. Each hand passes on its own
    // side of the object. Keep one in contact while the other changes role.
    float MainContact(int32 Side)const
    {
        const float Travel=1.f-SwitchHands;
        return Side*HandSide>0?FMath::SmoothStep(.02f,.57f,Travel):
            1.f-FMath::SmoothStep(.43f,.98f,Travel);
    }
    FVector GripTarget(int32 Side)const
    {
        const float Weight=MainContact(Side);
        const float PalmArc=4.f*Weight*(1.f-Weight);
        const FVector Main(-HandLead,Side*HandSideGap,HandRise);
        const FVector BraceGrip(10.8,Side*5.28,1.18);
        return FMath::Lerp(BraceGrip,Main,Weight)+FVector(0,Side*PalmArc*5.1,-PalmArc*5.8);
    }
    static FVector MagazineHome(){return FVector(8.23,0,-1.75);}
    FVector MagazinePalm()const{return FVector(-6.4,-HandSide*3.7,-5.9);}
    void PoseGloves(class USkeletalMeshComponent* Body)const;
    // Driven by the timed game action, never by a second inventory or timer.
    float ReloadPhase=-1.f,DrawPhase=-1.f;
    float DrawWeight()const{return FMath::SmoothStep(0.f,.46f,DrawPhase)-FMath::SmoothStep(.54f,1.f,DrawPhase);}
    float ReloadWeight()const
    {
        return FMath::SmoothStep(0.f,.26f,ReloadPhase)-FMath::SmoothStep(.75f,1.f,ReloadPhase);
    }
    float HandContact()const
    {
        return FMath::SmoothStep(.045f,.22f,ReloadPhase)-FMath::SmoothStep(.795f,.96f,ReloadPhase);
    }
    float CarryWeight()const
    {
        return FMath::SmoothStep(.23f,.42f,ReloadPhase)-FMath::SmoothStep(.62f,.78f,ReloadPhase);
    }
    FTransform MagazineMotion()const;
    bool bEyePose=false;
    FRotator LinkRotation=FRotator::ZeroRotator;
    FVector LocalEye(FVector Head)const;
    float BlinkWeight()const
    {
        const float T=FMath::Fmod(IdleTime,14.6f);
        auto Lid=[T](float At)
        {
            return FMath::SmoothStep(At,At+.075f,T)-FMath::SmoothStep(At+.105f,At+.242f,T);
        };
        return Lid(2.81f)+Lid(6.57f)+.88f*Lid(6.93f)+Lid(11.74f);
    }
    void FittingPose(bool InHand,bool Backpack)
    {
        bField=true;bFirst=false;bPack=Backpack;Carry=float(InHand);
        if(InHand)LinkRotation=FRotator(-26,-32,-12);
    }
    FTransform MagazineTransform(const class USkeletalMeshComponent* Body,const FTransform& Frame)const;
    FTransform AccessoryTransform(const class USkeletalMeshComponent* Body,const FQuat& Orientation)const;
    UPROPERTY(BlueprintReadOnly) float Up=0;
    UPROPERTY(BlueprintReadOnly) float UpAlpha=0;
    UPROPERTY(BlueprintReadOnly) float UpHeight=0;
    UPROPERTY(BlueprintReadOnly) float LipForward=0;
    UPROPERTY(BlueprintReadOnly) bool bVault=false;
};
