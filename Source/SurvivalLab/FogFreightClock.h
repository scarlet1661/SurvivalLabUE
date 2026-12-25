#pragma once

// Schedule requests use the outdoor terminals before the walk begins.
// Once walking, use the actual character floor for both district edges.
struct FFogClockProbe
{
    int Order=0,Crossings=0;
    float Train=-1,Air=-1,Seen=0,Limit=0,Enter=0;
    bool Due=false,West=false;
    bool Prepare(AFogRun& Run,const FString& Case)
    {
        auto& S=Run.R();
        auto& W=Run.Player();
        auto* Ch=W.Body.Get();
        const auto Origin=Ch->GetActorLocation();
        auto Request=[&](int Id)
        {
            Ch->SetActorLocation(Run.Spot(Id)+FVector(Id<Fog::West?-123.:0.,0.,92.),false,nullptr,ETeleportType::TeleportPhysics);
            if(Run.Near(W)!=Id)return false;
            Run.Use(0);
            return true;
        };
        Due=Case==TEXT("Expiry");
        if(Case!=TEXT("Waybill")&&Case!=TEXT("Receipt")&&!Due)return false;
        if(!Request(Fog::Receipt)||W.Order||S.TrainAt>=0.f||!Request(Fog::Dispatch)||W.Order!=1)return false;
        if(Case==TEXT("Receipt"))
        {
            if(!Request(Fog::Receipt)||W.Order!=2||S.TrainAt!=S.Elapsed+24.f)return false;
            Train=S.TrainAt;
            if(!Request(Fog::Dispatch)||!Request(Fog::Receipt)||W.Order!=2||S.TrainAt!=Train)return false;
            W.bHasPack=true;W.Worn.Rank[FogStore::Pack]=1;Run.UpdateCapacity(W);
            W.bEcho=true;S.EchoBy=0;Run.ApplyCargo(W);
            if(!Request(Fog::Air)||S.AirAt!=S.Elapsed+14.f)return false;
            Air=S.AirAt;
            if(!Request(Fog::Air)||S.AirAt!=Air)return false;
        }
        Ch->SetActorLocation(Origin,false,nullptr,ETeleportType::TeleportPhysics);
        if(Due)S.Elapsed=S.Limit-22.f;
        Order=W.Order;Seen=S.Elapsed;Limit=S.Limit;
        UE_LOG(LogTemp,Display,TEXT("CLOCK_START order=%d time=%.3f deadline=%.1f train=%.2f air=%.2f"),Order,Seen,Limit,Train,Air);
        return true;
    }
    bool Tick(AFogRun& Run)
    {
        const auto& S=Run.R();
        const auto& W=Run.Player();
        if(W.Order!=Order||S.TrainAt!=Train||S.AirAt!=Air||S.Limit!=Limit||
           S.Elapsed<Seen||S.Elapsed-Seen>.05f||S.Elapsed>Limit||S.TaskReward!=0)return false;
        Seen=S.Elapsed;
        const auto* Ground=W.Body->GetCharacterMovement()->CurrentFloor.HitResult.GetActor();
        const bool NewSide=Ground&&Ground->ActorHasTag(TEXT("FreightBed"));
        if(NewSide!=West)
        {
            ++Crossings;West=NewSide;
            if(West)Enter=S.Elapsed;
            UE_LOG(LogTemp,Display,TEXT("CLOCK_CROSS n=%d order=%d time=%.3f left=%.3f train=%s air=%s"),
                Crossings,W.Order,S.Elapsed,Run.TimeLeft(),*Run.GateNote(Fog::Train,W),*Run.GateNote(Fog::Air,W));
            if(Order==2&&West&&!(S.Elapsed<Train&&Run.Open(Fog::Air,W)&&!Run.Open(Fog::Train,W)))return false;
            if(Order==2&&!West&&!(Run.Open(Fog::Train,W)&&!Run.Open(Fog::Air,W)&&S.Elapsed>=Air+38.f&&
                Run.GateNote(Fog::Air,W).Contains(TEXT("已离场"))))return false;
        }
        return Crossings<=2&&Run.TimeLeft()==Limit-S.Elapsed;
    }
    bool Complete(AFogRun& Run)
    {
        const auto& W=Run.Player();
        if(Crossings!=2||West||W.Order!=Order)return false;
        if(Due)
        {
            auto& S=Run.R();
            if(!S.bEnded||W.Outcome!=EFogOutcome::Expired||!S.bSaved||S.Elapsed!=Limit||S.Bonus!=0)return false;
            Run.EndRound(EFogOutcome::Evacuated);
            return W.Outcome==EFogOutcome::Expired&&Run.Settle()&&S.Bonus==0;
        }
        if(Order==1)return Train==-1.f&&Air==-1.f&&!Run.Open(Fog::Train,W)&&!Run.Open(Fog::Air,W);
        const int Left=FMath::CeilToInt(Train+60.f-Run.R().Elapsed);
        return Run.Open(Fog::Train,W)&&!Run.Open(Fog::Air,W)&&Run.GateNote(Fog::Train,W).StartsWith(
            FString::Printf(TEXT("余 %d 秒"),Left));
    }
};
