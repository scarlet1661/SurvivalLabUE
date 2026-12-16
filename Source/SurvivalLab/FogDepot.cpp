#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogCareer.h"
#include "FogStyle.h"
#include "Misc/EngineVersion.h"

void ARidgeHUD::Depot(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    if(!V)return;
    const auto& L=V->Ledger;
    const bool Dormant=V->Suspended();
    const float X=(Width-1210)*.5f,Y=(Height-658)*.5f;
    const int32 ChoiceIndex=PC->Choice;
    if(PC->Page==EFogPage::Depot){Departure(PC);return;}
    if(PC->Page==EFogPage::LinePlan){LinePlan(PC);return;}
    const float R=X+1168;
    auto Feedback=[&]()
    {
        if(!V->Report.IsEmpty())Label(V->Report,X+34,Y+608,18,Warm);
    };
    if(PC->Page==EFogPage::Warehouse)
    {
        PaperWindow(X,Y,1210,658,TEXT("个人仓库"),TEXT("LOGISTICS     /     库存与交易"));
        Label(Credit(L.Credits),X+795,Y+26,23,Paper);
        Box(R-137,Y+19,145,43,TEXT("Tab    返回"),EKeys::Tab);
        Label(TEXT("物资"),X+85,Y+104,17,Ash);Label(TEXT("单价"),X+344,Y+104,17,Ash);
        Label(TEXT("库存"),X+457,Y+104,17,Ash);Label(TEXT("合计"),X+555,Y+104,17,Ash);
        for(int I=0;I<Fog::Slots;++I)
        {
            const float T=Y+140+I*47;
            const auto& Item=Fog::Goods(I);
            const auto Tint=L.Stock[I]?Ivory:Ash;
            SelectRow(X+29,T,658,46,I,ChoiceIndex);
            StockArt(I,X+40,T+2,42);
            Label(Item.Title,X+86,T+10,19,Tint);Label(Item.Short,X+263,T+14,15,Ash);
            Label(Format(Item.Value),X+344,T+12,17,Tint);
            Label(Format(L.Stock[I]),X+457,T+12,17,Tint);
            Label(Credit(Item.Value*L.Stock[I]),X+555,T+12,17,Tint);
        }
        Box(X+30,Y+544,273,45,TEXT("Enter    卖出所选 1 件"),EKeys::Enter,true);
        Box(X+313,Y+544,374,45,TEXT("Y    全部出售     ")+Credit(L.Value()),EKeys::Y);
        const float B=X+738;
        Ink(B-26,Y+105,B-26,Y+596,Rule);
        Label(TEXT("收购订单"),B,Y+104,23,Ivory);
        const int32 Wanted=Fog::Requested(L);
        const bool Delivered=L.Delivery==L.Returns;
        Label(Delivered?TEXT("订单已完成，下次成功撤离后更新。"):
            FString::Printf(TEXT("%s  × 2      库存 %d     /     %s"),Fog::Goods(Wanted).Title,L.Stock[Wanted],*Credit(Fog::Offer(L))),B,Y+149,18,Paper);
        Box(B,Y+190,437,46,Delivered?TEXT("本期已交付"):TEXT("V    交付两件"),EKeys::V,!Delivered&&L.Stock[Wanted]>=2);
        Label(TEXT("携行改装"),B,Y+269,23,Ivory);
        Label(FString::Printf(TEXT("背包  %d 格    /    %d kg       扩容等级 %d"),L.Tier*3+20+L.BonusSpace(),L.Tier*2+17,L.Tier),B,Y+311,18,Paper);
        Box(B,Y+352,437,43,L.Tier<3?TEXT("U   增加 3 格与 2 kg    ")+Credit(1600+1100*L.Tier):TEXT("背包已达最大容量"),EKeys::U);
        Box(B,Y+407,437,43,L.Locker?TEXT("已启用保险仓    可保护一件物资"):TEXT("I     解锁保险仓     2,500 CR"),EKeys::I,L.Locker!=0);
        Label(TEXT("出售前可先看工坊配方，保留所需材料。"),B,Y+489,17,Ash);
        Box(B,Y+544,437,45,TEXT("R    打开工坊"),EKeys::R);
        Feedback();return;
    }
    if(PC->Page==EFogPage::Contracts||PC->Page==EFogPage::Workshop)
    {
        const bool Workbench=PC->Page==EFogPage::Workshop;
        PaperWindow(X,Y,1210,658,Workbench?TEXT("基地工坊"):TEXT("行动委托"),Workbench?TEXT("WORKSHOP      /     单次携行组件"):TEXT("DISPATCH     /     成功撤离后结算"));
        Box(R-137,Y+19,145,43,TEXT("Esc    返回"),EKeys::Escape);
        const float B=X+541;
        const int32 Id=FMath::Clamp(ChoiceIndex,0,3);
        for(int I=0;I<4;++I)
        {
            const float T=Y+110+I*112;
            const bool Selected=Workbench?I==V->Module:(I<Fog::Guilds?I:-1)==V->Contract;
            SelectRow(X+30,T,440,108,I,Id);
            Label(FString::Printf(TEXT("0%d"),I+1),X+52,T+37,25,I==Id?Brass:Ash);
            Label(Workbench?Fog::Recipe(I).Name:Fog::Sponsor(I<Fog::Guilds?I:-1),X+125,T+18,23,Ivory);
            if(Workbench)Label(FString::Printf(TEXT("库存  %d     /    声望要求  %d"),L.Modules[I],Fog::Recipe(I).Level),X+125,T+63,16,Ash);
            else Label(I<Fog::Guilds?FString::Printf(TEXT("完成  %d     /    %s"),L.Completed[I],L.Completed[I]<3?TEXT("系列委托"):TEXT("常驻委托")):TEXT("无强制目标"),X+125,T+63,16,Ash);
            if(Selected)Label(Workbench?TEXT("已装配"):TEXT("已接取"),X+374,T+20,16,Moss);
        }
        Ink(B-34,Y+108,B-34,Y+571,Rule);
        Label(FString::Printf(TEXT("行动声望    %d"),L.Standing()),B,Y+125,19,Brass);
        if(Workbench)
        {
            const auto& Device=Fog::Recipe(Id);
            Label(Device.Name,B,Y+179,35,Ivory);Label(Device.Effect,B,Y+234,21,Paper);
            for(int I=0;I<2;++I)
            {
                const int Item=I?Device.B:Device.A;
                const int Need=I?1:Device.Qty;
                const float T=Y+304+65*I;
                CargoIcon(Item,B,T-4,34,Paper);
                Label(Fog::Goods(Item).Title,B+65,T,21,Ivory);
                Label(FString::Printf(TEXT("库存  %d     /     需要  %d"),L.Stock[Item],Need),B+374,T+1,19,L.Stock[Item]>=Need?Moss:Warm);
            }
            Label(TEXT("制作会消耗仓库原料。组件装配后，正式出击时消耗一件。"),B,Y+453,16,Ash);
            Box(B,Y+514,209,51,TEXT("X     制作并装配"),EKeys::X);
            Box(B+219,Y+514,206,51,V->Module==Id?TEXT("Enter    卸下"):TEXT("Enter   装配"),EKeys::Enter,true);
            Box(B+435,Y+514,190,51,TEXT("Tab    仓库"),EKeys::Tab);
            Feedback();
        }
        else
        {
            const int Selected=Id==Fog::Guilds?-1:Id;
            const int Done=Selected<0?0:L.Completed[Selected];
            const auto& Job=Fog::ContractInfo(Selected,Done);
            Label(Job.Name,B,Y+178,36,Ivory);
            Label(Job.Text,B,Y+239,21,Paper);
            if(Selected>=0)
            {
                for(int Step=0;Step<4;++Step)
                {
                    const float Lx=B+Step*154;
                    const FLinearColor Color=Done>Step&&Step<3?Moss:FMath::Min(Done,3)==Step?Brass:Ash;
                    Panel(Lx,Y+311,143,3,Color);
                    Label(Fog::ContractInfo(Selected,Step).Name,Lx,Y+335,17,Color);
                }
                Label(TEXT("本档难度报酬"),B,Y+414,18,Ash);
                Label(TEXT("+ ")+Credit(Job.Reward+240*V->Level),B+205,Y+405,27,Warm);
            }
            else Label(TEXT("不领取委托奖金，可自由搜集和撤离。"),B,Y+329,20,Ash);
            ActionButton(B,Y+510,624,57,Selected<0?TEXT("Enter     自由行动"):TEXT("Enter     接取本次委托"),EKeys::Enter);
            Label(TEXT("在地图按 7 追踪本次委托。取货区按首次发现计算，放回再取不增加进度。"),X+35,Y+607,17,Ash);
        }
        return;
    }
    const bool Settings=PC->Page==EFogPage::Settings;
    const bool ConfirmSale=PC->Page==EFogPage::SellConfirm;
    const float Lx=(Width-710)*.5f,Ty=(Height-(Settings?454:308))*.5f;
    PaperWindow(Lx,Ty,710,Settings?454:308,Settings?TEXT("行动设置"):ConfirmSale?TEXT("全部出售"):TEXT("退出游戏"),
        Settings?TEXT("PREFERENCES"):TEXT("CONFIRMATION"));
    if(Settings)
    {
        Label(TEXT("视角灵敏度"),Lx+35,Ty+123,20,Ivory);
        Label(FString::Printf(TEXT("%.1f"),PC->Sensitivity),Lx+324,Ty+120,24,Warm,true);
        Box(Lx+435,Ty+109,112,48,TEXT("<    降低"),EKeys::Left);
        Box(Lx+558,Ty+109,115,48,TEXT(">    提高"),EKeys::Right);
        Label(TEXT("游戏音量"),Lx+35,Ty+207,20,Ivory);
        Label(FString::Printf(TEXT("%d%%"),FMath::RoundToInt(PC->Volume*100)),Lx+324,Ty+205,24,Warm,true);
        Box(Lx+435,Ty+192,112,48,TEXT("↓    降低"),EKeys::Down);
        Box(Lx+558,Ty+192,115,48,TEXT("↑    提高"),EKeys::Up);
        Label(TEXT("L 控制或释放视角    /    F1 查看操作    /    F6 进入基地训练场"),Lx+36,Ty+286,17,Ash);
        Box(Lx+35,Ty+357,294,54,TEXT("Home     退出游戏"),EKeys::Home);
        ActionButton(Lx+349,Ty+357,324,54,TEXT("Enter     返回"),EKeys::Enter);
    }
    else
    {
        Label(ConfirmSale?FString::Printf(TEXT("卖出仓库中全部 %d 件物资，预计收入 %s。"),L.Quantity(),*Credit(L.Value())):
            Dormant?TEXT("暂停的行动只保留在本次游戏内，退出将失去这次行动。"):TEXT("确认退出雾线撤离？"),Lx+34,Ty+115,19,Ivory);
        Label(ConfirmSale?TEXT("工坊原料也会被出售。已制作的组件保留。"):TEXT("已结算的仓库与委托进度保留。"),Lx+34,Ty+163,17,Ash);
        Box(Lx+34,Ty+221,283,52,TEXT("Esc    取消"),EKeys::Escape);
        ActionButton(Lx+340,Ty+221,335,52,ConfirmSale?TEXT("Enter    确认全部出售"):TEXT("Enter    确认退出"),EKeys::Enter);
    }
}
