#include "RidgeController.h"
#include "FogWatch.h"
#include "FogWorkshop.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "Misc/SecureHash.h"

#if !UE_BUILD_SHIPPING
// CallOld uses actual files produced by the 0.9 executable, copied under a
// fresh test suffix by the harness. CallFault only writes to its empty slots.
void ARidgeController::WatchSaveBench()
{
    auto* V=Voyage();
    const auto* Cmd=FCommandLine::Get();
    const bool Fault=FParse::Param(Cmd,TEXT("RidgeCallFault"));
    const bool FromSix=FParse::Param(Cmd,TEXT("RidgeVisorOld"))||FParse::Param(Cmd,TEXT("RidgeVisorOldRead"));
    const bool FromFive=FParse::Param(Cmd,TEXT("RidgeServiceOld"))||FParse::Param(Cmd,TEXT("RidgeServiceOldRead"));
    const bool Cold=FParse::Param(Cmd,TEXT("RidgeVisorOldRead"))||FParse::Param(Cmd,TEXT("RidgeCallOldRead"))||FParse::Param(Cmd,TEXT("RidgeServiceOldRead"));
    auto Guard=[&](bool Good,const FString& Text)
    {
        Require(Good,Text);
        if(!Good)EndBench();
        return Good;
    };
    if(!Guard(V->SlotName(0).StartsWith(FromSix?TEXT("Test_Fog_VisorOld_"):FromFive?TEXT("Test_Fog_ServiceOld_"):Fault?TEXT("Test_Fog_CallFault_"):TEXT("Test_Fog_CallOld_"))&&
        V->SlotName(1)!=V->SlotName(0)&&!InFog(),TEXT("test slot boundary for legacy and failure cases")))return;
    auto Read=[&](int I){return Cast<UFogSave>(UGameplayStatics::LoadGameFromSlot(V->SlotName(I),0));};
    auto Reload=[&](){auto* Fresh=NewObject<UFogVoyage>(V->GetOuter());Fresh->Load();return Fresh;};
    auto Raw=[&](int I)
    {
        TArray<uint8> Bytes;
        UGameplayStatics::LoadDataFromSlot(Bytes,V->SlotName(I),0);
        return Bytes;
    };
    auto Backup=[&](int I,const TArray<uint8>& Bytes)
    {
        uint8 Digest[16];FMD5 Hash;Hash.Update(Bytes.GetData(),Bytes.Num());Hash.Final(Digest);
        return V->SlotName(I)+TEXT("_Before1740_")+BytesToHex(Digest,16);
    };
    if(FromSix)
    {
        using namespace FogStore;
        const auto& L=V->Ledger;
        const auto Coat=L.PreferredPiece(Kind(Vest,1));
        if(!Guard(V->Slot>=0&&!V->bWriteBlocked&&L.Placed()&&!L.Waiting()&&L.Count(Lenses)==0&&!L.Count(Lenses+1)&&
            !Coat.Front.Rank&&Coat.Back.Rank==1&&Coat.Back.Left()==29&&Coat.Wear==8&&L.Count(Plates+1)==1&&
            L.PreferredPiece(Kind(Primary,1)).Mod==2&&L.PreferredPiece(Kind(Primary,1)).Sight==0&&L.Returns==1&&
            L.Count(Supply(1,12))==1&&L.Count(Supply(2,12))==1&&V->Selected.Empty(),
            TEXT("real v6 full warehouse: exact old coat, separate insert, finish, ammunition, no new glass")))return;
        for(int I=0;I<2;++I)
        {
            const auto* D=Read(I);
            const bool Fresh=Cold&&V->Slot==I;
            if(!Guard(D&&D->Format==(Fresh?D->Ledger.SaveFormat():6)&&D->Ledger.Revision==L.Revision-int(I!=V->Slot)&&
                (Fresh?D->Stamp==D->Ledger.Key():D->Stamp==D->Ledger.Key(6)),TEXT("mixed full warehouse slot digests")))return;
        }
        const auto Compare=Read(Cold?1-V->Slot:V->Slot)->Ledger;
        if(!Cold)
        {
            const TArray<uint8> Originals[]={Raw(0),Raw(1)};
            if(!Guard(!V->Buy(Lenses)&&L.Count(Lenses)==0&&Compare.Credits==L.Credits&&Compare.Revision==L.Revision&&
                V->PinRecipe(109),TEXT("no space: decline a lens before archiving on one intentional write")))return;
            for(int I=0;I<2;++I)
            {
                TArray<uint8> Copy;
                if(!Guard(Originals[I].Num()>1000&&UGameplayStatics::LoadDataFromSlot(Copy,Backup(I,Originals[I]),0)&&Copy==Originals[I],
                    TEXT("each v6 slot archived without rewriting")))return;
            }
        }
        auto Prior=L;
        Prior.Supplies.SetNum(Lenses-Plates);Prior.Revision--;Prior.Recipe=Compare.Recipe;
        if(!Guard(L.Recipe==109&&Prior.Key(6)==Compare.Key(6)&&Prior.Shelves==Compare.Shelves&&Prior.Credits==Compare.Credits,
            TEXT("a full legacy store changes only the pin and revision")))return;
        EndBench();return;
    }
    if(FromFive)
    {
        using namespace FogStore;
        const auto& L=V->Ledger;
        if(!Guard(V->Slot>=0&&!V->bWriteBlocked&&L.Placed()&&L.Capacity()==90&&L.Workshop==3&&
            L.Recipe==Kind(Pack,2)&&L.Count(Cloth)==1&&L.Count(Kind(Vest,1))==1&&
            L.Credits==(Cold?55:300)&&L.Count(Plates)==int(Cold)&&V->Selected.Empty(),
            TEXT("real v5 workshop, pin, vest and balance survive migration")))return;
        for(int I=0;I<2;++I)
        {
            const auto* D=Read(I);
            const bool Fresh=Cold&&I==V->Slot;
            if(!Guard(D&&D->Format==(Fresh?D->Ledger.SaveFormat():5)&&D->Stamp==(Fresh?D->Ledger.Key():D->Ledger.V5Key())&&
                D->Ledger.Revision==L.Revision-int(I!=V->Slot)&&D->Ledger.Placed(),
                TEXT("verify both original v5 slots and new format on disk")))return;
        }
        const auto Compare=Read(Cold?1-V->Slot:V->Slot)->Ledger;
        if(!Cold)
        {
            const TArray<uint8> Originals[]={Raw(0),Raw(1)};
            if(!Guard(V->Buy(Plates),TEXT("buy one separate plate in a real v5 profile")))return;
            for(int I=0;I<2;++I)
            {
                TArray<uint8> Copy;
                if(!Guard(Originals[I].Num()>1000&&UGameplayStatics::LoadDataFromSlot(Copy,Backup(I,Originals[I]),0)&&Copy==Originals[I],
                    TEXT("each v5 slot archived without rewriting")))return;
            }
        }
        FFogLedger Prior=L;
        if(!Guard(Prior.Withdraw(Plates),TEXT("purchased plate has its own warehouse tile")))return;
        Prior.Credits+=245;
        Prior.Revision--;
        if(!Guard(Prior.Placed()&&Prior.V5Key()==Compare.V5Key()&&Prior.Shelves==Compare.Shelves&&
            Prior.Contents()==Compare.Contents()&&L.PreferredPiece(Kind(Vest,1)).Plain()&&L.Credits==55&&
            L.WaitingDetails.IsEmpty(),TEXT("exact prior coordinates, no granted inserts and no hidden stock")))return;
        EndBench();return;
    }
    if(!Fault)
    {
        const auto& L=V->Ledger;
        if(!Guard(V->Slot>=0&&!V->bWriteBlocked&&L.Placed()&&!L.Journal&&!L.Workshop&&
            L.Parts==TArray<int32>{0,0,0,0}&&L.Recipe==(Cold?109:INDEX_NONE),TEXT("real v4 ledger has no unearned workshop or journal")))return;
        for(int I=0;I<2;++I)
        {
            const auto* D=Read(I);
            const bool Fresh=Cold&&I==V->Slot;
            if(!Guard(D&&D->Format==(Fresh?D->Ledger.SaveFormat():4)&&D->Stamp==(Fresh?D->Ledger.Key():D->Ledger.V4Key())&&
                D->Ledger.Revision==L.Revision-int(I!=V->Slot)&&D->Ledger.Placed(),
                TEXT("independently verify real on-disk version, layout and revision")))return;
        }
        const auto Compare=Read(Cold?1-V->Slot:V->Slot)->Ledger;
        if(!Cold)
        {
            const TArray<uint8> Originals[]={Raw(0),Raw(1)};
            if(!Guard(V->PinRecipe(109),TEXT("pin one new recipe to exercise the v4 commit path")))return;
            for(int I=0;I<2;++I)
            {
                TArray<uint8> Copy;
                if(!Guard(Originals[I].Num()>1000&&UGameplayStatics::LoadDataFromSlot(Copy,Backup(I,Originals[I]),0)&&Copy==Originals[I],
                    TEXT("byte identical archive for each v4 save")))return;
            }
        }
        FFogLedger Result=L;Result.Revision--;
        if(!Guard(Result.V4Key()==Compare.V4Key()&&Result.Shelves==Compare.Shelves&&Result.Contents()==Compare.Contents()&&
            Result.Credits==Compare.Credits&&Result.LineRuns==Compare.LineRuns&&Result.Returns==Compare.Returns&&
            L.Recipe==109&&V->Selected.Empty(),TEXT("only revision and pin change; old items, cells, cash and route counters unchanged")))return;
        EndBench();return;
    }
    if(!Guard(V->Slot==-1&&!V->bWriteBlocked&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(0),0)&&
        !UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0),TEXT("fault injection refuses nonempty profiles")))return;
    auto Write=[&](int I,const FFogLedger& Data,int Version,const FString& Digest)
    {
        auto* Out=NewObject<UFogSave>();
        Out->Format=Version;Out->Ledger=Data;Out->Stamp=Digest;
        return UGameplayStatics::SaveGameToSlot(Out,V->SlotName(I),0);
    };
    FFogLedger Prior;
    Prior.Credits=4000;Prior.Stock[0]=4;Prior.Revision=5;Prior.Returns=2;Prior.Expeditions=2;Prior.Arrange();
    const auto Pin=FogStore::Kind(FogStore::Pack,2);
    for(int Mode=0;Mode<4;++Mode)
    {
        using namespace FogStore;
        auto Prev=Prior;
        if(Mode==2)
        {
            Prev.Units(Rifle(2))=1;
            Prev.Units(Supply(1,12,true))=1;
            Prev.Wearing.Pockets.Emplace(Supply(1,12,true),0);
            Prev.Cabin.Locker.Emplace(Box,31);
            Prev.Arrange();
            if(!Guard(Prev.Placed(),TEXT("valid v11 ammunition placement before export")))return;
        }
        Prev.Supplies.SetNum(LargePacket-Plates);
        if(Mode==3)Prev.Cabin.Locker.Emplace(LargePacket,0);
        const auto Signature=Prev.Key(11);
        if(Mode==0)Prev.Supplies.SetNumZeroed(Owned-Plates);
        if(!Guard(Write(0,Prev,11,Signature),TEXT("write v11 with short or omitted supply array")))return;
        auto* Imported=Reload();
        if(Mode==3)
        {
            if(!Guard(Imported->bWriteBlocked,TEXT("reject transient v11 ids that overlap new packet range")))return;
            continue;
        }
        const auto& Live=Imported->Ledger;
        if(!Guard(!Imported->bWriteBlocked&&Imported->Slot==0&&Live.Placed()&&Live.Revision==Prev.Revision&&
            Live.Shelves==Prev.Shelves&&Live.Cabin.Locker==Prev.Cabin.Locker&&Live.Wearing.Pockets==Prev.Wearing.Pockets&&
            Live.Supplies.Num()==Owned-Plates&&!Live.Count(LargePacket)&&!Live.Count(Supply(2,60,true))&&
            Live.Count(Rifle(2))==int(Mode==2)&&Live.Count(Supply(1,12,true))==int(Mode==2),
            TEXT("v11 migration preserves exact quantities, cells and carried ammunition without granting rounds")))return;
        Prev.Supplies.SetNum(LargePacket-Plates);
        Prev.Supplies.Last()+=1;
        if(!Guard(Write(0,Prev,11,Signature)&&Reload()->bWriteBlocked,TEXT("reject bad v11 digest before expansion")))return;
    }
    // Both shipped ledger widths must be checked against the original stamp,
    // including the serializer's implicit and explicit zero arrays.
    for(int Mode=0;Mode<4;++Mode)
    {
        using namespace FogStore;
        auto Before=Prior;
        if(Mode==2)
        {
            const int Legacy=Supply(2,20,false,WideSize);
            Before.Units(Full)=1;
            Before.Units(Legacy)=1;
            Before.Wearing.Pockets.Emplace(Full,0,false,FFogSpec::Magazine(177146));
            Before.Cabin.Locker.Emplace(Mag,31);
            Before.Arrange();
            if(!Guard(Before.Placed(),TEXT("valid legacy placement before reducing width")))return;
        }
        Before.Supplies.SetNum(RifleMag-Plates);
        if(Mode==3)Before.Cabin.Locker.Emplace(RifleMag,0);
        const auto Signature=Before.Key(10);
        if(Mode==0)Before.Supplies.SetNumZeroed(Owned-Plates);
        if(!Guard(Write(0,Before,10,Signature),TEXT("write isolated v10 pair candidate")))return;
        auto* Import=Reload();
        if(Mode==3)
        {
            if(!Guard(Import->bWriteBlocked,TEXT("a v10 non-persistent item id cannot become a new rifle magazine")))return;
            continue;
        }
        const auto& Now=Import->Ledger;
        if(!Guard(Import->Slot==0&&!Import->bWriteBlocked&&Now.Placed()&&Now.Shelves==Before.Shelves&&
            Now.Cabin.Locker==Before.Cabin.Locker&&Now.Wearing.Pockets==Before.Wearing.Pockets&&
            !Now.Count(RifleFull)&&!Now.Count(RifleMag)&&Now.Count(Full)==int(Mode==2)&&
            Now.Revision==Before.Revision&&Now.Supplies.Num()==Owned-Plates,
            TEXT("v10 keeps zero arrays, legacy stacks and order without a free refill")))return;
        Before.Supplies.SetNum(RifleMag-Plates);
        Before.Supplies.Last()=1;
        if(!Guard(Write(0,Before,10,Signature)&&Reload()->bWriteBlocked,TEXT("validate v10 digest before appending new kinds")))return;
    }
    for(int LegacyFormat:{8,9})
    {
        using namespace FogStore;
        for(int Mode=0;Mode<3;++Mode)
        {
            auto Store=Prior;
            if(Mode==2)
            {
                Store.Units(CareFlush)=1;
                Store.Cabin.Locker.Emplace(CareBrace,14);
                if(LegacyFormat==9)Store.Wearing.Pockets.Emplace(CareFlush,0);
                Store.Arrange();
            }
            Store.Supplies.SetNum(EndCare-Plates);
            const auto Signature=Store.Key(LegacyFormat);
            if(Mode==0)Store.Supplies.SetNumZeroed(Owned-Plates);
            if(!Guard(Write(0,Store,LegacyFormat,Signature),TEXT("test old clinic ledger width")))return;
            auto* Import=Reload();
            const auto& Restored=Import->Ledger;
            if(!Guard(Import->Slot==0&&!Import->bWriteBlocked&&Restored.Placed()&&Restored.Shelves==Store.Shelves&&
                Restored.Wearing.Pockets==Store.Wearing.Pockets&&Restored.Cabin.Locker==Store.Cabin.Locker&&
                Restored.Count(CareFlush)==int(Mode==2)&&Restored.Count(Wake)==0&&Restored.Count(Whitecap)==0&&
                Restored.Supplies.Num()==Owned-Plates&&Restored.Credits==4000&&Restored.Revision==5,
                FString::Printf(TEXT("v%d ledger width %d, clinic, worn and chest preserved without gifting throwables"),LegacyFormat,Mode)))return;
        }
        auto InvalidID=Prior;
        InvalidID.Supplies.SetNum(EndCare-Plates);
        InvalidID.Cabin.Showcase.Emplace(Wake,0);
        if(!Guard(Write(0,InvalidID,LegacyFormat,InvalidID.Key(LegacyFormat))&&Reload()->bWriteBlocked,
            TEXT("previous field token cannot turn into a new prop on a legacy display stand")))return;
        auto Damaged=Prior;
        Damaged.Supplies.SetNum(EndCare-Plates);
        auto Hash=Damaged.Key(LegacyFormat);
        Damaged.Supplies.Last()=1;
        if(!Guard(Write(0,Damaged,LegacyFormat,Hash)&&Reload()->bWriteBlocked,
            TEXT("old short array fails closed if modified after signing")))return;
    }
    for(int Format=1;Format<=5;++Format)
    {
        auto Unsigned=Prior;
        Unsigned.LineRuns=Format==3?1:0;
        Unsigned.Journal=15;Unsigned.Recipe=109;Unsigned.Workshop=3;Unsigned.Parts[2]=12;
        if(Format==5)
        {
            Unsigned.Journal=0;Unsigned.Workshop=0;Unsigned.Recipe=-1;Unsigned.Parts[2]=0;
            Unsigned.Supplies[0]=99;
        }
        const auto Original=Format==1?Unsigned.OldKey():Format==5?Unsigned.V5Key():Format==4?Unsigned.V4Key():Unsigned.LegacyKey();
        if(!Guard(Write(0,Unsigned,Format,Original),TEXT("isolated unsigned fixture written")))return;
        auto* Legacy=Reload();const auto& L=Legacy->Ledger;
        if(!Guard(Legacy->Slot==0&&L.Revision==5&&L.Stock[0]==4&&L.Journal==0&&L.Recipe==-1&&L.Count(FogStore::Regulator)==0&&
            L.Workshop==0&&L.Count(FogStore::Plates)==0&&L.LineRuns==int(Format==3)&&L.Placed(),FString::Printf(TEXT("format %d ignores data outside its digest"),Format)))return;
    }
    auto* Migration=Reload();
    const auto A=Raw(0);
    const auto Protected=Backup(0,A);
    const TArray<uint8> InvalidCopy={24,3,5};
    if(!Guard(!UGameplayStatics::DoesSaveGameExist(Protected,0)&&UGameplayStatics::SaveDataToSlot(InvalidCopy,Protected,0)&&
        !Migration->Fabricate(100,5)&&Migration->Ledger.Stock[0]==4&&Raw(0)==A&&!UGameplayStatics::DoesSaveGameExist(V->SlotName(1),0),
        TEXT("wrong archive bytes stop the first migration before any debit or overwrite")))return;
    if(!Guard(UGameplayStatics::SaveDataToSlot(A,Protected,0)&&Migration->Fabricate(100,5)&&Migration->Ledger.Credits==3965&&
        Migration->Ledger.Count(FogStore::Cloth)==1,TEXT("retry after archive correction pays once")))return;
    auto* Stale=Reload();auto* Winner=Reload();
    if(!Guard(Winner->Fabricate(100,6)&&!Stale->Fabricate(100,6)&&Stale->Ledger.Count(0)==2&&Stale->Ledger.Credits==3965&&
        Reload()->Ledger.Count(FogStore::Cloth)==2&&!Winner->Fabricate(100,6),
        TEXT("two windows and replay cannot spend a single revision twice")))return;
    const auto Good=Winner->Ledger;
    for(int Damage=0;Damage<4;++Damage)
    {
        auto Broken=Good;
        if(Damage==0)Broken.Parts[0]=22;
        if(Damage==1)Broken.Workshop=1;
        if(Damage==2)Broken.Recipe=Pin;
        if(Damage==3)Broken.Journal=15;
        Broken.Arrange();
        if(!Guard(Broken.Placed()&&Broken.Key()!=Good.Key()&&Write(0,Broken,10,Good.Key())&&
            Reload()->Ledger.Revision==6,FString::Printf(TEXT("new field %d participates in digest; surviving peer wins"),Damage)))return;
    }
    auto Conflict=Good;Conflict.Credits+=1;
    if(!Guard(Write(0,Good,10,Good.Key())&&Write(1,Conflict,10,Conflict.Key()),TEXT("same-generation fork created only under test prefix")))return;
    const auto LeftFile=Raw(0),RightFile=Raw(1);
    auto* Fork=Reload();
    if(!Guard(!Fork->PinRecipe(110)&&!Fork->RepairRadio()&&Raw(0)==LeftFile&&Raw(1)==RightFile,
        TEXT("never overwrite divergent peers of the same generation")))return;
    auto Invalid=Good;Invalid.Journal=FogWatch::Reply;
    auto BadBits=Good;BadBits.Workshop=4;
    auto WrongParts=Good;WrongParts.Parts.Add(1);
    auto BadPin=Good;BadPin.Recipe=111;
    if(!Guard(!Invalid.Valid()&&!BadBits.Valid()&&!WrongParts.Valid()&&!BadPin.Valid()&&
        Write(0,Invalid,10,Invalid.Key())&&Write(1,BadBits,10,BadBits.Key()),TEXT("structural guards reject impossible signed progress")))return;
    auto* Damaged=Reload();
    if(!Guard(Damaged->bWriteBlocked&&Damaged->bPractice&&!Damaged->PinRecipe(110)&&!Damaged->Fabricate(100,0)&&
        Damaged->Ledger.Total()==0,TEXT("two invalid slots permit practice without overwriting or gifting starter equipment")))return;
    EndBench();
}
#endif
