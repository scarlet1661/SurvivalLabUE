#include "FogRun.h"
#include "FogEdge.h"
#include "FogRivalKit.h"
#include "FogRoom.h"
#include "FogHallDeck.h"
#include "ClinicBody.h"
#include "FogService.h"
#include "FogWatch.h"
#include "FogWorkshop.h"
#include "FogCareer.h"
#include "FogBasin.h"
#include "FogFreightSpan.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "FogPoint.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "FogKeyHints.h"
#include "RidgeRival.h"
#include "RidgeSession.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EngineUtils.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"

AFogRun::AFogRun()
{
    PrimaryActorTick.bCanEverTick=true;
    PrimaryActorTick.TickGroup=TG_PostPhysics;
    bReplicates=false;
}
AFogPoint* AFogRun::Node(int32 Id)const{return Points.FindRef(Id).Get();}
FString AFogRun::PlaceName(int32 Id)const
{
    if(R().City())
    {
        if(const TCHAR* Sign=Fog::FStreet::Landmark(R().MapId,Id))return Sign;
        if(Id==Fog::West||Id==Fog::East)return Fog::FStreet::Exit(R().MapId,Id==Fog::East);
        if(Id>=0&&Id<Fog::Relay)if(const auto* P=Node(Id))return FString::Printf(TEXT("%02d    %s"),Id+1,*P->Caption);
    }
    if(Id>=0&&Id<Fog::Relay)
        if(const auto* P=Node(Id);P&&P->Fixture!=EFogFixture::Freight)
            return FString::Printf(TEXT("%s %02d"),P->FixtureName(),Id+1);
    return Fog::Site(Id);
}
FVector AFogRun::Spot(int32 Id)const
{
    if(R().MapId==Fog::Hall&&Id==Fog::LabAccess)return Fog::FStreet::Lower()+R().StreetBase();
    if(Id==FogWatch::Desk(R().MapId).Node)return FogWatch::Desk(R().MapId).Point();
    if(Id==Fog::Broadcast)return R().Line.Echo;
    if(Id==Fog::Forecast)return SupplyLocation();
    if(const auto* P=Node(Id))return P->GetActorLocation();
    return FVector::ZeroVector;
}
void AFogRun::BeginPlay()
{
    Super::BeginPlay();
    Voyage=GetGameInstance()->GetSubsystem<UFogVoyage>();
    Voyage->ActiveRun=this;
    if(Sighting())return;
    const int32 Field=Fog::FieldId(GetWorld()->GetMapName());
    // Legacy floor numbers are a separate mesh only in the north station.
    if(Field==0)for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
    {
        auto* Panel=It->GetStaticMeshComponent();
        if(Panel&&Panel->GetStaticMesh()&&Panel->GetStaticMesh()->GetFName()==TEXT("SM_CacheMarks"))
        {
            It->SetActorHiddenInGame(true);
            It->SetActorEnableCollision(false);
        }
    }
    if(GetNetMode()!=NM_Standalone)
    {
        // A shared sortie is never loaded from or reconciled to a solo slot.
        SharedRound=MakeUnique<FFogRound>();
        auto& Session=R();
        Session.MapId=Field;
        Session.bPractice=Session.bIntroduction=false;
        Session.Limit=Fog::RaidLimit(Field);
        Session.Random.Initialize(Session.Seed=FMath::Rand());
        Session.bStarted=true;
    }
    else
    {
        Voyage->Load();
        if(Voyage->CrossingReady()&&(Field!=Fog::Lab||!Voyage->RecoverPassage()))
        {bMapFault=true;return;}
    }
    if(!R().bStarted||R().bEnded)
    {
        // Opening this map directly from the editor is a practice session.
        Voyage->bPractice=true;
        Voyage->MapId=Field;
        bMapFault=!Voyage->Start();
    }
    for(TActorIterator<AFogPoint> It(GetWorld());It;++It)
    {
        if(Points.Contains(It->NodeId))bMapFault=true;
        Points.Add(It->NodeId,*It);
    }
    for(int I=0;I<=Fog::Air;++I)
    {
        if(I==39)continue;
        if(R().City()&&I>=Fog::Relay&&I!=Fog::West&&I!=Fog::East)continue;
        AFogPoint* P=Node(I);
        if(!P||(I<Fog::Relay&&(!P->Frame->GetStaticMesh()||!P->Lid->GetStaticMesh()||!P->BundleAsset)))bMapFault=true;
    }
    if(!R().City()&&!Node(Fog::Shuttle))bMapFault=true;
    if(Field==INDEX_NONE||Field!=R().EntryMap())bMapFault=true;
    if(Field==1)
    {
        for(TActorIterator<AStaticMeshActor> It(GetWorld());It;++It)
        {
            for(int I=0;I<2;++I)
            {
                if(!It->ActorHasTag(I==0?TEXT("BasinWaterWest"):TEXT("BasinWaterEast")))continue;
                auto* Sheet=It->GetStaticMeshComponent();
                if(Water[I].IsValid()||!Sheet||!Sheet->GetStaticMesh()||
                    Sheet->Mobility!=EComponentMobility::Movable||Sheet->IsCollisionEnabled())
                {
                    bMapFault=true;
                    continue;
                }
                const int32 Slot=Sheet->GetMaterialIndex(TEXT("Water"));
                if(Slot!=INDEX_NONE)WaterSkin[I]=Sheet->CreateDynamicMaterialInstance(Slot);
                if(!WaterSkin[I].IsValid())bMapFault=true;
                Water[I]=*It;
            }
        }
        if(!Water[0].IsValid()||!Water[1].IsValid()||Water[0]==Water[1])bMapFault=true;
    }
    if(!bMapFault&&!R().City())BuildWatch(Field);
    if(!bMapFault&&!R().City())BuildRepairRoom(Field);
    if(!bMapFault&&!R().City()&&!Sighting()&&!SharedRound)BuildShopDoors(Field);
    if(!bMapFault&&Field==Fog::Tiger&&!SharedRound&&!FitTiger(*GetWorld()->PersistentLevel,FVector::ZeroVector))bMapFault=true;
    if(!bMapFault&&Field==Fog::Hall&&!FogHall::Fit(*GetWorld()->PersistentLevel,FVector::ZeroVector))bMapFault=true;
    if(!bMapFault&&Field==Fog::Campus&&!FitSchool(*GetWorld()->PersistentLevel,FVector::ZeroVector))bMapFault=true;
    if(!bMapFault&&Field==0&&!Sighting()&&!SharedRound&&!MountStore(*GetWorld()->PersistentLevel,0.))bMapFault=true;
    if(!bMapFault&&!R().City())BuildFreightDoors(Field);
    if(!bMapFault&&!FogEdge::Fit(*GetWorld()->PersistentLevel))bMapFault=true;
    if(bMapFault){UE_LOG(LogTemp,Error,TEXT("Invalid field, stations or meshes for %s."),*GetWorld()->GetMapName());return;}
    Path.Gather(GetWorld(),Field==1);
    if((Field==0||Field==Fog::Tiger)&&!SharedRound&&GetNetMode()==NM_Standalone)
    {
        FActorSpawnParameters Params;
        Params.Owner=this;
        const double Shift=Field==Fog::Tiger?-AFogFreightSpan::TigerX:0.;
        auto* Span=GetWorld()->SpawnActor<AFogFreightSpan>(AFogFreightSpan::StaticClass(),FVector(Shift,0,0),FRotator::ZeroRotator,Params);
        // A missing road can keep the old wall for a new departure, but
        // cannot receive a suspended runner whose floor lies beyond it.
        if((!Span||!Span->IsActorTickEnabled())&&R().bAway&&!R().Runners.IsEmpty()&&
            (Field==0?Player().LastSafe.X>=12240.:Player().LastSafe.X<=-5070.))bMapFault=true;
    }
}
void AFogRun::EndPlay(const EEndPlayReason::Type Why)
{
    if(IsValid(WatchVoice))WatchVoice->Stop();
    if(IsValid(WatchWork))WatchWork->Stop();
    if(IsValid(PumpSound))PumpSound->Stop();
    if(IsValid(RotorSound))RotorSound->Stop();
    if(IsValid(AirSound))AirSound->Stop();
    if(Voyage&&Voyage->ActiveRun.Get()==this)Voyage->ActiveRun.Reset();
    Super::EndPlay(Why);
}
void AFogRun::MakeCache(int32 Id,const FVector& At)
{
    auto& Round=R();
    auto& C=Round.Caches.AddDefaulted_GetRef();
    C.Serial=Id;C.Position=At;
    // A set on the entry route, at each dispatch, and in redundant side stores.
    // Deliberately do not consume the cargo/AI random stream.
    if(Id<Fog::Relay)
    {
        C.Equipment=FogService::BaseKit(Id,Round);
        // Move the medic's helmet, bag and ammo to the nearby outfitting case.
        // Use the original rank calculation. Leave the B1 display allocation untouched.
        const int GearId=Round.MapId==Fog::Lab?Id:Id==6?INDEX_NONE:Id==7?6:Id;
        if(GearId>0&&Id!=Round.Line.CacheId&&GearId%3==0)
        {
            const int Slot=2+(GearId/3)%5;
            C.Equipment|=1<<Slot;
            C.Rating.Rank[Slot]=Round.Level>0&&GearId%2?2:1;
        }
    }
    if(Id>=Fog::FirstDrop)
    {
        const int Slot=2+Round.SupplyWave%5;
        C.Equipment|=1<<Slot;
        C.Rating.Rank[Slot]=2+(Round.Level==2);
    }
    if(C.Equipment&Fog::LinkUnit){C.Extras.Add(FogStore::RifleFull);C.Extras.Add(FogStore::RifleFull);}
    else if(Id%3==0&&(Id!=6||Round.MapId==Fog::Lab))C.Extras.Add(FogStore::Box);
    if(Id==7&&Round.MapId!=Fog::Lab)C.Extras.Add(FogStore::Box);
    // The entry first-aid cache and the contract stop retain their guaranteed set.
    // Supply, workshop and service stops have different, finite optional stock.
    if(Id!=0&&Id!=Round.Line.CacheId)
    {
        // Fixed supply points do not advance the shared story random stream.
        // The two decommissioned shore-service pieces are chest finds,
        // one per route, away from the gate, quest caches and free supplies.
        // Pick a site without consuming the expedition RNG or rerolling on F6.
        if(Id==14+int32(uint32(Round.Seed)%21u))
        {
            C.Extras.Add(FogStore::ShoreSidearm(Round.MapId));
            C.Extras.Add(FogStore::Supply(0,6));
            C.Extras.Add(FogStore::Full);
        }
        // A pair on separate approach lanes and a pair further inland.
        // No auto-credit, story cache or additional roll on a resumed trip.
        const uint32 SupplyRoute=uint32(Round.Seed)>>6;
        if(Id==4||Id==14+int(SupplyRoute%9))C.Extras.Add(FogStore::Whitecap);
        if(Id==(Round.MapId==Fog::Campus?7:5)||Id==23+int((SupplyRoute/9)%12))C.Extras.Add(FogStore::Wake);
        if(Id==3)C.Extras.Append({FogStore::CareSeal,FogStore::CareBrace,FogStore::CareRelief});
        if(Id==6)C.Extras.Append({FogStore::CareGauze,FogStore::CareAntibiotic,FogStore::CareFlush});
        if(Id==9)C.Extras.Append({FogStore::CareRation,FogStore::CareTobacco,FogStore::Water,FogStore::CareSpirit});
        if(Id>=Fog::FirstDrop)C.Extras.Add(FogStore::CareTonic);
        const auto List=FogService::Manifest(Id,Round.Line.CacheId);
        const int Glass=FogService::GlassStock(Id,Round.Line.CacheId,Round.Level);
        if(Glass!=INDEX_NONE)C.Extras.Add(Glass);
        const int Loose=FogService::LooseFitting(Round,Id);
        if(Loose!=INDEX_NONE)C.Extras.Add(Loose);
        if(List==FogService::EManifest::Carrier)
        {
            C.Extras.Add(FogStore::Plates);
            C.Extras.Add(FogStore::Kind(FogStore::Vest,1));
        }
        if(List==FogService::EManifest::Postal)
        {
            C.Extras.Add(FogStore::Supply(2,12,true));C.Extras.Add(FogStore::RifleMag);
            C.Extras.Add(FogStore::HeavyEmpty);
            C.Extras.Add(FogStore::LooseRoundsFor(2,12,FogStore::ECalibre::Heavy));
            C.Extras.Add(FogStore::Kind(FogStore::Helmet,1));
        }
        if(Id>=Fog::FirstDrop||List==FogService::EManifest::Express)
        {
            C.Extras.Add(FogStore::Rifle(1,Round.Level?FogStore::RifleSize:15));
            C.Extras.Add(FogStore::BattleMag(1,Round.Level?FogStore::HeavySize:10));
            C.Extras.Add(FogService::ExpressPlate(Id,Round.Level));
        }
    }
    auto& Random=Round.Random;
    const int32 Bonus=Id>=Fog::FirstDrop?4:FMath::Abs(At.X-Round.StreetBase().X)<1250?2:0;
    const int32 Count=Random.RandRange(2,3)+(Bonus>=2?1:0);
    for(int32 I=0;I<Count;++I)
    {
        int32 Kind=FMath::FloorToInt(FMath::Square(Random.FRand())*6.f)+Bonus/2;
        if(Round.Level>0&&Random.FRand()<.14f*Round.Level)++Kind;
        C.Contents.Add(FMath::Clamp(Kind,0,7));
    }
    // Sector specialties can be planned around. A single safe case stops being a guaranteed jackpot.
    if(Id==0)
    {
        C.Contents[0]=1;
        if(Round.bIntroduction)C.Contents[1]=3;
        else {C.Contents.SetNum(2);C.Contents[1]=Random.RandRange(0,1);}
    }
    const int Packed=FogWorks::Specialty(Id);
    if(Packed>=0)C.Contents[0]=Packed;
    if(Bonus>=4)C.Contents[0]=7;
    if(Round.MapId==Fog::Campus)
    {
        if(Id==Fog::AidHall)C.Extras.Append({FogStore::CareGauze,FogStore::Water,FogStore::CareRation});
        if(Id==Fog::Maize)
        {
            C.Contents[0]=5;
            C.Extras.Append({FogStore::CareRation,FogStore::CareRation});
        }
    }
    if(Round.MapId==Fog::Lab&&Id<Fog::Relay)
    {
        // A single real black box. Picking up, dropping and recovering it all
        // use the same cargo stack. The approach has only ordinary supplies.
        for(auto& Kind:C.Contents)Kind=FMath::Min(Kind,At.X<320+Round.StreetBase().X?3:5);
        if(Id==Fog::RecordsCase)C.Contents[0]=6;
        if(Id==Fog::CoreCase)C.Contents[0]=7;
    }
    if(Id==7&&Round.MapId!=Fog::Lab&&!SharedRound)
    {
        // Keep one treatment-room spool on the medical shelf. Paperwork and
        // equipment go in the adjoining dispatch stock, conserving the roll.
        if(auto* Aid=Round.Cache(6);Aid&&Aid->Contents.RemoveSingle(0))
        {
            C.Contents.Append(Aid->Contents);Aid->Contents={0};
        }
    }
    C.Contents.Sort([](int32 A,int32 B){return Fog::Goods(A).Value>Fog::Goods(B).Value;});
}
AFogPoint* AFogRun::PlaceDrop(FFogCache& C)
{
    // The deck is a temporary range inside the cabin level. It has no
    // map-authored case 0. Loose items there render their own meshes.
    const auto* Example=Node(0);
    if(C.FallenId<0&&!Example&&(!Sighting()||C.bSupply))return nullptr;
    if(Sighting()&&Local)
    {
        // Place the display mesh and its pickup point together, inside the firing bay.
        const FVector Forward=FRotator(0,Local->GetControlRotation().Yaw,0).Vector();
        const auto P=C.Position+Forward*76.-GetActorLocation();
        C.Position=GetActorLocation()+FVector(FMath::Clamp(P.X,-430.,82.),FMath::Clamp(P.Y,-275.,275.),.5);
    }
    auto* Actor=GetWorld()->SpawnActor<AFogPoint>(AFogPoint::StaticClass(),C.Position,FRotator::ZeroRotator);
    if(!Actor)return nullptr;
    Actor->NodeId=C.Serial;
    if(C.FallenId>=0)Actor->Caption=TEXT("行动员遗留装备");
    else if(C.RoomSlot>=0)Actor->SetActorRotation(C.CaseRotation);
    else if(Example)Actor->CopyCase(*Example);
    if(C.bSupply&&!Actor->FindCaseWall(C))
        UE_LOG(LogTemp,Warning,TEXT("FOG_SUPPLY_MISSING_BLOCKER id=%d"),C.Serial);
    Actor->ShowStock(C,!C.bSupply);
    Actor->SetOpening(C.Opening);
    Points.Add(C.Serial,Actor);
    return Actor;
}
void AFogRun::Prepare()
{
    auto& Round=R();
    const bool Restore=Round.bAway;
    if(!Restore)
    {
#if !UE_BUILD_SHIPPING
        if(Local->bTesting)
        {
            int32 Seed=44131;
            if(FParse::Param(FCommandLine::Get(),TEXT("StockSurvey"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeRivalKit"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeLabSupply"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeRepair"))||FParse::Param(FCommandLine::Get(),TEXT("RidgeLabPace")))
                FParse::Value(FCommandLine::Get(),TEXT("RidgeYardSeed="),Seed);
            if(FParse::Param(FCommandLine::Get(),TEXT("RidgeVisitor")))
            {
                for(int32 Candidate=1;Candidate<20000;++Candidate)
                {
                    FRandomStream Check(Candidate);
                    if(Fog::DrawVisitor(Check,Fog::Skill(Round.Level).Count,Round.Level)==1){Seed=Candidate;break;}
                }
            }
            Round.Random.Initialize(Round.Seed=Seed);
        }
#endif
        Round.Visitor=Fog::DrawVisitor(Round.Random,Fog::Skill(Round.Level).Count,Round.Level);
        Round.Line.CacheId=Round.City()?INDEX_NONE:Fog::LineNode(Round);
        Round.Line.OperatorId=Round.City()?INDEX_NONE:1;
        if(Round.City()){Round.Line.bGone=true;Round.Line.bScheduled=false;}
        Round.Line.NextBid=(Round.bIntroduction?23.f:15.f)-Round.Level*3.f;
        Round.SupplySite=(Round.Seed&0x7fffffff)%3;
        for(int32 I=0;I<Fog::Relay;++I)MakeCache(I,Spot(I));
    }
    if((Round.MapId==Fog::Lab||Round.EntryMap()==Fog::Lab)&&!LabDoors[0]){BuildLab();if(bMapFault)return;}
    if(!Round.City()&&!FogRoom::ArrangeCases(*this,Restore))
    {
        bMapFault=true;
        UE_LOG(LogTemp,Error,TEXT("Cannot match the outdoor case schedule and physical blockers."));
        return;
    }
    if(!Restore)
    {
        // Seven optional cases have just been removed. Choose two surviving
        // stops away from the pistol and story cargo, without advancing the
        // round stream or creating replacement ammunition on resume.
        TArray<FFogCache*,TInlineAllocator<Fog::Relay>> Spares;
        for(auto& C:Round.Caches)
            if(C.Serial>=14&&C.Serial<Fog::Relay&&C.Serial!=Round.Line.CacheId&&
               !C.Extras.Contains(FogStore::ShoreSidearm(Round.MapId)))
                Spares.Add(&C);
        FRandomStream ShortStock(int32(uint32(Round.Seed)^0x51de4c9bu^(uint32(Round.MapId)<<16)));
        for(int I=0;I<2&&Spares.Num();++I)
        {
            const int Pick=ShortStock.RandRange(0,Spares.Num()-1);
            Spares[Pick]->Extras.Add(FogStore::Full);
            Spares.RemoveAtSwap(Pick,1,EAllowShrinking::No);
        }
        for(auto& C:Round.Caches)
            if(!Node(C.Serial)||!Node(C.Serial)->FitHousing(C,Round.MapId,Round.Line.CacheId,Round.StreetBase()))
            {bMapFault=true;UE_LOG(LogTemp,Error,TEXT("Invalid field fixture %d"),C.Serial);return;}
        Path.Gather(GetWorld(),Round.MapId==1);
        if(!Round.City())StockRepairRoom();
        if(bMapFault)return;
        Round.Previous=Local->Runner()->FootPoint();
        Round.Trail.Add(Round.Previous);
        Round.Runners.SetNum(1+Fog::Skill(Round.Level).Count);
        for(int32 I=0;I<Round.Runners.Num();++I)Round.Runners[I].Id=I;
        if(Round.City())Round.News(FString(TEXT("到达"))+Fog::FieldName(Round.MapId)+TEXT(" · ")+Local->KeyName(EKeys::M)+TEXT(" 查看撤离口"));
        else Round.News(Round.MapId==1?TEXT("到达沉泵湾。泵站轮换水位，走桥可避开深水。"):TEXT("到达北岭转运站。"));
    }
    else
    {
        for(auto& Cache:Round.Caches)
        {
            if(Cache.Serial>=Fog::FirstDrop)PlaceDrop(Cache);
            if(auto* P=Node(Cache.Serial))
            {
                // The package travels. The fixture stays where it was built.
                if(!P->FitHousing(Cache,Round.MapId,Round.City()?INDEX_NONE:Fog::LineNode(Round),Round.StreetBase()))
                {bMapFault=true;UE_LOG(LogTemp,Error,TEXT("Cannot restore field fixture %d"),Cache.Serial);return;}
                if(Cache.bRelocated&&!P->MoveCase(Cache,Cache.Position,Cache.CaseRotation))
                    UE_LOG(LogTemp,Error,TEXT("FOG_CASE_RESTORE_FAILED id=%d"),Cache.Serial);
                P->SetOpening(Cache.Opening);
                if(Cache.Serial<Fog::FirstDrop)P->ShowStock(Cache,false,Cache.bSearched);
            }
        }
        Path.Gather(GetWorld(),Round.MapId==1);
        Round.News(TEXT("继续行动。"));
    }
    const bool Landing=Round.bIncoming;
    if(Landing)
    {
        auto& W=Player();W.LastSafe=Local->Runner()->FootPoint();W.Watched=W.LastSafe;
        W.Rotation=FRotator(-2,0,0);
    }
    SetUp(Player(),Local->Runner(),Restore||Landing);
    for(int32 Id=1;Id<Round.Runners.Num();++Id)
        if(Round.Runners[Id].IsActive())RestorePilot(Id,Restore);
#if !UE_BUILD_SHIPPING
    if(Landing&&!bMapFault&&Local->bTesting&&!CheckPendingArrival())return;
#endif
    if(Landing&&(bMapFault||!Voyage->AcceptPassage()))
    {
        bMapFault=true;return;
    }
    Round.bAway=false;
    PrepareShotFX();
    bReady=true;
    if(Round.MapId==1||bLeveeOpen)TickTide();
    TickTransport();
    SetUpScene();
    if(Restore&&Round.bAnnounced)TickSupply();
    AnimateScene(0.f);
    SyncOrderStep();
    RefreshRoute();
    Local->Notice(FogKeys::Prompt(Local,Landing?TEXT("已到实验室，物资与伤情保留。撤出后统一结算。"):
        Restore?TEXT("已恢复本局    /    L  控制视角"):Round.Focus==7?
        TEXT("中转箱    /    F 搜索"):Round.MapId==Fog::Lab?
        TEXT("候检座椅旁有物资    /    F 拾取    G 摆放"):Player().Worn.Empty()?TEXT("空手入场    /    靠近 01 号箱按 F 搜索"):
        Player().Worn.Borrowed()?TEXT("借用装备出发    /    撤离后归还"):TEXT("配装已就绪    /    M 查看撤离点")));
    FieldFeed.Welcome=Local->Message;
    UE_LOG(LogTemp,Display,TEXT("FOG_READY restored=%d actors=%d cases=%d points=%d solids=%d seed=%d visitor=%d"),
        Restore,Round.Runners.Num(),Round.Caches.Num(),Points.Num(),Path.Blocks.Num(),Round.Seed,Round.Visitor);
}
void AFogRun::SetUp(FFogRunner& Who,ARidgeCharacter* Body,bool Restore)
{
    Who.Body=Body;
    auto* Carry=Body->Pack();
    const bool Rare=Who.Id==R().Visitor;
    if(Who.Id>0)
    {
        static const FLinearColor Pigment[]={
            {1.f,1.f,1.f},{.33f,.66f,.72f},{.83f,.41f,.31f},{.49f,.58f,.33f},{.66f,.38f,.58f},
            {.48f,.51f,.78f},{.94f,.72f,.41f},{.32f,.67f,.48f},{.56f,.71f,.95f}};
        for(FName Slot:{FName(TEXT("Textile")),FName(TEXT("Body")),FName(TEXT("Hair"))})
        {
            const int32 N=Body->GetMesh()->GetMaterialIndex(Slot);
            if(N<0)continue;
            auto* Surface=Body->GetMesh()->CreateDynamicMaterialInstance(N);
            FLinearColor Tone=Pigment[1+(Who.Id-1)%(UE_ARRAY_COUNT(Pigment)-1)];
            if(Rare)Tone=Slot==TEXT("Hair")?FLinearColor(.35f,.22f,.49f):FLinearColor(.097f,.135f,.206f);
            if(Surface)Surface->SetVectorParameterValue(TEXT("Palette"),Tone);
        }
    }
    Body->bFieldRunner=true;
    // Stable phase per operator, including restores. Don't synchronize idle shifts.
    Body->IdleOffset=.4f+FMath::Fmod(Who.Id*1.819f,9.71f);
    Body->Pose.ReloadPhase=-1.f;Body->Pose.BoltPhase=-1.f;
    Body->bReturningMagazine=false;
    Body->BindFieldProp();
    if(!Restore)
    {
        const bool Rival=Who.Id!=0;
        if(!Rival)Who.Worn=R().Fitted;
        else
        {
            auto& Gear=Who.Worn;
            const int Tier=Rare?3:R().Level>0&&Who.Id%3==0?2:1;
            Gear.Rank[FogStore::Primary]=Rare?3:1;
            Gear.Details[FogStore::Primary].Sight=Rare?2:R().Level>0&&Who.Id%3==1?1:0;
            Gear.Rank[FogStore::Pack]=Tier;
            Gear.Rank[FogStore::Rig]=Tier;
            if(Rare||Who.Id%2==0)Gear.Rank[FogStore::Vest]=Tier;
            // A finite backup for one patrol role. The exact well drops on loss.
            if(!Rare&&Who.Id%3==2)
            {
                Gear.Rank[FogStore::SideSlot]=1;
                Gear.Details[FogStore::SideSlot].Seated=FogStore::Supply(0,8);
            }
            if(Rare||Who.Id%3==0)Gear.Rank[FogStore::Helmet]=Tier;
            if(Rare||Who.Id%2)Gear.Rank[FogStore::Headset]=Tier;
            if(Rare||Who.Id%3==2)Gear.Rank[FogStore::Mask]=Tier;
            Gear.Pouches.Init(FogStore::RifleFull,FMath::Min(2+Tier,FogStore::DeepPockets(Tier)));
            if(Rare||R().Level>0&&Who.Id%2==1)Gear.Pouches.Last()=FogStore::Rifle(Rare?1:2);
            if(!Rare)FogRivalKit::Refit(Gear,Who.Id,Who.Flight,R().MapId,R().Level,R().Seed);
            // The visitor carries one finite flash. Ordinary rivals have to
            // recover their throws from opened field supplies.
            if(Rare)verify(Gear.PutPocket(FogStore::Whitecap));
            if(Gear.Rank[FogStore::Vest]&&(Rare||R().Level>0))
            {
                auto& Coat=Gear.Details[FogStore::Vest];
                Coat.Front.Rank=Rare?3:1;
                if(Rare)Coat.Back.Rank=2;
            }
        }
        Who.bEquipped=Who.Worn.Rank[FogStore::Primary]!=0;
        Who.bHasPack=Who.Worn.Rank[FogStore::Pack]!=0;
        Who.Charge=0;Who.LoadedType=0;Who.LoadedLayers=Who.OtherLayers=0;
        Who.Module=!Rival?(Who.bHasPack?R().Outfit:-1):Rare?Fog::Coupler:R().Level>0?(Who.Id+R().Level)%Fog::Devices:-1;
        Carry->Items.Init(0,int32(ERidgeItem::Count));
        Carry->bScanner=false;Carry->bLeftHand=false;
    }
    UpdateCapacity(Who);
    if(Restore)
    {
        Carry->Items=Who.Gear;
        Carry->bScanner=Who.bEquipped;Carry->bLeftHand=Who.bLeft;
        Body->Vitals->Status=Who.Fitness;
        // Old saves can contain free-orbit and front-facing cameras.
        Body->View=Who.Id==0?ERidgeCamera::Eye:Who.Camera;
        Body->GetController()->SetControlRotation(Who.Rotation);
        Body->SetActorRotation(FRotator(0,Who.Rotation.Yaw,0));
        Body->GetCharacterMovement()->StopMovementImmediately();
        Body->SetActorLocation(Who.LastSafe+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        if(Who.Posture!=ERidgeStance::Standing)Body->SetPosture(Who.Posture,false);
    }
    else
    {
        if(Rare)Who.Cargo.Add(7);
        if(Who.bEquipped)
        {
            Carry->bScanner=Carry->Change(ERidgeItem::Scanner,1);
            if(Who.Worn.Borrowed()&&!Sighting()){Who.bMagazine=Who.bLoanMagazine=true;Who.Charge=6;}
            else
            {
                const int Main=Who.Worn.MainShell,Reserve=Who.Worn.ReserveShell;
                Who.Worn.MainShell=Who.Worn.ReserveShell=FFogEquipment::AutoLoad;
            Who.LoadedLayers=Who.Worn.MainLayers;
            Who.OtherLayers=Who.Worn.ReserveLayers;
            Who.Worn.MainLayers=Who.Worn.ReserveLayers=0;
                if(Main==FFogEquipment::AutoLoad)
                {
                    if(!Who.Id)for(int K:Who.Worn.Pouches)
                        if(FogStore::FitsWell(Who.Worn.GunAt(FogStore::Primary),K)&&FogStore::Rounds(K)){Who.NextSupply=K;break;}
                    LoadMag(Who);
                }
                else
                {
                    Who.bMagazine=Main>=0;
                    Who.Charge=Who.bMagazine?FogStore::Rounds(Main):0;
                    Who.LoadedType=Who.bMagazine?FogStore::Family(Main):0;
                    Who.ActiveCapacity=FogStore::ClipSize(Main);
                }
                if(Reserve==FFogEquipment::AutoLoad)Who.LoadOther();
                else Who.OtherMagazine=Reserve;
            }
        }
        if(!Who.Id&&!Who.Worn.Packed.IsEmpty())
        {
            Who.Layout=MoveTemp(Who.Worn.Packed);
            for(const auto& Item:Who.Layout)verify(Who.ChangeBagPiece(Item.Kind,1));
            ApplyCargo(Who);
        }
        if(Who.bHasPack)StockPack(Who);
        if(!Who.Id&&R().bExtraBox)
        {
            if(!Who.Worn.PutPocket(FogStore::Box))
            {
                // A full rig must not overwrite another item. The sealed
                // packet stays at the entry if every pocket remains occupied.
                auto& Drop=R().Caches.AddDefaulted_GetRef();
                Drop.Serial=R().NextSerial++;
                Drop.Position=Body->FootPoint();Drop.bSearched=true;Drop.Opening=1;
                Drop.AddExtra(FogStore::Box,FFogSpec{});
                if(!PlaceDrop(Drop))
                {
                    R().Caches.Pop();
                    UE_LOG(LogTemp,Warning,TEXT("Unable to put the issued packet at entry"));
                }
                else Notify(0,TEXT("快取已满，弹药已放在出发点"));
            }
            R().bExtraBox=false;
        }
        Who.LastSafe=Body->FootPoint();
        Who.Watched=Who.LastSafe;Who.LastMoved=R().Elapsed;
        if(Who.Id==0)
        {
            Body->View=ERidgeCamera::Eye;
            Body->GetController()->SetControlRotation(FRotator(-2,0,0));
        }
    }
    const auto* ClinicData=GetWorld()->GetSubsystem<UClinicRules>();
    check(ClinicData&&ClinicData->bReady);
    Who.Condition.Bind(ClinicData->Data,R().Seed^(Who.Id*65537),R().Limit,Restore,GetWorld()->GetRealTimeSeconds());
    if(!Restore&&!Who.Id&&!R().bPractice)
    {
        Who.Condition.ApplyDeparture(R().bMessMeal,R().CarryStress);
        if(R().bMessMeal)Body->Vitals->Status.Hydration=100.f;
    }
    Body->Clinical->ProjectMobility(Who.Condition.Sim.S);
    ApplyCargo(Who);
    Body->DressOutfit(Who.Worn,false,Who.OtherMagazine);
    Body->RefreshFieldProp();
}
void AFogRun::CarryLimit(const FFogRunner& Who,int32& Space,float& Kg)const
{
    if(!Who.bHasPack)
    {
        Space=0;Kg=0;
        return;
    }
    const int Tier=Who.Id==R().Visitor?3:R().Level;
    const int Rank=Who.Worn.Rank[FogStore::Pack];
    Space=(Who.Id?FogStore::PackSize(Rank)+Tier*3:Voyage->Ledger.BagSpace(Rank))+(Who.Module==Fog::Carrier?5:0);
    Kg=(Who.Id?FogStore::LoadKg(Rank)+Tier*2:Voyage->Ledger.BagKg(Rank))+(Who.Module==Fog::Carrier?3:0);
}
void AFogRun::UpdateCapacity(FFogRunner& Who)
{
    auto* Carry=Who.Body->Pack();
    Who.Body->bWearingPack=Who.bHasPack;
    Carry->bSeparateHands=true;
    CarryLimit(Who,Carry->Capacity,Carry->MaxKg);
}
void AFogRun::StockPack(FFogRunner& Who)
{
    // Field supplies belong to this sortie, not to every re-equipped pack.
    if(Who.bStockIssued)return;
    Who.bStockIssued=true;
    const int Kit=!Who.Id?R().Kit:Who.Id==R().Visitor?2:(Who.Id+R().Level)%3;
    auto* Carry=Who.Body->Pack();
    const bool Extra=!Who.Id&&!R().bPractice&&GetNetMode()==NM_Standalone&&Voyage->Ledger.Duty.ExtraKit();
    const int Patches=Who.Id?(Kit==1?3:1)+(Who.Module==Fog::Spare?1:0):
        Voyage->Ledger.IssuePatches(Kit,Who.Module)+int(Extra);
    // The player's chosen positions take priority. Issue only into cells
    // that actually fit, keeping the remainder together at the entry.
    TArray<int32> Excess;
    auto Supply=[&](int K)
    {
        if((Who.Layout.IsEmpty()||FitsExtra(Who,K))&&Who.ChangeBagPiece(K,1))
        {
            if(!Who.Layout.IsEmpty())ApplyCargo(Who);
        }
        else if(!Who.Id)Excess.Add(K);
    };
    Supply(FogStore::Water);
    for(int I=0;I<Patches;++I)Supply(FogStore::Patch);
    if(Excess.Num())
    {
        auto& Drop=R().Caches.AddDefaulted_GetRef();
        Drop.Position=Who.Body->FootPoint();Drop.Serial=R().NextSerial++;
        Drop.bSearched=true;Drop.Opening=1;
        for(int K:Excess)Drop.AddExtra(K,FFogSpec{});
        if(PlaceDrop(Drop))Notify(0,TEXT("背包已满，额外补给在脚边。"));
        else
        {
            R().Caches.Pop();
            for(int K:Excess)Who.Unissued.Emplace(K,INDEX_NONE);
            Notify(0,TEXT("无法放置额外补给，撤离时随物资回收。"));
        }
    }
    auto Issue=[&](int Wear)
    {
        auto& Jacket=Who.Worn.Details[FogStore::Vest];
        if(!Who.Worn.Rank[FogStore::Vest])Who.Worn.Rank[FogStore::Vest]=1;
        if(!Jacket.Front.Rank||!Jacket.Back.Rank)
        {
            auto& Plate=!Jacket.Front.Rank?Jacket.Front:Jacket.Back;
            Plate.Rank=1;Plate.Wear=Wear;
            return;
        }
        // Never overwrite an installed plate or insert gear into a full bag.
        FFogGrid Grid(FogStore::BagWidth,Carry->Capacity);
        const auto K=FogStore::Plates;
        FFogSpec Condition;Condition.Wear=Wear;
        if(FitBag(Who,Grid)&&Grid.Insert(K)&&Carry->Kg()+FogStore::Mass(K)<=Carry->MaxKg)
        {
            Grid.Tiles.Last().State=Condition;Who.Layout=MoveTemp(Grid.Tiles);
            Who.Spares.Add(K);ApplyCargo(Who);
        }
        else if(!Who.Id)
        {
            auto& Drop=R().Caches.AddDefaulted_GetRef();
            Drop.Position=Who.Body->FootPoint();Drop.Serial=R().NextSerial++;
            Drop.bSearched=true;Drop.Opening=1;Drop.AddExtra(K,Condition);
            if(PlaceDrop(Drop))Notify(0,TEXT("背包已满，备用插板在脚边。"));
            else
            {
                R().Caches.Pop();
                const int Bin=Near(Who);
                if(auto* Cache=R().Cache(Bin))
                {
                    Cache->AddExtra(K,Condition);
                    Notify(0,TEXT("背包已满，备用插板留在原箱。"));
                }
                else
                {
                    // No world placement and no nearby container at spawn.
                    // Keep the item in the field ledger for a successful return.
                    Who.Unissued.Emplace(K,INDEX_NONE,false,Condition);
                    Notify(0,TEXT("无法放置备用插板，撤离时随物资回收。"));
                }
            }
        }
    };
    if(Kit==2)Issue(0);
    if(Who.Module==Fog::Spare)Issue(16);
}
void AFogRun::RestorePilot(int32 Id,bool Restore)
{
    auto& Who=R().Runners[Id];
    static const FVector Entries[]={
        FVector(4820,100,93),FVector(-3750,-2450,93),FVector(3760,2420,93),FVector(650,-3675,93),
        FVector(-4310,2860,93),FVector(3950,-3180,93),FVector(-780,3710,93),FVector(1990,-536,93)};
    const FVector P=Restore?Who.LastSafe+FVector(0,0,92):Who.Flight>0?Who.Landing+FVector(0,0,93):
        R().City()?Fog::FStreet::Entry(R().MapId,Id):Entries[Id-1];
    UWorld* World=GetWorld();
    auto* Mode=World->GetAuthGameMode<ARidgeGymMode>();
    const FRotator Rot=Restore?Who.Rotation:FRotator(0,(-P).Rotation().Yaw,0);
    FActorSpawnParameters Params;
    Params.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
    auto* AI=World->SpawnActor<ARidgeRivalController>();
    auto* Pawn=World->SpawnActor<ARidgeCharacter>(Mode->DefaultPawnClass,P,FRotator(0,Rot.Yaw,0),Params);
    if(AI&&Pawn)AI->Possess(Pawn);
    if(!AI||!Pawn||!Pawn->Pack()||Pawn->GetController()!=AI)
    {
        UE_LOG(LogTemp,Error,TEXT("FOG_RIVAL %d could not join the session"),Id);
        if(AI)AI->Destroy();if(Pawn)Pawn->Destroy();
        Who.Outcome=EFogOutcome::Lost;return;
    }
    Who.Pilot=AI;
    SetUp(Who,Pawn,Restore);
    AI->SetControlRotation(Rot);
    AI->bExpert=R().Visitor==Id;
    AI->SkillRank=AI->bExpert?3:R().Level;
    const auto& Brain=Fog::Skill(R().Level,AI->bExpert);
    AI->SightRadius=2200+AI->SkillRank*260;
    AI->HalfViewDegrees=56+Id%4;
    AI->ReactionSeconds=Brain.Reaction;
    AI->SignalInterval=Brain.Interval;
    AI->TurnDegreesPerSecond=Brain.TurnRate;
    AI->StopSeconds=Brain.StopTime;
    AI->StopRadius=25.f;
    AI->OnInteract.BindUObject(this,&AFogRun::Use,Id,false);
    AI->OnSignal.BindWeakLambda(this,[this,Id](){
        if(!R().Runners.IsValidIndex(Id))return;
        auto* Subject=R().Runners[Id].Body.Get();
        if(Subject&&Subject->bKnifeOut)SwingKnife(Id);
        else Pulse(Id);
    });
    Who.NextPlan=R().Elapsed+.2f+(Who.Flight?Id%3:Id)*.09f;
}
void AFogRun::Tick(float Dt)
{
    Super::Tick(Dt);
    if(SharedRound)
    {
        if(!bMapFault&&Dt>0)
        {
            if(HasAuthority()&&GetNetMode()!=NM_Client)StepCrew(Dt);
            if(GetNetMode()!=NM_DedicatedServer)
            {
                DrawCrew(Dt);
                TickRide(Dt);
            }
        }
        return;
    }
    if(!bReady)
    {
        Local=Cast<ARidgeController>(GetWorld()->GetFirstPlayerController());
        if(!Local||!Local->Runner()||!Local->Runner()->Pack())return;
        if(bMapFault)
        {
            if(!bFaultShown)
            {
                bFaultShown=true;
                UE_LOG(LogTemp,Warning,TEXT("FOG_FIELD_LOAD_STOP map=%s field=%d slot=%d passage=%d"),
                    *GetWorld()->GetMapName(),R().MapId,Voyage?Voyage->Slot:INDEX_NONE,Voyage&&Voyage->CrossingReady());
                Local->SetCapture(false);
            }
            return;
        }
        if(!Sighting()&&!SharedRound&&R().bAway&&!R().Runners.IsEmpty()&&GetNetMode()==NM_Standalone&&
            Circuit.Needs(R().EntryMap(),Player().LastSafe)&&!Circuit.Advance(*this))
        {
            if(Circuit.Failed)bMapFault=true;
            return;
        }
        if(R().bAway&&R().PassageHome!=INDEX_NONE&&!OpenUnderpass())
        {
            if(bWalkFault)bMapFault=true;
            return;
        }
        if(!Sighting()&&R().bAway&&!R().Runners.IsEmpty()&&GetNetMode()==NM_Standalone&&
            ((R().MapId==0&&(Player().LastSafe.X<-5310||FMath::Abs(Player().LastSafe.Y)>9900.))||
             (R().MapId==1&&(FMath::Abs(Player().LastSafe.X)>5310||FMath::Abs(Player().LastSafe.Y)>9900.))||
             (R().MapId==Fog::Campus&&Player().LastSafe.X<-5040))&&!OpenLevee())
        {
            if(bLeveeFailed)bMapFault=true;
            return;
        }
        if(!Sighting()&&R().bAway&&!R().Runners.IsEmpty()&&GetNetMode()==NM_Standalone&&
            Fog::FStreet::BeyondQuay(R().MapId,Player().LastSafe)&&!OpenWharf())
        {
            if(bWharfFailed)bMapFault=true;
            return;
        }
        if(!Sighting()&&R().bAway&&!R().Runners.IsEmpty()&&GetNetMode()==NM_Standalone&&
            Fog::FStreet::BeyondCourt(R().MapId,Player().LastSafe)&&!OpenCourt())
        {
            if(bCourtFailed)bMapFault=true;
            return;
        }
        if(R().bAway&&!R().Runners.IsEmpty()&&
            ((R().MapId==0&&Player().LastSafe.X>AFogFreightSpan::GateX-90.)||
             (R().MapId==Fog::Tiger&&Player().LastSafe.X<AFogFreightSpan::GateX+90.-AFogFreightSpan::TigerX)))
            for(TActorIterator<AFogFreightSpan> It(GetWorld());It;++It)
                if(!It->IsOpen())
                {
                    if(It->IsFailed())bMapFault=true;
                    return;
                }
        Prepare();
        if(!bReady)return;
    }
    if(!Local||Local->bChangingWorld||R().bAway||Dt<=0)return;
    if(bLabChoice&&(!AtLabAccess()||Local->Page!=EFogPage::Field))bLabChoice=false;
    if(R().bEnded){TickLoss(Dt);TickRide(Dt);return;}
    if(!Local->LiveExpedition())return;
    if(!bLeveeOpen&&!bLeveeFailed&&!Sighting()&&GetNetMode()==NM_Standalone&&Local->Runner())
    {
        const auto X=Local->Runner()->GetActorLocation().X;
        if(LeveeStarted>0||(R().MapId==0&&X<-2300)||(R().MapId==1&&FMath::Abs(X)>2300)||
            (R().MapId==Fog::Campus&&X<-1850))OpenLevee();
    }
    if(!bWharfOpen&&!bWharfFailed&&(R().MapId==Fog::Tiger||R().EntryMap()==Fog::Hall)&&
        !Sighting()&&GetNetMode()==NM_Standalone)OpenWharf();
    if(!bCourtOpen&&!bCourtFailed&&!Sighting()&&GetNetMode()==NM_Standalone&&
        ((R().EntryMap()==Fog::Hall&&bWharfOpen)||(R().MapId==Fog::Campus&&bLeveeOpen)))OpenCourt();
    if(!Sighting()&&GetNetMode()==NM_Standalone&&(R().EntryMap()==Fog::Lab||R().EntryMap()==Fog::Hall))
    {
        if(!bWalkOpen&&!bWalkFault)OpenUnderpass();
        if(bWalkOpen)TickUnderpass();
    }
    if(!Circuit.Ready&&!Circuit.Failed&&!SharedRound&&!Sighting()&&GetNetMode()==NM_Standalone&&
        Player().Body.IsValid()&&Circuit.Needs(R().EntryMap(),Player().Body->FootPoint()))Circuit.Advance(*this);
    TickFreightDoors(Dt);
    TickShopDoors(Dt);
    TickStore(Dt);
    for(auto& W:R().Runners)if(W.IsActive())
    {
        TickKnife(Dt,W.Id);
        if(R().bEnded)return;
        TickSidearm(Dt,W.Id);
    }
    if(Sighting()){TickSighting(Dt);return;}
    if(GripSite>=0)UpdateGrip(Dt);
    for(const auto& W:R().Runners)if(Hauling(W.Id))TickHaul(Dt,W.Id);
    for(auto& C:R().Caches)
        if(C.FallenId>=0)if(auto* Point=Node(C.Serial);Point&&Point->Falling)Point->FollowFall(C,Dt);
    TickRound(Dt);
    SyncOrderStep();
}
void AFogRun::SendHome(bool Keep)
{
    if(!Local||Local->bChangingWorld)return;
    EndHaul();
    auto& Round=R();
    if(Sighting())
    {
        LeaveSighting();
        return;
    }
    if(Keep&&bReady&&!Round.bEnded)
    {
        if(!Player().Body.IsValid())return;
        if(Player().Body->Transit.IsBusy()||!Player().Body->GetCharacterMovement()->IsMovingOnGround())
        {
            Local->Notice(TEXT("落地并结束动作后可暂存本局。"));return;
        }
        SaveFreightDoors(Round.MapId,0);
        if(InFreightYard())SaveFreightDoors(Fog::Tiger,2);
        for(auto& Who:Round.Runners)
        {
            if(!Who.IsActive()||!Who.Body.IsValid())continue;
            auto* Body=Who.Body.Get();
            EndHaul(Who.Id);
            if(Who.Activity==EFogActivity::Charge||Who.Activity==EFogActivity::PackRounds||Who.Activity==EFogActivity::Toss)Abort(Who);
            auto* Carry=Body->Pack();
            if(Body->GetCharacterMovement()->IsMovingOnGround()&&!Body->Transit.IsBusy())Who.LastSafe=Body->FootPoint();
            Who.Gear=Carry->Items;Who.bLeft=Carry->bLeftHand;Who.bEquipped=Carry->bScanner;
            Who.Rotation=Body->GetControlRotation();Who.Posture=Body->Stance;Who.Fitness=Body->Vitals->Status;Who.Camera=Body->View;
            Who.Condition.Sim.Inspect(false);Who.Condition.Sim.Rules=nullptr;
            Who.Body.Reset();Who.Pilot.Reset();
        }
        Round.bAway=true;
    }
    else if(!Round.bEnded&&bReady)return;
    if(!bReady&&Voyage->CrossingReady()&&!Voyage->RecoverPassage())Voyage->bWriteBlocked=true;
    Voyage->bBackToCamp=!Keep;
    Voyage->bWakeInBerth=!Keep&&bReady&&Round.bEnded&&Round.bSaved&&!Round.bPractice&&
        Player().Outcome==EFogOutcome::Lost;
    Voyage->Volume=Local->Volume;Voyage->Sensitivity=Local->Sensitivity;
    Local->ViewPage(EFogPage::Field);
    Local->bChangingWorld=true;
    Local->SetCapture(false);
    UGameplayStatics::OpenLevel(this,TEXT("/Game/Ridge/Maps/Fogline"));
}
void AFogRun::Notify(int32 Id,const FString& Text)
{
    if(Id==0&&Local)Local->Notice(FogKeys::Prompt(Local,Text));
}
void AFogRun::ApplyCargo(FFogRunner& Who)
{
    if(!Who.Body.IsValid()||!Who.Body->Pack())return;
    auto* Carry=Who.Body->Pack();
    Who.Body->WornMagazine=Who.HandShell();
    Carry->CargoKg=Who.KgTenths()*.1f;
    Carry->CargoCells=(Who.bEcho?1:0)+(Who.bMail?2:0);
    for(int Item:Who.Cargo)Carry->CargoCells+=FogStore::Area(Item);
    for(const auto& Item:Who.Vault)Carry->CargoCells-=FogStore::Area(Item.Kind);
    for(int K:Who.Spares)Carry->CargoCells+=FogStore::Area(K);
    FFogGrid Grid(FogStore::BagWidth,Carry->Capacity);
    if(FitBag(Who,Grid))Who.Layout=MoveTemp(Grid.Tiles);
    if(SharedRound&&PartyStock.Trip.IsValid())FFogStock::Weigh(Who);
}
bool AFogRun::CanTake(const FFogRunner& Who,int32 Item)const
{
    return Item>=-1&&Item<Fog::Slots&&FitsExtra(Who,Item<0?FogStore::Echo:Item);
}
void AFogRun::TickTransport()
{
    if(auto* Train=Node(Fog::Shuttle))
    {
        constexpr float Closing=.65f;
        const float Dwell=R().Elapsed-R().TrainAt;
        float Offset=12800.f;
        float Opening=0.f;
        if(R().TrainAt>=0)
        {
            if(Dwell<0)Offset*=FMath::Square(FMath::Min(1.f,-Dwell/9.f));
            else
            {
                // Keep all 60 seconds usable. The car moves only after the leaves meet.
                Offset*=-FMath::Square(FMath::Clamp((Dwell-60.f-Closing)/(9.f-Closing),0.f,1.f));
                Opening=FMath::SmoothStep(0.f,Closing,Dwell)*(1.f-FMath::SmoothStep(60.f,60.f+Closing,Dwell));
            }
        }
        Train->SetActorLocation(FVector(Offset,4330,0));
        for(int I=0;I<2;++I)if(auto* Leaf=TrainLeaves[I].Get())
        {
            const FVector P((I?1.:-1.)*(39.+80.*Opening),-169.,0.);
            if(!Leaf->GetRelativeLocation().Equals(P,.001))Leaf->SetRelativeLocation(P);
        }
    }
}
