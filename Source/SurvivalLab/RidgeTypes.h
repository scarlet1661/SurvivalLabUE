#pragma once
#include "CoreMinimal.h"
#include "RidgeSteps.h"
#include "RidgeTypes.generated.h"

// An angular impulse (pitch/yaw/roll), resolved analytically in seconds.
// Keeping velocity across shots lets the muzzle cross its rest position.
struct FRidgeSpring
{
    FVector Offset=FVector::ZeroVector;
    FVector Rate=FVector::ZeroVector;
    void Tick(double Dt,double Drag,double Frequency)
    {
        const double Fade=FMath::Exp(-Drag*Dt);
        const double C=FMath::Cos(Frequency*Dt)*Fade;
        const double S=FMath::Sin(Frequency*Dt)*Fade/Frequency;
        const auto Last=Offset;
        Offset=Last*(C+Drag*S)+Rate*S;
        Rate=Rate*(C-Drag*S)-Last*((Drag*Drag+Frequency*Frequency)*S);
        if(Offset.IsNearlyZero(.00001)&&Rate.IsNearlyZero(.0001))Offset=Rate=FVector::ZeroVector;
    }
};

struct FRidgeRecoil
{
    FRidgeSpring Muzzle,Shoulder,Climb;
    float Stock=0.f,Walk=0.f;
    int32 Cycle=0,Burst=0;
    void Tick(float Dt);
    void Fire(float Vertical,float Horizontal,float Stability,float Support,float Side,float Interval,int32 Identity);
    FVector Sights()const{return Climb.Offset+Shoulder.Offset+Muzzle.Offset;}
    FVector View(float Aim)const{return Climb.Offset+Shoulder.Offset+Muzzle.Offset*(.42+.51*Aim);}
};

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
    UPROPERTY(BlueprintReadOnly) float EntrySpeed=0.f;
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
    float Align=0,Weight=0,Bend=0,Twist=0,Span=0,Point=0;
};

// Small value copy for the animation worker. Clinical state and inventory stay on the game thread.
struct FRidgeAidPose
{
    int32 Item=INDEX_NONE;
    float Phase=0.f,Side=1.f,Blend=0.f;
    bool bActive=false;
    int32 Site=INDEX_NONE;
    FQuat WristFrame=FQuat::Identity;
    FVector GripToPalm=FVector::ZeroVector;
    float Closure=0.f;
    FVector PartFromGrip=FVector::ZeroVector;
    FVector FingerPad()const;
    float Pinch()const;
    void Solve(bool Holding,FVector Eye,FQuat View,float Breath,FVector& Palm,FQuat& Wrist)const;
    float PresentArm()const;
    int LegSide()const;
    void TreatLeg(bool Holding,float Ready,FVector Hip,FVector Knee,FVector Ankle,FVector& Palm,FQuat& Wrist)const;
    void TreatArm(FQuat View,FVector Elbow,FVector Hand,FVector& Palm,FQuat& Wrist)const;
};

USTRUCT(BlueprintType)
struct FRidgePose
{
    GENERATED_BODY()
    UPROPERTY(BlueprintReadOnly) float Phase=0;
    float SwingLag=0.f; // fractional cycle retained by the torso on a change of support
    UPROPERTY(BlueprintReadOnly) float Stride=0;
    UPROPERTY(BlueprintReadOnly) float Pace=0;
    FSilverLedge Ledge;
    FRidgeSpring ImpactTurn,ImpactLoad;
    // Negative outside the cabin sequence. The same rig sleeps and then rises.
    float Recline=-1.f,ShutEyes=0.f;
    bool bAtCounter=false;
    FTransform BunkSpace=FTransform::Identity;
    float Run=0,Impulse=0,Support=.6f,Arc=0;
    float GearLoad=0,RunHold=0;
    FVector Ankle[2]={FVector(0,-12.4,6.62),FVector(0,12.4,6.62)};
    float FootYaw[2]{};
    float FootPitch[2]{};
    float BallPitch[2]{};
    FQuat TreadTilt=FQuat::Identity;
    double TreadZero=0.;
    FRidgeSteps Stairs;
    FVector OnTread(const FVector& Position)const
    {
        return TreadTilt.RotateVector(Position)+FVector(0.,0.,TreadZero);
    }
    UPROPERTY(BlueprintReadOnly) float Forward=1;
    UPROPERTY(BlueprintReadOnly) float Right=0;
    static constexpr float CrouchSeconds=.34f;
    UPROPERTY(BlueprintReadOnly) float Crouch=0;
    UPROPERTY(BlueprintReadOnly) float Prone=0;
    UPROPERTY(BlueprintReadOnly) float Airborne=0;
    UPROPERTY(BlueprintReadOnly) float Landing=0;
    UPROPERTY(BlueprintReadOnly) float Lean=0;
    UPROPERTY(BlueprintReadOnly) float Reach=0;
    UPROPERTY(BlueprintReadOnly) float Slide=0;
    int32 LeadBoot=0;
    float KneeCarry=0.f;
    UPROPERTY(BlueprintReadOnly) float Dodge=0;
    UPROPERTY(BlueprintReadOnly) float Pivot=0;
    UPROPERTY(BlueprintReadOnly) float LookYaw=0;
    UPROPERTY(BlueprintReadOnly) float LookPitch=0;
    // Torso, hands and reload props are independent of a head-only glance.
    float WorkYaw=0.f,WorkPitch=0.f,AirRise=0.f,AirDrop=0.f,Kneel=0.f;
    float PackPitch=0.f;
    float SideLoad=0.f,ForwardLoad=0.f;
    UPROPERTY(BlueprintReadOnly) float IdleTime=0;
    UPROPERTY(BlueprintReadOnly) float Seat=0;
    UPROPERTY(BlueprintReadOnly) float FatigueLean=0;
    UPROPERTY(BlueprintReadOnly) float Faint=0;
    UPROPERTY(BlueprintReadOnly) float Carry=0;
    UPROPERTY(BlueprintReadOnly) float HandSide=1;
    UPROPERTY(BlueprintReadOnly) float Interact=0;
    UPROPERTY(BlueprintReadOnly) float Guard=0;
    UPROPERTY(BlueprintReadOnly) float Emit=0;
    UPROPERTY(BlueprintReadOnly) bool bFirst=false;
    UPROPERTY(BlueprintReadOnly) bool bPack=false;
    uint8 PackTier=0;
    bool bField=false;
    // Local, unreplicated hand target for a single-player station. No camera or root motion.
    FVector DeskPalm=FVector::ZeroVector;
    float DeskReach=0,DeskTurn=0,TowGrip=0;
    bool bShelfReach=false,bWatchReach=false,bReader=false;
    float Focus=0,SwitchHands=0;
    float IndexFlex=0; // Visible finger travel only. Never delays or authorizes a shot.
    float Single=0,Crowded=0,Cast=0,Turn=0,EyeLevel=159;
    float CoverYaw=0;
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
    FVector GripTarget(int32 Side)const;
    static FVector MagazineHome(){return FVector(8.23,0,-1.75);}
    FVector MagazinePalm()const{return FVector(-6.4,-HandSide*3.7,-5.9);}
    void GloveWeights(struct FRidgeGripWeights& Both)const;
    void PoseGloves(class USkeletalMeshComponent* Body)const;
    void PoseFace(class USkeletalMeshComponent* Body)const;
    // Driven by the timed game action, never by a second inventory or timer.
    float ReloadPhase=-1.f,DrawPhase=-1.f;
    float BoltPhase=-1.f;
    static FVector SlideAt(float T){return FVector(5.28-5.68*T,0.,8.34);}
    static FVector CasePort(){return FVector(5.8,3.08,8.34);}
    float BoltTravel()const
    {
        return FMath::SmoothStep(.31f,.59f,BoltPhase)-FMath::SmoothStep(.655f,.77f,BoltPhase);
    }
    float BoltReach()const
    {
        return FMath::SmoothStep(0.f,.29f,BoltPhase)-FMath::SmoothStep(.65f,.995f,BoltPhase);
    }
    float BoltClasp()const
    {
        return FMath::SmoothStep(.19f,.34f,BoltPhase)-FMath::SmoothStep(.61f,.71f,BoltPhase);
    }
    FVector BoltPalm()const
    {
        // The fingertips unhook before the spring drives the handle forward.
        const float DrawBack=FMath::SmoothStep(.31f,.59f,BoltPhase);
        return SlideAt(DrawBack)+FVector(-5.29,-HandSide*8.45,-.15);
    }
    // Sling, fetch, pull and follow-through use one timeline for the two hands.
    float Fetch=0,Pinch=0,Wind=0,PitchOut=0,OpenPalm=0,Underarm=0;
    float CastTop=0,TabDraw=0;
    // Local glove frame for the Enclose pose. The held mesh uses its inverse.
    FVector CastPalm()const{return FVector(-7.74,HandSide*4.30,-.4);}
    FQuat CastWrist()const{return FRotator(80.f,-HandSide,.2f*HandSide).Quaternion();}
    FVector TabLocation()const
    {
        return FVector(-2.-.94*TabDraw,-HandSide*(1.8+8.*TabDraw),CastTop+1.4*TabDraw);
    }
    float Sling=0.f,PressHold=0.f,PressHand=0.f,PressBeat=-1.f;
    float Blade=0.f,BladeSwing=-1.f;
    float SideDraw=0.f,PistolReload=-1.f;
    // Continuous, reversible travel between the right (belt side) and left hand.
    float PistolLeft=0.f;
    bool PassingPistol()const{return PistolLeft>0.f&&PistolLeft<1.f;}
    int32 Pistol=0;
    static FTransform SideGrip(float Side)
    {
        return FTransform(FRotator(-81.672f,-17.200f*Side,27.967f*Side),FVector(4.386f,18.004f*Side,78.812f));
    }
    static FTransform HipSeat()
    {
        return FTransform(FRotator(-45.843f,-132.284f,175.474f),FVector(-21.942f,18.416f,86.771f));
    }
    FRidgeAidPose Aid;
    // DockKnife has a grip-centred origin. Share the sculpted grip pose
    // between the socket placement and the animation solver.
    static FTransform KnifeGrip(float Side)
    {
        return FTransform(FRotator(-25.779,1.318*Side,48.806*Side),FVector(.377,18.47*Side,82.673));
    }
    bool bSeatAfterPack=false;
    int32 PackStyle=INDEX_NONE;
    int32 ExchangeOld=INDEX_NONE,ExchangeNew=INDEX_NONE;
    FVector KeepPoint=FVector::ZeroVector,TakePoint=FVector::ZeroVector;
    float PocketReach()const
    {
        if(bSeatAfterPack)return 0.f;
        return FMath::SmoothStep(.285f,.485f,ReloadPhase)-FMath::SmoothStep(.627f,.795f,ReloadPhase);
    }
    float FreeFingers()const
    {
        return FMath::SmoothStep(.478f,.521f,ReloadPhase)-FMath::SmoothStep(.595f,.636f,ReloadPhase);
    }
    FTransform PocketPose(float CarryPhase)const
    {
        const float Along=FMath::SmoothStep(.513f,.599f,CarryPhase);
        const float CarryArc=4.f*Along*(1.f-Along);
        const float Lift=FMath::SmoothStep(.285f,.393f,CarryPhase)-FMath::SmoothStep(.393f,.506f,CarryPhase)
            +FMath::SmoothStep(.614f,.717f,CarryPhase)-FMath::SmoothStep(.717f,.792f,CarryPhase);
        return FTransform(FRotator(6.f+4.f*Lift,HandSide*(69.f-16.f*CarryArc),-9.f*HandSide),
            FMath::Lerp(KeepPoint,TakePoint,Along)+FVector(2.*Lift+6.*CarryArc,0,13.*Lift+10.*CarryArc));
    }
    float PressLoad=0.f,ReturnPocket=0.f,BatchShift=0.f,Unclasp=0.f;
    int32 InPalm=0;
    uint8 PalmFamily[3]={};
    FVector AmmoReach=FVector::ZeroVector;
    float ThumbDrive()const
    {
        if(PressBeat<0.f)return 1.f-.82f*Unclasp;
        // The thumb rolls farther to collect the inner round. Let the
        // pad settle a little longer as the magazine fills.
        const float OpenBy=.245f+.023f*InPalm;
        const float PushAt=.443f+.034f*PressLoad+.012f*(3-InPalm);
        return 1.f-FMath::SmoothStep(.015f,OpenBy,PressBeat)+FMath::SmoothStep(PushAt,.94f,PressBeat);
    }
    float FeedTravel()const{return FMath::SmoothStep(.075f,.445f,PressBeat);}
    float ReturnArc()const
    {
        if(PressBeat<0.f)return 0.f;
        return FMath::SmoothStep(.015f,.355f,PressBeat)-FMath::SmoothStep(.445f,.93f,PressBeat);
    }
    float Pressure()const
    {
        return (FMath::SmoothStep(.57f,.88f,PressBeat)-FMath::SmoothStep(.91f,1.f,PressBeat))*(.55f+.45f*PressLoad);
    }
    // Glove pads from the matching Gather and ThumbPress morph at ring 6.
    FVector ThumbPad()const
    {
        return FMath::Lerp(FVector(6.42,-HandSide*4.88,-8.75),
            FVector(5.12,-HandSide*6.53,-7.71),ThumbDrive());
    }
    // The chest stops bending before the view reaches its limits. Both palms
    // and the magazine still work in the same frame, independent of free look.
    FQuat PackingFrame()const{return FRotator(PackPitch,WorkYaw,0).Quaternion();}
    FQuat WorkingTurn()const
    {
        const float Lift=ReturnArc();
        const float Roll=Lift*(InPalm-2);
        return PackingFrame()*
            FRotator(46.f+Lift*(4.f+InPalm)+BatchShift*2.f+3.f*Roll-6.f*Unclasp,
                -HandSide*(117.f+Lift*(5.f+1.4f*InPalm)-3.f*Pressure()+2.8f*Roll-5.f*Unclasp),
                HandSide*(-79.f+BatchShift*2.5f-Lift*6.f-Pressure()*3.f-4.6f*Roll+10.f*Unclasp)).Quaternion();
    }
    FVector FeedPoint()const
    {
        const float Lift=ReturnArc();
        return FVector(1.15+Lift*(.25+.4*InPalm)-.75*Unclasp,
            HandSide*(.07+Lift*(.49+.68*InPalm)+2.9*Unclasp),
            7.44+Lift*(1.42+.27*InPalm)-.20*Pressure()-.24*ThumbDrive()+1.15*Unclasp);
    }
    FQuat PackingFacing()const
    {
        const float Lift=ReturnArc();
        return PackingFrame()*
            FRotator(-4.f+BatchShift*2.2f+Pressure()*1.1f,
                HandSide*(49.f+BatchShift*3.5f-Lift*1.6f),
                -HandSide*(8.f+3.f*Lift+2.8f*Pressure())).Quaternion();
    }
    FTransform SlingMount()const
    {
        return FTransform(FRotator(-67.f,13.f*HandSide,-79.f*HandSide),
            FVector(4.+13.*Prone,HandSide*(29.+6.*Prone),-15.+13.*Prone));
    }
    FVector SupportOffset()const
    {
        return FMath::Lerp(MagazinePalm(),FVector(-6.92,-HandSide*3.86,-1.64),PressHold);
    }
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
    FTransform SlotFrame(const USkeletalMeshComponent* Body,float CarryPhase)const;
    bool bEyePose=false;
    // The hands are solved from the eyes: the local player, and every runner in
    // a match, so that others see the same hold the runner has.
    bool bSightFrame=false;
    // Lowest pitch that keeps a prone runner's rifle over the ground.
    float GroundTilt=-76.f;
    // Off duty and in the depot: the rifle held low across the body, a chest
    // rig or vest to rest empty hands on, and a stand that is turned by hand.
    float Ready=0,Stand=0;
    bool bRig=false;
    bool bFrontGrip=false,bWideGuard=false;
    static constexpr float LeanRoll=6.35f;
    float RigHold(bool Left)const
    {
        const float At=FMath::Fmod(IdleTime,38.7f)-(Left?0.f:.35f);
        return bRig?FMath::SmoothStep(6.2f,7.3f,At)-FMath::SmoothStep(18.8f,20.1f,At)+
            FMath::SmoothStep(27.5f,28.6f,At)-FMath::SmoothStep(35.8f,37.1f,At):0.f;
    }
    // Anything that takes the body out of standing at ease, each from 0 to 1.
    float Occupied()const
    {
        return Stride+Crouch+Prone+Slide+Airborne+Landing+FMath::Abs(Dodge)+Interact+Guard+Emit+Up+DeskReach+
            ReloadWeight()+Sling+Focus+Seat+Faint+FMath::Abs(Lean)+FMath::Abs(Reach);
    }
    // A desk reach, or the hauling hand still letting go of the webbing.
    float Reaching()const{return FMath::Max(DeskReach,TowGrip);}
    // Hands that are packing, drawing, throwing or towing are not at rest either.
    float Handling()const{return FMath::Max(PressHold,PressHand)+ReturnPocket+Fetch+TowGrip+Cast+Single+DrawWeight()+Aid.Blend;}
    // The shoulder can carry the butt only while both hands are on the rifle.
    float ShoulderMount()const
    {
        if(!bSightFrame||!bField)return 0.f;
        return FMath::SmoothStep(.1f,.98f,Carry)*(1.f-FMath::SmoothStep(0.f,1.f,
            Handling()+ReloadWeight()+Sling+Slide+Ledge.Weight+Crowded+Interact+RunHold));
    }
    // Both the sight line and the socket must clear the upturned collar.
    // The cheek rests further out as the folded torso shortens the reach.
    float StockClearance(float Low,float Crouched)const
    {
        const float Down=FMath::SmoothStep(18.f,46.f,-PackPitch);
        const float Lift=FMath::SmoothStep(12.f,40.f,PackPitch);
        return .78f+.16f*Low+Crouched*(1.17f-1.48f*Down-1.17f*Lift);
    }
    float TorsoPitch(float Low,float Crouched)const
    {
        const float Pitch=FMath::Clamp(PackPitch,-53.f,44.f);
        const float Weight=Pitch>0.f?1.f-.28f*Low-.33f*Crouched:1.f-Low-.61f*Crouched;
        return Pitch*Weight;
    }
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
        if(InHand)
        {
            const float Breathe=FMath::Sin(IdleTime*1.71f+.35f*FMath::Sin(IdleTime*.63f));
            LinkRotation=FRotator(-24+1.3*Breathe,-29.+1.65*FMath::Sin(IdleTime*.84f),-12+.95*Breathe);
        }
    }
    FTransform MagazineTransform(const class USkeletalMeshComponent* Body,const FTransform& Frame)const;
    FTransform AccessoryTransform(const class USkeletalMeshComponent* Body,const FQuat& Orientation)const;
    UPROPERTY(BlueprintReadOnly) float Up=0;
    UPROPERTY(BlueprintReadOnly) float UpAlpha=0;
    UPROPERTY(BlueprintReadOnly) float UpHeight=0;
    UPROPERTY(BlueprintReadOnly) float LipForward=0;
    UPROPERTY(BlueprintReadOnly) bool bVault=false;
};
