#include "ClinicCanvas.h"
#include "FogAmounts.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"

void FClinicCanvas::Wounds(float X,float Y,float W,int Count)const
{
    if(S.bUnknown){Group(X,Y,W,TEXT("人偶伤情"),TEXT("待检查"));return;}
    TArray<const FClinicWound*> Rows;
    for(auto& Part:S.Parts)for(auto& Wound:Part.Wounds)Rows.Add(&Wound);
    Rows.Sort([](const FClinicWound& A,const FClinicWound& B){return A.Id>B.Id;});
    const int First=FMath::Clamp(UI.Scroll,0,FMath::Max(0,Rows.Num()-Count));
    Group(X,Y,W,TEXT("人偶伤口"),Rows.Num()?FString::Printf(TEXT("%d / %d    滚轮"),First+1,Rows.Num()):TEXT("0"));
    if(Rows.IsEmpty())Text(TEXT("没有伤口"),X,Y+58,W,16,.65f);
    for(int I=0;I<Count&&First+I<Rows.Num();I++)
    {
        const auto& Wound=*Rows[First+I];
        const float T=Y+35+I*44;
        const bool On=S.Selection==Wound.Region&&S.WoundId==Wound.Id;
        Box(X,T,W,39,On?.276f:Over(X,T,W,39)?.232f:.144f);
        if(On)Box(X,T,3,39,.99f);
        Text(FString::Printf(TEXT("#%d   %s"),Wound.Id,*Tables.Regions[Wound.Region].Label),X+10,T+19,106,16,.96f,0,true);
        const FString State=Wound.bBleeding?FString::Printf(TEXT("%s   %.1f / 分"),Wound.bHeavy?TEXT("重"):TEXT("轻"),Wound.Rate()):
            Wound.bHeavy?TEXT("重   已闭合"):TEXT("轻   已闭合");
        Text(State,X+123,T+19,112,15,.84f);
        const FString Result=Wound.bSwollen?TEXT("肿胀"):Wound.bProtected?TEXT("已保护"):
            Wound.bRolled?TEXT("已检查"):Wound.bHeavy?TEXT("检查倒计时  ")+Clinic::Time(1200.-Wound.Age):TEXT("无并发症");
        Text(Result,X+240,T+19,W-251,14,.774f,1);
        Register(X,T,W,39,Tap::Order,Act::SelectWound,Wound.Region,Wound.Id,0,0,
            TEXT("伤口持续 ")+Clinic::Time(Wound.Age)+TEXT("   ·   ")+Result);
    }
}
void FClinicCanvas::Therapy(bool Packed)const
{
    const auto& Job=S.Job;
    if(Packed)
    {
        Wounds(844,149,488,3);
        Group(844,335,488,TEXT("训练药品"),TEXT("给人偶 · 完成扣 1 件"));
        // Physical stacks keep their own serial even when their kind matches.
        int I=0;
        const int First=FMath::Clamp(UI.Tab*12,0,FMath::Max(0,(Bag.Items.Num()-1)/12*12));
        for(int J=First;J<Bag.Items.Num()&&I<12;J++)
        {
            auto& Stack=Bag.Items[J];
            const float X=844+(I%4)*123,Y=372+(I/4)*65;
            const bool On=Stack.Serial==UI.Item;
            Box(X,Y,117,60,On?.31f:Over(X,Y,117,60)?.258f:.16f);
            if(On)Edge(X,Y,117,60,.93f,1.5f);
            Icon(Stack.Kind,X+9,Y+9,27,.89f);
            Number(FString::FromInt(Stack.Count),X+73,Y+19,35,19);
            Text(Tables.Remedies[Stack.Kind].Label,X+8,Y+45,103,15,.916f);
            Register(X,Y,117,60,Tap::Item,Act::None,Stack.Serial,Stack.CaseId,Stack.Cell,0,
                Stack.bReserved?TEXT("此组已预留"):TEXT("选中后按 Enter，或直接拖到身体部位"),!Stack.bReserved);
            ++I;
        }
        if(!I)
        {
            Text(TEXT("缺药 · 从训练背包领取"),844,421,488,18,.746f,.5f);
            SetPage(953,454,270,TEXT("到训练背包领取"),Page::Gear);
        }
        if(Bag.Items.Num()>12)
        {
            Button(844,570,96,28,TEXT("上一页"),Act::None,FMath::Max(0,First/12-1),0,false,{},First>0,Tap::Log);
            Button(1236,570,96,28,TEXT("下一页"),Act::None,First/12+1,0,false,{},First+12<Bag.Items.Num(),Tap::Log);
        }
    }
    else
    {
        Wounds(420,149,392,7);
        Group(420,510,392,TEXT("最近处置"),FString::Printf(TEXT("%d 条"),S.Treated.Num()));
        for(int I=0;I<FMath::Min(4,S.Treated.Num());I++)Text(S.Treated[I],420,563+I*32,390,15,.82f);
        Group(844,149,488,TEXT("人偶诊疗"),FString::Printf(TEXT("余额 %d 训练 CR"),S.Credit));
        for(int I=0;I<Tables.Remedies.Num();I++)
        {
            const auto& R=Tables.Remedies[I];
            const float X=844+I%2*247,Y=189+I/2*63;
            const bool Lit=I==UI.Supply;
            Box(X,Y,241,58,Lit?.297f:Over(X,Y,241,58)?.236f:.147f);
            if(Lit)Box(X,Y,3,58,.93f);
            Icon(I,X+12,Y+14,30,.89f);
            Text(R.Label,X+55,Y+18,126,16,.95f,0,true);
            Text(FString::Printf(TEXT("%d CR    /    %.1f 秒"),R.Cost,R.Duration),X+55,Y+41,167,14,.744f);
            const auto Why=S.Reject(I,S.Selection,S.WoundId);
            if(Why.IsEmpty()&&S.Credit>=R.Cost)Box(X+220,Y+13,8,8,.95f);
            Register(X,Y,241,58,Tap::Supply,Act::None,I,0,0,0,Why);
        }
        Text(TEXT("仅扣训练 CR · 开始即扣费，手动取消不退"),844,591,488,15,.69f);
    }
    const FClinicStack* Stack=Packed?Bag.Find(UI.Item):nullptr;
    const int Kind=Packed?(Stack?Stack->Kind:-1):UI.Supply;
    if(Job.Active())
    {
        const float Left=Job.Remaining/S.WorkSpeed();
        const FString Source=Job.Stack?FString(TEXT("训练药品 ×1 · 已预留")):FString::Printf(TEXT("已扣 %d 训练 CR"),Job.Paid);
        Text(TEXT("人偶 · ")+Tables.Regions[Job.Region].Label+TEXT(" / ")+Tables.Remedies[Job.Item].Label+TEXT(" / ")+Source,
            844,614,408,16,.92f,0,true);
        Text(FString::Printf(TEXT("%.1f 秒"),FogAmount::Tenths(Left)),1258,614,74,16,.94f,1);
        Meter(844,631,488,1.-Job.Remaining/Job.Total,.93f,4);
        Button(844,650,488,41,Job.Stack?TEXT("停止处置 · 不扣药品"):TEXT("停止处置 · 费用不退"),Act::Cancel);
    }
    else if(Tables.Remedies.IsValidIndex(Kind))
    {
        int Region=S.Selection,Id=S.WoundId;
        auto Why=S.bUnknown?FString(TEXT("人偶伤情待查")):S.Reject(Kind,Region,Id,Packed);
        if(Why.IsEmpty()&&!Packed&&Tables.Remedies[Kind].Cost>S.Credit)Why=TEXT("余额不足");
        if(Stack&&Stack->bReserved)Why=TEXT("已预留");
        if(Why.IsEmpty())S.Match(Kind,Region,Id,!Packed);
        const TCHAR* Cases[]={TEXT("口袋"),TEXT("背包"),TEXT("胸挂"),TEXT("保险箱")};
        const FString Source=Stack?FString::Printf(TEXT("训练%s ×1"),Stack->CaseId>=0&&Stack->CaseId<4?Cases[Stack->CaseId]:TEXT("物资")):
            FString::Printf(TEXT("%d 训练 CR"),Tables.Remedies[Kind].Cost);
        const FString Where=Tables.Regions[Region].Label+(Id>0?FString::Printf(TEXT(" #%d"),Id):FString());
        Text(TEXT("人偶 · ")+Where+TEXT("   /   ")+Tables.Remedies[Kind].Label+TEXT("   /   ")+Source,844,621,488,16,.88f,0,true);
        Button(844,650,488,41,Why.IsEmpty()?FString(Packed?TEXT("给人偶用药"):TEXT("确认诊疗")):Why,Packed?Act::Packed:Act::Buy,
            Packed?UI.Item:Kind,Region,Why.IsEmpty(),Why,Why.IsEmpty(),Tap::Order,Id);
    }
    else if(Packed)
    {
        if(Tables.Regions.IsValidIndex(S.Selection))Text(TEXT("人偶 · ")+Tables.Regions[S.Selection].Label+
            (Bag.Items.IsEmpty()?TEXT("    缺少训练药品"):TEXT("    请选择训练药品")),844,621,488,16,.88f,0,true);
        SetPage(844,650,488,TEXT("查看诊疗服务"),Page::Supply);
    }
}

void FClinicCanvas::Recovery()const
{
    const auto Why=S.StationBlock();
    const bool Running=S.Station>0.;
    Group(844,149,488,TEXT("输注站"),FString::Printf(TEXT("%d CR"),S.Credit));
    Text(FString::Printf(TEXT("已恢复 %.1f  /  60"),S.Restored),844,208,245,18,.93f,0,true);
    Text(Running?FString::Printf(TEXT("%.1f 秒"),FogAmount::Tenths(S.Station)):S.Assisted>0?
        FString::Printf(TEXT("辅助恢复 %.1f 秒"),FogAmount::Tenths(S.Assisted)):Why,1084,208,248,16,.81f,1);
    Meter(844,232,488,Running?1.-S.Station/30.:S.Restored/60.,.88f,5,24);
    Text(S.StationNote,844,260,488,16,.73f);
    Button(844,284,488,42,Running?TEXT("中断输注"):TEXT("输注 30 秒     −2,500 CR"),Act::Station,0,0,
        Running,Running?TEXT("中断不退款，保留已经恢复的生命"):Why,Running||Why.IsEmpty());
    Group(844,360,488,TEXT("队友协助"),S.bHelp?TEXT("在线"):TEXT("离线"));
    Button(844,400,151,39,S.bHelp?TEXT("关闭协助"):TEXT("开启协助"),Act::Help,0,0,S.bHelp,{},S.Alive());
    Button(1000,400,164,39,S.bCarried?TEXT("放下人偶"):TEXT("背起人偶"),Act::Carry,0,0,S.bCarried,
        TEXT("需有队友协助，且人偶不在执行处置"),S.Alive()&&S.bHelp&&!S.Busy());
    Button(1169,400,163,39,TEXT("唤醒"),Act::Assist,0,0,false,TEXT("失去意识、生命至少 20 且定时昏迷已结束"),
        S.bHelp&&S.Alive()&&S.Awareness<25&&S.Blackout<=0&&S.HP>=20);
    const bool Exiting=S.Extract>0.;
    Group(844,473,488,TEXT("撤离"),S.bExtracted?TEXT("已撤离"):Exiting?FString::Printf(TEXT("%.1f 秒"),FogAmount::Tenths(S.Extract)):TEXT("+500 CR"));
    Meter(844,523,488,S.bExtracted?1.f:Exiting?1.f-S.Extract/15.:0.f,.93f,4,15);
    Button(844,553,488,42,Exiting?TEXT("中止撤离"):TEXT("开始撤离     15 秒"),Act::Evacuate,0,0,Exiting,
        TEXT("能自行移动或由队友背负时可撤离"),Exiting||(S.Alive()&&!S.Busy()&&(S.bCarried||S.Abilities().bMove)));
    Group(844,618,488,TEXT("持续效果"));Timers(844,665,488);
}
