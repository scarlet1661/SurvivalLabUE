#include "FogShore.h"
#include "RidgeController.h"
#include "FogOrigin.h"
#include "FogRecord.h"
#include "HAL/CriticalSection.h"
#include "Kismet/GameplayStatics.h"

namespace
{
    struct FListening
    {
        const TCHAR* Title;
        const TCHAR* Lines[4];
    };
    // The two public recordings are available on arrival, even for a legacy profile.
    constexpr FListening Stories[4][2]={
        {
            {TEXT("候船室的票"),{
                TEXT("雨把一张船票吹到了长椅底下。"),
                TEXT("老太太弯下腰，值班员先替她捡了起来。"),
                TEXT("「小心点，字都快洇没了。」"),
                TEXT("他把票摊在灯下。十七码头，十七点四十。")}},
            {TEXT("晚班开场"),{
                TEXT("电视台值班员把带子往回倒了几秒。"),
                TEXT("「风把收音筒吹歪了。听，雨声一下就近了。」"),
                TEXT("窗外的船离了岸，镜头却留在空下来的栈桥上。"),
                TEXT("「晚班每天从这里开始。连着播了六天。」")}}
        },{
            {TEXT("等人接班"),{
                TEXT("老调度员关掉话筒，给你匀了半张椅子。"),
                TEXT("第六天了。接班的人还没到。"),
                TEXT("「岸上的人走光了，船上的没走。」"),
                TEXT("「我要是一晚上没出声，他们就以为连码头也没了。」")}},
            {TEXT("第一班"),{
                TEXT("港务员掀开旧海图，里面夹着一张合照。"),
                TEXT("老调度员站在她身旁，手里紧紧攥着话筒。"),
                TEXT("「他也有刚来的第一天。」"),
                TEXT("「那时别人肯等他说完一句话。」")}}
        },{
            {TEXT("复印的名单"),{
                TEXT("搭档把橘子掰了一半递给你，抽出一张复印纸。"),
                TEXT("「看这一行。十七码头头。多打了一个字。」"),
                TEXT("妹妹的名字旁，铅笔写着五点四十。"),
                TEXT("「她有票。可这张纸没记她上没上船。」")}},
            {TEXT("逆着人流"),{
                TEXT("「你只数了上船的。」值班员按下倒带键。"),
                TEXT("蓝雨衣的姑娘咬着衣袖，把计数器递给身边的人。"),
                TEXT("她调头下了船，和另一个人抬起一张折叠床。"),
                TEXT("值班员递来一只空信封。「周四还能送信。」")}}
        },{
            {TEXT("搪瓷杯"),{
                TEXT("值班员给杯子添了点水。「你原来住哪一带？」"),
                TEXT("你记得办公室的夜班，记得公共厨房。"),
                TEXT("冰箱底下，一块地砖被压碎了角。"),
                TEXT("可头一天上班，你是从哪扇家门走出来的？")}},
            {TEXT("剪掉的几秒"),{
                TEXT("一段没播过的采访。画外有个孩子喊妈妈。"),
                TEXT("创始人伸手示意，叫人把这几秒剪掉。"),
                TEXT("「她没答应让我们播。」"),
                TEXT("值班员停住画面。「那录之前，问过她吗？」")}}
        }
    };
    FString ShoreSlot(const UFogVoyage& V,uint8 Site)
    {
        return V.SlotName(0)+(Site==1?TEXT("_Pier"):TEXT("_Studio"));
    }
    bool Listened(const UFogVoyage& V,const UFogOrigin& Story,uint8 Site)
    {
        const FString Name=ShoreSlot(V,Site);
        if(!UGameplayStatics::DoesSaveGameExist(Name,0))return false;
        auto* Record=Cast<UFogShoreStamp>(UGameplayStatics::LoadGameFromSlot(Name,0));
        return Record&&Record->Matches(Story,Site);
    }
}

bool UFogShoreStamp::Matches(const UFogOrigin& Story,uint8 Expected)const
{
    return Story.Signed()&&Owner==Story.Identity&&Route==Story.Path&&Port==Story.Port&&Site==Expected;
}

const TCHAR* FFogShore::Guidance()const
{
    if(bFailed)return TEXT("保存失败 · 原记录保留，存档可写后重播");
    if(bReadOnly)return TEXT("存档只读 · 本次不记进度");
    if(!Open())return Route?TEXT("先到十七码头听完个人对话"):TEXT("登记出身后可听个人对话");
    if(Heard>=2)return TEXT("两地对话已记录");
    if(bPersonal&&Heard<Site)return TEXT("听完自动记录 · 中途离开需从头再听");
    if(Site==1&&Heard==1)return TEXT("按 2 去电视台找值班员");
    return TEXT("按 4 与值班员交谈");
}

const TCHAR* FFogShore::Title()const
{
    return Active()?Stories[bPersonal&&Open()?Route:0][Site-1].Title:TEXT("");
}
const TCHAR* FFogShore::Line()const
{
    return Active()?Stories[bPersonal&&Open()?Route:0][Site-1].Lines[FMath::Clamp(int(Time/Sentence),0,3)]:TEXT("");
}

void FFogShore::Visit(ARidgeController& PC)
{
    *this={};
    Site=1;
    const auto* V=PC.Voyage();
    const auto* S=PC.PersonalStory.Get();
    if(!V||!S||!S->Signed())return;
    Route=S->Path;Owner=S->Identity;Port=S->Port;
    bReadOnly=V->Suspended()||V->bWriteBlocked;
    if(Listened(*V,*S,1))Heard=Listened(*V,*S,2)?2:1;
}

bool FFogShore::Save(ARidgeController& PC)const
{
    const auto* S=PC.PersonalStory.Get();
    const auto* V=PC.Voyage();
    if(!V||!S||!S->Signed()||V->bWriteBlocked||V->Suspended()||
        S->Identity!=Owner||S->Path!=Route||S->Port!=Port||!Open())return false;
    const FString Name=ShoreSlot(*V,Site);
    FSystemWideCriticalSection Lock(TEXT("SurvivalLab_")+Name);
    if(!Lock.IsValid()||(Site==2&&!Listened(*V,*S,1)))return false;
    if(UGameplayStatics::DoesSaveGameExist(Name,0))return Listened(*V,*S,Site);
    auto* Stamp=NewObject<UFogShoreStamp>();
    Stamp->Owner=Owner;Stamp->Route=Route;Stamp->Port=Port;Stamp->Site=Site;
    return UGameplayStatics::SaveGameToSlot(Stamp,Name,0)&&Listened(*V,*S,Site);
}

void FFogShore::Tick(ARidgeController& PC,float Delta)
{
    if(!Active())return;
    const auto* S=PC.PersonalStory.Get();
    if(Route&&(!S||!S->Signed()||S->Identity!=Owner||S->Path!=Route||S->Port!=Port)){Visit(PC);return;}
    if(bPaused||Complete())return;
    Time=FMath::Min(Time+FMath::Max(0.f,Delta),Duration);
    if(Complete()&&bPersonal&&Heard<Site&&!bReadOnly)
    {
        if(Save(PC))Heard=Site;
        else bFailed=true;
    }
}

void FFogShore::Key(ARidgeController& PC,FKey K)
{
    if(K==EKeys::Escape||K==EKeys::BackSpace||K==EKeys::G||K==EKeys::RightMouseButton){*this={};return;}
    if(K==EKeys::SpaceBar&&!Complete()){bPaused=!bPaused;return;}
    if(K==EKeys::One||K==EKeys::Two){Site=K==EKeys::One?1:2;bPersonal=false;}
    else if(K==EKeys::Three)bPersonal=false;
    else if(K==EKeys::Four&&Open())bPersonal=true;
    else if(K!=EKeys::R&&!(Complete()&&K==EKeys::SpaceBar))return;
    Time=0;bPaused=bFailed=false;
}
