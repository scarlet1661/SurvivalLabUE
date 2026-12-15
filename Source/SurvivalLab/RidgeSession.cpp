#include "RidgeSession.h"
#include "FogRun.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "GameFramework/PlayerStart.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"
#include "Components/SceneComponent.h"
#include "Components/BoxComponent.h"

ARidgeBarrier::ARidgeBarrier()
{
    Shape=CreateDefaultSubobject<UBoxComponent>(TEXT("Solid"));
    SetRootComponent(Shape);
    Shape->SetBoxExtent(HalfSize);
    Shape->SetCollisionProfileName(TEXT("BlockAll"));
    Shape->SetMobility(EComponentMobility::Static);
    Shape->SetGenerateOverlapEvents(false);
    Shape->SetHiddenInGame(true);
}
void ARidgeBarrier::OnConstruction(const FTransform& T)
{
    Super::OnConstruction(T);
    Shape->SetBoxExtent(HalfSize);
    Tags.Remove(TEXT("Obstacle"));
    for(int32 I=0;I<4;++I)Tags.Remove(FName(*FString::Printf(TEXT("Lane%d"),I)));
    if(Lane>=0)
    {
        Tags.AddUnique(TEXT("Obstacle"));
        Tags.AddUnique(FName(*FString::Printf(TEXT("Lane%d"),Lane)));
    }
}

namespace RidgeItems
{
    struct FData { const TCHAR* Name; float Kg; int32 Cells; };
    static const FData Data[]={
        {TEXT("Water pouch"), .65f, 2}, {TEXT("Training wrap"), .13f, 1},
        {TEXT("Repair patch"), .18f, 1}, {TEXT("Relay log"), .48f, 2},
        {TEXT("Ballast"), 5.f, 4}, {TEXT("Field reader"), .72f, 2}
    };
    static_assert(UE_ARRAY_COUNT(Data)==int32(ERidgeItem::Count));
    static bool IsValidItem(ERidgeItem I){return uint8(I)<uint8(ERidgeItem::Count);}
}
URidgePack::URidgePack()
{
    SetIsReplicatedByDefault(true);
    Items.Init(0,int32(ERidgeItem::Count));
}
FString URidgePack::Label(ERidgeItem I){return RidgeItems::IsValidItem(I)?RidgeItems::Data[int32(I)].Name:TEXT("");}
int32 URidgePack::Cells(ERidgeItem I){return RidgeItems::IsValidItem(I)?RidgeItems::Data[int32(I)].Cells:0;}
float URidgePack::Mass(ERidgeItem I){return RidgeItems::IsValidItem(I)?RidgeItems::Data[int32(I)].Kg:0.f;}
int32 URidgePack::Pieces(ERidgeItem I)const{return Items.IsValidIndex(int32(I))?Items[int32(I)]:0;}
float URidgePack::Kg()const
{
    float Total=CargoKg; for(int32 I=0;I<Items.Num();++I) Total+=Mass(ERidgeItem(I))*Items[I];return Total;
}
int32 URidgePack::Occupied()const
{
    int32 Total=CargoCells; for(int32 I=0;I<Items.Num();++I) Total+=Cells(ERidgeItem(I))*Items[I];return Total;
}
bool URidgePack::Change(ERidgeItem I,int32 Num)
{
    if(!GetOwner()||!GetOwner()->HasAuthority()||!RidgeItems::IsValidItem(I)||Num==0||Num>64||Num< -64)return false;
    const int32 Value=Pieces(I)+Num;
    if(Value<0||Value>64||Occupied()+Cells(I)*Num>Capacity||Kg()+Mass(I)*Num>MaxKg+.0001f)return false;
    Items[int32(I)]=uint8(Value);
    if(I==ERidgeItem::Scanner&&Value==0)bScanner=false;
    GetOwner()->ForceNetUpdate();
    return true;
}
void URidgePack::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(URidgePack, Items);
    DOREPLIFETIME(URidgePack, CargoCells);
    DOREPLIFETIME(URidgePack, CargoKg);
    DOREPLIFETIME(URidgePack, bScanner);
    DOREPLIFETIME(URidgePack, bLeftHand);
}
ARidgePlayerState::ARidgePlayerState()
{
    Pack=CreateDefaultSubobject<URidgePack>(TEXT("Field pack"));
    SetNetUpdateFrequency(14);
}
int32 ARidgePlayerState::Passed()const{return FMath::CountBits64(uint64(LaneBits&15));}
void ARidgePlayerState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(ARidgePlayerState,LaneBits);
    DOREPLIFETIME(ARidgePlayerState,Finishes);
    DOREPLIFETIME(ARidgePlayerState,bSupplied);
    DOREPLIFETIME(ARidgePlayerState,bServiced);
    DOREPLIFETIME(ARidgePlayerState,StartTimeSeconds);
    DOREPLIFETIME(ARidgePlayerState,BestSeconds);
    DOREPLIFETIME(ARidgePlayerState,LastSeconds);
}
URidgeVitals::URidgeVitals(){SetIsReplicatedByDefault(true);}
void URidgeVitals::Exercise(float Effort,float Dt)
{
    if(!GetOwner()->HasAuthority()||Dt<=0)return;
    Status.Hydration=FMath::Max(0.f,Status.Hydration-Dt*(.025f+.21f*Effort));
    const float Rate=Effort>0?-SprintDrain*Effort:Status.Hydration>12?10.f:3.5f;
    Status.Stamina=FMath::Clamp(Status.Stamina+Dt*Rate,0.f,100.f);
    if(Status.Stamina<.1f)bExhausted=true;
    if(Status.Stamina>=28)bExhausted=false;
}
void URidgeVitals::ResetDrill()
{
    if(!GetOwner()->HasAuthority())return;
    Status=FRidgeCondition();
    Status.bDrill=true;
    Status.Zones[2]=40;Status.Zones[5]=55;
    GetOwner()->ForceNetUpdate();
}
bool URidgeVitals::Assist(ERidgeItem I)
{
    if(!GetOwner()->HasAuthority()||!Status.bDrill||(I!=ERidgeItem::Wrap&&I!=ERidgeItem::Patch))return false;
    const int32 Idx=I==ERidgeItem::Wrap?2:5;
    if(Status.Zones[Idx]==100)return false;
    Status.Zones[Idx]=100;
    Status.bAssisted=Status.Zones[2]+Status.Zones[5]==200;
    GetOwner()->ForceNetUpdate();
    return true;
}
void URidgeVitals::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps)const
{
    Super::GetLifetimeReplicatedProps(OutLifetimeProps);
    DOREPLIFETIME(URidgeVitals,Status);
    DOREPLIFETIME(URidgeVitals,bExhausted);
}
ARidgeStation::ARidgeStation()
{
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Station")));
    bReplicates=false;
}
FString ARidgeStation::Prompt(const ARidgeCharacter* V)const
{
    const ARidgePlayerState* R=V?V->Record():nullptr;
    if(!R)return TEXT("");
    switch(Kind)
    {
    case ERidgeStation::Supply:return R->bSupplied?TEXT("Refill practice kit"):TEXT("Collect field kit");
    case ERidgeStation::Recorder:return R->Pack->Pieces(ERidgeItem::Relay)?TEXT("Log collected"):TEXT("Pick up relay log");
    case ERidgeStation::Return:return R->Pack->Pieces(ERidgeItem::Relay)?TEXT("Return relay log"):TEXT("Check run");
    case ERidgeStation::Mannequin:return TEXT("Dummy drill / reset");
    case ERidgeStation::Depot:return TEXT("打开行动基地");
    default:return R->Pack->Pieces(ERidgeItem::Weight)?TEXT("Return ballast"):TEXT("Load ballast   +5 kg");
    }
}
bool ARidgeStation::Activate(ARidgeCharacter* V)
{
    if(!HasAuthority()||!V||V->Nearest()!=this)return false;
    ARidgePlayerState* R=V->Record();if(!R)return false;
    URidgePack* B=R->Pack;
    switch(Kind)
    {
    case ERidgeStation::Supply:
    {
        int32 Added=0;
        for(auto I:{ERidgeItem::Scanner,ERidgeItem::Wrap,ERidgeItem::Patch,ERidgeItem::Canteen})
        {
            const int32 Want=I==ERidgeItem::Canteen?2:1;
            if(B->Pieces(I)<Want && B->Change(I,Want-B->Pieces(I)))++Added;
        }
        if(!Added){V->Say(TEXT("Kit full   /   TAB to inspect"));return false;}
        R->bSupplied=true;
        V->Say(TEXT("Kit ready   /   TAB pack    1 field reader"));break;
    }
    case ERidgeStation::Recorder:
        if(B->Pieces(ERidgeItem::Relay)){V->Say(TEXT("Log secured   /   Return to the orange gate"));return false;}
        if(R->Passed()<1){V->Say(TEXT("First clear one marked obstacle   /   Hold SPACE"));return false;}
        if(!B->Change(ERidgeItem::Relay,1)){V->Say(TEXT("Free two pack cells"));return false;}
        V->Say(TEXT("Relay log secured   /   Return to the orange gate"));break;
    case ERidgeStation::Return:
    {
        if(!B->Pieces(ERidgeItem::Relay)){V->Say(TEXT("Clear a lane and collect the relay log beyond it"));return false;}
        if(!B->Change(ERidgeItem::Relay,-1))return false;
        const float Time=V->Clock()-R->StartTimeSeconds;
        R->LastSeconds=Time;
        if(R->BestSeconds==0||Time<R->BestSeconds)R->BestSeconds=Time;
        ++R->Finishes;
        V->Say(FString::Printf(TEXT("Lap %02d    %.2f s     /     %d of 4 lanes"),R->Finishes,Time,R->Passed()));
        R->LaneBits=0;R->StartTimeSeconds=0;
        break;
    }
    case ERidgeStation::Mannequin:
        if(ARidgeCharacter* D=V->Partner())
        {
            D->Vitals->ResetDrill();
            V->Say(TEXT("Dummy drill active   /   TAB then select wrap and patch"));
        }else return false;
        break;
    case ERidgeStation::Depot:
        if(auto* PC=Cast<ARidgeController>(V->GetController());PC&&GetNetMode()==NM_Standalone)
        {
            PC->Hotkey(EKeys::F6);break;
        }
        return false;
    case ERidgeStation::Locker:
    {
        const bool bHas=B->Pieces(ERidgeItem::Weight)>0;
        if(!B->Change(ERidgeItem::Weight,bHas?-1:1)){V->Say(TEXT("Free four pack cells first"));return false;}
        V->Say(bHas?TEXT("Ballast returned"):TEXT("Ballast packed   /   +5 kg"));break;
    }
    }
    R->ForceNetUpdate();V->OnStationUsed(Kind);return true;
}
ARidgeGymMode::ARidgeGymMode()
{
    DefaultPawnClass=ARidgeCharacter::StaticClass();
    PlayerControllerClass=ARidgeController::StaticClass();
    HUDClass=ARidgeHUD::StaticClass();
    PlayerStateClass=ARidgePlayerState::StaticClass();
}
void ARidgeGymMode::BeginPlay()
{
    Super::BeginPlay();
    if(GetWorld()->GetMapName().EndsWith(TEXT("NorthRidge"))&&GetNetMode()==NM_Standalone)
    {
        GetWorld()->SpawnActor<AFogRun>();
        return;
    }
    for(TActorIterator<ARidgeStation> It(GetWorld());It;++It)
    {
        if(It->Kind!=ERidgeStation::Mannequin)continue;
        FTransform T(FRotator(0,160,0),It->GetActorLocation()+FVector(0,0,93));
        UClass* PartnerClass=TrainingPartner?TrainingPartner.Get():DefaultPawnClass.Get();
        auto* Target=GetWorld()->SpawnActorDeferred<ARidgeCharacter>(PartnerClass,T,nullptr,nullptr,ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
        if(Target){ Target->bMannequin=true;Target->FinishSpawning(T);Target->Vitals->ResetDrill(); }
        break;
    }
}
void ARidgeGymMode::RestartPlayer(AController* NewPlayer)
{
    Super::RestartPlayer(NewPlayer);
    if(auto* Ch=Cast<ARidgeCharacter>(NewPlayer->GetPawn()))Ch->ResetCamera();
}
AActor* ARidgeGymMode::ChoosePlayerStart_Implementation(AController* Player)
{
    TArray<APlayerStart*> Spots;
    for(TActorIterator<APlayerStart> It(GetWorld());It;++It)Spots.Add(*It);
    Spots.Sort([](const APlayerStart& A,const APlayerStart& B){return A.PlayerStartTag.LexicalLess(B.PlayerStartTag);});
    for(int32 I=0;I<Spots.Num();++I)
    {
        APlayerStart* S=Spots[(NextStart++)%Spots.Num()];
        if(!GetWorld()->OverlapBlockingTestByChannel(S->GetActorLocation(),FQuat::Identity,ECC_Pawn,FCollisionShape::MakeCapsule(34,89)))return S;
    }
    return Super::ChoosePlayerStart_Implementation(Player);
}
