#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "FogRun.h"
#include "FogContractChoice.h"
#include "FogStyle.h"
#include "FogWorkshop.h"
#include "Misc/EngineVersion.h"

void ARidgeHUD::Depot(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    if(!V)return;
    const auto& L=V->Ledger;
    const bool Dormant=V->Suspended();
    if(PC->Page==EFogPage::Fabricate){WorkDesk(PC);return;}
    if(PC->Page==EFogPage::Watch){NightDesk(PC);return;}
    if(PC->Page==EFogPage::Depot){Departure(PC);return;}
    if(PC->Page==EFogPage::Itinerary){Itinerary(PC);return;}
    if(PC->Page==EFogPage::LinePlan){LinePlan(PC);return;}
    const float X=Width*.5f-648,Y=(Height-768)*.5f;
    const bool Preset=PC->Page==EFogPage::Presets;
    const bool Workshop=Preset||PC->Page==EFogPage::Workshop;
    if(PC->AtFittingDesk()){Outfit(PC);return;}
    if(PC->Page==EFogPage::Market){Market(PC);return;}
    if(PC->Page==EFogPage::Bench){Armory(PC);return;}
    const bool Contract=PC->Page==EFogPage::Contracts;
    if(Workshop||Contract)
    {
        Panel(0,0,Width,Height,Opacity(FogBlack,.90f));
        Wash(0,0,Width,Height,Opacity(SteelPlate,.23f),Ghost,true);
        NavBar(PC,X,0,1296);
        ChartPrint(X,Y+88,1054,58,.57f,.55f,.46f);
        Wash(X,Y+88,1054,58,Opacity(Carbon,.77f),Ghost);
        if(Preset&&V->PresetPane.Open){V->PresetPane.Draw(*this,X,Y);return;}
        if(Preset)Box(X+882,Y+96,228,42,TEXT("G  配装方案"),EKeys::G,true);
        Type(Preset?TEXT("行动预设"):Workshop?TEXT("组件配方"):TEXT("行动委托"),X+9,Y+118,181,35,Ivory,Heavy);
        Type(Workshop?FString::Printf(TEXT("行动声望   %d      /      携行组件"),L.Standing()):
            FString::Printf(TEXT("行动声望   %d      /      当前  %s"),L.Standing(),Fog::Sponsor(V->Contract)),
            X+197,Y+122,533,17,Paper);
        if(Contract)
        {
            Type(TEXT("按委托要求撤离交付 · 可同时做复线"),X+573,Y+122,334,16,SeaGlass);
            if(!Dormant)Box(X+925,Y+96,209,42,TEXT("O  行程图"),EKeys::O);
        }
        if(Workshop&&!Preset)
        {
            const bool Pin=L.Recipe==FogStore::Device+PC->Choice;
            Box(X+530,Y+96,182,42,Pin?TEXT("Z   取消备料"):TEXT("Z   固定备料"),EKeys::Z,Pin);
            Box(X+724,Y+96,184,42,PC->WorkTrail.IsEmpty()?TEXT("N   船上制造"):TEXT("N   原配方"),EKeys::N);
            Box(X+928,Y+96,204,42,TEXT("K   穿戴升级"),EKeys::K);
        }
        Box(X+1152,Y+96,144,42,TEXT("Esc  返回"),EKeys::Escape);
    }
    const float T=Y+165;
    if(Workshop||Contract)
    {
        const int Pick=FMath::Clamp(PC->Choice,0,3);
        const float B=X+464;
        for(int I=0;I<4;++I)
        {
            const float A=T+I*129;
            const int Id=I==Fog::Guilds?-1:I;
            const bool Equipped=Workshop?V->Module==I:V->Contract==Id;
            const auto C=I==Pick?Brass:Paper;
            Wash(X,A,441,119,Workshop?SeaInk:Shade,Shade);
            SelectRow(X,A,441,119,I,Pick);
            if(Workshop)GearArt(I,X+12,A+9,101);
            else
            {
                Scenic(I==0?0:I==1?2:I==2?3:1,X+5,A+3,126,113);
                Wash(X+72,A+3,60,113,Ghost,Shade);
            }
            Type(Workshop?Fog::Recipe(I).Name:Fog::Sponsor(Id),X+149,A+40,192,22,I==Pick?Ivory:Paper,Heavy);
            if(Equipped)Type(Workshop?TEXT("已装配"):Id<0?TEXT("当前"):
                Fog::DistrictRaid(V->MapId)?TEXT("保留中"):TEXT("已接取"),X+336,A+40,84,15,Moss,Heavy,1);
            if(Workshop)
            {
                const int Need=Fog::Recipe(I).Level;
                Type(Preset?FString::Printf(TEXT("可用  %d  件"),L.Modules[I]):
                    FString::Printf(TEXT("库存  %d      /      所需声望  %d"),L.Modules[I],Need),X+149,A+80,263,16,Preset||L.Standing()>=Need?Ash:Warm);
            }
            else Type(Id<0?FString(TEXT("自选目标")):FString::Printf(TEXT("已完成  %d     /     %s"),L.Completed[I],
                L.Completed[I]<3?TEXT("系列委托"):TEXT("常驻委托")),X+149,A+80,265,16,C);
        }
        Type(TEXT("方向键或鼠标选择"),X,T+541,414,16,Ash);
        Plate(B,T,832,507,Shade,18);
        if(Workshop)
        {
            const auto& Device=Fog::Recipe(Pick);
            const bool Materials=L.Stock[Device.A]>=Device.Qty&&L.Stock[Device.B]>=1;
            const bool Qualified=L.Standing()>=Device.Level;
            const bool On=V->Module==Pick;
            if(Preset)
            {
                const bool Trial=V->bPractice,Ready=On||Trial||L.Modules[Pick]>0;
                // Lay out the supply card like a parts manifest. On the right
                // the actual model can be compared against a quiet ruled field.
                Wash(B,T,832,365,SeaInk,Ghost,true);
                ChartPrint(B,T,832,365,.68f,.5f,.78f);
                Wash(B,T,832,365,Opacity(SeaInk,.96f),Opacity(SeaInk,.27f));
                const float Entry=FMath::SmoothStep(0.f,1.f,OpenPaper);
                for(int Side=0;Side<2;++Side)
                {
                    const float U=B+441+Side*354;
                    for(int I=0;I<15;++I)
                        Panel(U-(Side?1:0)*(I%7?5:14),T+42+I*20,I%7?5:14,1,Opacity(SeaGlass,I%7?.37f:.72f));
                }
                Panel(B,T,4,62+Entry*131,Brass);
                GearArt(Pick,B+443,T+7,350);
                Type(Trial?TEXT("演练试用"):TEXT("携行组件"),B+38,T+56,263,17,Brass,Heavy);
                Type(Device.Name,B+36,T+121,416,37,Ivory,Heavy);
                Type(Device.Effect,B+38,T+179,470,19,Paper);
                Type(On?TEXT("已装配"):Trial?TEXT("不消耗库存"):FString::Printf(TEXT("储物柜可用    %d 件"),L.Modules[Pick]),
                    B+38,T+282,350,19,Ready?Moss:Warm,Heavy);
                Panel(B+35,T+370,762,1,Rule);
                Panel(B+35,T+370,Entry*122,2,Ready?SeaGlass:Brass);
                Type(Trial?TEXT("本局可免费试用"):TEXT("正式出击消耗一件，可随时卸下。"),B+38,T+435,402,16,Paper);
                if(Ready)ActionButton(B+485,T+404,310,60,On?TEXT("Enter  卸下"):Trial?TEXT("Enter  试用"):TEXT("Enter  装配"),EKeys::Enter);
                else Type(TEXT("缺 1 件，演练可试用"),B+485,T+435,310,18,Ash,Heavy,1);
                if(!V->Report.IsEmpty())Type(V->Report,B,T+541,820,17,Warm);
                return;
            }
            const int Active=PC->WorkMaterial==Device.A||PC->WorkMaterial==Device.B?PC->WorkMaterial:
                L.Stock[Device.A]>=Device.Qty&&!L.Stock[Device.B]?Device.B:Device.A;
            ChartPrint(B,T,832,148,.54f,.31f);
            Wash(B,T,832,148,SteelPlate,Opacity(SeaInk,.14f));
            Vignette(B+678,T+74,147,74,Opacity(SeaGlass,.19f));
            GearArt(Pick,B+603,T+2,148);
            Glyph(Icon::Module,B+28,T+15,22,Brass);
            const FString Rank=Qualified?FString(Materials?TEXT("材料已齐"):TEXT("已解锁")):
                FString::Printf(TEXT("还差 %d 点声望    /    完成委托解锁"),Device.Level-L.Standing());
            Type(FString::Printf(TEXT("组件  %02d     /     %s"),Pick+1,*Rank),B+63,T+26,490,16,Qualified?Warm:Alert);
            Type(Device.Name,B+29,T+72,522,34,Ivory,Heavy);
            Type(Device.Effect,B+30,T+115,540,18,Paper);
            Type(TEXT("制作材料"),B+29,T+160,110,16,Paper,Heavy);
            Type(TEXT("单击材料查看来源和用途"),B+145,T+160,355,15,Ash);
            for(int I=0;I<2;++I)
            {
                const int Item=I?Device.B:Device.A,Need=I?1:Device.Qty;
                const float A=B+29+I*394;
                const bool Ready=L.Stock[Item]>=Need,Focus=Item==Active;
                const bool Hover=Over(A,T+174,379,89);
                const auto Accent=Focus?Brass:Hover?Paper:Rule;
                const float Light=Highlight(A,T+174,Hover);
                Wash(A,T+174,379,89,Focus?SelectedInk:FMath::Lerp(SteelPlate,TabFill,Light),Shade);
                Panel(A,T+174,3,89,Accent);
                StockArt(Item,A+8,T+179,78);
                Type(Fog::Goods(Item).Title,A+99,T+201,177,19,Ivory,Heavy);
                Type(FString::Printf(TEXT("持有 %d     /     需要 %d"),L.Stock[Item],Need),A+99,T+237,188,16,Ready?Moss:Warm);
                Meter(A+99,T+251,173,3,float(L.Stock[Item])/FMath::Max(Need,1),Ready?Moss:Brass,Need);
                if(Ready)Glyph(Icon::Check,A+328,T+206,25,Moss);
                else Type(FString::Printf(TEXT("缺 %d"),Need-L.Stock[Item]),A+291,T+218,66,17,Warm,Heavy,1);
                Buttons.Add({{A,T+174},{379,89},EKeys::F10,Item});
                if(Focus)
                {
                    Panel(A,T+262,379,2,Brass);
                    Panel(A+188,T+264,2,13,Brass);
                }
            }
            Panel(B+29,T+277,773,64,Opacity(SelectedInk,.48f));
            Type(Fog::Goods(Active).Title,B+43,T+299,158,17,Ivory,Heavy);
            Type(TEXT("可能出产"),B+43,T+324,150,15,Ash);
            Panel(B+209,T+288,1,42,Rule);
            SupplyPlates(Active,L.Stock[Active],Active==Device.A?Device.Qty:1,B+217,T+280,585,B,T,832);
            MaterialUses(PC,B+16,T+357,Active,FogStore::Device+Pick);
            Panel(B+30,T+408,771,1,Rule);
            if(Materials&&Qualified)ActionButton(B+30,T+425,323,54,TEXT("X    制作并装配"),EKeys::X);
            else Box(B+30,T+425,323,54,TEXT("X  制作并装配"),EKeys::X);
            Box(B+365,T+425,229,54,On?TEXT("Enter  卸下"):V->bPractice?TEXT("Enter  试用"):TEXT("Enter  装配"),EKeys::Enter,On||V->bPractice||L.Modules[Pick]>0);
            Box(B+605,T+425,193,54,TEXT("Tab  储物柜"),EKeys::Tab);
            Type(!V->Report.IsEmpty()?V->Report:V->bPractice?TEXT("演练可直接试用组件，制作仍会消耗原料。"):
                TEXT("每次行动可装配一件组件。"),B,T+541,820,17,V->Report.IsEmpty()?Ash:Warm);
        }
        else
        {
            const Fog::FContractPick OrderPick(*V,Pick);
            const int Guild=OrderPick.Guild,Done=OrderPick.Done;
            const auto& Job=OrderPick.Job();
            const bool Street=Fog::DistrictRaid(V->MapId);
            if(Pick==3&&Fog::DistrictRaid(V->MapId))StreetCard(V->MapId,B,T,832,212);
            else if(Pick==3)Scenic(V->MapId,B,T,832,212);
            else Scenic(Pick==0?0:Pick==1?2:3,B,T,832,212,Pick==1?.28f:.54f);
            Wash(B,T,832,212,Opacity(Carbon,.97f),Ghost);
            Wash(B,T,832,30,Opacity(Dark,.42f),Ghost,true);
            Panel(B,T,4,212,Brass);
            Wash(B,T+55,832,158,Ghost,Shade,true);
            Type(Fog::Sponsor(Guild),B+30,T+48,331,19,Warm,Heavy);
            const TCHAR* State=OrderPick.Current?(Guild>=0?(Street?TEXT("保留中"):TEXT("已接取")):TEXT("当前")):
                Guild<0?TEXT("预览"):OrderPick.Replacing?TEXT("可改接"):TEXT("可接取");
            Type(State,B+560,T+48,238,18,OrderPick.Current?Moss:Warm,Heavy,1);
            Type(Job.Name,B+28,T+118,656,42,Ivory,Heavy);
            Type(Job.Text,B+31,T+176,765,19,Ivory);
            if(Guild>=0)
            {
                for(int I=0;I<4;++I)
                {
                    const float A=B+31+I*196;
                    const auto Tone=Done>I&&I<3?Moss:I==FMath::Min(Done,3)?Brass:Ash;
                    const bool Passed=I<3&&Done>I,Current=I==FMath::Min(Done,3);
                    if(Current)Wash(A,T+251,183,60,SelectedInk,Opacity(SelectedInk,.14f),true);
                    Panel(A,T+250,183,3,Rule);
                    if(Passed||Current)Panel(A,T+250,183*FMath::SmoothStep(0.f,1.f,OpenPaper),3,Tone);
                    if(Passed)Glyph(Icon::Check,A+4,T+274,22,Tone);
                    else Type(FString::Printf(TEXT("%02d"),I+1),A+4,T+285,28,22,Tone,Dial);
                    Type(Fog::ContractInfo(Guild,I).Name,A+37,T+285,143,18,Current?Ivory:Tone,Current?Heavy:Body);
                }
                const int Required=Done<3?0:Guild==1?1:Guild==2?2:0;
                const bool MultiArea=(Guild==0&&Done!=1)||(Guild==2&&Done>=3);
                FString DeliveryTerms=MultiArea?TEXT("同区只计一次"):TEXT("");
                if(Required)
                {
                    if(!DeliveryTerms.IsEmpty())DeliveryTerms+=TEXT("  ·  ");
                    DeliveryTerms+=Required==1?TEXT("警戒或风暴"):TEXT("仅风暴");
                    if(Required>V->Level)DeliveryTerms+=TEXT("  ·  回整备调难度");
                }
                if(!DeliveryTerms.IsEmpty())Type(DeliveryTerms,B+33,T+355,472,17,Required>V->Level?Warm:Paper);
                if(Street)Type(TEXT("行程图换至北岭或沉泵湾"),B+509,T+355,290,16,Warm,Heavy,1);
                else if(OrderPick.Current)Type(FString(TEXT("行动中  "))+PC->KeyName(EKeys::Seven)+TEXT("  追踪委托"),B+509,T+355,290,16,Ash,Body,1);
                else if(OrderPick.Replacing)Type(FString(TEXT("将替换  "))+Fog::ContractInfo(V->Contract,L.Completed[V->Contract]).Name,B+509,T+355,290,16,Warm,Body,1);
                Wash(B+18,T+405,389,83,Opacity(Moss,.078f),Ghost);
                Panel(B+18,T+405,2,83,Moss);
                Type(Street?TEXT("其他地区报酬"):V->bPractice?TEXT("演练预估"):TEXT("达标撤离时自动交付"),B+30,T+424,238,16,Paper);
                if(!V->bPractice&&Job.Ammo!=INDEX_NONE)Type(TEXT("+ ")+FogStore::Label(Job.Ammo),B+247,T+461,164,18,Moss);
                Type(TEXT("+ ")+Credit(Job.Reward+240*V->Level),B+30,T+461,248,29,Moss,Dial);
            }
            else
            {
                Type(TEXT("无委托奖金"),B+29,T+271,680,25,Ivory,Heavy);
                Type(TEXT("物资、复线交件和撤离照常结算"),B+30,T+330,745,17,Paper);
            }
            ActionButton(B+421,T+416,377,63,OrderPick.Action(),EKeys::Enter);
            if(V->bPractice)Type(TEXT("演练不保存进度，不发报酬"),B,T+541,814,16,Warm);
        }
        return;
    }

    const bool Settings=PC->Page==EFogPage::Settings;
    if(PC->EditingKeys()){KeyPanel(PC);return;}
    const bool Sale=PC->Page==EFogPage::SellConfirm,Single=Sale&&PC->SaleItem>=0;
    const bool Protected=Single||(Sale&&L.Recipe>=0&&[&L](){
        for(int K=0;K<FogStore::Device;++K)if(L.Count(K)>0&&L.Needed(K)>0)return true;
        return false;
    }());
    const float A=(Width-736)*.5f,U=(Height-(Settings?447:326))*.5f;
    PaperWindow(A,U,736,Settings?447:326,Settings?TEXT("行动设置"):Single?TEXT("备料提醒"):Sale?TEXT("出售全部原料"):TEXT("退出游戏"),
        Settings?TEXT("显示与操作"):Sale?(PC->bConsigning?TEXT("寄售"):TEXT("回收")):TEXT("请确认操作"));
    if(Settings)
    {
        Controls(A+34,U+103,668,PC);
        Panel(A+35,U+265,665,1,Rule);
        Box(A+35,U+282,248,44,PC->bCompass?TEXT("O  指南针    开"):TEXT("O  指南针    关"),EKeys::O,PC->bCompass);
        Box(A+294,U+282,200,44,PC->bLargePrint?TEXT("T  文字    加大"):TEXT("T  文字    标准"),EKeys::T,PC->bLargePrint);
        Box(A+505,U+282,195,44,TEXT("K   按键设置"),EKeys::K);
        Box(A+35,U+359,272,53,TEXT("Home  退出游戏"),EKeys::Home);
        ActionButton(A+320,U+359,380,53,TEXT("Enter  返回"),EKeys::Enter);
        return;
    }
    Glyph(Sale?Icon::Wallet:Icon::Alert,A+34,U+113,43,Warm);
    if(Sale)
    {
        const bool Listing=Single&&PC->bConsigning;
        const auto State=L.Shelves.IsValidIndex(PC->SaleRow)?L.Shelves[PC->SaleRow].State:L.OverflowPiece(PC->SaleItem);
        const int Total=!Single?L.Value():Listing?FogStore::ConsignValue(PC->SaleItem,State):FogStore::Resale(PC->SaleItem,State);
        Type(FString::Printf(TEXT("%s ×%d     +%s"),Single?*FogStore::Label(PC->SaleItem):TEXT("全部原料"),
            Single?1:L.Quantity(),*Credit(Total)),A+97,U+119,606,21,Ivory,Heavy);
        Type(Listing?TEXT("下场正式行动结束后到账    当前余额 ")+Credit(L.Credits):
            TEXT("立即到账 · 无法撤销    回收后余额 ")+Credit(L.Credits+Total),A+97,U+157,606,17,Warm);
        Type(Protected?FString::Printf(TEXT("「%s」仍需这批材料"),*FogWorks::Plan(L,L.Recipe).Name):
            TEXT("保留加工件、组件与装备"),A+97,U+197,603,17,Ash);
    }
    else
    {
        Type(Dormant?TEXT("退出会丢失尚未结算的暂存行动。"):TEXT("确认退出雾线撤离？"),A+97,U+136,606,21,Ivory,Heavy);
        Type(TEXT("已结算的物资和委托进度会保留"),A+97,U+185,603,17,Ash);
    }
    Box(A+34,U+238,265,53,TEXT("Esc  取消"),EKeys::Escape);
    ActionButton(A+313,U+238,389,53,Single?(PC->bConsigning?TEXT("Enter  仍然寄售"):TEXT("Enter  仍然回收")):Sale?TEXT("Enter  确认全部回收"):TEXT("Enter  确认退出"),EKeys::Enter);
}
