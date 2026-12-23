#include "FogBrief.h"
#include "FogParty.h"
#include "FogBuddy.h"
#include "FogOrigin.h"
#include "FogWatch.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Kismet/GameplayStatics.h"
#include "HAL/CriticalSection.h"

int FFogBriefRecord::Target()const
{
    if(Step>=4||!Valid())return INDEX_NONE;
    const int FirstMap=Path==FogOrigin::Leaver?1:0;
    return Step>=2?1-FirstMap:FirstMap;
}
bool FFogBriefRecord::Valid()const
{
    return Reader.IsValid()&&Path>=FogOrigin::Technician&&Path<=FogOrigin::Office&&Step<=5&&
        First.IsValid()==(Step>=1)&&Second.IsValid()==(Step>=3)&&(!Second.IsValid()||First!=Second);
}

namespace
{
    // Five irreversible transitions at most. Never overwrite an existing page, even on retry.
    FString Prefix(ARidgeController& PC,const FGuid& Id)
    {
        return PC.Voyage()->SlotName(0)+TEXT("_LanNotes_")+Id.ToString(EGuidFormats::Digits)+TEXT("_");
    }
    bool ReadNotes(const FString& Name,FFogBriefRecord& Journal)
    {
        for(int Page=1;Page<=5;++Page)
        {
            const auto Key=Name+FString::FromInt(Page);
            if(!UGameplayStatics::DoesSaveGameExist(Key,0))continue;
            auto* Saved=Cast<UFogPrivateNotes>(UGameplayStatics::LoadGameFromSlot(Key,0));
            if(!Saved||!Saved->Record.Valid()||Saved->Record.Step!=Page||Journal.Step+1!=Page)return false;
            FFogBriefRecord Prior=Saved->Record;
            --Prior.Step;
            if(Page==1)Prior.First.Invalidate();
            if(Page==3)Prior.Second.Invalidate();
            if(!(Prior==Journal))return false;
            Journal=Saved->Record;
        }
        return true;
    }
}

void FFogBrief::Load(ARidgeController& PC)
{
    *this={};
    auto* Story=PC.PersonalStory.Get();
    if(!Story||!Story->Signed()||!PC.IsLocalController()||!PC.Voyage())return;
    Log.Reader=Story->Identity;Log.Path=Story->Path;Tag=Story->Signal();
    if(!ReadNotes(Prefix(PC,Log.Reader),Log))
    {
        Log={};bBlocked=true;
        Alert=TEXT("个人记录无法核对，已保留原件。仍可协助队友。");
    }
}

bool FFogBrief::Advance(ARidgeController& PC,FGuid Trip)
{
    if(!CanFile()||!PC.IsLocalController()||!PC.Voyage()||PC.Voyage()->bWriteBlocked||Log.Step>=5)return false;
    if(Trip.IsValid()!=(Log.Step==0||Log.Step==2))return false;
    auto Next=Log;
    if(!Log.Step)Next.First=Trip;
    if(Log.Step==2)Next.Second=Trip;
    ++Next.Step;
    if(!Next.Valid())return false;
    const FString Name=Prefix(PC,Log.Reader);
    FSystemWideCriticalSection WriteLock(TEXT("SurvivalLab_")+Name);
    if(!WriteLock.IsValid())return false;
    FFogBriefRecord Current;
    Current.Reader=Log.Reader;Current.Path=Log.Path;
    if(!ReadNotes(Name,Current))return false;
    if(!(Next==Current))
    {
        if(!(Log==Current))return false;
        auto* Save=NewObject<UFogPrivateNotes>();
        Save->Record=Next;
        const auto File=Name+FString::FromInt(Next.Step);
        if(UGameplayStatics::DoesSaveGameExist(File,0)||!UGameplayStatics::SaveGameToSlot(Save,File,0))return false;
        auto* Verify=Cast<UFogPrivateNotes>(UGameplayStatics::LoadGameFromSlot(File,0));
        if(!Verify||!(Verify->Record==Next))return false;
    }
    Log=Next;Retry.Invalidate();Alert.Reset();return true;
}

void FFogBrief::Collect(ARidgeController& PC,const FFogSlip& Slip)
{
    const auto* Room=UFogParty::Get(PC.GetWorld());
    const auto* Ch=PC.Runner();
    if(!CanFile()||Log.Pending()||!Ch||!Room||!Room->bLive||!Room->Active()||
       Slip.Witness<0||Slip.Witness!=Ch->Buddy->Mark.Id||!Slip.Valid()||Room->Field!=Slip.Map||
       Log.Target()!=Slip.Map||Log.First==Slip.Trip||Log.Second==Slip.Trip)return;
    if(!Advance(PC,Slip.Trip))
    {
        Retry=Slip.Trip;
        Alert=TEXT("笔记未能保存。请在离开本场前重试。");
    }
}

FString FFogBrief::Caller()const
{
    if(!CanFile()||Log.Step<4)return {};
    return Log.Path==FogOrigin::Office?TEXT("内线    /    仅本人接听"):TEXT("泊灯号    /    值班室");
}
FString FFogBrief::Message()const
{
    if(!CanFile()||Log.Step!=5)return {};
    if(Log.Path==FogOrigin::Office)return TEXT("工号还留在那一栏。别用公用机回拨。");
    if(Log.Path==FogOrigin::Leaver)return TEXT("孩子，回执我收到了。下一班有人替你。");
    return TEXT("两处时间对上了。辛苦了，回舱休息。");
}

bool FFogBrief::Input(ARidgeController& PC,FKey Key)
{
    auto* Room=UFogParty::Get(PC.GetWorld());
    if(!Room||!PC.Runner())return false;
    auto& Aid=*PC.Runner()->Buddy;
    if(!bOpen)
    {
        if(Key!=EKeys::U||Room->Loot.bBrowse||Room->Loot.bBag||(!Room->bChoose&&
           (!Room->bLive||(!Aid.Mark.Outcome&&(Aid.Busy()||Aid.Mark.ReloadAt)))))return false;
        bOpen=true;bHearing=false;PC.ResetHeld();PC.SetCapture(false);return true;
    }
    if(Key==EKeys::LeftMouseButton)
    {
        if(auto* H=Cast<ARidgeHUD>(PC.GetHUD());H&&PC.PointerDownAt.X>=0)
            H->DispatchClick(PC.PointerDownAt.X,PC.PointerDownAt.Y);
        return true;
    }
    if(Key==EKeys::Escape||Key==EKeys::U||Key==EKeys::RightMouseButton)
    {
        bOpen=bHearing=false;
        PC.SetCapture(Room->bLive&&!Room->Loot.bReceipt);
        return true;
    }
    if(Key!=EKeys::Enter||!CanFile())return true;
    if(bHearing){bHearing=false;return true;}
    if(Retry.IsValid()||Log.Pending()||Log.Step>=4)
    {
        // A call has to be answered separately. Submitting a note never opens its dialogue.
        const bool Call=Log.Step>=4;
        if(Log.Step!=5&&!Advance(PC,Retry))
        {Alert=TEXT("保存失败，请重试。原有进度已保留。");return true;}
        bHearing=Call;
        if(Call)PC.Runner()->Cue(TEXT("seal"),.24f);
        else if(Log.Step==4)PC.Runner()->Cue(TEXT("seal"),.18f,1.3f);
    }
    return true;
}
