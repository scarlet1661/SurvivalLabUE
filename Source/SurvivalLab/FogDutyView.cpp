#include "RidgeController.h"
#include "FogOrigin.h"
#include "FogRecord.h"
#include "FogPitch.h"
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
            TEXT("这班的票已经核完。"));
        if(!D.Met())Say(269,TEXT("以后手头紧，旧包和旧步枪可以在这里借用。"),Ash);
        else if(Cut)Say(269,D.Cleared()?TEXT("除名决定仍然有效。"):TEXT("善后可恢复调查权限，无法撤销除名。"),Ash);
        else if(!D.Cleared())Say(269,TEXT("核对两份可调阅档案，并获得额外补给。"),Ash);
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
        else Say(574,TEXT("成功撤离一次，再来取下一份回执"),Warm);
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
            Say(214,TEXT("上交 · 保留联络，建立信任后可申请空运"));
            Say(265,TEXT("私藏 · 除名并失去空运，凭埋藏凭据自建"));
            if(!D.Checked)Say(399,D.CanCheck(L.Returns)?TEXT("返回班长处核对第一张回执"):TEXT("先成功撤离 1 次，再回来核对回执"),Warm);
            else if(!D.bWarrant)
            {
                Say(375,TEXT("缺复电款凭据 · 前往实验室"),Warm);
                Say(429,TEXT("搜索档案和核心机柜，带保温片与黑匣一起撤离"));
            }
            else
            {
                Box(R+30,Y+394,295,52,TEXT("1   查看上交后果"),EKeys::One);
                Box(R+342,Y+394,300,52,TEXT("2   查看私藏后果"),EKeys::Two);
            }
        }
        else
        {
            const auto& Pass=L.Transfer;
            const bool Built=L.Camp.Pitched();
            const int Fee=FogCamp::Offer(FogCamp::Order::Pitch).Fee;
            const auto Next=[&](float Top)
            {
                if(Pass.Flying())Say(Top,TEXT("营地主箱 · P 签收或退回"),Moss);
                else if(Built)Say(Top,Cut?Pass.Delivered?TEXT("营地主箱 · 可存取物资"):TEXT("营地主箱 · P 确认安家"):
                    TEXT("营地主箱 · P 预览货单"),Moss);
                else
                {
                    const auto Need=FogCamp::PitchBlock(L,D.Member);
                    Say(Top,Need.IsEmpty()?TEXT("荒地 · 在自己的地块按 F 扎营"):Need,Need.IsEmpty()?Moss:Warm);
                }
            };
            if(Pass.Issued())
            {
                Say(223,Cut?Pass.Fund?FString::Printf(TEXT("已封存 %d CR · 扎营不再扣款"),Pass.Fund):
                    FString(TEXT("自建款已结清")):FString(Pass.Flying()?TEXT("货物已启运"):TEXT("已领转运牌")),Moss);
                Next(289);
                Say(370,Cut?TEXT("舰上物资保留 · 自行搬运"):TEXT("装备、寄售和待入库物品留在舰上"),Ash);
            }
            else if(!Cut&&!D.CanShip())
            {
                Say(220,FString::Printf(TEXT("信任 %d / %d · 暂不能领牌"),D.Trust(),FogDuty::Access),Warm);
                Say(285,D.CanCheck(L.Returns)?TEXT("返回班长处核对回执"):TEXT("先成功撤离，再回来核对回执"));
            }
            else if(L.Returns<1)Say(230,TEXT("先成功撤离 1 次"),Warm);
            else if(Cut&&!Built)
            {
                const bool Enough=L.Credits>=Fee;
                Say(217,FString::Printf(TEXT("安家款 %d CR · 尚未扣款"),Fee),Warm);
                Say(278,Enough?FString::Printf(TEXT("封存后余额 %d CR · 扎营不再扣款"),L.Credits-Fee):
                    FString::Printf(TEXT("还差 %d CR"),Fee-L.Credits));
                Say(338,TEXT("保留舰上物资 · 自行搬运"),Ash);
                if(Enough)Box(R+30,Y+405,612,53,TEXT("Enter  封存安家款"),EKeys::Enter,true);
            }
            else
            {
                Say(225,Cut?TEXT("已有帐篷 · 无需再付款"):TEXT("领牌免费 · 货物仍留在舰上"),Moss);
                Say(288,Cut?TEXT("核对后到营地主箱确认安家"):TEXT("只运储物柜上架的物品 · 先预览再装运"));
                Box(R+30,Y+374,612,53,Cut?TEXT("Enter  核对埋藏凭据"):TEXT("Enter  领取转运牌"),EKeys::Enter,true);
            }
        }
        Say(567,FString::Printf(TEXT("调查完成后，%d 项最终委托均可选"),FFogDuty::AvailableEndings(true)),Ash);
    }
    else
    {
        Title(P.Row==Buried?TEXT("确认私藏凭据？"):TEXT("确认上交凭据？"));
        Say(230,P.Row==Buried?TEXT("信任归零，调查队除名，永久失去空运和额外补给。"):TEXT("保留与班长联络的方式，取得信任后可以申请转运。"),Warm);
        Say(283,TEXT("此决定无法重选。个人仓储和随身装备保留。"));
        if(P.Row==Buried)Say(344,TEXT("以后仍可通过善后委托补足调查权限。"));
        Say(438,TEXT("Esc    先不决定"),Ash);
        Main(P.Row==Buried?TEXT("Enter    确认私藏"):TEXT("Enter    确认上交"));
    }
    if(!V->Report.IsEmpty())Type(V->Report,X,Y+675,1232,19,Warm,Heavy,.5f);
}
