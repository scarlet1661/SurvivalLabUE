// Real level actors, four fixed observations per station. The halfway pose and
// empty display are visual fixtures only. The search itself goes through F.
    int32 Sector=0;
    FParse::Value(FCommandLine::Get(),TEXT("FixtureMap="),Sector);
    const bool Night=FParse::Param(FCommandLine::Get(),TEXT("FixtureNight"));
    const bool Photo=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    if(!InFog())
    {
        if(bStartDepot||Elapsed<.6f||Stage)return;
        if(!Guard(V->SlotName(0).StartsWith(FParse::Param(FCommandLine::Get(),TEXT("StockSurvey"))?TEXT("Test_Fog_Aisle140"):TEXT("Test_Fog_Bank139"))&&Page==EFogPage::Depot&&
           V->Slot<0&&!V->Ledger.Revision&&V->Selected.Empty()&&Sector>=0&&Sector<Fog::FieldCount&&
           FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),TEXT("isolated fixture inspection")))return;
        V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->Level=Grade;V->MapId=Sector;
        for(int I=0;I<3&&(V->Shift==EFogShift::Live||(V->Shift==EFogShift::Night)!=Night);++I)V->CycleShift();
        Advance();Deploy();return;
    }
    if(!Run||!Run->bReady||Elapsed<.24f)return;
    auto& W=Run->Player();
    if(FParse::Param(FCommandLine::Get(),TEXT("StockSurvey")))
    {
#include "FogGoodsSurvey.inl"
    }
    if(!Stage)
    {
        if(!Guard(S.bPractice&&S.MapId==Sector&&!S.bEnded,TEXT("expected map")))return;
        for(auto& B:S.Runners)if(B.Id&&B.Pilot.IsValid())
        {B.Pilot->StopRace();B.Pilot->SetActorTickEnabled(false);B.NextPlan=1.e5f;}
        int Kinds=0,N=0;
        for(const auto& C:S.Caches)if(C.Serial<Fog::Relay)
        {
            auto* P=Run->Node(C.Serial);
            if(!Guard(P&&P->GetActorLocation().Equals(C.Position,.2),TEXT("stock anchor retained")))return;
            if(C.bLabDisplay)
            {
                if(!Guard(C.Exposed()&&!P->Frame->IsVisible()&&!P->Lid->IsVisible(),TEXT("public display stays direct")))return;
                continue;
            }
            if(!Guard(!C.Exposed()&&!C.bSearched&&P->Frame->IsVisible()&&P->Lid->IsVisible()&&P->LidOpen==0&&
                P->Inserts.IsEmpty()&&P->Frame->GetStaticMesh()->GetNumLODs()==4&&P->Lid->GetStaticMesh()->GetNumLODs()==4,
                TEXT("sealed unit, no stock visible, four levels of detail")))return;
            ++N;
            Kinds|=1<<int(P->Fixture);
            if(P->Fixture==EFogFixture::Freight)continue;
            const auto Half=P->ShellHalf();
            if(!Guard(P->CaseWall.IsValid()&&P->CaseWall->Shape->GetUnscaledBoxExtent().Equals(Half,.1)&&
                P->CaseWall->GetActorLocation().Equals(C.Position+P->GetActorUpVector()*Half.Z,.2)&&
                P->CaseWall->GetActorEnableCollision(),TEXT("blocker matches fixture footprint and height")))return;
            const auto Start=P->Lid->GetRelativeTransform();
            const auto Pose=P->GetActorTransform();
            for(int J=0;J<=12;++J)
            {
                P->SetOpening(J/12.f);
                const auto Box=P->Lid->Bounds.GetBox();
                if(!Guard(P->GetActorTransform().Equals(Pose,.01)&&Box.IsValid&&Box.Min.Z>=C.Position.Z-.2&&
                    (J==0||!P->Lid->GetRelativeTransform().Equals(Start,.0001)),TEXT("only active part moves, no floor crossing")))return;
            }
            FFogCache Copy=C;
            P->ShowStock(Copy,false,true);
            int OnView=0;
            for(int J=0;J<P->Inserts.Num();++J)
            {
                const auto* Piece=P->Inserts[J].Get();
                if(Piece->IsVisible())++OnView;
                const auto Box=Piece->Bounds.GetBox();
                if(!Guard(Piece->IsVisible()&&Piece->GetStaticMesh()&&Box.Min.Z>C.Position.Z&&
                    Box.Max.Z<=C.Position.Z+2*Half.Z+1.,TEXT("all visible pieces in vertical envelope")))return;
                for(int K=0;K<J;++K)if(!Guard(!P->Inserts[K]->Bounds.GetBox().Intersect(Box),TEXT("separate pieces")))return;
            }
            if(!Guard(OnView==C.StockPieces(false).Num()&&OnView>0,TEXT("one view per real item")))return;
            if(C.Serial==6&&!Guard(!C.Equipment&&C.Extras.Contains(FogStore::CareGauze)&&
                C.Extras.Contains(FogStore::CareFlush)&&C.Extras.Contains(FogStore::CareAntibiotic)&&
                !C.Extras.Contains(FogStore::Box)&&C.Contents.Num()==1&&C.Contents[0]==0&&
                S.Cache(7)&&(S.Cache(7)->Equipment&Fog::FieldPack)&&S.Cache(7)->Rank(4)==1&&
                S.Cache(7)->Extras.Contains(FogStore::Box),TEXT("clinic holds medical goods and spool, old gear available nearby")))return;
            const auto First=P->Inserts[0]->GetComponentLocation();
            P->SetOpening(0);
            const double Delta=FVector::Distance(First,P->Inserts[0]->GetComponentLocation());
            if(!Guard(FMath::IsNearlyEqual(Delta,P->Fixture==EFogFixture::Archive?34.:0.,.01)&&P->Lid->GetRelativeTransform().Equals(Start,.01),
                TEXT("tray carries its load, other shelves remain in place")))return;
            FFogCache Empty;Empty.Serial=C.Serial;
            P->ShowStock(Empty,false,true);
            for(const auto& Part:P->Inserts)if(!Guard(!Part->IsVisible(),TEXT("empty site hides every piece")))return;
            if(!Guard(C.Contents==Copy.Contents&&C.Equipment==Copy.Equipment&&C.Extras==Copy.Extras&&C.Rating.Rank[0]==Copy.Rating.Rank[0],
                TEXT("drawing and reopening never mint or lose loot")))return;
            UE_LOG(LogTemp,Display,TEXT("FITTING_SPOT id=%d type=%d tiles=%d at=%s yaw=%.0f"),C.Serial,int(P->Fixture),OnView,*C.Position.ToString(),P->GetActorRotation().Yaw);
        }
        UE_LOG(LogTemp,Display,TEXT("FITTING_MAP id=%d night=%d sealed=%d types=%d"),Sector,int(Night),N,Kinds);
        if(!Guard(Kinds==(Sector==Fog::Lab?29:31),TEXT("dedicated B1 archive, locker, luggage and freight, five uses elsewhere")))return;
        if(Sector==Fog::Lab){EndBench();return;}
        if(Photo)
        {
            auto* Cam=GetWorld()->SpawnActor<ACameraActor>();
            if(!Guard(Cam!=nullptr,TEXT("inspection camera")))return;
            Cam->GetCameraComponent()->bConstrainAspectRatio=false;
            Cam->GetCameraComponent()->SetFieldOfView(62.f);
            Ch->View=ERidgeCamera::Follow;SetViewTarget(Cam);
            if(auto* Hud=GetHUD())Hud->bShowHUD=false;
        }
        V->SampleCount=0;Advance();return;
    }
    const int Sites[]={6,25,14,20,0};
    if(V->SampleCount>=5){EndBench();return;}
    const int Id=Sites[V->SampleCount];
    auto* Bin=S.Cache(Id);
    auto* P=Run->Node(Id);
    if(!Guard(Bin&&P,TEXT("observed unrotated manifest is present")))return;
    auto Frame=[&](const TCHAR* State)
    {Capture(*FString::Printf(TEXT("stock-%d-%s"),V->SampleCount,State));};
    if(Stage==1)
    {
        auto Pose=P->GetActorTransform();
        const auto Target=Pose.TransformPosition({0,0,P->ShellHalf().Z+6});
        const auto Feet=Pose.TransformPosition({-132.,0,0});
        Ch->SetActorLocation(Feet+FVector(0,0,92),false,nullptr,ETeleportType::TeleportPhysics);
        Ch->GetCharacterMovement()->StopMovementImmediately();
        SetControlRotation((Target-Ch->FieldEye()).Rotation());
        if(Photo)
        {
            const auto Eye=Pose.TransformPosition({-142.,72.,P->Fixture==EFogFixture::Clinic?123.:132.});
            GetViewTarget()->SetActorLocationAndRotation(Eye,(Target-Eye).Rotation());
        }
        Advance();return;
    }
    if(Stage==2)
    {
        Frame(TEXT("closed"));Advance();return;
    }
    if(Stage==3){P->SetOpening(.48f);Advance();return;}
    if(Stage==4){Frame(TEXT("moving"));Advance();return;}
    if(Stage==5)
    {
        P->SetOpening(0);
        if(!Guard(Run->Near(W)==Id&&Ch->GetCharacterMovement()->IsMovingOnGround(),TEXT("F reaches this station from the aisle")))return;
        Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(Page==EFogPage::Transfer&&SearchId==Id&&W.Activity==EFogActivity::Search,TEXT("F starts a real timed search")))return;
        Advance();return;
    }
    if(Stage==6)
    {
        if(W.Activity==EFogActivity::Search&&Elapsed<14.f)return;
        if(!Guard(Bin->bSearched&&Bin->ClaimedBy<0&&P->LidOpen>.999f&&P->Inserts.Num()>0,TEXT("completed and remains available")))return;
        Hotkey(EKeys::Escape);
        Advance();return;
    }
    if(Stage==7)
    {
        if(!Guard(Page==EFogPage::Field&&Bin->bSearched&&P->LidOpen>.999f,TEXT("contents stay visible after closing panel")))return;
        Frame(TEXT("open"));Advance();return;
    }
    if(Stage==8)
    {
        // Simulate a cleared record here. Reopening
        // with F must display the same empty record, with no new search timer.
        Bin->Contents.Reset();Bin->Equipment=0;Bin->Extras.Reset();Bin->ExtraDetails.Reset();
        P->ShowStock(*Bin,false,true);Advance();return;
    }
    if(Stage==9){Frame(TEXT("empty"));Advance();return;}
    if(Stage==10)
    {
        Run->Prompt();Hotkey(EKeys::F);
        if(!Guard(Page==EFogPage::Transfer&&SearchId==Id&&W.Activity!=EFogActivity::Search&&
            Bin->Shelf(false).Tiles.IsEmpty()&&Bin->bSearched,TEXT("empty F reopen does not reroll or show a second progress bar")))return;
        Hotkey(EKeys::Escape);
        UE_LOG(LogTemp,Display,TEXT("FITTING_SEARCH id=%d frame=%s"),Id,*P->Frame->GetStaticMesh()->GetName());
        ++V->SampleCount;Advance(1);return;
    }
    return;
