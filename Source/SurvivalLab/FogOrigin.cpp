#include "FogOrigin.h"
#include "RidgeController.h"
#include "FogRecord.h"
#include "FogCabin.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/CriticalSection.h"

namespace
{
    using namespace FogOrigin;
    FString StorySlot(const UFogVoyage& V){return V.SlotName(0)+TEXT("_Origin");}
    UFogOrigin* ReadStory(const UFogVoyage& V)
    {
        auto* Entry=Cast<UFogOrigin>(UGameplayStatics::LoadGameFromSlot(StorySlot(V),0));
        return Entry&&Entry->ValidRoute()?Entry:nullptr;
    }

    bool UseStory(const ARidgeController& PC)
    {
#if !UE_BUILD_SHIPPING
        if(PC.bTesting)return PC.bFogCheck&&(FParse::Param(FCommandLine::Get(),TEXT("RidgeDestinations"))||
            FParse::Param(FCommandLine::Get(),TEXT("RidgeOrigin"))||
            FParse::Param(FCommandLine::Get(),TEXT("RidgeDuty")));
#endif
        return PC.GetNetMode()==NM_Standalone;
    }
}
using FogOrigin::EBeat;

bool UFogOrigin::ValidRoute()const
{
    using namespace FogOrigin;
    if(Format!=1||Path>Office)return false;
    return Path==Technician?Port>0&&Port<UE_ARRAY_COUNT(Ports):Port==0;
}

bool UFogOrigin::Bound()const
{
    if(!Identity.IsValid()||Alias.IsEmpty()||Alias.Len()>FogOrigin::AliasLimit)return false;
    for(int I=0;I<Alias.Len();++I)
        if(!(Alias[I]>='A'&&Alias[I]<='Z')&&!(I>0&&Alias[I]>='0'&&Alias[I]<='9'))return false;
    return true;
}

FString UFogOrigin::Signal()const
{
    if(!Signed())return {};
    // Both names bind to the same local record. No online account or global rank is implied.
    static const TCHAR* Tides[]={TEXT("双环"),TEXT("归帆"),TEXT("沉星")};
    return Fixed()?FString::Printf(TEXT("%s-%04u"),Tides[Identity.B%3],Identity.C%10000)
        :FString::Printf(TEXT("%c-%04u"),Alias[0],Identity.A%10000);
}
FString UFogOrigin::Badge(const ARidgeController& PC,const TCHAR* Fallback)
{
    return PC.PersonalStory&&PC.PersonalStory->Signed()?PC.PersonalStory->Signal():FString(Fallback);
}

namespace
{
    FString BadgeSlot(const UFogVoyage& V){return V.SlotName(0)+TEXT("_Badge");}
    UFogOrigin* ReadBadge(const UFogVoyage& V)
    {
        auto* S=Cast<UFogOrigin>(UGameplayStatics::LoadGameFromSlot(BadgeSlot(V),0));
        return S&&S->Bound()&&S->ValidRoute()?S:nullptr;
    }
}

bool UFogOrigin::Store(ARidgeController& PC,bool Start)
{
    auto* V=PC.Voyage();
    if(!V||V->bWriteBlocked||V->Suspended()||!UseStory(PC)||!ValidRoute()||!Bound())return false;
    const auto Slot=StorySlot(*V);
    FSystemWideCriticalSection Guard(TEXT("SurvivalLab_")+Slot);
    if(!Guard.IsValid())return false;
    // The registration is written once. A pre-existing path can gain a badge, never a new path.
    uint8 OldPath=0,OldPort=0;
    if(UGameplayStatics::DoesSaveGameExist(Slot,0))
    {
        auto* Current=ReadStory(*V);
        if(!Current||Current->Identity.IsValid()||!Current->Alias.IsEmpty())return false;
        OldPath=Current->Path;OldPort=Current->Port;
    }
    if(Start)
    {
        if(Path!=OldPath||Port!=OldPort||UGameplayStatics::DoesSaveGameExist(BadgeSlot(*V),0))return false;
        if(!UGameplayStatics::SaveGameToSlot(this,BadgeSlot(*V),0))return false;
        auto* Stored=ReadBadge(*V);
        return Stored&&Stored->Identity==Identity&&Stored->Alias==Alias;
    }
    auto* ID=ReadBadge(*V);
    if(!ID||ID->Identity!=Identity||ID->Alias!=Alias||ID->Path||OldPath||!Path)return false;
    if(!UGameplayStatics::SaveGameToSlot(this,Slot,0))return false;
    auto* Stored=ReadStory(*V);
    return Stored&&Stored->Path==Path&&Stored->Port==Port&&Stored->Identity==Identity&&Stored->Alias==Alias;
}

void UFogOrigin::Restore(ARidgeController& PC)
{
    if(!UseStory(PC))return;
    auto* V=PC.Voyage();
    if(!V)return;
    const bool Old=UGameplayStatics::DoesSaveGameExist(StorySlot(*V),0);
    const bool Registered=UGameplayStatics::DoesSaveGameExist(BadgeSlot(*V),0);
    auto* Story=Old?ReadStory(*V):nullptr;
    auto* ID=Registered?ReadBadge(*V):nullptr;
    if((Old&&!Story)||(Registered&&!ID)||
        (Story&&(Story->Identity.IsValid()||!Story->Alias.IsEmpty())&&(!ID||ID->Identity!=Story->Identity||ID->Alias!=Story->Alias))||
        (ID&&ID->Path&&(!Story||Story->Path!=ID->Path||Story->Port!=ID->Port)))
    {
        V->Report=FogOrigin::ReadError;
        return;
    }
    auto* Record=Story?Story:ID?ID:NewObject<UFogOrigin>();
    if(ID){Record->Identity=ID->Identity;Record->Alias=ID->Alias;Record->bJoinedLate=ID->bJoinedLate;}
    PC.PersonalStory=Record;
    if(!PC.bStartDepot||V->bWriteBlocked||V->Suspended()||V->Slot>=0||Record->bJoinedLate||Record->Path)return;
    if(PC.FirstReel())
    {
        if(!Record->Bound())Record->Move(EBeat::Enroll);
    }
    else if(Old||Registered)Record->Move(Record->Bound()?EBeat::Notice:EBeat::Enroll);
}

void UFogOrigin::AfterNews(ARidgeController& PC)
{
    if(!UseStory(PC)||!PC.PersonalStory||PC.PersonalStory->Path)return;
    PC.PersonalStory->Move(PC.PersonalStory->Bound()?EBeat::Notice:EBeat::Enroll);
}

bool UFogOrigin::CanInvite(const ARidgeController& PC)
{
    auto* V=PC.Voyage();
    auto* S=PC.PersonalStory.Get();
    return V&&S&&!S->Active()&&!S->Signed()&&!V->bWriteBlocked&&!V->Suspended()&&
        PC.NewsAt<0&&!PC.bChangingWorld&&PC.Quarters&&PC.Quarters->Inside()&&PC.Quarters->Panel==ECabinPage::Room;
}
void UFogOrigin::Invite(ARidgeController& PC)
{
    if(!CanInvite(PC))return;
    auto* S=PC.PersonalStory.Get();
    S->bOptional=true;S->bOldCapture=PC.bCaptured;
    PC.ResetHeld();PC.SetCapture(false);
    S->Move(S->Bound()?EBeat::Notice:EBeat::Enroll);
}
void UFogOrigin::Leave(ARidgeController& PC)
{
    Move(EBeat::Off);
    if(bOptional)PC.SetCapture(bOldCapture);
    if(Fixed())PC.RestoreAppearance();
    bOptional=false;
}

void UFogOrigin::Move(EBeat Next)
{
    Trouble.Reset();Beat=Next;Age=0;Targets.Reset();bReading=bSettings=false;
    if(Beat==EBeat::Notice||Beat==EBeat::Shift)
    {
        Proposed=Selected=0;Scene=0;Sheet=0;bAcknowledged=false;
    }
}
void UFogOrigin::Reveal(uint8 Route)
{
    Proposed=Route;
    if(Route!=FogOrigin::Technician)Selected=0;
    Move(EBeat::Outcome);
}
float UFogOrigin::Remaining()const
{
    const float Length=Beat==EBeat::Notice?FogOrigin::Decision:FogOrigin::Watch;
    return FMath::Max(0.f,Length-Scene);
}

void UFogOrigin::Tick(ARidgeController& PC,float Dt)
{
    if(!Active()||bSettings||bReading||PC.bAway||!FMath::IsFinite(Dt)||Dt<=0||Dt>.2f)return;
    Age+=Dt;
    if(Beat==EBeat::Notice||Beat==EBeat::Shift)
    {
        Scene+=FMath::Min(Dt,Remaining());
        if(Beat==EBeat::Shift&&Scene>=11.f)Sheet=1;
        // A clock can finish presenting the scene. It cannot choose for a player.
    }
    if(Beat==EBeat::Late&&Age>=3.2f&&bAcknowledged)Reveal(FogOrigin::Office);
}

bool UFogOrigin::Click(ARidgeController& PC,FVector2D Pixel)
{
    const auto* Hit=Targets.FindByPredicate([&](const FogOrigin::FTarget& Target){
        return Pixel.X>=Target.Min.X&&Pixel.Y>=Target.Min.Y&&Pixel.X<Target.Max.X&&Pixel.Y<Target.Max.Y;});
    if(!Hit||PC.bAway||!Active())return false;
    Key(PC,Hit->Action);
    return true;
}

void UFogOrigin::Key(ARidgeController& PC,FKey Button)
{
    using namespace FogOrigin;
    if(PC.bAway||!Active())return;
    if(Button==EKeys::LeftMouseButton)
    {
        float X,Y;
        if(PC.GetMousePosition(X,Y))Click(PC,{X,Y});
        return;
    }
    if(!bReading&&!bSettings&&Button==EKeys::End&&bOptional)
    {
        if(!Bound()){Alias.Reset();Identity.Invalidate();}
        Leave(PC);return;
    }
    if(Enrolling()){EnrollKey(PC,Button);return;}
    if(Button==EKeys::Escape)
    {
        if(bReading)bReading=false;
        else bSettings=!bSettings;
        Targets.Reset();
        return;
    }
    if(bSettings)
    {
        if(Button==EKeys::Left||Button==EKeys::Right)
        {
            PC.SetMix(PC.Volume+(Button==EKeys::Left?-.05f:.05f));
            if(PC.Voyage())PC.Voyage()->Volume=PC.Volume;
        }
        return;
    }
    if(Button==EKeys::Tab&&(Beat==EBeat::Shift||Beat==EBeat::Notice))
    {
        bReading=!bReading;Targets.Reset();
        if(bReading&&Beat==EBeat::Shift)Sheet=1;
        return;
    }
    if(bReading||Age<.19f)return;
    const bool Fast=Button==EKeys::SpaceBar;
    switch(Beat)
    {
    case EBeat::Notice:
        if(Fast){Scene=Decision;return;}
        if(Scene<2.f)return;
        if(Button==EKeys::F)Move(EBeat::Home);
        else if(Button==EKeys::R)Move(EBeat::Shift);
        return;
    case EBeat::Home:
        if(Button==EKeys::BackSpace)Move(EBeat::Notice);
        else if(Button==EKeys::One||Button==EKeys::Two||Button==EKeys::Three)
            Selected=Button==EKeys::One?1:Button==EKeys::Two?2:3;
        else if(Button==EKeys::Enter&&Selected)Reveal(Technician);
        return;
    case EBeat::Shift:
        if(Fast){Scene=Watch;Sheet=1;return;}
        if(Button==EKeys::E&&!Sheet){Sheet=1;return;}
        if(!Sheet||Scene<3)return;
        if(Button==EKeys::F)Reveal(Leaver);
        else if(Button==EKeys::R)Move(EBeat::LastCall);
        return;
    case EBeat::LastCall:
        if(Button==EKeys::F)Reveal(Leaver);
        else if(Button==EKeys::BackSpace)Move(EBeat::Shift);
        else if(Button==EKeys::Enter){bAcknowledged=true;Move(EBeat::Late);}
        return;
    case EBeat::Late:
        if(Fast&&bAcknowledged)Reveal(Office);
        return;
    case EBeat::Outcome:
        if(Button==EKeys::BackSpace){Move(EBeat::Notice);return;}
        if(Button!=EKeys::Enter||!Proposed||Path)return;
        Path=Proposed;Port=Selected;
        if(!Store(PC,false))
        {
            Path=Port=0;Trouble=TEXT("经历未保存，请重试。");
            return;
        }
        Leave(PC);
        return;
    default:return;
    }
}
