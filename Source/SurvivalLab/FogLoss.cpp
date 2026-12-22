#include "FogRun.h"
#include "FogPoint.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogStyle.h"
#include "Camera/CameraTypes.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/PoseableMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

// This transient point shares the rival's physics and outfit, but is never
// inserted into the searchable caches. The receipt owns the only item data.
void AFogRun::BeginLoss()
{
    auto& Me=Player();
    auto* Pawn=Me.Body.Get();
    if(!Pawn)return;
    LossAge=0.f;
    LossEye=Pawn->LastCam;
    LossLook=Pawn->LastHeading;
    LossHead=LossEye;LossChest=LossEye-FVector(0,0,34);
    LossSide=(Me.FallPush|Pawn->GetActorRightVector())>0?-1.f:1.f;
    LossPose.FallenId=0;
    LossPose.Position=Pawn->FootPoint();
    for(int Slot=0;Slot<FogStore::Safe;++Slot)
    {
        if(!Me.Worn.Rank[Slot])continue;
        LossPose.Equipment|=1<<Slot;
        LossPose.Rating.Rank[Slot]=FMath::Abs(Me.Worn.Rank[Slot]);
        LossPose.Rating.Details[Slot]=Me.Worn.Details[Slot];
    }
    LossBody=GetWorld()->SpawnActor<AFogPoint>(LossPose.Position,FRotator::ZeroRotator);
    if(LossBody)LossBody->BeginFall(LossPose,*Pawn,Me.FallPush);
    // Copy the final live pose and linear velocity BEFORE stopping the capsule.
    Pawn->SetActorEnableCollision(false);
    Pawn->GetCharacterMovement()->DisableMovement();
    Pawn->SetActorHiddenInGame(true);
    Pawn->SetActorTickEnabled(false);
    if(!LossBody||!LossBody->Falling)
    {
        UE_LOG(LogTemp,Error,TEXT("FOG_LOSS failed to create local skeletal fall"));
        LossAge=FogLossTime::BlackAt;
    }
    else
    {
        LossHead=LossBody->Falling->GetSocketLocation(TEXT("Head"));
        LossChest=LossBody->Falling->GetSocketLocation(TEXT("Chest"));
    }
}

void AFogRun::TickLoss(float Dt)
{
    if(!ShowingLoss()||Dt<=0.f)return;
    const float Before=LossAge;
    LossAge=FMath::Min(LossAge+Dt,FogLossTime::ReportAt);
    if(LossBody)
    {
        LossBody->FollowFall(LossPose,Dt);
        const USkinnedMeshComponent* Body=LossBody->Falling?
            static_cast<USkinnedMeshComponent*>(LossBody->Falling.Get()):LossBody->Rest.Get();
        if(Body)
        {
            const float Alpha=1.f-FMath::Exp(-21.f*Dt);
            LossHead=FMath::Lerp(LossHead,Body->GetSocketLocation(TEXT("Head")),Alpha);
            LossChest=FMath::Lerp(LossChest,Body->GetSocketLocation(TEXT("Chest")),Alpha);
        }
    }
    if(Before<1.44f&&LossAge>=1.44f)FieldCue(TEXT("loss"),.39f);
    if(!ShowingLoss())
    {
        BookStart=GetWorld()->GetRealTimeSeconds();
        Local->SetCapture(false);
        UGameplayStatics::SetGamePaused(this,true);
    }
}

void AFogRun::LossCamera(FMinimalViewInfo& Shot)const
{
    // Retract along a short shoulder arc, keeping the actual falling head
    // in frame. No independent orbit or free aim after control is lost.
    const auto Basis=FRotator(0,LossLook.Yaw,0);
    const float Pull=FMath::SmoothStep(.015f,.45f,LossAge);
    const auto Aim=FMath::Lerp(LossHead,LossChest,.64*Pull);
    const auto Boom=Basis.RotateVector(FVector(-119.,LossSide*84.,48.));
    const auto Position=FMath::Lerp(LossEye,Aim+Boom,double(Pull));
    FCollisionQueryParams Params(SCENE_QUERY_STAT(LossCamera),false,Player().Body.Get());
    Params.AddIgnoredActor(LossBody.Get());
    FHitResult Contact;
    const bool Blocked=GetWorld()->SweepSingleByChannel(Contact,Aim,Position,FQuat::Identity,
        ECC_Camera,FCollisionShape::MakeSphere(5.5f),Params);
    Shot.Location=Blocked?Contact.Location:Position;
    const auto Focus=Aim+Basis.Vector()*(84.*(1.-Pull));
    auto Angle=(Focus-Shot.Location).Rotation();
    Angle.Roll=LossSide*6.*FMath::Sin(FMath::Min(double(LossAge)*3.6,UE_DOUBLE_PI));
    Shot.Rotation=FQuat::Slerp(LossLook.Quaternion(),Angle.Quaternion(),Pull).Rotator();
    Shot.FOV=FMath::Lerp(Local->LensDegrees(80.f),69.f,Pull);
    Shot.bConstrainAspectRatio=false;
    auto& Grade=Shot.PostProcessSettings;
    Grade.bOverride_ColorSaturation=true;
    Grade.ColorSaturation=FVector4(1.,.995,.985,.92-.46*Pull);
    Grade.bOverride_VignetteIntensity=true;
    Grade.VignetteIntensity=.16f+.61f*Pull;
    Shot.PostProcessBlendWeight=1.f;
}

void ARidgeHUD::LossTransition(AFogRun* Run)
{
    using namespace FogStyle;
    const auto& S=Run->R();
    const float T=Run->LossAge;
    const float Fade=FMath::SmoothStep(.52f,FogLossTime::BlackAt,T);
    const float PaperIn=FMath::SmoothStep(1.45f,1.72f,T)*(1.f-FMath::SmoothStep(2.42f,2.71f,T));
    const float Reveal=FMath::SmoothStep(2.78f,FogLossTime::ReportAt,T);
    Panel(0,0,Width,Height,Opacity(FLinearColor::Black,Fade*(1.f-Reveal)));
    if(PaperIn<=0)return;
    const float X=Width*.5f,Y=Height*.485f;
    const float Span=114.f*FMath::SmoothStep(1.42f,1.96f,T);
    Ink(X-Span,Y-42,X+Span,Y-42,Opacity(Brass,PaperIn*.75f),1.f);
    Type(TEXT("你已阵亡"),X-200,Y,400,42,Opacity(Ivory,PaperIn),Heavy,.5f);
    const auto Where=(S.MapId?FString(TEXT("沉泵湾")):FString(TEXT("北岭转运站")))+TEXT("     /     ")+Fog::Time(S.Elapsed);
    Type(Where,X-220,Y+46,440,17,Opacity(Ash,PaperIn),Body,.5f);
}
