#include "RidgeController.h"
#include "FogOrigin.h"
#include "FogRecord.h"
#include "FogStyle.h"

void ARidgeHUD::DutyDesk(ARidgeController* PC)
{
    using namespace FogStyle;
    using namespace FogDuty;
    const auto* V=PC->Voyage();
    const auto& L=V->Ledger;
    const auto& Record=L.Duty;
    const auto& P=PC->DutyPage;
    const auto* S=PC->PersonalStory.Get();
    const float X=(Width-1232)*.5f,Y=(Height-700)*.5f,R=X+560;
    Panel(0,0,Width,Height,Opacity(FogBlack,.988f));
    Wash(0,0,Width,Height,Opacity(SteelPlate,.3f),Ghost,true);
    Type(TEXT("值班角"),X,Y+44,164,33,Ivory,Heavy);
    Type(TEXT("泊灯号    /    当班联络"),X+150,Y+48,387,18,Ash);
    Type(S&&S->Signed()?S->Signal():TEXT("尚未登记"),R,Y+48,390,20,Brass,Heavy);
    Box(X+1075,Y+22,157,43,TEXT("Esc   返回"),EKeys::Escape);
    NightScene(L.Journal,X,Y+99,522,294);
    Wash(X,Y+234,522,159,Ghost,Carbon,true);
    Type(TEXT("班长"),X+25,Y+311,440,18,Warm,Heavy);
    const bool Allowed=S&&S->Signed()&&(!Record.Met()||(Record.Member==S->Identity&&Record.Arrival==S->Path));
    const FFogDuty Blank;
    const auto& D=Allowed?Record:Blank;
    const bool Cut=D.Way==Buried;
    Type(!Allowed?TEXT("先去个人舱看看自己的工牌吧。"):
        !D.Met()?Greeting(S->Path):Cut?D.Cleared()?TEXT("档案给你留了。船上的事，我做不了主。"):
        TEXT("还愿意帮忙的话，把那一联念给我听。"):
        P.Screen==Match?TEXT("念慢一点，我来找背面那半张。"):
        !D.Checked?TEXT("失联那天，码头有人替他签过一笔。"):
        D.Cleared()?TEXT("下一趟，我再替你留一份急救包。"):TEXT("饭盒在你手边，记得趁热。"),X+25,Y+353,474,18,Ivory);
    Panel(X,Y+406,522,231,Shade);
    auto Line=[&](int I,const TCHAR* Name,FString Text,bool Lit)
    {
        const float T=Y+436+I*48;
        Type(Name,X+25,T,132,17,Ash);
        Type(Text,X+154,T,342,18,Lit?Moss:Paper,Heavy,1);
    };
    static const TCHAR* Rank[]={TEXT("初识"),TEXT("搭班"),TEXT("信任"),TEXT("老搭档")};
    Line(0,TEXT("关系"),!D.Met()?TEXT("待见面"):Cut&&!D.Trust()?TEXT("失信"):Rank[D.Trust()],D.Cleared());
    Line(1,TEXT("回执"),FString::Printf(TEXT("已核对 %d 份"),D.Checked),D.Checked>0);
    Line(2,TEXT("调查权限"),D.Cleared()?TEXT("可调阅"):FString::Printf(TEXT("还需核对 %d 份"),Access-D.Trust()),D.Cleared());
    Line(3,TEXT("出击补给"),D.ExtraKit()?TEXT("急救包  +1"):TEXT("常规"),D.ExtraKit());
    Panel(R,Y+99,672,538,Shade);Panel(R,Y+99,672,2,Rule);
    auto Title=[&](const TCHAR* Caption){Type(Caption,R+30,Y+150,605,28,Ivory,Heavy);};
    auto Say=[&](float Top,const FString& Text,FLinearColor Ink=Paper){Type(Text,R+30,Y+Top,610,19,Ink);};
    auto Main=[&](FString Text){ActionButton(R+30,Y+547,612,55,Text,EKeys::Enter);};
    if(!Allowed||!V->CanEditWatch()||V->bPractice)
    {
        Title(TEXT("当班联络"));
        Say(238,!S||!S->Signed()?TEXT("回到个人舱，按 K 补录当班经历。"):!Allowed?
            TEXT("呼号与档案不符，暂不受理。"):TEXT("请结束暂存行动，并在正式模式下联络。"),Warm);
    }
    else if(P.Screen==Duty)
    {
        Title(Cut?TEXT("外部协助    /    善后"):D.Met()?TEXT("当班交接"):TEXT("第一次搭班"));
        Say(222,!D.Met()?TEXT("班长把船员合照翻过来，写下你上船的日期。"):
            !D.Checked?TEXT("失联班员留下半张回执。你来认票，班长对底联。"):
            D.CanCheck(L.Returns)?TEXT("岸上又送来一沓船票，里面有一份待核的回执。"):
            TEXT("这班的票已经核完。成功撤离一次，再来取下一份。"));
        Say(269,!D.Met()?TEXT("以后手头紧，旧包和旧步枪可以在这里借用。"):Cut?
            TEXT("善后可以恢复调查权限，无法撤销除名。"):TEXT("每次撤离可再核一张。两份可调阅档案，并获得额外补给。"),Ash);
        if(D.Met())
        {
            Box(R+30,Y+329,612,55,Cut?TEXT("T    自建与调查权限"):TEXT("T    离舰与转运条件"),EKeys::T);
            if(V->CanBorrow()&&V->Selected.Empty())
                Box(R+30,Y+403,612,55,TEXT("B    借旧步枪、6 发弹药和小背包"),EKeys::B);
            else Say(433,V->Selected.Borrowed()?TEXT("已借用救济装，归还时可留下战利品。"):
                V->CanBorrow()?TEXT("先放回当前装备，才可借救济装。"):TEXT("现有家当够配基础装备，暂不需要救济。"),Ash);
        }
        if(!D.Met())Main(TEXT("Enter    搬把椅子，留下来帮忙"));
        else if(D.CanCheck(L.Returns))Main(Cut?TEXT("Enter    协助善后"):TEXT("Enter    一起核对回执"));
        else Say(574,TEXT("下一份回执    /    等待撤离"),Warm);
    }
    else if(P.Screen==Match)
    {
        Title(Cut?TEXT("善后    /    核对失联班员"):TEXT("对底联    /    失联班员"));
        Panel(R+30,Y+195,612,82,FLinearColor(.72f,.712f,.616f));
        Type(TEXT("存根"),R+49,Y+236,111,18,Carbon,Heavy);
        Type(D.Original().Caption(),R+148,Y+236,463,24,Dark,Heavy);
        const FKey Num[]={EKeys::One,EKeys::Two,EKeys::Three};
        for(int I=0;I<3;++I)
            Box(R+30,Y+305+I*68,612,55,FString::Printf(TEXT("%d      %s%s"),I+1,*D.Copy(I).Caption(),
                P.Row==I?TEXT("    已选"):TEXT("")),Num[I],P.Row==I);
        if(P.Row>=0)Main(TEXT("Enter    交给班长复核"));
        else Say(574,TEXT("选出站名、票号和时间都吻合的一联。"),Warm);
    }
    else if(P.Screen==Plans)
    {
        Title(D.Way==Aboard?TEXT("离舰前    /    转运条件"):Cut?TEXT("离舰后    /    自建"):TEXT("离舰后    /    转运"));
        if(!D.Way)
        {
            Say(214,TEXT("上交    保留联络，建立信任后可申请转运。"));
            Say(265,TEXT("私藏    失去信任、编制和空运，凭埋下的凭据自建。"));
            Say(331,D.Cleared()?TEXT("已达到转运所需的信任。"):TEXT("离舰前后均可核对回执，补足调查权限。"),Moss);
            if(!D.bWarrant)
            {
                Say(399,TEXT("尚缺实验室带回的复电款凭据。"),Warm);
                Say(445,TEXT("先核一张回执，再去实验室搜索档案和核心机柜。"));
                Say(482,TEXT("带着保温片与黑匣一起撤离，回来选择钱款去向。"));
            }
            else if(!D.Checked)Say(399,TEXT("先和班长核完第一张回执。"),Warm);
            else
            {
                Box(R+30,Y+394,295,52,TEXT("1   查看上交后果"),EKeys::One);
                Box(R+342,Y+394,300,52,TEXT("2   查看私藏后果"),EKeys::Two);
            }
        }
        else
        {
            Say(230,Cut?TEXT("凭埋藏凭据自行安家。调查队已除名，不能申请空运。"):
                D.CanShip()?TEXT("转运权限已保留，备齐物资并登记地块后办理。"):TEXT("已保留联络，和班长再核回执即可取得转运权限。"),Warm);
            Say(295,D.Cleared()?TEXT("可联络档案室。"):TEXT("回到上一页接受善后委托。"));
            if(L.Transfer.Issued())
            {
                const TCHAR* Status=Cut?(L.Transfer.Fund?TEXT("安家款已封存，请带一只纤维线轴到地块扎营。"):
                    L.Transfer.Delivered?TEXT("已自行安家，原储物柜保留。"):TEXT("请回主箱按 P 确认自建。")):
                    L.Transfer.Flying()?TEXT("空运艇已出发，请到主箱按 P 签收或退回。"):TEXT("转运牌已领取。在主箱按 P 查看装运清单。");
                Say(374,Status,Moss);
            }
            else if(Cut||D.CanShip())
            {
                Say(362,Cut?(L.Camp.Pitched()?TEXT("已扎营，无需再次扣款。"):TEXT("从现有余额封存 200 CR 用于扎营，旧仓物资保留。")):
                    TEXT("只运寄存货物。装备、待入库物资和挂售物品留在原处。"));
                Box(R+30,Y+411,612,53,Cut?(L.Camp.Pitched()?TEXT("Enter  核对埋藏凭据"):TEXT("Enter  封存自建款")):
                    TEXT("Enter  领取转运牌"),EKeys::Enter,true);
            }
        }
        Say(546,TEXT("关系只影响取证过程。"));
        Say(584,FString::Printf(TEXT("调查完成后，%d 项最终委托都可选择。"),FFogDuty::AvailableEndings(true)),Ash);
    }
    else
    {
        Title(P.Row==Buried?TEXT("确认私藏凭据？"):TEXT("确认上交凭据？"));
        Say(230,P.Row==Buried?TEXT("信任归零，调查队除名，永久失去空运和额外补给。"):TEXT("保留与班长联络的方式，取得信任后可以申请转运。"),Warm);
        Say(283,TEXT("此决定无法重选。个人仓储和随身装备保留。"));
        Say(344,TEXT("以后仍可通过善后委托补足调查权限。"));
        Say(438,TEXT("Esc    先不决定"),Ash);
        Main(P.Row==Buried?TEXT("Enter    确认私藏"):TEXT("Enter    确认上交"));
    }
    if(!V->Report.IsEmpty())Type(V->Report,X,Y+675,1232,19,Warm,Heavy,.5f);
}
