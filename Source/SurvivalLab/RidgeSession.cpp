#include "RidgeSession.h"
#include "ClinicBody.h"
#include "FogRun.h"
#include "FogBasin.h"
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
        {TEXT("净水壶"), .55f, 2}, {TEXT("训练绷带"), .13f, 1},
        {TEXT("随身急救包"), .18f, 1}, {TEXT("中继记录"), .48f, 2},
        {TEXT("负重块"), 5.f, 4}, {TEXT("随身读数器"), .72f, 2}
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
    float Total=CargoKg;
    for(int32 I=0;I<Items.Num();++I)
        if(!bSeparateHands||I!=int(ERidgeItem::Scanner))Total+=Mass(ERidgeItem(I))*Items[I];
    return Total;
}
int32 URidgePack::Occupied()const
{
    int32 Total=CargoCells;
    for(int32 I=0;I<Items.Num();++I)
        if(!bSeparateHands||I!=int(ERidgeItem::Scanner))Total+=Cells(ERidgeItem(I))*Items[I];
    return Total;
}
bool URidgePack::Change(ERidgeItem I,int32 Num)
{
    if(!GetOwner()||!GetOwner()->HasAuthority()||!RidgeItems::IsValidItem(I)||Num==0||Num>64||Num< -64)return false;
    const int32 Value=Pieces(I)+Num;
    if(Value<0||Value>64)return false;
    if(bSeparateHands&&I==ERidgeItem::Scanner){if(Value>1)return false;}
    else if(Occupied()+Cells(I)*Num>Capacity||Kg()+Mass(I)*Num>MaxKg+.0001f)return false;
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
    DOREPLIFETIME(URidgePack, bSeparateHands);
    DOREPLIFETIME(URidgePack, bScanner);
    DOREPLIFETIME(URidgePack, bLeftHand);
}
ARidgePlayerState::ARidgePlayerState()
{
    Shelf=CreateDefaultSubobject<UClinicShelf>(TEXT("TrainingSupplies"));
    Pack=CreateDefaultSubobject<URidgePack>(TEXT("训练包"));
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
    const auto* Body=Cast<ARidgeCharacter>(GetOwner());
    if(!Body||!Body->bFieldRunner)Status.Hydration=FMath::Max(0.f,Status.Hydration-Dt*(.025f+.21f*Effort));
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
    case ERidgeStation::Supply:return R->bSupplied?TEXT("补充训练物资"):TEXT("领取训练包");
    case ERidgeStation::Recorder:return R->Pack->Pieces(ERidgeItem::Relay)?TEXT("已领取记录"):TEXT("领取中继记录");
    case ERidgeStation::Return:return R->Pack->Pieces(ERidgeItem::Relay)?TEXT("交还中继记录"):TEXT("查看本圈");
    case ERidgeStation::Mannequin:return TEXT("启动或重置人偶");
    case ERidgeStation::Depot:return TEXT("打开行动基地");
    default:return R->Pack->Pieces(ERidgeItem::Weight)?TEXT("归还负重块"):TEXT("负重训练    +5 kg");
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
        if(!Added){V->Say(TEXT("背包已满，按 Tab 整理"));return false;}
        R->bSupplied=true;
        V->Say(TEXT("训练包已收好，按 Tab 查看，按 1 启用读数器"));break;
    }
    case ERidgeStation::Recorder:
        if(B->Pieces(ERidgeItem::Relay)){V->Say(TEXT("已领取记录，返回起点"));return false;}
        if(R->Passed()<1){V->Say(TEXT("按住空格，先越过一个编号障碍"));return false;}
        if(!B->Change(ERidgeItem::Relay,1)){V->Say(TEXT("需留出 2 格"));return false;}
        V->Say(TEXT("中继记录已收好，回到起点"));break;
    case ERidgeStation::Return:
    {
        if(!B->Pieces(ERidgeItem::Relay)){V->Say(TEXT("越过任意障碍并带回中继记录"));return false;}
        if(!B->Change(ERidgeItem::Relay,-1))return false;
        const float Time=V->Clock()-R->StartTimeSeconds;
        R->LastSeconds=Time;
        if(R->BestSeconds==0||Time<R->BestSeconds)R->BestSeconds=Time;
        ++R->Finishes;
        V->Say(FString::Printf(TEXT("第 %02d 圈    %.2f 秒     /     通过 %d 条，合计 4 条"),R->Finishes,Time,R->Passed()));
        R->LaneBits=0;R->StartTimeSeconds=0;
        break;
    }
    case ERidgeStation::Mannequin:
        if(ARidgeCharacter* D=V->Partner())
        {
            D->Vitals->ResetDrill();
            D->Clinical->RefitPatient(true);
            V->Say(TEXT("人偶已就位，按 Tab 选择训练绷带和修复贴"));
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
        if(!B->Change(ERidgeItem::Weight,bHas?-1:1)){V->Say(TEXT("需留出 4 格"));return false;}
        V->Say(bHas?TEXT("已归还负重块"):TEXT("已装入负重块   +5 kg"));break;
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
    if(Fog::FieldId(GetWorld()->GetMapName())!=INDEX_NONE&&GetNetMode()==NM_Standalone)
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
