#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogContractChoice.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"

#if !UE_BUILD_SHIPPING
namespace
{
    // Each pair differs in just one required condition. Rewards are intentionally
    // independent of the production table to catch swapped rows and stale text.
    void VerifyCommissions(ARidgeController& PC)
    {
        struct FSample
        {
            int32 Exit,Grade,Reward;
            void (*Remove)(FFogRunner&,int32&,int32&);
        };
        const FSample Samples[]={
            {40,0,800,[](FFogRunner& W,int32&,int32&){W.Cargo.Remove(1);}},
            {43,0,1560,[](FFogRunner& W,int32&,int32&){W.Order=1;}},
            {41,0,2300,[](FFogRunner& W,int32&,int32&){W.AreaMask=15;}},
            {43,0,2650,[](FFogRunner&,int32&,int32& E){E=41;}},
            {42,0,980,[](FFogRunner& W,int32&,int32&){W.bRelayRead=false;}},
            {40,0,1640,[](FFogRunner& W,int32&,int32&){W.bEcho=false;}},
            {44,0,2620,[](FFogRunner&,int32&,int32& E){E=42;}},
            {44,1,3040,[](FFogRunner&,int32& Level,int32&){Level=0;}},
            {40,0,890,[](FFogRunner& W,int32&,int32&){W.Cargo.Remove(3);}},
            {41,0,1980,[](FFogRunner& W,int32&,int32&){W.bSpecial=false;}},
            {41,0,2240,[](FFogRunner& W,int32&,int32&){W.bRecycled=false;}},
            {41,2,3350,[](FFogRunner&,int32& Level,int32&){Level=1;}}
        };
        int32 Id=0;
        for(const auto& Example:Samples)
        {
            FFogRunner W;W.Order=2;W.AreaMask=31;
            W.bRelayRead=W.bEcho=W.bSpecial=W.bRecycled=true;
            W.Cargo={0,1,2,3,4,5,6,7};
            FFogRound S;S.Contract=Id/4;S.Chapter=Id%4;
            S.Level=Example.Grade;S.ExitUsed=Example.Exit;S.bPractice=false;
            Fog::Award(S,W);
            PC.Require(S.TaskReward==Example.Reward+240*Example.Grade&&S.TravelReward==1530&&
                S.Pending.Completed[S.Contract]==1&&S.Pending.Standing()==1&&S.Pending.Streak==1,
                FString::Printf(TEXT("contract %02d award and independent area bonus"),Id));
            const int Expected=Id==0?FogStore::Supply(2,6,true):Id==9?FogStore::Supply(1,6,true):INDEX_NONE;
            PC.Require(Fog::EarnedAmmo(S)==Expected,FString::Printf(TEXT("contract %02d exact ammunition supplement"),Id));
            S.bPractice=true;
            PC.Require(Fog::EarnedAmmo(S)==INDEX_NONE,TEXT("training cannot pay the packet"));
            Example.Remove(W,S.Level,S.ExitUsed);
            FFogRound Miss;Miss.bPractice=false;Miss.Contract=S.Contract;Miss.Chapter=S.Chapter;
            Miss.Level=S.Level;Miss.ExitUsed=S.ExitUsed;
            Fog::Award(Miss,W);
            PC.Require(!Miss.TaskReward&&Fog::EarnedAmmo(Miss)==INDEX_NONE,TEXT("incomplete contract cannot pay the packet"));
            PC.Require(!Fog::Fulfilled(S.Contract,S.Chapter,W,S.Level,S.ExitUsed),FString::Printf(TEXT("contract %02d rejects incomplete proof"),Id));
            ++Id;
        }
        FFogRunner Free;
        PC.Require(!Fog::Fulfilled(-1,0,Free,0,40),TEXT("free run has no employer bonus"));
        FFogRound View;FFogRunner Partial;
        View.Contract=0;View.Chapter=2;Partial.AreaMask=3;Partial.Cargo={0};
        FString Hint=Fog::Status(View,Partial);
        PC.Require(Hint.Contains(TEXT("3 区"))&&Hint.Contains(TEXT("3380 CR")),TEXT("five-zone brief subtracts both earned areas and cargo value"));
        Partial.AreaMask=31;Hint=Fog::Status(View,Partial);
        PC.Require(!Hint.Contains(TEXT("区"))&&Hint.Contains(TEXT("3380 CR")),TEXT("completed regions drop off the brief"));
        View.Contract=2;View.Chapter=0;
        Partial.Cargo={0,0,1};Hint=Fog::Status(View,Partial);
        PC.Require(Hint.Contains(TEXT("差 1 种"))&&Hint.Contains(TEXT("镜片")),TEXT("duplicates do not fill the variety goal"));
        Partial.Cargo={0,3};Hint=Fog::Status(View,Partial);
        PC.Require(Hint.Contains(TEXT("差 1 种"))&&!Hint.Contains(TEXT("镜片")),TEXT("held lens no longer requested"));
        View.Chapter=2;Partial.bRecycled=true;Hint=Fog::Status(View,Partial);
        PC.Require(Hint.Contains(TEXT("差 2 种"))&&!Hint.Contains(TEXT("合成")),TEXT("do not repeat completed craft"));
        View.Chapter=3;View.Level=2;Hint=Fog::Status(View,Partial);
        PC.Require(Hint.Contains(TEXT("黑匣"))&&!Hint.Contains(TEXT("区")),TEXT("storm shipment only needs the missing case"));
    }
}

void ARidgeController::CareerBench()
{
    auto* V=Voyage();
    auto* Ch=Runner();
    if(!bTesting||!V||!Ch||bChangingWorld||Stage==9999)return;
    const auto Guard=[&](bool Condition,const TCHAR* Msg)
    {
        Require(Condition,Msg);
        if(!Condition)EndBench();
        return Condition;
    };
    const bool Review=FParse::Param(FCommandLine::Get(),TEXT("RidgeReviewLedger"));
    auto Press=[&](const FKey& KeyCode){BenchTaps.Add(KeyCode);};
    auto Snapshot=[&](const TCHAR* Title)
    {
        if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(Title);
    };
    const auto& L=V->Ledger;
    auto& S=V->Round;
    if(!InFog())
    {
        if(Elapsed<.29)return;
        if(Stage==0&&!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_"))&&
            Page==EFogPage::Depot&&!V->bWriteBlocked&&!bCaptured,TEXT("only inspect isolated depot save slots")))return;
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeMigrate")))
        {
            // Only a pair created by the previous game's Line regression, under a
            // fresh, isolated test name. There is no path to a player save here.
            const bool Cold=FParse::Param(FCommandLine::Get(),TEXT("RidgeMigrateRead"));
            if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Migrate_"))&&V->Slot>=0&&
                L.Revision==(Cold?7:6)&&L.Expeditions==3&&L.Returns==3&&L.LineRuns==3&&
                L.Credits==(Cold?9890:10270)&&L.Quantity()==0&&L.Placed()&&
                L.Total()==int(Cold)&&V->Selected.Empty(),TEXT("0.7 Line archive retained without starter items")))return;
            const int Bag=FogStore::Kind(FogStore::Pack,1);
            for(int I=0;I<2;++I)
            {
                auto* D=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));
                const bool Old=!Cold||I!=V->Slot;
                if(!Guard(D&&D->Format==(Old?3:L.SaveFormat())&&D->Ledger.Revision==(I==V->Slot?L.Revision:L.Revision-1)&&
                   D->Stamp==(Old?D->Ledger.LegacyKey():D->Ledger.Key()),TEXT("original and new disk formats verified independently")))return;
            }
            if(!Cold&&!Guard(V->Buy(Bag),TEXT("first ordinary purchase writes one new format slot")))return;
            Require(L.Revision==7&&L.Count(Bag)==1&&L.Total()==1&&L.Shelves.Num()==1&&
                L.Shelves[0].Kind==Bag&&L.Placed()&&L.Credits==9890&&L.LineRuns==3&&L.BonusSpace()==2&&L.SparePatch()==1,
                TEXT("single paid bag survives and courier unlocks carry forward"));
            EndBench();return;
        }
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeGuardLedger")))
        {
            if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_LedgerGuard_"))&&V->Slot<0&&L.Revision==0&&
                      !UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&
                      !UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0),
                      TEXT("ledger guard may only create its own two empty test slots")))return;
            auto* Fixture=CastChecked<UFogSave>(UGameplayStatics::CreateSaveGameObject(UFogSave::StaticClass()));
            Fixture->Format=1;Fixture->Ledger.Revision=1;Fixture->Ledger.Credits=1050;
            Fixture->Ledger.Stock[0]=1300;
            // Simulate untrusted new fields in a v1 container. They were never signed.
            Fixture->Ledger.Equipment[0]=17;
            Fixture->Stamp=Fixture->Ledger.OldKey();
            if(!Guard(UGameplayStatics::SaveGameToSlot(Fixture,V->SlotName(0),0),TEXT("old slot fixture written")))return;
            auto* Migrated=NewObject<UFogVoyage>(V->GetOuter());Migrated->Load();
            const auto& Old=Migrated->Ledger;
            if(!Guard(Migrated->Slot==0&&Old.Total()==1300&&Old.Stock[0]==1300&&Old.Waiting()>0&&Old.Placed()&&
                Old.Credits==1050&&!Migrated->Start()&&Old.Revision==1,TEXT("v1 overflow retained, unsigned gear ignored, no silent loss on launch")))return;
            Fixture->Ledger=FFogLedger{};

            Fixture->Format=2;Fixture->Ledger.Revision=1;Fixture->Ledger.Credits=1946;
            Fixture->Stamp=Fixture->Ledger.LegacyKey();
            if(!Guard(UGameplayStatics::SaveGameToSlot(Fixture,V->SlotName(0),0),
                      TEXT("independent writer created a new ledger")))return;
            Require(!V->Commit(L),TEXT("stale first save rejected before overwrite"));
            auto Reopen=[&](){V->bLoaded=false;V->Load();};
            Reopen();
            Require(L.Credits==1946&&V->Slot==0&&!V->bWriteBlocked,TEXT("independent ledger survives"));
            Fixture->Ledger.Revision=2;Fixture->Ledger.Credits=9000;
            // Deliberately keep the previous stamp. The container is valid but the ledger has changed.
            if(!Guard(UGameplayStatics::SaveGameToSlot(Fixture,V->SlotName(1),0),TEXT("wrote mismatched stamp")))return;
            Reopen();
            Require(V->Report.Contains(TEXT("恢复"))&&L.Revision==1&&L.Credits==1946&&!V->bWriteBlocked&&V->Slot==0,
                    TEXT("bad newest record falls back to previous verified balance"));
            Fixture->Format=99;Fixture->Stamp=Fixture->Ledger.Key();
            if(!Guard(UGameplayStatics::SaveGameToSlot(Fixture,V->SlotName(0),0),TEXT("wrote unknown future format")))return;
            Reopen();
            Require(V->bWriteBlocked&&V->Slot<0&&V->bPractice&&V->Report.Contains(TEXT("原档保留"))&&
                V->Report.Contains(TEXT("演练"))&&!V->Commit(L)&&V->Report.Contains(TEXT("只读"))&&V->Start()&&S.bPractice,
                    TEXT("two invalid records block all writes but still allow rehearsal"));
            for(int I=0;I<2;++I)
            {
                auto* Original=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));
                Require(Original&&Original->Format==(I?2:99)&&Original->Ledger.Credits==9000&&
                        (Original->Stamp==Original->Ledger.Key())==(I==0),TEXT("invalid input remains untouched"));
            }
            EndBench();return;
        }
        if(Review)
        {
            Require(L.Count(FogStore::Supply(2,6,true))==1&&!L.Count(FogStore::Supply(1,6,true)),
                TEXT("failed subsequent run and cold reload preserve just the paid red packet"));
            Require(L.Revision==9&&L.Expeditions==2&&L.Returns==1&&L.Credits==7840&&L.Standing()==1&&
                L.Completed[0]==1&&L.Streak==0&&L.HighStreak==1&&L.Delivery==0&&L.Locker==1&&L.Stock[7]>=2&&
                !L.Modules[0]&&!L.Modules[1]&&V->Slot==0,TEXT("independent launch restores exact paid, insured and failed expedition records"));
            for(int I=0;I<2;++I)
            {
                auto* Save=Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));
                Require(Save&&Save->Format==14&&Save->Ledger.Placed()&&Save->Ledger.Revision==9-I&&Save->Stamp==Save->Ledger.Key(),
                    FString::Printf(TEXT("reopen ledger slot %d with valid content and checksum"),I));
            }
            EndBench();return;
        }
        if(V->Phase==0)
        {
            if(Stage==0)
            {
                if(!Guard(L.Revision==0&&V->Slot<0&&!V->bPractice,TEXT("empty ledger defaults to formal expedition")))return;
                VerifyCommissions(*this);
                Press(EKeys::Q);Press(EKeys::Down);Advance();return;
            }
            if(Stage==1)
            {
                if(!Guard(Page==EFogPage::Contracts&&Choice==1,TEXT("inspect second sponsor")))return;
                Snapshot(TEXT("career-01-contracts"));Advance();return;
            }
            if(Stage==2)
            {
                Press(EKeys::Enter);Advance(20);return;
            }
            if(Stage==20)
            {
                Require(V->Contract==1&&Page==EFogPage::Depot,TEXT("commit selected contract"));
                Press(EKeys::Q);Press(EKeys::Up);Advance(201);return;
            }
            if(Stage==201)
            {
                if(!Guard(Page==EFogPage::Contracts&&Choice==0&&Fog::ContractInfo(0,L.Completed[0]).Ammo==FogStore::Supply(2,6,true),
                    TEXT("first postmark advertises the same six-round red packet before signing")))return;
                Snapshot(TEXT("career-01-postmark"));Advance(202);return;
            }
            if(Stage==202)
            {
                Press(EKeys::Enter);Press(EKeys::Q);Advance(203);return;
            }
            if(Stage==203)
            {
                if(!Guard(Page==EFogPage::Contracts&&Choice==V->Contract&&V->Contract==0,TEXT("reopened contract highlights active employer")))return;
                Snapshot(TEXT("career-active"));Press(EKeys::Enter);Press(EKeys::B);Advance(204);return;
            }
            if(Stage==204)
            {
                if(!Guard(Page==EFogPage::Market&&L.Stock[1]==0&&L.Revision==0,TEXT("empty inventory request cannot pay")))return;
                Snapshot(TEXT("career-insufficient"));Press(EKeys::F4);Advance(205);return;
            }
            if(Stage==205)
            {
                if(!Guard(L.Revision==0&&L.Delivery!=L.Returns&&V->Report.Contains(TEXT("×2")),TEXT("missing units shown without committing")))return;
                Press(EKeys::Escape);
                Press(EKeys::G);Press(EKeys::R);Press(EKeys::Down);Press(EKeys::Enter);Advance(21);return;
            }
            if(Stage==21)
            {
                if(!Guard(V->bPractice&&V->Contract==0&&V->Module==1&&L.Revision==0&&Page==EFogPage::Presets,
                    TEXT("practice equips loan module and does not create inventory")))return;
                Snapshot(TEXT("career-02-loan"));Advance(3);return;
            }
            if(Stage==3)
            {
                Press(EKeys::Escape);V->Phase=1;Press(EKeys::Enter);Advance();return;
            }
        }
        if(V->Phase==2)
        {
            if(Stage==0)
            {
                if(!Guard(L.Revision==0&&V->Slot<0&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&
                    !UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0),TEXT("leaving a rehearsal did not create a save file")))return;
                Press(EKeys::G);Advance(10);return;
            }
            if(Stage==10)
            {
                if(!Guard(!V->bPractice&&V->Module==-1,TEXT("practice loan is not available for free on deployment")))return;
                // Give only this test save enough ingredients to check both sides
                // of a locked recipe, delivery, locker, equipment and settlement.
                auto SampleLedger=L;SampleLedger.Stock={2,3,3,1,1,1,0,1};SampleLedger.Credits=8400;
                if(!Guard(V->Commit(SampleLedger)&&L.Revision==1,TEXT("test inventory persisted with readback")))return;
                Require(!V->Commit(SampleLedger)&&L.Revision==1,TEXT("stale revision cannot pay twice"));
                Require(!V->Craft(1)&&L.Revision==1,TEXT("locked recipe does not spend materials"));
                Press(EKeys::J);Advance(1620);return;
            }
            if(Stage==1620)
            {
                if(!Guard(Page==EFogPage::Watch&&L.Revision==1,TEXT("watch offers the current market request without spending")))return;
                Snapshot(TEXT("career-watch"));Press(EKeys::B);Advance(1621);return;
            }
            if(Stage==1621)
            {
                if(!Guard(Page==EFogPage::Market&&L.Stock[1]==3&&L.Revision==1,TEXT("watch links to the actual delivery action")))return;
                Snapshot(TEXT("career-request"));Press(EKeys::P);Advance(2091);return;
            }
            if(Stage==2091)
            {
                if(!Guard(Page==EFogPage::Settings&&L.Stock[1]==3&&L.Revision==1,TEXT("settings key cannot sell requested goods")))return;
                Press(EKeys::P);Press(EKeys::B);Advance(2092);return;
            }
            if(Stage==2092)
            {
                if(!Guard(Page==EFogPage::Market&&L.Stock[1]==3&&L.Revision==1,TEXT("return to market preserves sellable stock")))return;
                Press(EKeys::F4);Press(EKeys::F4);Advance(210);return;
            }
            if(Stage==210)
            {
                if(!Guard(Page==EFogPage::Market&&L.Revision==2&&L.Stock[1]==1&&L.Delivery==0,
                    TEXT("the market order key accepts the two stamps once")))return;
                Snapshot(TEXT("career-delivered"));
                Press(EKeys::Tab);Press(EKeys::I);Press(EKeys::I);Advance(11);return;
            }
            if(Stage==11)
            {
                Require(L.Stock[1]==1&&L.Credits==7100&&L.Delivery==0&&L.Revision==3&&L.Locker,
                    TEXT("delivery consumes two stamps, delivery and protection unlock cannot repeat"));
                Snapshot(TEXT("career-04-store"));Advance(1);return;
            }
            if(Stage==1)
            {
                Press(EKeys::R);Press(EKeys::X);Advance(211);return;
            }
            if(Stage==211)
            {
                if(!Guard(Page==EFogPage::Presets&&L.Revision==3&&L.Modules[0]==0,TEXT("opening a preset cannot consume the spool")))return;
                OpenOrder(FogStore::Device+Fog::Carrier);Press(EKeys::X);Advance(12);return;
            }
            if(Stage==12)
            {
                if(!Guard(L.Stock[0]==1&&L.Stock[1]==0&&L.Modules[0]==1&&V->Module==0&&L.Revision==4,
                    TEXT("craft one carrier from one spool and one stamp and equip it")))return;
                Snapshot(TEXT("career-05-workshop"));Advance(2);return;
            }
            if(Stage==2)
            {
                Press(EKeys::X);Advance(13);return;
            }
            if(Stage==13)
            {
                Require(L.Revision==4&&L.Modules[0]==1,TEXT("failed second craft is free"));
                Press(EKeys::Escape);Press(EKeys::Down);V->Phase=3;Press(EKeys::Enter);Advance();return;
            }
        }
        if(V->Phase==4&&Stage==0)
        {
            Require(L.Count(FogStore::Supply(2,6,true))==1,TEXT("postmark packet remains in locker after coming home"));
            if(!Guard(L.Standing()==1&&L.Credits==7840&&L.Revision==6&&L.Streak==1&&L.HighStreak==1&&
                L.Completed[0]==1&&L.Returns==1&&L.Expeditions==1&&V->Module==-1,TEXT("first completed contract stored exactly once")))return;
            Press(EKeys::Q);Advance(405);return;
        }
        if(V->Phase==4&&Stage==405)
        {
            const Fog::FContractPick Pick(*V,Choice);
            if(!Guard(Page==EFogPage::Contracts&&Pick.Current&&Pick.Guild==0&&Pick.Done==1&&
                FString(Pick.Job().Name)==TEXT("最后一班")&&Pick.Action()==TEXT("Enter  返回整备"),
                TEXT("paid chapter shows next job immediately, no claim-again action")))return;
            Snapshot(TEXT("career-08-next"));Press(EKeys::Enter);Advance(406);return;
        }
        if(V->Phase==4&&Stage==406)
        {
            if(!Guard(Page==EFogPage::Depot&&L.Standing()==1&&L.Credits==7840&&L.Revision==6&&L.Completed[0]==1&&
                L.Count(FogStore::Supply(2,6,true))==1,TEXT("return after payout cannot grant again")))return;
            V->SampleCount=L.Stock[3];V->Expected=L.Stock[2];
            OpenOrder(FogStore::Device+Fog::Carrier);Press(EKeys::Down);Press(EKeys::X);Advance(1);return;
        }
        if(V->Phase==4&&Stage==1)
        {
            UE_LOG(LogTemp,Display,TEXT("CAREER_RECIPE space=%d items=%d waiting=%d rev=%d reason=%s"),L.Capacity(),L.Total(),L.Waiting(),L.Revision,*V->Report);
            if(!Guard(V->Module==1&&L.Modules[1]==1&&L.Stock[3]==V->SampleCount-1&&L.Stock[2]==V->Expected-1&&L.Revision==7,
                TEXT("first reputation unlocks second recipe")))return;
            Press(EKeys::Escape);
            if(V->Kit!=0)Press(EKeys::Up);
            V->Phase=5;Press(EKeys::Enter);Advance();return;
        }
        if(V->Phase==6)
        {
            Require(L.Revision==9&&L.Credits==7840&&L.Expeditions==2&&L.Returns==1&&L.Streak==0&&L.HighStreak==1&&
                L.Quantity()==V->SampleCount+1&&L.Stock[7]==V->Expected,TEXT("abandonment keeps exactly one insured item and stops streak"));
            EndBench();return;
        }
        return;
    }
    auto* Run=Fog();
    if(!Run||!Run->bReady)return;
    if(Elapsed<.22f&&!(V->Phase==1&&Stage==10))return;
    auto& W=Run->Player();
    // Inventory now contains supplies and equipment as well as cargo. Select
    // the actual physical tile via input, then verify it before the next action.
    auto ChooseCargo=[&](int32 Kind)
    {
        const int32 At=W.Layout.IndexOfByPredicate([Kind](const auto& Item){return Item.Kind==Kind;});
        if(!Guard(Page==EFogPage::Inventory&&At!=INDEX_NONE&&BagPick==INDEX_NONE,
            TEXT("fresh selection and a physical item in the pack")))return false;
        for(int32 I=0;I<=At;++I)Press(EKeys::Down);
        return true;
    };
    auto SelectedCargo=[&](int32 Kind)
    {
        return Guard(Page==EFogPage::Inventory&&W.Layout.IsValidIndex(BagPick)&&
            W.Layout[BagPick].Kind==Kind&&Choice==Kind&&ReservePick==INDEX_NONE&&WearPick==INDEX_NONE,
            TEXT("bag selection identifies the exact intended goods before acting"));
    };
    auto Place=[&](int32 Id,double Offset)
    {
        auto* M=Ch->GetCharacterMovement();
        M->StopMovementImmediately();
        Ch->SetActorLocation(Run->Spot(Id)+FVector(Offset,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        M->SetMovementMode(MOVE_Walking);
    };
    auto Abandon=[&]()
    {
        Press(EKeys::P);Press(EKeys::Home);Press(EKeys::Enter);
    };
    if((V->Phase==1||V->Phase==5)&&Stage==0&&!GetBenchKit())return;
    if(V->Phase==1)
    {
        if(Stage==0)
        {
            if(!Guard(S.bPractice&&W.Module==1&&S.Paid==0&&L.Revision==0,TEXT("free practice really has the selected sensor")))return;
            Press(EKeys::Y);Advance(10);return;
        }
        if(Stage==10)
        {
            Require(FMath::IsNearlyEqual(W.ToolReady-S.Elapsed,17.f,.06f),TEXT("sensor uses shorter cooldown"));
            // Advance only the event clock on this fixture. Player and rivals
            // continue to use their real action, physics and transfer functions.
            S.Elapsed=56.25f;Run->TickSupply();
            Press(EKeys::M);Press(EKeys::Six);Advance(11);return;
        }
        if(Stage==11)
        {
            if(!Guard(Page==EFogPage::District&&S.bAnnounced&&!Run->Parcel&&Run->Objective()==Fog::Forecast,
                TEXT("before arrival, public forecast can be tracked but not collected")))return;
            Snapshot(TEXT("career-03-forecast"));Advance(1);return;
        }
        if(Stage==1)
        {
            Press(EKeys::M);
            for(int Wave=0;Wave<3;++Wave)
            {
                const auto Ground=Run->SupplyLocation();
                S.Elapsed=(Wave==0?80.f:Wave==1?172.f:282.f)-5;
                Run->TickSupply();
                const int32 Before=S.Caches.Num();
                if(!Guard(S.bAnnounced&&Run->Parcel&&Run->Parcel->GetActorLocation().Z>=Ground.Z+200&&
                          S.SupplyWave==Wave,TEXT("in transit shipment is not yet a lootable cache")))return;
                S.Elapsed+=5.1f;Run->TickSupply();Run->TickSupply();
                auto* Bin=S.Cache(S.NextFocus);
                if(!Guard(Bin&&Bin->bSupply&&Bin->Contents.Contains(7)&&Run->Node(S.NextFocus)&&
                    S.Caches.Num()==Before+1&&S.SupplyWave==Wave+1&&!Run->Parcel&&
                    FVector::Dist(Bin->Position,Ground)<1,TEXT("shipment becomes exactly one real cache with promised stock")))return;
            }
            Require(S.SupplyWave==3&&!S.bAnnounced,TEXT("no fourth wave"));
            Abandon();Advance();return;
        }
        if(Stage==2)
        {
            if(!Guard(Page==EFogPage::Resolve&&S.bSaved&&L.Revision==0,TEXT("abandoning practice costs nothing")))return;
            V->Phase=2;Press(EKeys::Enter);Advance();return;
        }
    }
    if(V->Phase==3)
    {
        if(Stage==0)
        {
            if(!Guard(L.Revision==5&&S.Paid==240&&L.Credits==6860&&L.Expeditions==1&&S.Outfit==0&&L.Modules[0]==0&&
                Ch->Pack()->Capacity==0&&!W.bHasPack&&W.Module<0,
                TEXT("formal run reserves one module and charges one fee without issuing a pack")))return;
            const int32 OriginalSeed=S.Seed;
            Require(!V->Start()&&S.Seed==OriginalSeed&&L.Revision==5&&L.Credits==6860&&L.Expeditions==1,
                TEXT("a duplicate deployment cannot reroll or debit an active expedition"));
            Place(0,-116);Advance();return;
        }
        if(Stage==1){Press(EKeys::F);Advance(); return;}
        if(Stage==2&&Elapsed>.96f&&W.Activity!=EFogActivity::Search)
        {
            if(!Guard(Page==EFogPage::Transfer,TEXT("immediate inspection stays open")))return;
            Advance(20);return;
        }
        if(Stage==20)
        {
            const auto* Bin=S.Cache(0);
            if(!Guard(Page==EFogPage::Transfer&&Bin&&Bin->bSearched&&Bin->Contents.Contains(1)&&
                Run->Node(0)&&Run->Node(0)->Inserts.Num()>=2,TEXT("opened live case contains real stock and inserts")))return;
            Press(EKeys::Two);Press(EKeys::One);Advance(201);return;
        }
        if(Stage==201)
        {
            const auto* Bin=S.Cache(0);
            if(!Guard(Bin&&Page==EFogPage::Transfer&&W.bHasPack&&W.bEquipped&&W.Module==0&&Ch->Pack()->Capacity==25&&FMath::IsNearlyEqual(Ch->Pack()->MaxKg,20.f)&&
                L.Credits==6860&&L.Revision==5&&L.Modules[0]==0,
                TEXT("formal run consumes exactly one module and one fee for +5 slots / +3 kg")))return;
            V->SampleCount=Bin->Contents.Num();
            if(!Guard(SearchPick<0&&Choice<0,TEXT("nothing selected automatically after equipping")))return;
            Press(EKeys::Down);Advance(2001);return;
        }
        if(Stage==2001)
        {
            auto* Source=S.Cache(0);
            const auto Grid=Source->Shelf(Run->MailAt(0));
            if(!Guard(SearchPick==0&&Grid.Tiles.IsValidIndex(0)&&Choice==Grid.Tiles[0].Kind,
                TEXT("first explicit selection uses the actual first item")))return;
            const int At=Grid.Tiles.IndexOfByPredicate([](const FFogTile& T){return T.Kind==1;});
            if(!Guard(At>=0,TEXT("a selectable physical stamp is present")))return;
            for(int I=0;I<At;++I)Press(EKeys::Down);
            Advance(21);return;
        }
        if(Stage==21)
        {
            if(!Guard(Choice==1,TEXT("transfer selection reached stamp")))return;
            Press(EKeys::Enter);Advance(22);return;
        }
        if(Stage==22)
        {
            const auto* Bin=S.Cache(0);
            if(!Guard(Bin!=nullptr,TEXT("transfer retains the selected case")))return;
            Require(W.Count(1)==1&&W.CountAreas()==1&&Bin->Contents.Num()==V->SampleCount-1,
                TEXT("individual transfer awards one real discovery"));
            Snapshot(TEXT("career-06-transfer"));Advance(3);return;
        }
        if(Stage==3)
        {
            Press(EKeys::Delete);Advance(30);return;
        }
        if(Stage==30)
        {
            const auto* Bin=S.Cache(0);
            if(!Guard(!W.Count(1)&&Bin&&Bin->Contents.Num()==V->SampleCount&&Bin->Returned.Contains(1),
                TEXT("stowing preserves quantity and marks returned items")))return;
            if(!Guard(PackCaseForBench(),TEXT("each returned item taken separately")))return;
            Advance(31);return;
        }
        if(Stage==31)
        {
            const auto* Bin=S.Cache(0);
            if(!Guard(Bin!=nullptr,TEXT("case remains available after returning contents")))return;
            const auto* Node=Run->Node(0);
            bool Empty=Node&&!Node->Inserts.IsEmpty();
            if(Node)for(const auto& Part:Node->Inserts)Empty&=!Part->IsVisible();
            Require(W.Cargo.Num()==V->SampleCount&&W.CountAreas()==1&&Bin->Contents.IsEmpty()&&
                Bin->Returned.IsEmpty()&&Empty,TEXT("last selection hides the last insert without double counting a district"));
            Press(EKeys::Tab);Advance(310);return;
        }
        if(Stage==310)
        {
            if(ChooseCargo(1))Advance(311);
            return;
        }
        if(Stage==311)
        {
            if(!SelectedCargo(1))return;
            Press(EKeys::Enter);Advance(32);return;
        }
        if(Stage==32)
        {
            if(!Guard(W.Protected==1,TEXT("select one stamp for insurance")))return;
            Snapshot(TEXT("career-07-bag"));Advance(4);return;
        }
        if(Stage==4)
        {
            Hotkey(EKeys::Tab);
            if(!Guard(Page==EFogPage::Field,TEXT("close pack before approaching the next container")))return;
            // Go prone behind the centre of the case. Runner 2 approaches from
            // (164,-1408) relative to it and can shoot past the corner.
            Ch->GetCharacterMovement()->StopMovementImmediately();
            Ch->SetActorLocation(Run->Spot(1)+FVector(-10,92,92),false,nullptr,ETeleportType::TeleportPhysics);
            SetControlRotation(FRotator(-22,-84,0));
            Ch->PressProne();Advance();return;
        }
        if(Stage==5)
        {
            Hotkey(EKeys::F);
            if(Page!=EFogPage::Transfer||SearchId!=1)
                UE_LOG(LogTemp,Display,TEXT("CAREER_SECOND page=%d near=%d claim=%d at=%s msg=%s"),int(Page),Run->Near(W),
                    S.Cache(1)->ClaimedBy,*Ch->FootPoint().ToString(),*Message);
            if(!Guard(Page==EFogPage::Transfer&&SearchId==1,TEXT("F opens the second case immediately")))return;
            Advance();return;
        }
        if(Stage==6&&Elapsed>.95f&&W.Activity!=EFogActivity::Search)
        {
            if(Page!=EFogPage::Transfer)
                UE_LOG(LogTemp,Display,TEXT("CAREER_STOP page=%d time=%.2f hits=%d near=%d loc=%s attacker=%d from=%s crouch=%d msg=%s"),int(Page),S.Elapsed,
                    S.AIHits,Run->Near(W),*Ch->FootPoint().ToString(),S.LastOpponent,*S.LossAt.ToString(),int(Ch->bIsCrouched),*Message);
            if(!Guard(PackCaseForBench(),TEXT("each second case item taken separately")))return;
            Ch->SetPosture(ERidgeStance::Standing,false);
            Advance(60);return;
        }
        if(Stage==60)
        {
            if(!Guard(W.CountAreas()==2&&W.Count(1)>0&&W.Count(0)>0,TEXT("two distinct zones and stamp before leaving")))return;
            V->SampleCount=L.Quantity()+W.Cargo.Num();
            Place(Fog::West,22);Press(EKeys::F);Advance(7);return;
        }
        if(Stage==7)
        {
            if(!S.bEnded&&Elapsed<10.f)return;
            if(!Guard(S.bEnded&&S.bSaved&&S.ExitUsed==Fog::West&&S.TaskReward==800&&S.Bonus==980&&
                L.Quantity()==V->SampleCount&&L.Returns==1&&L.Revision==6&&L.Credits==7840,
                TEXT("real timed west gate pays one 800 CR commission plus 180 CR extraction")))return;
            Require(L.Count(FogStore::Supply(2,6,true))==1,TEXT("first postmark commission deposits one six-round red packet"));
            Run->EndRound(EFogOutcome::Evacuated);
            Require(Run->Settle()&&L.Revision==6&&L.Credits==7840&&L.Count(FogStore::Supply(2,6,true))==1,TEXT("closing and retrying settlement are idempotent"));
            Advance(70);return;
        }
        if(Stage==70)
        {
            if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"))&&Run->ReportAge()<1.1f&&Elapsed<2.f)return;
            Snapshot(TEXT("career-08-return"));Advance(8);return;
        }
        if(Stage==8&&!Run->Ride.Showing()){V->Phase=4;Press(EKeys::Enter);Advance();return;}
    }
    if(V->Phase==5)
    {
        if(Stage==0)
        {
            if(!Guard(S.Contract==0&&S.Chapter==1&&!S.bIntroduction&&S.Freight==1&&!Run->CanLeaveHome(W)&&
                W.Module==1&&L.Modules[1]==0&&L.Revision==8,TEXT("return changes west conditions and advances sponsor chapter")))return;
            W.Order=2;
            Require(Run->CanLeaveHome(W),TEXT("signed receipt enables west exit"));
            W.Order=0;S.Freight=0;W.AreaMask=1;
            Require(!Run->CanLeaveHome(W),TEXT("one area alone cannot satisfy two-area day"));
            W.AreaMask=3;
            Require(Run->CanLeaveHome(W),TEXT("two-area day validates shared cargo stamps"));
            S.Freight=2;W.bRelayRead=true;W.Cargo={7,7,7};Run->ApplyCargo(W);
            Require(!Run->CanLeaveHome(W),TEXT("researched relay cannot bypass heavy cargo limit"));
            W.Cargo={0,2,4,7};Run->ApplyCargo(W);
            Require(Run->CanLeaveHome(W),TEXT("researched light consignment accepted"));
            W.bRelayRead=false;S.Freight=1;
            V->SampleCount=L.Quantity();V->Expected=L.Stock[7]+1;
            SamplePatches=Ch->Pack()->Pieces(ERidgeItem::Patch);
            Press(EKeys::Tab);Advance(100);return;
        }
        if(Stage==100||Stage==102||Stage==104||Stage==106)
        {
            if(ChooseCargo(Stage<104?0:7))Advance();
            return;
        }
        if(Stage==101||Stage==103)
        {
            if(!SelectedCargo(0))return;
            Press(EKeys::Enter);Press(EKeys::X);Advance(Stage==101?10:104);return;
        }
        if(Stage==105)
        {
            if(!SelectedCargo(7))return;
            Press(EKeys::Enter);Advance();return;
        }
        if(Stage==107)
        {
            if(!SelectedCargo(7)||!Guard(W.Protected==7,TEXT("protected cargo reselected before delete")))return;
            Press(EKeys::Delete);Advance(11);return;
        }
        if(Stage==10)
        {
            Require(W.Protected==0&&!W.bRecycled&&W.Count(0)&&W.Count(2),TEXT("field crafting cannot consume insurance"));
            Advance(102);return;
        }
        if(Stage==11)
        {
            if(!Guard(W.bRecycled&&!W.Count(0)&&!W.Count(2)&&Ch->Pack()->Pieces(ERidgeItem::Patch)==SamplePatches+1&&
                W.Protected==7&&W.Count(7)==1,TEXT("unprotected ingredients yield one patch, protected box cannot be discarded")))return;
            Press(EKeys::Tab);Abandon();Advance(1);return;
        }
        if(Stage==1)
        {
            if(!Guard(S.bEnded&&Page==EFogPage::Resolve&&W.Outcome==EFogOutcome::Abandoned&&S.bSaved&&L.Revision==9,
                TEXT("abandon prompt leads to a recorded failed expedition")))return;
            V->Phase=6;Press(EKeys::Enter);Advance();return;
        }
    }
}
#endif
