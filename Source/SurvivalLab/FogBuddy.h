#pragma once
#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "FogRun.h"
#include "FogBuddy.generated.h"

class AFogRun;
class ARidgeCharacter;
struct FFogRunner;

UENUM()
enum class EFogAidOrder : uint8 { Assist, Tow, Stop, Permit, Self, Evacuate };

UENUM()
enum class EFogFireKey : uint8 { Press, Release, Aim, Lower, Reload };

// Only the physical action is public. Health, inventory and progress are sent
// to the owning machine. A request never contains an amount or a result.
USTRUCT()
struct FFogPresence
{
    GENERATED_BODY()
    UPROPERTY() int32 Id=-1;
    UPROPERTY() int32 Crew=-1;
    UPROPERTY() int32 Pulling=-1;
    UPROPERTY() int32 CarriedBy=-1;
    UPROPERTY() int32 Helping=-1;
    UPROPERTY() int32 Remedy=-1;
    UPROPERTY() uint8 Gesture=0;
    UPROPERTY() uint8 Outcome=0;
    UPROPERTY() bool bAsking=false;
    UPROPERTY() bool bDown=false;
    UPROPERTY() bool bLeaving=false;
    UPROPERTY() bool bReady=false;
    UPROPERTY() bool bArmed=false;
    UPROPERTY() bool bAiming=false;
    UPROPERTY() bool bWorkingAtDesk=false;
    UPROPERTY() uint8 BoltAt=0;
    UPROPERTY() FVector_NetQuantize10 Stow=FVector::ZeroVector;
    UPROPERTY() FVector_NetQuantize10 Take=FVector::ZeroVector;
    UPROPERTY() uint8 ReloadAt=0;
};

// Owner-only preview, never a client choice of patient state or inventory slot.
USTRUCT()
struct FFogAidPreview
{
    GENERATED_BODY()
    UPROPERTY() int32 Patient=-1;
    UPROPERTY() int32 Item=-1;
    UPROPERTY() int32 Region=-1;
    static constexpr int32 Wake=-2;
    bool For(int32 Id)const{return Id>=0&&Id==Patient&&(Item==Wake||Item>=0);}
};

USTRUCT()
struct FFogBuddyReport
{
    GENERATED_BODY()
    UPROPERTY() int32 Tick=0;
    UPROPERTY() int32 HP=100;
    UPROPERTY() int32 Awareness=100;
    UPROPERTY() int32 Supplies=0;
    UPROPERTY() int32 Rescues=0;
    UPROPERTY() FFogAidPreview Personal;
    UPROPERTY() FFogAidPreview Assistance;
    UPROPERTY() int32 ActiveItem=-1;
    UPROPERTY() bool bUnexamined=false;
    UPROPERTY() bool bAidStopped=false;
    UPROPERTY() bool bAidDone=false;
    UPROPERTY() bool bOwnSupply=false;
    UPROPERTY() FFogAidPreview RecentAid;
    UPROPERTY() int32 Region=-1;
    UPROPERTY() int32 Bandager=-1;
    UPROPERTY() int32 Gate=-1;
    UPROPERTY() int32 Phase=0;
    UPROPERTY() int32 Bonus=0;
    UPROPERTY() uint8 Ammo=0;
    UPROPERTY() uint8 Spares=0;
    UPROPERTY() uint8 ReadyCount=0;
    UPROPERTY() uint8 Present=0;
    UPROPERTY() bool bLive=false;
    UPROPERTY() uint8 Defeats=0;
    UPROPERTY() uint8 Step=0;
    UPROPERTY() bool bBleed=false;
    UPROPERTY() bool bWake=false;
    UPROPERTY() bool bMove=true;
};

UCLASS()
class SURVIVALLAB_API UFogBuddy : public UActorComponent
{
    GENERATED_BODY()
public:
    UFogBuddy();
    void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& Out)const override;
    UPROPERTY(Replicated) FFogPresence Mark;
    UPROPERTY(Replicated) FFogBuddyReport Info;
    UPROPERTY(Replicated) FFogManifest Cargo;
    UFUNCTION(Server,Reliable) void Trade(EFogTrade Op,int32 Target,int32 Visit);
    UFUNCTION(Client,Reliable) void ReceiveSlip(const FFogSlip& Receipt);
    int32 LeavingAt=INDEX_NONE;
    UPROPERTY(Replicated) FVector_NetQuantize10 TowLocation;
    UFUNCTION(Server,Reliable) void Ready(bool Prepared);
    UFUNCTION(Server,Reliable) void Control(EFogFireKey Key);
    UFUNCTION(NetMulticast,Unreliable) void Discharge(FVector_NetQuantize10 Origin,FVector_NetQuantizeNormal Direction);
    UFUNCTION(NetMulticast,Unreliable) void Struck(FVector_NetQuantizeNormal Direction,int32 RegionIndex,int32 Damage,int32 Stopped);
    void StepWeapon(AFogRun& Run,FFogRunner& W,float Dt);
    void Swap(AFogRun& Run,FFogRunner& W);
    bool bTrigger=false,bAim=false;
    float LastFireCommand=-1.f;
    float DeskGesture=0.f;
    UFUNCTION(Server,Reliable) void Order(EFogAidOrder Action,int32 Target);
    static AFogRun* Field(const UObject* World);
    static int32 Nearest(ARidgeCharacter& Body);
    UFUNCTION(Server,Reliable) void ConfirmAid(int32 Target,int32 PreviewItem,int32 PreviewRegion);
    void ReceiveOrder(EFogAidOrder Action,int32 Target,int32 PreviewItem,int32 PreviewRegion);
    void Request(AFogRun& Run,EFogAidOrder Action,int32 Target,int32 PreviewItem=-1,int32 PreviewRegion=-1);
    void Step(AFogRun& Run,FFogRunner& W,float Dt);
    void Report(AFogRun& Run,FFogRunner& W);
    void Release(AFogRun& Run);
    void Show(ARidgeCharacter& Body);
    UPROPERTY(Transient) FFogTether Strap;
    void Towing(ARidgeCharacter& Ch,float Dt);
    bool Busy()const{return Mark.Helping>=0||Mark.Pulling>=0||Mark.CarriedBy>=0||Mark.bLeaving||
        Info.Bandager>=0||Mark.Outcome!=0||Mark.bDown;}
    static constexpr float EvacSeconds=15.f;
    static constexpr int32 PartnerCare=-2;
    bool bMovingPatient=false;
    float LastRequest=-1.f;
    int32 Bandager=-1;
    int32 Treatment=-1,Site=-1,Wound=-1,Cell=-1;
    float WakeTime=0.f;
    double AidStoppedUntil=-1.,AidDoneUntil=-1.;
    bool bDressed=false;
};
