#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogCareer.h"
#include "FogWatch.h"
#include "FogWorkshop.h"
#include "FogStyle.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWave.h"

void ARidgeController::StopPlayback()
{
    if(PlaybackVoice.IsValid())PlaybackVoice->Stop();
    PlaybackVoice.Reset();ReplyLine=-1;ReplyUntil=0;
}
void ARidgeController::DeskSound(const FName Id)
{
    if(PlaybackVoice.IsValid())PlaybackVoice->Stop();
    const FString Label=Id.ToString();
    const FString Asset=FString::Printf(TEXT("/Game/Ridge/Watch/S_%s.S_%s"),*Label,*Label);
    auto* Wave=LoadObject<USoundWave>(nullptr,*Asset);
    if(!Wave){UE_LOG(LogTemp,Error,TEXT("Cabin recording missing %s"),*Asset);return;}
    PlaybackVoice=UGameplayStatics::SpawnSound2D(this,Wave,ReplyLine<0?.42f:.82f);
    if(PlaybackVoice.IsValid())PlaybackVoice->bIsUISound=true;
    // Independent caption time runs in paused menus, also on silent devices.
    if(ReplyLine>=0)ReplyUntil=GetWorld()->GetRealTimeSeconds()+FMath::Max(2.85f,Wave->GetDuration()+.29f);
#if !UE_BUILD_SHIPPING
    if(bTesting)UE_LOG(LogTemp,Display,TEXT("WATCH_PLAYER id=%s line=%d at=%.3f until=%.3f length=%.3f audio=%d"),
        *Label,ReplyLine,GetWorld()->GetRealTimeSeconds(),ReplyUntil,Wave->GetDuration(),int(PlaybackVoice.IsValid()));
#endif
}
void ARidgeController::TickPlayback()
{
    if(ReplyLine<0||GetWorld()->GetRealTimeSeconds()<ReplyUntil)return;
    if(++ReplyLine<UE_ARRAY_COUNT(FogWatch::Playback))
    {
        DeskSound(*FString::Printf(TEXT("reply%d"),ReplyLine));
        return;
    }
    StopPlayback();
    auto* V=Voyage();
    if(V&&V->AcknowledgeReply())V->Report=TEXT("回电已收录");
}
bool ARidgeController::NightKey(FKey K)
{
    using namespace FogWatch;
    auto* V=Voyage();
    const auto& L=V->Ledger;
    const bool Active=ReplyLine>=0;
    if(DutyPage.Screen)return DutyKey(K);
    if(K==EKeys::G&&!Active&&WorkPending<0)
    {
        DutyPage={FogDuty::Duty,-1,L.Revision};V->Report.Reset();
        return true;
    }
    if(K==EKeys::Escape||K==EKeys::J)
    {
        if(Active||WorkPending>=0)
        {StopPlayback();CancelReview();V->Report.Reset();return true;}
        ViewPage(EFogPage::Depot);V->Report.Reset();return true;
    }
    if(K==EKeys::Tab||K==EKeys::B||K==EKeys::N||K==EKeys::Q||K==EKeys::One||K==EKeys::Two)
    {
        ViewPage(EFogPage::Depot);V->Report.Reset();
        if(K==EKeys::One||K==EKeys::Two)
        {
            if(!V->Suspended())
            {
                Hotkey(EKeys::O);
                if(Page==EFogPage::Itinerary)PreviewField=K==EKeys::Two?1:0;
            }
        }
        else Hotkey(K);
        return true;
    }
    if(K==EKeys::V&&L.Recipe>=0){OpenOrder(L.Recipe);return true;}
    if(Active)
    {
        if(K==EKeys::Enter){StopPlayback();V->Report=TEXT("已停止，可从头收听。");}
        return true;
    }
    if(K==EKeys::X)
    {
        if(L.HasNote(Radio))return true;
        if(!L.HasNote(North)){V->Report=TEXT("先从北调度带回频段。");return true;}
        if(L.Count(Cell)<1){V->Report=FogWorks::Supply(Cell,V->MapId);return true;}
        V->Report.Reset();WorkPending=Radio;WorkRevision=L.Revision;return true;
    }
    if(K==EKeys::Enter)
    {
        if(WorkPending==Radio)
        {
            const int Reviewed=WorkRevision;CancelReview();
            if(L.Revision!=Reviewed){V->Report=TEXT("库存已变，请重新核对。");return true;}
            if(V->RepairRadio())DeskSound(TEXT("repair"));
        }
        else if(L.HasNote(Both))
        {
            V->Report.Reset();ReplyLine=0;DeskSound(TEXT("reply0"));
        }
        else V->Report=L.HasNote(North)?TEXT("还缺东泵房的交班回执。"):TEXT("还缺北调度的频段。");
    }
    return true;
}

void ARidgeHUD::NightDesk(ARidgeController* PC)
{
    using namespace FogStyle;
    using namespace FogWatch;
    const auto* V=PC->Voyage();const auto& L=V->Ledger;
    if(PC->DutyPage.Screen){DutyDesk(PC);return;}
    const bool Ready=L.HasNote(Both),Heard=L.HasNote(Reply),Working=L.HasNote(Radio);
    const bool On=PC->ReplyLine>=0&&PC->ReplyLine<UE_ARRAY_COUNT(Playback);
    const bool Confirm=PC->WorkPending==Radio;
    const float X=(Width-1296)*.5f,Y=(Height-768)*.5f,T=Y+157,B=X+852;
    Panel(0,0,Width,Height,Opacity(FogBlack,.963f));
    Wash(0,0,Width,Height,Opacity(SteelPlate,.28f),Ghost,true);
    NavBar(PC,X,0,1296);
    Type(TEXT("泊灯号"),X,Y+113,129,35,Ivory,Heavy);
    Type(TEXT("值班角    /    十七码头"),X+139,Y+116,393,18,Paper);
    if(!On&&!Confirm)Box(X+458,Y+90,192,43,TEXT("G   联系班长"),EKeys::G,true);
    Type(TEXT("17:40"),X+672,Y+111,155,38,Brass,Dial,1);
    Box(B,Y+90,136,43,TEXT("N  制造"),EKeys::N);
    Box(B+147,Y+90,143,43,TEXT("Tab  储物柜"),EKeys::Tab);
    Box(B+301,Y+90,143,43,On?TEXT("Esc  停止"):Confirm?TEXT("Esc  取消"):TEXT("Esc  行动台"),EKeys::Escape);
    Panel(X,T,828,465,Shade);
    NightScene(L.Journal|(On?16:0),X,T,828,465.75f);
    Wash(X,T+342,828,124,Ghost,Carbon,true);
    const FString Who=On?Speakers[PC->ReplyLine]:Ready?TEXT("班长的公用机"):TEXT("旧船期    /    末班船");
    const FString Line=On?Playback[PC->ReplyLine]:Ready?Heard?TEXT("她今天才来接班。昨天是谁签的？"):
        TEXT("两份记录都写着昨天，只有一份签了字。"):
        L.HasNote(North)?TEXT("班长把那串频段用铅笔记在了票夹下。"):
        L.HasNote(East)?TEXT("回执边沿有一道压痕，像是刚从一叠纸里撕下来的。"):
        TEXT("船期牌灭了。每天这个时候，还是有人报站。");
    Type(Who,X+24,T+398,732,17,Warm,Heavy);
    Type(Line,X+24,T+434,780,22,Ivory,Heavy);
    if(On)Meter(X,T+464,828,3,(PC->ReplyLine+1)/3.f,Brass,3);
    // A return address never takes over the selected map or tracked task.
    for(int SiteId=0;SiteId<2;++SiteId)
    {
        const bool Filed=L.HasNote(Site(SiteId));
        const float A=T+SiteId*120;
        const bool Hover=Over(B,A,444,111);
        Plate(B,A,444,111,Hover?TabFill:Shade,9);
        KeyTag(B+17,A+24,25,SiteId?TEXT("2"):TEXT("1"),Hover);
        Type(SiteId?TEXT("沉泵湾   /   东泵房"):TEXT("北岭   /   北调度"),B+56,A+23,244,17,Hover?Ivory:Paper,Heavy);
        Type(Filed?TEXT("已带回"):TEXT("未归档"),B+314,A+23,83,15,Filed?Moss:Ash,Body,1);
        Glyph(Icon::Next,B+409,A+15,17,Hover?Brass:Ash);
        Type(Filed?Ready?SiteId?TEXT("昨日  17:40    已签收"):TEXT("昨日  17:40    无人接班"):
             SiteId?TEXT("17:40    交班回执"):TEXT("17:40    十七码头频段"):
             SiteId?TEXT("在东窗台拓印回执"):TEXT("在旧录音机抄下频段"),B+18,A+61,408,22,Filed?Ivory:Paper,Heavy);
        Type(Filed?Desk(SiteId).Recording:SiteId?TEXT("预览沉泵湾    /    带着回执撤离"):TEXT("预览北岭    /    抄录后撤离"),B+19,A+90,397,15,Ash);
        Buttons.Add({{B,A},{444,111},SiteId?EKeys::Two:EKeys::One});
    }
    Panel(B,T+240,444,152,Shade);
    Glyph(Icon::Radio,B+17,T+259,25,Working?Moss:Warm);
    Type(Working?TEXT("个人机已接通"):TEXT("个人收音机"),B+55,T+271,212,22,Ivory,Heavy);
    const int Stock=L.Count(Cell);
    if(!Working)Type(FString::Printf(TEXT("旧式电芯  %d / 1"),Stock),B+257,T+272,167,16,Stock?Moss:Warm,Body,1);
    Type(Confirm?FString::Printf(TEXT("消耗 1 枚电芯，放弃 %d CR 售价%s"),FogStore::Resale(Cell),L.LastPart(Cell)?TEXT("，会动用备料"):TEXT("")):
        TEXT("每次出发，提前听到首批补给的站名。"),B+18,T+306,405,16,Confirm?Warm:Paper);
    if(Confirm)ActionButton(B+18,T+330,408,45,TEXT("Enter   确认维修"),EKeys::Enter);
    else if(!Working&&!L.HasNote(North))Type(TEXT("等待北调度频段"),B+19,T+353,405,17,Ash);
    else if(!Working&&!Stock)Type(FogWorks::Supply(Cell,V->MapId),B+19,T+353,409,17,Warm);
    else if(!Working&&!On)Box(B+18,T+330,408,45,TEXT("X  维修个人机"),EKeys::X,true);
    if(Ready&&!Confirm)ActionButton(B,T+405,444,61,On?TEXT("Enter   停止回电"):Heard?TEXT("Enter   重听回电"):TEXT("Enter   接听公用机"),EKeys::Enter);
    else Type(Confirm?TEXT("Esc   暂缓维修"):TEXT("两份记录齐全后，可用公用机接听。"),B,T+434,444,16,Ash,Body,.5f);
    const int Request=Fog::Requested(L);
    for(int I=0;I<2;++I)
    {
        const float A=X+I*656;
        const bool Pin=L.Recipe>=0;
        const bool Hover=Over(A,T+483,640,67);
        Panel(A,T+483,640,67,Hover?TabFill:Shade);
        KeyTag(A+15,T+516,36,I?(Pin?TEXT("V"):TEXT("N")):TEXT("B"),Hover);
        Type(I?TEXT("备料"):TEXT("本期收购"),A+67,T+517,99,17,Ash,Heavy);
        const FString RequestInfo=L.Delivery==L.Returns?FString(TEXT("已交付，成功撤离后更新")):
            FString::Printf(TEXT("市场  ·  %s   %d/2    +%s"),*FogStore::Label(Request),FMath::Min(2,L.Stock[Request]),*Credit(Fog::Offer(L)));
        Type(I?(Pin?FogWorks::ShortGoal(L):FString(TEXT("到制造间选择工单"))):RequestInfo,
             A+172,T+517,417,17,I&&Pin?Warm:Ivory,Heavy);
        Glyph(Icon::Next,A+600,T+507,18,Hover?Brass:Ash);
        Buttons.Add({{A,T+483},{640,67},I?(Pin?EKeys::V:EKeys::N):EKeys::B});
    }
    if(!V->Report.IsEmpty())Type(V->Report,X,Y+736,1296,16,Warm,Heavy,.5f);
}
