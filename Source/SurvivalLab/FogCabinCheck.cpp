#include "FogCabin.h"
#include "FogCabinStores.h"
#include "FogCabinLayout.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRecord.h"
#include "Components/CapsuleComponent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/CharacterMovementComponent.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::CabinBench()
{
    auto* V=Voyage();auto* Ch=Runner();auto* Room=Quarters.Get();
    if(!bTesting||!V||!Ch||bChangingWorld||Stage==9999||bStartDepot)return;
    auto Check=[&](bool Pass,const TCHAR* Detail)
    {
        Require(Pass,Detail);
        if(!Pass)
        {
            UE_LOG(LogTemp,Display,TEXT("CABIN_FAIL stage=%d page=%d local=%s target=%d view=%s"),Stage,int(Page),
                *(Ch->FootPoint()-(Room?Room->GetActorLocation():FVector::ZeroVector)).ToString(),Room?Room->Target():-1,*GetControlRotation().ToString());
            EndBench();
        }
        return Pass;
    };
    auto Shot=[&](const TCHAR* File){if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeNoFrames")))TakeFrame(File);};
    if(Elapsed<.15f)return;
    if(!Room||!Room->bReady){Check(false,TEXT("loaded three cabin assets"));return;}
    const auto Base=Room->GetActorLocation();
    const auto Feet=Ch->FootPoint()-Base;
    auto* Move=Ch->GetCharacterMovement();
    using namespace CabinStock;
    const int Gun=FogStore::Kind(FogStore::Primary,1);
    const int Jacket=FogStore::Kind(FogStore::Vest,1);
    const int Small=FogStore::Sidearms;
    FFogSpec Scuffed;
    Scuffed.Wear=7;Scuffed.Front.Rank=2;Scuffed.Front.Wear=11;
    FFogSpec Built;
    Built.Grip=2;Built.Sight=1;Built.Butt=1;
    auto& L=V->Ledger;
    auto& LockerSave=L.Cabin;
    const bool Reading=FParse::Param(FCommandLine::Get(),TEXT("RidgeCabinRead"));
    auto Recovered=[&]()
    {
        return Check(L.Valid()&&L.Placed()&&!V->bWriteBlocked&&V->Slot>=0&&L.Waiting()==0&&L.Wearing.Num()==0,
            TEXT("two-slot save readable without overflow or invented worn equipment"))&&
            Check(LockerSave.Racks.Num()==6&&LockerSave.Racks.Contains(FFogTile{Gun,5,false,Built})&&
                LockerSave.ShortA==1&&LockerSave.ShortA2==1&&LockerSave.ShortB1==1,
                TEXT("A and B hold distinct long weapons, variant parts and mixed drawers"))&&
            Check(LockerSave.Wardrobe.Contains(FFogTile{Jacket,1,false,Scuffed})&&L.HasPiece(Jacket,FFogSpec{})&&
                !L.HasPiece(Jacket,Scuffed)&&LockerSave.Showcase.Num()==1&&LockerSave.Locker.Num()==1&&Contraband(LockerSave)==12,
                TEXT("plate damage, one plain duplicate, magazine and display survive exactly once"))&&
            Check(Room->ExhibitRevision==L.Revision&&Room->Exhibits.Num()>=12,TEXT("cabin uses the actual occupied mounts on load"));
    };
    if(Reading&&Stage==0)
    {
        if(Elapsed<.75f)return;
        if(!Recovered())return;
        Hotkey(EKeys::Escape);
        if(!Check(Page==EFogPage::Depot,TEXT("cold read retains the normal embarkation controls")))return;
        Hotkey(EKeys::Escape);
        EndBench();return;
    }
    if(Stage==0)
    {
        if(Elapsed<1.6f)return;
        if(!Check(V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_"))&&!V->bWriteBlocked&&Room->Inside()&&
           Page==EFogPage::Field&&Ch->View==ERidgeCamera::Eye&&Move->IsMovingOnGround()&&FVector::Dist(Feet,Cabin06::Spawn)<5.,
           TEXT("single player opens inside 06, eyes at the cabin spawn, separate save")))return;
        Shot(TEXT("cabin-entry"));Advance();return;
    }
    if(Stage==1)
    {
        if(Feet.X<218.f&&Elapsed<4.f){Forward=1;return;}
        Forward=0;
        if(!Check(Feet.X>=218&&Room->Aperture==0.f&&Room->Target()==0,TEXT("walk from bunk to closed hatch using real movement")))return;
        Advance();return;
    }
    if(Stage==2)
    {
        if(Elapsed<.6f){Forward=1;return;}
        Forward=0;
        if(!Check(Feet.X>230&&Feet.X<275&&Room->Aperture==0.f,TEXT("closed door blocks the capsule")))return;
        Hotkey(EKeys::F);Advance();return;
    }
    if(Stage==3)
    {
        if(Elapsed<.72f)return;
        const double Actual=Room->Latch->GetComponentLocation().Y-Base.Y;
        if(!Check(Actual>18&&Actual<88&&Room->Panel==ECabinPage::Room,TEXT("hatch collision follows a partially opened leaf")))return;
        Shot(TEXT("cabin-hatch"));Advance();return;
    }
    if(Stage==4)
    {
        if(Elapsed<1.25f)return;
        if(!Check(Room->Panel==ECabinPage::Passage&&bMenu&&Room->Aperture>.999f,TEXT("one interaction opens the four destinations")))return;
        Shot(TEXT("cabin-passage"));Advance();return;
    }
    if(Stage==5)
    {
        Hotkey(EKeys::One);
        if(!Check(Room->Panel==ECabinPage::Deck,TEXT("deck routes open")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Three);
        if(!Check(Room->Panel==ECabinPage::Smith,TEXT("gunsmith opens from the passage")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Four);
        if(!Check(Room->Panel==ECabinPage::Mess,TEXT("barracks opens from the passage")))return;
        Hotkey(EKeys::Escape);Hotkey(EKeys::Escape);
        Advance();return;
    }
    if(Stage==6)
    {
        if(Feet.X<382&&Elapsed<2.f){Forward=1;return;}
        Forward=0;
        if(!Check(Feet.X>320&&Room->Panel==ECabinPage::Passage,TEXT("walk past the open leaf without snagging")))return;
        Hotkey(EKeys::Escape);Advance();return;
    }
    if(Stage==7)
    {
        if(Feet.X>8.f&&Elapsed<3.4f){Forward=-1;return;}
        Forward=0;
        if(!Check(Feet.X<40.f&&Move->IsMovingOnGround(),TEXT("reverse through the sill without being pushed by the door")))return;
        Advance();return;
    }
    if(Stage==8)
    {
        if(Elapsed<2.f)return;
        if(!Check(Room->Aperture==0.f&&Room->Panel==ECabinPage::Room,TEXT("hatch shuts after clearing the doorway")))return;
        Hotkey(EKeys::Tab);
        if(!Check(Page==EFogPage::Warehouse,TEXT("original depot accessible from room")))return;
        Hotkey(EKeys::Escape);if(Page==EFogPage::Depot)Hotkey(EKeys::Escape);
        if(!Check(Page==EFogPage::Field&&Ch->View==ERidgeCamera::Eye,TEXT("return from the depot to first person")))return;
        Hotkey(EKeys::F6);Advance();return;
    }
    if(Stage==9)
    {
        if(!Check(!Room->Inside()&&FVector::Dist(Room->Home.GetLocation(),Ch->GetActorLocation())<8.&&Move->IsMovingOnGround(),TEXT("F6 restores the separate training start")))return;
        Hotkey(EKeys::F6);Advance();return;
    }
    if(Stage==10)
    {
        if(!Check(Room->Inside()&&FVector::Dist(Feet,Cabin06::Spawn)<5,TEXT("F6 back without world or profile duplication")))return;
        Subtest=1;Advance();return;
    }
    if(Stage==11)
    {
        const auto& Spot=Subtest==9?Cabin06::Inspect[0]:Subtest==10?Cabin06::Sound[0]:Cabin06::Interact[Subtest];
        Move->StopMovementImmediately();
        const auto At=Base+Spot.Stand+FVector(0,0,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f);
        Ch->SetActorLocation(At,false,nullptr,ETeleportType::TeleportPhysics);
        Move->SetMovementMode(MOVE_Walking);
        SetControlRotation((Spot.At-Spot.Stand-FVector(0,0,157)).Rotation());
        Ch->ResetCamera();Advance();return;
    }
    if(Stage==12)
    {
        if(Elapsed<.45f)return;
        UE_LOG(LogTemp,Display,TEXT("CABIN_SITE want=%d hit=%d loc=%s"),Subtest,Room->Target(),*Feet.ToString());
        if(!Check(Room->Target()==Subtest&&Move->IsMovingOnGround(),TEXT("measured interaction position stands on deck and points at the intended site")))return;
        if(Subtest==1)Shot(TEXT("cabin-berth"));
        if(Subtest==5)Shot(TEXT("cabin-racks"));
        if(Subtest==9)Shot(TEXT("cabin-sea"));
        if(++Subtest<11){Advance(11);return;}
        Advance();return;
    }
    auto MovePiece=[&](int A,int B,int K,int Where,const FFogSpec& Spec=FFogSpec{})
    {
        const auto Group=Items(L,A);
        for(const auto& T:Group)if(T.Kind==K&&T.State==Spec)
            return Transfer(*V,{L.Revision,A,B,T,Where,false});
        return false;
    };
    if(Stage==13)
    {
        if(!Check(L.Revision==0&&V->Slot<0&&V->SlotName(0).StartsWith(TEXT("Test_Fog_Cabin_")),TEXT("visiting cabin stations made no account edits")))return;
        auto Set=L;
        if(!Check(Set.Deposit(Jacket,Scuffed)&&Set.Deposit(Gun,Built)&&Set.Deposit(Small)&&Set.Deposit(Small)&&
            Set.Deposit(Small+1)&&Set.Deposit(FogStore::Kind(FogStore::Helmet,2)),TEXT("load exact variants in a clean fixture")))return;
        for(int I=1;I<5;++I)Set.Cabin.Racks.Emplace(Gun+(I%3),I);
        if(!Check(V->Commit(Set)&&L.Waiting()==0,TEXT("stock the five physical sockets without losing items")))return;
        if(!Check(MovePiece(Depot,RackB,Gun,0,Built)&&MovePiece(Depot,RackA,Gun,0)&&
            MovePiece(Depot,RackA,Small,5)&&MovePiece(Depot,RackB,Small,5)&&
            MovePiece(Depot,RackA,Small+1,6),TEXT("two long cabinets and both short collections")))return;
        const auto Stamp=L.Key();
        const int Rev=L.Revision;
        if(!Check(!MovePiece(RackB,RackA,Gun,-1,Built)&&!MovePiece(Depot,Wardrobe,FogStore::Box,-1)&&
            !MovePiece(Depot,RackA,Jacket,2,Scuffed)&&!MovePiece(Depot,Locker,Jacket,1279,Scuffed)&&
            L.Key()==Stamp&&L.Revision==Rev,TEXT("full, wrong type and edge drops preserve both containers")))return;
        if(!Check(MovePiece(Depot,Wardrobe,Jacket,1,Scuffed)&&MovePiece(Wardrobe,Depot,Jacket,-1,Scuffed)&&
            L.HasPiece(Jacket,Scuffed)&&L.HasPiece(Jacket,FFogSpec{})&&MovePiece(Depot,Wardrobe,Jacket,1,Scuffed)&&
            MovePiece(Depot,Case,FogStore::Kind(FogStore::Helmet,2),2),TEXT("remove just the damaged copy; restore the plate and the shelf model")))return;
        Room->Site=RackA;Room->Show(ECabinPage::Drawer);Advance();return;
    }
    if(Stage==14)
    {
        if(Elapsed<.4f)return;
        Shot(TEXT("cabin-collection"));
        if(!Check(Room->Exhibits.Num()>=12,TEXT("meshes on racks, lower drawers, wardrobe and display")))return;
        Advance();return;
    }
    if(Stage==15)
    {
        Hotkey(EKeys::Escape);
        Move->StopMovementImmediately();
        const auto Stand=Cabin06::Interact[5].Stand;
        Ch->SetActorLocation(Base+FVector(165,Stand.Y-73,Ch->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.f),false,nullptr,ETeleportType::TeleportPhysics);
        SetControlRotation(FRotator(-17,80,0));
        Ch->ResetCamera();Advance();return;
    }
    if(Stage==16)
    {
        if(Elapsed<.45f)return;
        Shot(TEXT("cabin-guns"));Advance();return;
    }
    if(Stage==17)
    {
        Room->Site=Locker;Room->Show(ECabinPage::Drawer);
        for(int I=0;I<7;++I)Hotkey(EKeys::Down);
        auto* HUD=Cast<ARidgeHUD>(GetHUD());
        if(!Check(HUD&&Room->DrawerTop==65,TEXT("scroll stops at row eighty")))return;
        const auto* Found=L.Shelves.FindByPredicate([](const FFogTile& T){return T.Kind==FogStore::Full&&!T.bTurned;});
        if(!Check(Found!=nullptr,TEXT("upright two-cell magazine available for input exercise")))return;
        const auto Saved=*Found;
        const auto Origin=FVector2D((HUD->Width-1272)*.5,(HUD->Height-714)*.5);
        auto Pointer=[&](bool Press,FVector2D At)
        {
            if(HUD->Width>0)
            {
                if(Press){PointerDownAt=At*HUD->Scale;Key(EKeys::LeftMouseButton);}
                else{PointerUpAt=At*HUD->Scale;KeyUp(EKeys::LeftMouseButton);}
            }
            else Room->DrawerPointer(Press,At);
        };
        const FVector2D From=Origin+FVector2D(45+Saved.Cell%10*34,135+(Saved.Cell/10+1)*34);
        const FVector2D AtEnd=Origin+FVector2D(694+15*34,135+14*34);
        const int Before=L.Revision;
        Pointer(true,From);
        if(!Check(Room->InHand==Saved&&Room->Offset.Y==1,TEXT("pick by the lower cell at real HUD scale")))return;
        Hotkey(EKeys::R);
        Pointer(false,AtEnd);
        if(!Check(LockerSave.Locker.Num()==0&&L.Revision==Before,TEXT("rotated magazine crossing the last column is refused")))return;
        Pointer(true,From);Pointer(false,AtEnd);
        if(!Check(LockerSave.Locker.Contains(FFogTile{FogStore::Full,1263,false})&&L.Revision==Before+1&&
            L.Count(FogStore::Full)==2,TEXT("drag to last two cells; both cells belong to one item")))return;
        if(!Check(!Transfer(*V,{Before,Depot,Locker,Saved,0,false})&&L.Revision==Before+1,TEXT("duplicate release rejected on the prior revision")))return;
        const auto Copy=L;
        auto Draw=Copy;
        ++Draw.Expeditions;
        if(!Check(Inspect(Draw,L.Expeditions,0)&&Draw.Credits==L.Credits-36&&
            !Inspect(Draw,L.Expeditions,0)&&Draw.Credits==L.Credits-36,TEXT("inspection charged only once on this deployment")))return;
        Draw=Copy;++Draw.Expeditions;
        if(!Check(Inspect(Draw,L.Expeditions,3)&&Draw.Credits==L.Credits&&Draw.Cabin.LastFine==0,TEXT("passed inspection does not charge")))return;
        Pointer(true,AtEnd);Pointer(false,AtEnd);
        Advance();return;
    }
    if(Stage==18)
    {
        if(Elapsed<.4f)return;
        if(!Recovered())return;
        Shot(TEXT("cabin-locker"));Advance();return;
    }
    if(Stage==19)
    {
        Hotkey(EKeys::RightMouseButton);
        if(!Check(Room->InHand.Kind<0&&Room->Panel==ECabinPage::Drawer,TEXT("right-click cancels item without closing the locker")))return;
        Hotkey(EKeys::Escape);
        EndBench();
    }
}
#endif
