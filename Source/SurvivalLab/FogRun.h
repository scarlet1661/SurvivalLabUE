#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "FogPath.h"
#include "FogRecord.h"
#include "FogRun.generated.h"

class ARidgeController;
class AFogPoint;

// The standalone round is authoritative. Human and AI issue identical requests.
UCLASS()
class SURVIVALLAB_API AFogRun : public AActor
{
    GENERATED_BODY()
public:
    AFogRun();
    virtual void BeginPlay()override;
    virtual void Tick(float Dt)override;
    virtual void EndPlay(const EEndPlayReason::Type Reason)override;

    UPROPERTY(Transient) TObjectPtr<UFogVoyage> Voyage;
    UPROPERTY(Transient) TObjectPtr<ARidgeController> Local;
    UPROPERTY(Transient) TMap<int32,TObjectPtr<AFogPoint>> Points;
    UPROPERTY(Transient) TObjectPtr<AFogPoint> Parcel;
    FFogPath Path;
    TWeakObjectPtr<class AStaticMeshActor> Water[2];
    TWeakObjectPtr<class UMaterialInstanceDynamic> WaterSkin[2];
    int32 WakeCursor[2]={};
    TArray<int32> LastFootfall;
    void TickTide();
    void TickSupply();
    FVector SupplyLocation()const;
    int32 RivalContract(FFogRunner& Who,float Reserve);
    bool AttendGoal(FFogRunner& Who);
    bool SwapItem(FFogRunner& Who,FFogCache& Bin,int32 Index);
    TArray<FVector> Hint;
    float NextHint=0;
    bool bReady=false;
    bool bMapFault=false;
    FFogRound& R()const{return Voyage->Round;}
    FFogRunner& Player()const{return R().Runners[0];}
    AFogPoint* Node(int32 Id)const;
    FVector Spot(int32 Id)const;
    int32 Near(const FFogRunner& Who,bool bIncludeExits=true)const;
    int32 NearestGate(const FFogRunner& Who)const;
    int32 Objective()const;
    int32 Assignment()const;
    void Recycle(int32 Id);
    bool TakeOne(FFogRunner& Who,int32 Item);
    bool Stow(int32 Item);
    bool CanLeaveHome(const FFogRunner& Who)const;
    FString Prompt()const;
    FString GateNote(int32 Gate,const FFogRunner& Who)const;
    float GateTime(int32 Id)const;
    bool Open(int32 Gate,const FFogRunner& Who)const;
    void Use(int32 Id);
    void Action(int32 Id,EFogActivity Kind);
    void Pulse(int32 Id);
    void Tool(int32 Id);
    void SendHome(bool bKeep);
    void EndRound(EFogOutcome Outcome);
    bool Settle();
    bool Protect(int32 Item);
    void Remove(int32 Item);
    void ApplyCargo(FFogRunner& Who);
    bool CanTake(const FFogRunner& Who,int32 Item)const;
    void Plan(int32 Id);
    void Tag(int32 Victim,int32 From);
    float TimeLeft()const{return R().Limit-R().Elapsed;}

private:
    void Prepare();
    void MakeCache(int32 Id,const FVector& At);
    void SetUp(FFogRunner& Who,ARidgeCharacter* Body,bool bRestore);
    void RestorePilot(int32 Id,bool bRestore);
    AFogPoint* PlaceDrop(FFogCache& Cache);
    void FinishSearch(FFogRunner& Who,int32 Single=-1);
    void Stamp(FFogRunner& Who,const FFogCache& Cache);
    void Abort(FFogRunner& Who);
    void Notify(int32 Id,const FString& Text);
    void TickRound(float Dt);
    void TickRunner(FFogRunner& Who,float Dt);
    void TickPilot(FFogRunner& Who);
    void TickPulses(float Dt);
    void TickTransport();
    void Resolve(FFogRunner& Who,EFogOutcome Status);
    void Drop(FFogRunner& Who);
};
