#include "FogReach.h"
#include "FogSun.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/SpotLightComponent.h"
#include "FogCabin.h"
#include "FogRecord.h"
#include "FogOrigin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

#if !UE_BUILD_SHIPPING
void FFogReach::Test(ARidgeController& PC)
{
    using namespace FogReach;
    if(PC.bChangingWorld||PC.bStartDepot||PC.Elapsed<.21f)return;
    auto* V=PC.Voyage();
    auto* Cabin=PC.Quarters.Get();
    auto* S=PC.PersonalStory.Get();
    if(!PC.bTesting||!V||!V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))||!S)
    {PC.Require(false,TEXT("selection requires isolated cabin"));PC.EndBench();return;}
    if(!Cabin||!Cabin->Inside())return;
    auto& Field=Cabin->Reach;
    auto* Body=PC.Runner();
    auto* World=PC.GetWorld();
    const bool Read=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    const bool Pair=FParse::Param(FCommandLine::Get(),TEXT("RidgeLandPair"));
    const bool West=FParse::Param(FCommandLine::Get(),TEXT("ReachWest"));
    const bool DrawFrames=!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames"));
    const auto Me=Member(PC);
    const FString Group=Area(*V);
    const auto Place=Field.Local(*Cabin);
    const auto Feet=Field.Here(*Cabin);
    auto Check=[&](bool OK,const TCHAR* What)
    {
        PC.Require(OK,What);
        if(!OK)
        {
            UE_LOG(LogTemp,Display,TEXT("LAND_ERROR stage=%d at=%s owner=%d feet=%d menu=%d hint=%s group=%s"),
                PC.Stage,*Place.ToString(),Field.Book.Mine(Me),Feet,int(Field.bMap),*Cabin->Hint,*Group);
            PC.EndBench();
        }
        return OK;
    };
    auto Press=[&](FKey K){PC.Hotkey(K);};
    auto Proof=[&](const TCHAR* Shot)
    {
        if(!DrawFrames||PC.bObserved)return false;
        PC.TakeFrame(Shot);PC.bObserved=true;return true;
    };
    auto Walk=[&](FVector Target,int Next,double Seconds=20)
    {
        const FVector D=Target-Place;
        if(PC.Elapsed>Seconds){Check(false,TEXT("stalled on walkable access route"));return;}
        PC.SetControlRotation(FRotator(-5,D.Rotation().Yaw,0));
        if(D.Size2D()>64.){PC.Forward=1;return;}
        PC.Forward=0;
        if(!Check(Body->GetCharacterMovement()->IsMovingOnGround(),TEXT("waypoint reached on foot")))return;
        UE_LOG(LogTemp,Display,TEXT("LAND_WALK stage=%d at=%s time=%.2f"),PC.Stage,*Place.ToString(),PC.Overall);
        PC.Advance(Next);
    };
    auto Hit=[&](FVector A,FVector B)
    {
        FHitResult R;
        FCollisionQueryParams Params(SCENE_QUERY_STAT(ReachCheck),false,Body);
        const auto Shift=Body->FootPoint()-Place;
        return World->LineTraceSingleByChannel(R,A+Shift,B+Shift,ECC_Visibility,Params);
    };
    auto Barrier=[&](const TCHAR* Label)
    {
        const FString Base=FPaths::ProjectSavedDir()/TEXT("RidgeTests")/(Group+Label);
        const FString Ready=Base+(West?TEXT("-west.ready"):TEXT("-east.ready"));
        const FString Other=Base+(West?TEXT("-east.ready"):TEXT("-west.ready"));
        if(!FPaths::FileExists(Ready)&&!FFileHelper::SaveStringToFile(TEXT("waiting"),*Ready))
        {Check(false,TEXT("cannot synchronize local profiles"));return false;}
        return FPaths::FileExists(Other);
    };
    switch(PC.Stage)
    {
    case 0:
    {
        if(!Check(!V->Round.bStarted&&V->Slot<0,TEXT("no live round or ledger mutation")))return;
        for(int I=0;I<18;++I)
        {
            const auto C=Center(I);
            if(!Check(Locate(C)==I&&Locate(C-FVector(800,800,0))==I&&Locate(C+FVector(799.99,799.99,0))==I&&
                Locate(C+FVector(800,0,0))==(I%3==2?-1:I+1)&&Locate(C+FVector(0,800,0))==(I%9>=6?-1:I+3),
                TEXT("half-open boundaries including exact corners")))return;
            FBook Test;
            Test.Owners[I]=FGuid::NewGuid();
            for(int J=0;J<18;++J)
            {
                const bool Far=I/9!=J/9||FMath::Abs(I%3-J%3)>1||FMath::Abs(I%9/3-J%9/3)>1;
                if(!Check(Test.Free(J)==Far,TEXT("neighbour and diagonal exclusion versus independent row and column")))return;
            }
        }
        if(!Check(Locate({1199,1300,0})<0&&Locate({6000,5300,0})<0&&Locate({2000,1300,199})<0&&
           Locate({8080,1350,0})<0&&!Field.Book.Free(18),TEXT("outside, gap and raised claims rejected")))return;
        if(!Read)
        {
            if(!Check(!S->Signed()&&!Field.Book.Reserve(Group,4,FGuid{}),TEXT("anonymous person cannot reserve")))return;
            S->Identity=FGuid::NewGuid();S->Alias=West?TEXT("WEST7"):TEXT("EAST3");
            if(!Check(S->Store(PC,true),TEXT("signed independent badge")))return;
            S->Path=West?FogOrigin::Office:FogOrigin::Leaver;
            if(!Check(S->Store(PC,false),TEXT("individual origin saved")))return;
        }
        else if(!Check(S->Signed()&&S->Alias==(West?TEXT("WEST7"):TEXT("EAST3")),TEXT("same identity after a fresh login")))return;
        int32 Fixture=-1;
        if(!Pair&&DrawFrames&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&
            FParse::Value(FCommandLine::Get(),TEXT("RidgeLightHour="),Fixture)&&Fixture>=0&&Fixture<24)
        {
            Cabin->PreviewHour=float(Fixture);
            Cabin->UpdateCoast();
        }
        Cabin->Show(ECabinPage::Passage);
        Press(EKeys::One);Press(EKeys::Four);Press(EKeys::Five);
        if(!Check(Field.Active()&&Field.bValid&&!Cabin->Shore.Active(),TEXT("arrive via deck and shore without raid")))return;
        PC.Advance();return;
    }
    case 1:
    {
        if(!Check(Body->GetCharacterMovement()->IsMovingOnGround(),TEXT("landed on firm ground")))return;
        const FFogSun Sun(Cabin->SolarHour);
        bool Lit=Field.Ridge.IsValid()&&Field.Ridge->K2_GetVectorParameterValue(TEXT("CoastalLight")).Equals(Sun.LandColor(),.001f)&&
            Field.Ridge->K2_GetVectorParameterValue(TEXT("SolarVector")).Equals(Sun.Direction(),.0001f);
        int ShadowCasters=0;
        for(const auto& Handle:Field.Forecourt)
        {
            auto* Lamp=Handle.Spot.Get();
            Lit=Lit&&Lamp&&Lamp->IsRegistered()&&Lamp->IsVisible()==(Lamp->Intensity>.001f)&&
                (Sun.Day>.95f?Lamp->Intensity==0.f:Sun.Day>.07f||Lamp->Intensity>=60.f);
            if(Lamp&&Lamp->CastShadows)++ShadowCasters;
        }
        if(!Check(Lit&&Field.Forecourt.Num()==12&&ShadowCasters==2,*FString::Printf(
            TEXT("flats horizon and 12 attached luminaires share ship time %.1f"),Cabin->SolarHour)))return;
        if(!Check(Hit({4800,2800,158},{11500,2800,158})&&!Hit({350,0,158},{5200,0,158})&&
            !Hit({6440,-2700,158},{9620,-2700,158}),TEXT("bank masks the river while both roads are open")))return;
        if(!Check(Hit({2350,-1200,128},{2820,-1200,128})&&Hit({3510,-3450,237},{3510,-2650,237})&&
            Hit({2290,-1210,311},{2290,-1210,600}),TEXT("pump, tank and canopy physically present")))return;
        if(Read)
        {
            const int Own=Field.Book.Mine(Me);
            if(!Check((Own==4||Own==13)&&Feet==Own&&(!Pair||(Field.Book.Owners[4].IsValid()&&Field.Book.Owners[13].IsValid())),
                TEXT("login returns to own lot with both neighbours preserved")))return;
            PC.Advance(17);return;
        }
        if(!Check(Feet==-1&&Field.Book.Mine(Me)==-1,TEXT("new owner arrives outside the grid")))return;
        if(Proof(TEXT("FlatsGate")))return;
        Press(EKeys::F);Press(EKeys::Enter);
        if(!Check(Field.bMap&&Field.Selected<0,TEXT("cannot register from outside the border")))return;
        Press(EKeys::Escape);PC.Advance();return;
    }
    case 2:Walk({2340,20,0},3,30);return;
    case 3:
        PC.SetControlRotation(FRotator(-7,-59,0));
        if(PC.Elapsed<.53f||Proof(TEXT("FlatsStop")))return;
        PC.Advance();return;
    case 4:Walk(Center(4),5,36);return;
    case 5:
        if(!Check(Feet==4,TEXT("walked to A5 before confirming")))return;
        Press(EKeys::F);
        if(!Check(Field.Selected==4&&Field.bMap,TEXT("confirmation binds physical parcel")))return;
        PC.Advance();return;
    case 6:
        if(Proof(TEXT("FlatsMap")))return;
        if(Pair&&!Barrier(TEXT("race")))return;
        if(!Pair)
        {
            Press(EKeys::Escape);
            if(!Check(Field.Book.Mine(Me)<0&&!Field.bMap,TEXT("cancel does not allocate a deed")))return;
            FBook Peer;
            if(!Check(Peer.Reserve(Group,0,FGuid::NewGuid()),TEXT("second resident registers A1")))return;
            Press(EKeys::F);
            if(!Check(Field.bMap&&!Field.Book.Free(4)&&Field.Selected==INDEX_NONE,
                TEXT("standing on diagonal neighbour A5 cannot open confirmation")))return;
            PC.Advance(60);return;
        }
        Press(EKeys::Enter);
        if(!Check(!Field.bMap,TEXT("confirmation returns to field")))return;
        PC.Advance();return;
    case 7:
        if(!Barrier(TEXT("raceEnd")))return;
        if(!Check(Field.Book.Read(Group)&&Field.Book.Owners[4].IsValid()&&!Field.Book.Free(0)&&!Field.Book.Free(5),
            TEXT("both processes read single winning deed and locked neighbours")))return;
        if(Field.Book.Mine(Me)==4)
        {
            if(!Check(Field.Book.Reserve(Group,4,Me)&&!Field.Book.Reserve(Group,13,Me),TEXT("retry idempotent and owner cannot register twice")))return;
            PC.Advance(17);return;
        }
        if(!Check(Field.Book.Mine(Me)<0&&!Field.Book.Reserve(Group,4,Me)&&!Field.Book.Reserve(Group,8,Me),
            TEXT("stale attempt and adjacent parcel both denied")))return;
        PC.Advance();return;
    case 60:
        if(Proof(TEXT("FlatsNeighbour")))return;
        Press(EKeys::Enter);Press(EKeys::Escape);
        if(!Check(!Field.bMap&&Field.Book.Mine(Me)<0,TEXT("blocked land key cannot claim")))return;
        PC.Advance(8);return;
    case 8:Walk({5700,0,0},9,38);return;
    case 9:Walk({6210,-1810,0},10);return;
    case 10:Walk({6780,-2680,0},11);return;
    case 11:Walk({9330,-2670,0},12,27);return;
    case 12:Walk({10230,-160,0},13,27);return;
    case 13:
        PC.SetControlRotation(FRotator(-7,24,0));
        if(PC.Elapsed<.53f||Proof(TEXT("FlatsRiver")))return;
        PC.Advance();return;
    case 14:Walk(Center(13),15,42);return;
    case 15:
        if(!Check(Feet==13&&Field.Book.Free(13),TEXT("reachable river site behind high cut")))return;
        Press(EKeys::F);Press(EKeys::Enter);
        if(!Check(Field.Book.Mine(Me)==13&&Field.bValid&&!Field.bMap,TEXT("B5 saved and read back with same member")))return;
        Press(EKeys::M);PC.Advance();return;
    case 16:
        if(Proof(TEXT("FlatsOwned")))return;
        if(!Check(Field.bMap&&Field.Selected<0,TEXT("owned site can never trigger another claim")))return;
        Press(EKeys::Escape);PC.Advance();return;
    case 17:
    {
        const int Own=Field.Book.Mine(Me);
        Press(EKeys::G);
        if(!Check(!Field.Ridge.IsValid()&&Field.Forecourt.IsEmpty()&&Field.LitHour<0.f,
            TEXT("removed all flats lighting on return to ship")))return;
        if(!Check(!Field.Active()&&!V->Round.bStarted&&V->Slot<0&&Cabin->Inside(),TEXT("free round trip and collision unloaded")))return;
        Cabin->Show(ECabinPage::Passage);Press(EKeys::One);Press(EKeys::Four);Press(EKeys::Five);
        if(!Check(Field.bValid&&Field.Book.Mine(Me)==Own&&Field.Here(*Cabin)==Own,TEXT("second visit resolves place by owner not by latest claimant")))return;
        UE_LOG(LogTemp,Display,TEXT("LAND_OK owner=%d pair=%d read=%d"),Own,int(Pair),int(Read));
        PC.EndBench();return;
    }
    }
}
#endif
