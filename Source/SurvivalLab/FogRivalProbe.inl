// Isolated inventory census, then a physical firing, loss and departure test.
using namespace FogStore;
if(!InFog())
{
    if(bStartDepot||Elapsed<.7f||Stage)return;
    if(!Guard(V->SlotName(0).StartsWith(TEXT("Test_Fog_Bank133"))&&Page==EFogPage::Depot&&V->Slot<0&&
        !V->Ledger.Revision&&V->Selected.Empty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen")),
        TEXT("empty duty-test profile")))return;
    int Total=0,Same=0,OldSame=0,Pairs=0,Credit=0,Used=0,Med=0,Relief=0,Base[4]={},Tuned[4]={};
    for(int Area=0;Area<Fog::FieldCount;++Area)for(int L=0;L<=2;++L)for(int Seed=1;Seed<=32;++Seed)
    {
        FRandomStream Line(Seed);
        const int N=Fog::Skill(L).Count,Guest=Fog::DrawVisitor(Line,N,L);
        const int Seats=L==2?3:2;
        int Old[4]={},Now[4]={};
        bool Legal=true;
        for(int Id=1;Id<=N+3*Seats;++Id)
        {
            // The previous ordinary opening kit. Keep the visitor out of
            // the changes but include their gun in the duplicate-pair count.
            const int Wave=Id>N?1+(Id-N-1)/Seats:0;
            FFogEquipment G;
            G.Rank[Rig]=L&&Id%3==0?2:1;
            G.Rank[Primary]=1;
            G.Details[Primary].Sight=L&&Id%3==1;
            G.Pouches.Init(RifleFull,3);
            if(L&&Id%2)G.Pouches.Last()=Rifle(2);
            const int Before=Resale(Kind(Primary,1))+3*Resale(RifleFull)+
                (L&&Id%2?Resale(Rifle(2))-Resale(RifleFull):0)+(L&&Id%3==1?Resale(Lenses):0);
            if(Id!=Guest)
            {
                FFogEquipment Copy=G;
                FogRivalKit::Refit(G,Id,Wave,Area,L,Seed);
                FogRivalKit::Refit(Copy,Id,Wave,Area,L,Seed);
                int Cost=Resale(G.GunAt(Primary)),Clips=0;
                const auto& Part=G.Details[Primary];
                if(Part.Sight)Cost+=Resale(Lenses+Part.Sight-1);
                for(int J=0;J<Mounts;++J)if(Part.Part(J))Cost+=Resale(Fitting(J,Part.Part(J)));
                for(int K:G.Pouches)
                {
                    Cost+=Resale(K);
                    if(IsMag(K)){++Clips;Legal&=FitsWell(G.GunAt(Primary),K)&&Rounds(K)>0;}
                    else {Legal&=IsCare(K);++Med;}
                }
                Legal&=Cost<=Before&&Clips>=2&&Part.Valid(G.GunAt(Primary))&&G.PocketGrid().Tiles.Num()==G.Pouches.Num()&&
                    Copy.GunAt(Primary)==G.GunAt(Primary)&&Copy.Details[Primary]==Part&&Copy.Pouches==G.Pouches;
                Credit+=Before;Used+=Cost;++Total;Relief+=int(Wave>0);
            }
            if(!Wave)
            {
                const int Was=Guest==Id?3:1,Is=Guest==Id?3:G.Rank[Primary];
                OldSame+=Old[Was]++;Same+=Now[Is]++;Pairs+=Id-1;
                ++Base[Was];++Tuned[Is];
            }
        }
        Require(Legal&&Now[1]+Now[2]+Now[3]==N&&Now[1]<N,TEXT("all shifts deterministic, fit and within old salvage ceiling"));
    }
    UE_LOG(LogTemp,Display,TEXT("DUTY_TOTAL kits=%d relief=%d med=%d pairs=%d before=%d after=%d value=%d/%d rifles=%d,%d,%d->%d,%d,%d"),
        Total,Relief,Med,Pairs,OldSame,Same,Used,Credit,Base[1],Base[2],Base[3],Tuned[1],Tuned[2],Tuned[3]);
    Require(Same*2<OldSame&&Used<=Credit&&Med>Total/4,TEXT("reduce duplicate rifles without inflating rewards"));
    int AreaId=0;FParse::Value(FCommandLine::Get(),TEXT("DutyMap="),AreaId);
    V->bPractice=true;V->Contract=-1;V->Module=-1;V->Kit=0;V->Level=Grade;V->MapId=FMath::Clamp(AreaId,0,Fog::FieldCount-1);
    if(V->Shift==EFogShift::Live)V->CycleShift();
    if(V->Shift==EFogShift::Night)V->CycleShift();
    Advance();Deploy();return;
}
if(!Run||!Run->bReady||Elapsed<.35f)return;
auto InspectOutfit=[&](const FFogRunner& W)
{
    const auto& G=W.Worn;
    const int K=G.GunAt(Primary),Shell=W.MountedSupply(Primary);
    Require(W.bEquipped&&FitsWell(K,Shell)&&W.Charge>0&&G.Details[Primary].Valid(K)&&
        G.PocketGrid().Tiles.Num()==G.Pouches.Num(),TEXT("real equipped rig has a compatible loaded well"));
    Require(!G.Rank[SideSlot]||FitsWell(G.GunAt(SideSlot),G.Details[SideSlot].Seated),TEXT("backup remains short"));
    if(W.Id==S.Visitor)Require(G.Rank[Primary]==3&&G.ViewStyle()==2&&G.Rank[Vest]==3&&
        G.Pouches.Contains(Whitecap)&&W.Cargo.Contains(7),TEXT("visitor has exact rare outfit and cargo"));
    else Require(!G.Pouches.Contains(Whitecap)&&!Run->HasLoad(W),TEXT("ordinary starter cannot leave on supplies alone"));
    UE_LOG(LogTemp,Display,TEXT("DUTY_SEAT map=%d seed=%d id=%d wave=%d gun=%d lens=%d parts=%d ammo=%d/%d family=%d"),
        S.MapId,S.Seed,W.Id,W.Flight,G.Rank[Primary],G.ViewStyle(),G.Details[Primary].LayerCode(),W.Charge,W.ActiveCapacity,W.LoadedType);
};
const bool Gallery=FParse::Param(FCommandLine::Get(),TEXT("DutyPhoto"));
auto Face=[&](FFogRunner& W,FVector At,float Yaw)
{
    W.Pilot->StopRace();W.Pilot->SetActorTickEnabled(false);W.NextPlan=W.NextSignal=1.e5f;
    auto* B=W.Body.Get();B->GetCharacterMovement()->StopMovementImmediately();
    B->SetActorLocationAndRotation(At,FRotator(0,Yaw,0),false,nullptr,ETeleportType::TeleportPhysics);
    W.Pilot->SetControlRotation(FRotator(0,Yaw,0));
};
if(!Stage)
{
    for(auto& W:S.Runners)if(W.Id)
    {
        if(!Guard(W.Body.IsValid()&&W.Pilot.IsValid(),TEXT("rival deployed")))return;
        InspectOutfit(W);
        Face(W,W.Body->GetActorLocation(),0);
    }
    if(Gallery)
    {
        Ch->View=ERidgeCamera::Eye;
        SetControlRotation(FRotator(-11,0,0));
        const FVector Base=Ch->GetActorLocation()+FVector(285,0,0);
        Face(S.Runners[3],Base+FVector(0,-140,0),122);
        Face(S.Runners[2],Base,130);
        Face(S.Runners[4],Base+FVector(0,140,0),139);
    }
    Advance();return;
}
if(Stage==1)
{
    if(Elapsed<1.35f)return;
    Capture(TEXT("squad"));V->SampleCount=0;Advance();return;
}
if(Stage==2)
{
    // Keep everybody else clear of the settled firing line.
    if(Gallery&&V->SampleCount<4)
    {
        const int Faces[]={3,2,4,2};
        const bool BeltView=V->SampleCount==3;
        const auto& W=S.Runners[Faces[V->SampleCount]];
        const FVector Pivot=W.Body->GetActorLocation();
        Ch->SetActorLocation(Pivot+(BeltView?FVector(-69,-86,0):FVector(-132,-13,0)),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation((Pivot+(BeltView?FVector(-9,-14,1):FVector(-15,19,32))-Ch->FieldEye()).Rotation());
        Advance(11);return;
    }
    if(Gallery)
    {
        Ch->SetActorLocation(S.Runners[2].Body->GetActorLocation()-FVector(290,0,0),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-11,0,0));
    }
    if(!Gallery)for(int I=1;I<=4;++I)
        Face(S.Runners[I],Ch->GetActorLocation()+FVector(230,155*(I-2),0),10);
    Advance();return;
}
if(Stage==3)
{
    if(Elapsed<.9f)return;
    for(int I:{2,3,4})
    {
        auto& W=S.Runners[I];W.NextSignal=0;
        const int N=S.Pulses.Num(),RoundsBefore=W.Charge,Fam=W.LoadedType;
        Run->Pulse(I);
        UE_LOG(LogTemp,Display,TEXT("DUTY_SPENT id=%d gun=%d count=%d->%d support=%d"),I,W.Worn.Rank[Primary],
            RoundsBefore,W.Charge,int(W.Body->HasWeaponSupport(false)));
        Require(S.Pulses.Num()==N+1&&S.Pulses.Last().Source==I&&S.Pulses.Last().Family==Fam&&
            S.Pulses.Last().Rating==W.Worn.Rank[Primary]&&W.Charge==RoundsBefore-1,TEXT("configured weapon fires its own round"));
    }
    Advance();return;
}
if(Stage==4)
{
    TGuardValue<bool> Live(S.bPractice,false);
    auto& W=S.Runners[2];
    V->Expected=S.NextSerial;
    const auto GearCopy=W.Worn;
    const int Clip=W.MountedSupply(Primary);
    W.Link=1;Run->Tag(2,0,EFogZone::Limb);
    const auto* Bin=S.Cache(V->Expected);
    if(!Guard(Bin&&Bin->FallenId==2&&Bin->Rank(Primary)==GearCopy.Rank[Primary]&&
        Bin->Rating.Details[Primary]==GearCopy.Details[Primary]&&Bin->Rating.Pouches==GearCopy.Pouches&&
        (Bin->Equipment&Fog::LinkUnit)&&Bin->Extras.FilterByPredicate([&](int K){return K==Clip;}).Num()==1&&!Bin->Extras.ContainsByPredicate([](int K){return RifleGun(K);})&&
        !W.Worn.Rank[Primary]&&!W.bMagazine&&!W.Charge,TEXT("one rifle only, exact fittings, fired magazine and rig on body")))return;
    auto& Leaving=S.Runners[3];
    V->SampleCount=Leaving.Charge;
    Leaving.Cargo.Add(0);Run->ApplyCargo(Leaving);
    const int Gate=S.MapId==Fog::Lab?Fog::West:Fog::East;
    Face(Leaving,Run->Spot(Gate)+FVector(0,0,92),0);
    Advance();return;
}
if(Stage==5)
{
    auto& Leaving=S.Runners[3];
    if(Elapsed<1.f)return;
    if(Leaving.IsActive()&&Leaving.Waiting>0)Leaving.Waiting=8.f;
    if(Leaving.IsActive()&&Elapsed<3.f)return;
    UE_LOG(LogTemp,Display,TEXT("DUTY_LEAVE id=3 status=%d wait=%.2f stock=%d/%d"),int(Leaving.Outcome),Leaving.Waiting,Leaving.Charge,V->SampleCount);
    Require(Leaving.Outcome==EFogOutcome::Evacuated&&Leaving.Charge==V->SampleCount&&
        !S.Caches.ContainsByPredicate([](const auto& Bin){return Bin.FallenId==3;}),TEXT("departure keeps spent balance and no corpse"));
    if(!S.City())
    {
        const int Previous=S.Runners.Num();
        S.SupplyWave=0;S.SupplyAt=S.Elapsed+10.f;S.CalledIn=0;S.bAnnounced=true;
        Run->Admit();
        Require(S.Runners.Num()>Previous,TEXT("relief enters through scheduled wave"));
        for(int J=Previous;J<S.Runners.Num();++J){InspectOutfit(S.Runners[J]);Require(S.Runners[J].Flight==1,TEXT("relief role"));}
    }
    if(Gallery){Advance();return;}
    EndBench();return;
}
if(Stage==6)
{
    if(Elapsed<4.f)return;
    const auto* Body=S.Cache(V->Expected);
    if(!Guard(Body&&!Body->bSearched,TEXT("wait for an actual search")))return;
    Ch->GetCharacterMovement()->StopMovementImmediately();
    Ch->SetActorLocation(Body->Position+FVector(-116,0,92),false,nullptr,ETeleportType::TeleportPhysics);
    SetControlRotation((Body->Position+FVector(0,0,12)-Ch->FieldEye()).Rotation());Advance();return;
}
if(Stage==7)
{
    if(!Guard(Run->Near(Run->Player())==V->Expected,TEXT("search points to fired rival")))return;
    Capture(TEXT("fallen"));Advance(12);return;
}
if(Stage==12){Hotkey(EKeys::F);Advance(8);return;}
if(Stage==10)
{
    const auto* Bin=S.Cache(V->Expected);
    if(!Guard(Bin&&Bin->FallenId==2,TEXT("known payload before transfer")))return;
    const int Rank=Bin->Rank(Primary);
    const auto Details=Bin->Rating.Details[Primary];
    Require(Run->EquipFound(V->Expected,Fog::LinkUnit)&&!Run->EquipFound(V->Expected,Fog::LinkUnit)&&
        Run->Player().Worn.Rank[Primary]==Rank&&Run->Player().Worn.Details[Primary]==Details&&
        !S.Cache(V->Expected)->Rank(Primary)&&!Run->Player().Worn.Rank[OtherPrimary],TEXT("one take only including the same lens and parts"));
    EndBench();return;
}
if(Stage==11)
{
    if(Elapsed<.74f)return;
    ++V->SampleCount;
    Capture(*FString::Printf(TEXT("kit-%d"),V->SampleCount));Advance(2);return;
}
if(Stage==8)
{
    const auto* Bin=S.Cache(V->Expected);
    if(Bin&&!Bin->bSearched&&Elapsed<16.f)return;
    if(!Guard(Bin&&Bin->bSearched&&SearchId==V->Expected&&Page==EFogPage::Transfer,TEXT("complete normal search")))return;
    Advance();return;
}
if(Stage==9)
{
    Capture(TEXT("contents"));Advance();return;
}
