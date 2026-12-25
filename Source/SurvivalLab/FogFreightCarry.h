#pragma once

// One continuously moving player. A carried item belongs to a tile, the
// equipped well or an active hand. A reservation alone is not a second item.
struct FFogCarryProbe
{
    const FFogRunner* Owner=nullptr;
    const URidgePack* Bag=nullptr;
    TArray<FFogTile> Layout,Vault,StartRig,EndRig;
    TArray<int32> Cargo,Spares;
    TArray<uint8> Items;
    FFogEquipment Kit;
    float CargoKg=0,KitKg=0,Limit=0,Stamina=0,Remaining=0,Time=0;
    double Clinical=0;
    int32 Saves=0,Doses=0,Ammo=0,Count=0,Triggers=0,Finished=0;
    bool AtWest=false,Pending=false;
    static constexpr int32 Old=FogStore::Rifle(1,7),New=FogStore::Rifle(2,17);
    static constexpr int64 OldOrder=37,NewOrder=154;
    bool Prepare(AFogRun& Run)
    {
        using namespace FogStore;
        auto& W=Run.Player();
        Owner=&W;
        auto* Ch=W.Body.Get();
        auto* PackData=Ch->Pack();
        Bag=PackData;
        // The empty rehearsal slot has no pre-equipped loadout.
        if(!Bag||!W.Cargo.IsEmpty()||!W.Vault.IsEmpty())return false;
        W.bEquipped=W.bHasPack=W.bMagazine=PackData->bScanner=true;
        W.Worn.Rank[Primary]=1;W.Worn.Rank[FogStore::Pack]=2;
        Run.UpdateCapacity(W);
        W.Worn.Rank[Safe]=1;
        W.Worn.Rank[Rig]=2;
        W.Worn.Rank[Vest]=1;
        W.Worn.Pouches.Reset();W.Worn.PocketCells.Reset();W.Worn.PocketLayers.Reset();
        W.bLoanMagazine=false;W.Charge=Rounds(Old);W.LoadedType=Family(Old);
        W.ActiveCapacity=ClipSize(Old);W.LoadedLayers=OldOrder;
        if(!W.Worn.PutPocket(New,INDEX_NONE,NewOrder)||!W.Worn.PutPocket(Patch))return false;
        UE_LOG(LogTemp,Display,TEXT("CROSS_KIT slots=%d patch=%d"),Bag->Capacity,W.AvailableCare(Patch));
        auto& Plate=W.Worn.Details[Vest].Front;
        Plate.Rank=1;Plate.Wear=Plate.Max()/2;
        W.Cargo.Append({0,0,1});
        W.bMail=W.bEcho=W.bRelayRead=true;
        Run.ApplyCargo(W);
        if(!Run.Protect(0)||W.Vault.Num()!=1||W.Count(0)!=2)return false;
        FFogGrid Grid(BagWidth,Bag->Capacity);
        if(!Run.FitBag(W,Grid)||Grid.Tiles!=W.Layout||!Grid.Tiles.ContainsByPredicate([](const auto& T){return T.Kind==Mail;})||
           !Grid.Tiles.ContainsByPredicate([](const auto& T){return T.Kind==Echo;}))return false;
        // Production rejects new acquisitions above MaxKg. Stress the
        // existing contents with a reduced capacity in this isolated run.
        PackData->MaxKg=PackData->Kg()-.25f;
        if(Bag->MaxKg<=0||Run.FitsExtra(W,0))return false;
        Ch->Vitals->Status.Stamina=47.f;
        W.Condition.Sim.Wound(FFogBodyState::ArmL,false);
        W.Condition.Sim.S.Water=Ch->Vitals->Status.Hydration=72.f;
        W.Condition.Project();
        Kit=W.Worn;Layout=W.Layout;Vault=W.Vault;Cargo=W.Cargo;
        Spares=W.Spares;Items=Bag->Items;StartRig=Kit.PocketGrid().Tiles;
        Doses=W.AvailableCare(Patch);Saves=W.Saves;Ammo=W.Bullets()+W.Charge;
        Limit=Bag->MaxKg;CargoKg=Bag->Kg();KitKg=W.WornMass();
        Stamina=Ch->Vitals->Status.Stamina;Clinical=W.Condition.Sim.S.Clock;
        UE_LOG(LogTemp,Display,TEXT("CROSS_TEST pockets=%d bleeding=%d"),StartRig.Num(),int(W.Condition.Injuries[FFogBodyState::ArmL].Small));
        if(StartRig.Num()!=2||!W.CanUseCare(Patch,FFogBodyState::ArmL))return false;
        UE_LOG(LogTemp,Display,TEXT("CROSS_READY bag=%.2f limit=%.2f kit=%.2f doses=%d ammo=%d front=%d grid=%d vault=%d"),
            CargoKg,Limit,KitKg,Doses,Ammo,Plate.Left(),Layout.Num(),Vault.Num());
        return true;
    }
    bool SameKit(const FFogRunner& W)const
    {
        using namespace FogStore;
        if(&W!=Owner||W.Body->Pack()!=Bag||W.Cargo!=Cargo||W.Spares!=Spares||Bag->Items!=Items||
            W.Vault!=Vault||W.Layout!=Layout||!W.bMail||!W.bEcho||!W.bRelayRead||
            Bag->MaxKg!=Limit||!FMath::IsNearlyEqual(Bag->Kg(),CargoKg,.001f)||
            W.Worn.bSecondActive!=Kit.bSecondActive)return false;
        for(int I=0;I<WearSlots;++I)
            if(W.Worn.Rank[I]!=Kit.Rank[I]||!(W.Worn.Details[I]==Kit.Details[I]))return false;
        return true;
    }
    bool Ammunition(const FFogRunner& W)const
    {
        using namespace FogStore;
        int A=0,B=0,D=0,Total=0;
        auto See=[&](int K,int64 Seq)
        {
            if(K==Patch){++D;return true;}
            if(K==Old&&Seq==OldOrder)++A;
            else if(K==New&&Seq==NewOrder)++B;
            else return false;
            Total+=Rounds(K);
            return true;
        };
        if(W.bMagazine&&!See(W.MountedSupply(Primary),W.LoadedLayers))return false;
        for(int I=0;I<W.Worn.Pouches.Num();++I)
            if(!See(W.Worn.Pouches[I],W.Worn.LayersAt(I)))return false;
        const auto& Held=W.MagPass;
        if(Held.bStored&&!Held.bDrawn&&!Held.bInPouch&&!See(Held.Was,Held.OldLayers))return false;
        if(Held.bDrawn&&!Held.bSeated&&!See(Held.Source,Held.NewLayers))return false;
        const int Treated=W.Saves-Saves;
        return A==1&&B==1&&Total==Ammo&&Treated>=0&&Treated<=1&&D==1-Treated&&
            W.AvailableCare(Patch)==Doses-Treated&&
            FMath::IsNearlyEqual(W.WornMass(),KitKg-Mass(Patch)*Treated,.001f);
    }
    bool Sample(AFogRun& Run,int Leg)
    {
        using namespace FogStore;
        auto& W=Run.Player();
        auto* Ch=W.Body.Get();
        auto& Model=W.Condition.Sim.S;
        const auto S=Ch->Vitals->Status.Stamina;
        const auto X=Ch->FootPoint().X;
        auto* Floor=Ch->GetCharacterMovement()->CurrentFloor.HitResult.GetActor();
        const bool West=Floor&&Floor->ActorHasTag(TEXT("FreightBed"));
        const bool Out=Leg==0;
        const auto Job=Out?EFogActivity::Charge:EFogActivity::Mend;
        if(!SameKit(W)||!Ammunition(W)||!FMath::IsFinite(S)||FMath::Abs(S-Stamina)>3.f||
           Model.Clock<Clinical||Model.Water>73.f||!W.IsActive()||(!Finished&&W.Saves!=Saves))
        {
            UE_LOG(LogTemp,Error,TEXT("CROSS_STATE owner=%d items=%d stamina=%.2f->%.2f at %.2f kg=%.2f worn=%.2f left=%.2f"),
                int(SameKit(W)),int(Ammunition(W)),Stamina,S,X,Bag->Kg(),W.WornMass(),W.ActivityLeft);
            return false;
        }
        Stamina=S;Clinical=Model.Clock;
        if(Pending&&W.Activity!=EFogActivity::None&&FMath::Fmod(W.ActivityLeft,.5f)<.034f)
            UE_LOG(LogTemp,Display,TEXT("CROSS_POSE x=%.1f speed=%.2f remaining=%.3f"),X,Ch->GetVelocity().Size2D(),W.ActivityLeft);
        if(Leg<2&&Triggers==Leg&&(Out?X>=15030.:X<=15358.))
        {
            if(Out)Run.Reload(W);
            else if(!Run.BeginCare(0,FFogBodyState::ArmL,Patch))return false;
            if(W.Activity!=Job)return false;
            ++Triggers;Pending=true;
            Remaining=Time=W.ActivityLeft;
            UE_LOG(LogTemp,Display,TEXT("CROSS_START leg=%d x=%.1f duration=%.3f"),Leg,X,Time);
        }
        if(West!=AtWest)
        {
            UE_LOG(LogTemp,Display,TEXT("CROSS_FLOOR leg=%d west=%d x=%.1f left=%.3f duration=%.3f stamina=%.2f clock=%.2f drawn=%d"),
                Leg,int(West),X,W.ActivityLeft,Time,S,Model.Clock,int(W.MagPass.bDrawn));
            if(!Pending||West!=Out||W.Activity!=Job||W.ActivityLeft<=0||W.ActivityLeft>=Time||
                FMath::Abs(X-15380.)>65.||!W.Condition.Injuries[FFogBodyState::ArmL].Small)return false;
            AtWest=West;++Count;
        }
        if(Pending)
        {
            if(W.Activity!=EFogActivity::None)
            {
                if(W.Activity!=Job||W.ActivityTime!=Time||W.ActivityLeft>Remaining+.001f||
                    W.ActivityLeft<Remaining-.14f||W.ActivityLeft<=0)return false;
                Remaining=W.ActivityLeft;
            }
            else
            {
                UE_LOG(LogTemp,Display,TEXT("CROSS_DONE n=%d x=%.1f remaining=%.2f doses=%d"),Count,X,Remaining,W.AvailableCare(Patch));
                if(Count<=Finished||Remaining>.14f||W.MountedSupply(Primary)!=New||W.LoadedLayers!=NewOrder)return false;
                EndRig=W.Worn.PocketGrid().Tiles;
                if(EndRig.Num()!=(Out?2:1)||EndRig[0].Kind!=Old||EndRig[0].State.Layers!=OldOrder)return false;
                if(Out&&!(StartRig[1]==EndRig[1]))return false;
                if(!Out&&(W.Saves!=Saves+1||W.Condition.Injuries[FFogBodyState::ArmL].Small))return false;
                ++Finished;Pending=false;
            }
        }
        if(!Pending&&((W.Worn.PocketGrid().Tiles!=(Finished?EndRig:StartRig))||W.Activity!=EFogActivity::None))return false;
        return true;
    }
    bool Complete()const{return Count==2&&Finished==2&&!AtWest&&!Pending;}
};
