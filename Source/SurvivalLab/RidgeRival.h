#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "RidgeTypes.h"
#include "RidgeRival.generated.h"

class ARidgeCharacter;
namespace RidgeRace
{
    FVector Eyes(const ARidgeCharacter& Ch);
    bool Visible(const ARidgeCharacter& Ch,const ARidgeCharacter& Other,const FVector& From,
                 const FVector& Facing,double MinDot,double Radius,FVector& Point);

    // Whether the rifle is held up. Begin late in the reaction to an actual
    // sighting, ride over a short break in view, and come down at once when
    // the hands or feet have other work. Remembers times only, never a place.
    inline bool HoldSights(bool Up,bool Free,bool Seen,float Now,float ReactAt,float Lead,float LastSeenAt)
    {
        if(!Free)return false;
        return Seen?Up||Now>=ReactAt-Lead:Up&&Now-LastSeenAt<.42f;
    }
}

/**
 * A server-side player of the relay competition. This controller only contributes
 * input. The possessed Ridge character still owns all motion, costs and outcomes.
 * Points are world-space foot positions, in visiting order, including the return.
 */
UCLASS(Blueprintable)
class SURVIVALLAB_API ARidgeRivalController : public AAIController
{
    GENERATED_BODY()
public:
    ARidgeRivalController(const FObjectInitializer& ObjectInitializer=FObjectInitializer::Get());

    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category="Ridge|Rival")
    void SetRoute(const TArray<FVector>& Points,bool bLoop=true,int32 Seed=1);

    // Set after SetRoute. An explicit list replaces automatic gym-station use.
    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category="Ridge|Rival")
    void SetInteractionStops(const TArray<int32>& Indices);

    UFUNCTION(BlueprintCallable,BlueprintAuthorityOnly,Category="Ridge|Rival")
    void StopRace();

    UFUNCTION(BlueprintPure,Category="Ridge|Rival")
    bool IsRacing()const{return Route.IsValidIndex(RouteIndex);}

    UFUNCTION(BlueprintPure,Category="Ridge|Rival")
    int32 GetRouteIndex()const{return RouteIndex;}

    UFUNCTION(BlueprintPure,Category="Ridge|Rival")
    int32 GetLapCount()const{return Laps;}

    UFUNCTION(BlueprintPure,Category="Ridge|Rival")
    int32 GetActionCount(FName Action)const{return ActionCounts.FindRef(Action);}

    UFUNCTION(BlueprintPure,Category="Ridge|Rival")
    FString GetActionSummary()const;

    // Bind the SAME handlers as the human's controls. Neither callback grants
    // points or accepts a target. Interact and Signal count requests, not awards.
    FSimpleDelegate OnInteract;
    FSimpleDelegate OnSignal;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival")
    bool bExpert=false;
    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival",meta=(ClampMin="0",ClampMax="3"))
    int32 SkillRank=0;
    bool HasContact()const{return VisibleRunner.IsValid();}
    // Non-zero only during a fresh line-of-sight checked signal.
    float ContactRange()const{return ConfirmedRange;}

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival",meta=(ClampMin="0.0"))
    float SightRadius=1950.f;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival",meta=(ClampMin="5",ClampMax="89"))
    float HalfViewDegrees=57.f;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival",meta=(ClampMin="0.08"))
    float ReactionSeconds=.22f;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival",meta=(ClampMin="0.25"))
    float SignalInterval=.83f;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival",meta=(ClampMin="0.55"))
    float StopSeconds=1.2f;
    float StopRadius=50.f;
    bool bWatching=false;
    void Watch();
    void SettleForPacking(){bEaseOff=true;}
    void Face(ARidgeCharacter& Ch,const FVector& Direction,float Dt);
    // Set by the match each tick: reloading, treating, throwing, searching,
    // rushing or an injury that keeps this runner from using the rifle.
    bool bHandsBusy=false;
    // Decisions consume the last observed range only after the reaction delay.
    float SeenRange(float Now)const{return HasContact()&&Now>=ReactAt?ObservedDistance:0.f;}
    int32 PullCase=INDEX_NONE;
    float GripUntil=0.f,NextGrip=0.f;
    bool BackStep=false;

    UPROPERTY(EditAnywhere,BlueprintReadWrite,Category="Ridge|Rival",meta=(ClampMin="60",ClampMax="540"))
    float TurnDegreesPerSecond=305.f;

    virtual void Tick(float DeltaTime) override;
    virtual void UpdateControlRotation(float DeltaTime,bool bUpdatePawn=true) override;

protected:
    virtual void OnPossess(APawn* InPawn) override;
    virtual void OnUnPossess() override;

private:
    enum class EPlay : uint8 { Travel, Feint, SideStep, Jump, Slide, Dive, Recover };
    TArray<FVector> Route;
    TSet<int32> Stops;
    int32 RouteIndex=INDEX_NONE;
    int32 Laps=0;
    bool bLoopRoute=false;
    bool bManualStops=false;
    bool bUsedStop=false;
    bool bEaseOff=false;
    bool bSights=false;
    float Dwell=0;
    FRandomStream Choices;

    TMap<FName,int32> ActionCounts;
    FName LastGait=NAME_None;
    ERidgeStance LastStance=ERidgeStance::Standing;
    ERidgeAction LastTransit=ERidgeAction::Free;
    int32 LastLean=0,LastReach=0;
    bool bLastSlow=false,bLastLook=false;

    EPlay Play=EPlay::Travel;
    int32 MoveSide=1;
    int32 ComboIndex=0;
    float PlayStarted=0,NextPlay=0,NextLook=0,LookEnds=0,NextItem=0;
    bool bDoSecondMove=false;
    float NextScan=0,ReactAt=0,NextPulse=0,ConfirmedRange=0;
    TWeakObjectPtr<ARidgeCharacter> VisibleRunner;
    FVector ObservedPoint=FVector::ZeroVector;
    float ObservedDistance=0,LastSeenAt=-100,LastDuel=-100;
    FVector SampledVelocity=FVector::ZeroVector;
    FVector Detour=FVector::ZeroVector;
    float DetourUntil=0;
    int32 PassSide=0;
    float HoldStart=0,LastProgress=0;
    double Closest=0;

    void Count(FName Action);
    void ObserveActions(const ARidgeCharacter& Ch);
    void AdvancePoint(float Now);
    bool ProcessStop(ARidgeCharacter& Ch,float Dt,float Now,double Distance);
    void Scan(const ARidgeCharacter& Ch,float Now);
    void TrySignal(ARidgeCharacter& Ch,float Now);
    void Sights(ARidgeCharacter& Ch,float Now,bool bFree);
    void UseKit(ARidgeCharacter& Ch,float Now);
    FVector Steer(ARidgeCharacter& Ch,FVector Heading,double Distance,float Now,bool& bClimb);
    void ChoosePlay(ARidgeCharacter& Ch,float Now,const FVector& Heading);
    void Drive(ARidgeCharacter& Ch,FVector Heading,double Distance,float Now,float Dt,bool bClimb);
};
