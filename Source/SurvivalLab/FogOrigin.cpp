#include "FogOrigin.h"
#include "RidgeController.h"
#include "FogRecord.h"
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
        if(PC.bTesting)return PC.bFogCheck&&FParse::Param(FCommandLine::Get(),TEXT("RidgeOrigin"));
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

bool UFogOrigin::Store(ARidgeController& PC,bool Start)
{
    auto* V=PC.Voyage();
    if(!V||V->bWriteBlocked||!UseStory(PC)||!ValidRoute()||Start!=(Path==0))return false;
    const auto Slot=StorySlot(*V);
    FSystemWideCriticalSection Guard(TEXT("SurvivalLab_")+Slot);
    if(!Guard.IsValid())return false;
    if(UGameplayStatics::DoesSaveGameExist(Slot,0))
    {
        auto* Current=ReadStory(*V);
        if(!Current||Current->Path||Start)return false;
    }
    if(!UGameplayStatics::SaveGameToSlot(this,Slot,0))return false;
    auto* Stored=ReadStory(*V);
    return Stored&&Stored->Path==Path&&Stored->Port==Port;
}

void UFogOrigin::Restore(ARidgeController& PC)
{
    if(!UseStory(PC))return;
    auto* V=PC.Voyage();
    if(!V||!UGameplayStatics::DoesSaveGameExist(StorySlot(*V),0))return;
    PC.PersonalStory=ReadStory(*V);
    if(!PC.PersonalStory)
    {
        V->Report=TEXT("经历档案无法读取，已保留原件。");
        return;
    }
    if(PC.bStartDepot&&PC.PersonalStory->Path==0&&!V->bWriteBlocked&&!V->Suspended()&&V->Slot<0)
        PC.PersonalStory->Move(EBeat::Notice);
}

void UFogOrigin::AfterNews(ARidgeController& PC)
{
    if(!UseStory(PC)||PC.PersonalStory)return;
    auto* V=PC.Voyage();
    if(!V||UGameplayStatics::DoesSaveGameExist(StorySlot(*V),0))return;
    PC.PersonalStory=NewObject<UFogOrigin>();
    PC.PersonalStory->Move(EBeat::Notice);
    if(!PC.PersonalStory->Store(PC,true))
        PC.PersonalStory->Trouble=TEXT("暂时不能保存进度。报到时可重试。");
}

void UFogOrigin::Move(EBeat Next)
{
    Beat=Next;Age=0;Targets.Reset();bReading=bSettings=false;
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
            Path=Port=0;Trouble=TEXT("档案未保存。确认存档可写，关闭其他窗口后重试。");
            return;
        }
        Move(EBeat::Off);
        return;
    default:return;
    }
}
