#include "ClinicCanvas.h"
#include "FogAmounts.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"

FClinicCanvas::FIndicators FClinicCanvas::Indicators(const FClinicRecord& Record)
{
    FIndicators Out;
    if(Record.bUnknown)return Out;
    int Heavy=0,Light=0,Bones=0,Swollen=0,Locks=0;
    double Worst=0.;
    for(int I=0;I<Record.Parts.Num();I++)
    {
        const auto& Part=Record.Parts[I];
        if(Part.Fracture&&!Part.bLost)Bones++;
        if(Part.bLocked&&!Part.bLost)Locks++;
        for(const auto& Wound:Part.Wounds)
        {
            if(Wound.bSwollen)Swollen++;
            if(Wound.bBleeding){if(Wound.bHeavy)Heavy++;else Light++;}
        }
        Worst=FMath::Max(Worst,Record.Pain(I));
    }
    const auto Ability=Record.Abilities();
    auto Add=[&](int N,const TCHAR* Tag,const TCHAR* Hint)
    {
        if(N>0)Out.Add(FIndicator{N,Tag,Hint});
    };
    Add(Heavy,TEXT("重出血"),TEXT("H · 每个重伤单独流失生命，加压绷带每次处理一处"));
    Add(Light,TEXT("轻出血"),TEXT("B · 绷带每次处理一处轻出血"));
    Add(Bones,TEXT("骨折"),TEXT("F · 夹板每次减轻一级，断裂需要两次"));
    Add(Swollen,TEXT("肿胀"),TEXT("S · 此处暂停恢复，可选择对应伤口处理"));
    Add(Locks,TEXT("局部锁定"),TEXT("局部危急，需要辅助恢复至四分之一"));
    Add(Record.bGlobalLock,TEXT("全身锁定"),TEXT("全身恢复暂停，输注达到 25 生命后解除"));
    Add(Worst>10,TEXT("疼痛"),TEXT("局部疼痛会影响持枪"));
    Add(Record.Dizziness>0,TEXT("眩晕"),TEXT("视野模糊，持枪与处置变慢"));
    Add(Record.Fear>0,TEXT("恐惧"),TEXT("持枪不稳，随时间缓解"));
    Add(Record.Confusion>10,TEXT("混乱"),TEXT("降低意识与处置速度"));
    Add(Record.HP<80,TEXT("失血"),TEXT("生命低于 80，影响供氧"));
    Add(Record.Shock>55,TEXT("休克"),TEXT("意识和肢体功能下降"));
    Add(Record.Fatigue>70,TEXT("疲惫"),TEXT("降低活动能力，休息可恢复"));
    Add(Record.Food<20,TEXT("饥饿"),TEXT("饱腹偏低，耗尽后持续损失生命"));
    Add(Record.Water<20,TEXT("缺水"),TEXT("水分偏低，耗尽后持续损失生命"));
    Add(Record.Alcohol>0,TEXT("镇静"),TEXT("镇痛并降低清醒程度"));
    Add(Record.Painkiller>0,TEXT("镇痛"),TEXT("疼痛抑制生效中"));
    Add(Record.Cigarette>0,TEXT("吸烟"),TEXT("恐惧衰减加快"));
    Add(Record.Overdrive>0,TEXT("超载"),TEXT("短时间清除恐惧、混乱和眩晕"));
    Add(Record.Assisted>0||Record.Station>0,TEXT("血液恢复"),TEXT("辅助恢复优先于强化剂"));
    Add(Record.Booster>0,TEXT("强化"),TEXT("加速基础恢复，无法解除恢复锁定"));
    Add(Record.Job.Active(),TEXT("处置中"),TEXT("处置目标已锁定"));
    Add(Record.bSeated,TEXT("坐姿"),TEXT("可以在安全状态下进入输注"));
    Add(!Ability.bAwake&&!Record.bDead,TEXT("失去意识"),TEXT("无法自主行动，队友可协助"));
    return Out;
}

void FClinicCanvas::Conditions(float X,float Y,float W)const
{
    const auto& Record=Control.Page==Page::Self?Player:S;
    if(Record.bUnknown)return;
    const auto ActiveFlags=Indicators(Record);
    if(ActiveFlags.IsEmpty()){Text(TEXT("未发现异常"),X,Y+12,W,16,.63f);return;}
    // Keep even a fully populated status strip above the footer at y=704.
    const int Columns=ActiveFlags.Num()>20?6:5;
    const float Width=W/Columns;
    const float Step=FMath::Min(28.f,(704.f-Y)/FMath::DivideAndRoundUp(ActiveFlags.Num(),Columns));
    for(int I=0;I<ActiveFlags.Num();++I)
    {
        const auto& Entry=ActiveFlags[I];
        const FString Value=Entry.Count>1?FString::Printf(TEXT("%s ×%d"),Entry.Tag,Entry.Count):FString(Entry.Tag);
        const float L=X+(I%Columns)*Width,T=Y+(I/Columns)*Step;
        Box(L,T,Width-4,Step-3,.215f);
        Box(L,T,2,Step-3,.83f);
        Text(Value,L+5,T+(Step-3)*.5f,Width-14,14,.96f,.5f,true);
        Register(L,T,Width-4,Step-3,Tap::Order,Act::None,0,0,0,0,Entry.Hint,false);
    }
}

void FClinicCanvas::Timers(float X,float Y,float W)const
{
    const auto& R=Control.Page==Page::Self?Player:S;
    if(R.bUnknown)return;
    const double Time[]={R.Painkiller,R.Alcohol,R.Cigarette,R.Overdrive,R.Blackout,R.Assisted,R.Booster,R.Dazzle};
    const TCHAR* Codes[]={TEXT("镇痛"),TEXT("镇静"),TEXT("吸烟"),TEXT("超载"),TEXT("昏迷"),TEXT("辅助恢复"),TEXT("强化"),TEXT("闪光")};
    int N=0;
    for(int I=0;I<8;I++)if(Time[I]>0)
    {
        const float At=X+(N%4)*(W*.25f);
        Text(FString::Printf(TEXT("%s %d 秒"),Codes[I],FMath::CeilToInt32(Time[I])),At,Y+N/4*29,W*.25f-6,15,.825f);
        N++;
    }
    if(!N)Text(TEXT("无持续效果"),X,Y,W,15,.535f);
}

void FClinicCanvas::Personal()const
{
    const bool Hidden=Player.bUnknown;
    Text(TEXT("个人生命体征"),34,107,330,24,.96f,0,true);
    Text(TEXT("本人只读 · 训练药品仅供人偶"),375,108,416,16,.67f);
    Text(Clinic::Time(Player.Clock),1141,106,191,20,.88f,1,true);
    Group(427,149,481,TEXT("本人检查"),Hidden?(Player.bInspecting?TEXT("检查中"):TEXT("待检查")):Player.Status());
    Group(941,149,391,TEXT("防弹插板"),Bag.Plate==2?TEXT("岩灰"):Bag.Plate==1?TEXT("标准"):TEXT("未穿戴"));
    const double Plates[]={double(Bag.Front),double(Bag.Rear)};
    for(int I=0;I<2;I++)
    {
        const float Top=221+I*65;
        Text(I?TEXT("后板"):TEXT("前板"),941,Top,90,17,.87f);
        const int Max=Bag.Plate==2?120:Bag.Plate==1?80:0;
        Text(Max?FString::Printf(TEXT("%.0f / %d    ·    %d 级"),Plates[I],Max,Bag.Plate+2):TEXT("未安装"),1065,Top,267,16,.79f,1);
        Meter(941,Top+19,391,Max?Plates[I]/Max:0.,.89f,4,8);
    }
    if(Player.Adrenaline>0)Text(FString::Printf(TEXT("肾上腺素    %.1f 秒"),FogAmount::Tenths(Player.Adrenaline)),427,206,462,18,.95f,1,true);
    if(Hidden)
    {
        Text(TEXT("未知"),427,242,259,46,.95f,0,true);
        Text(TEXT("检查进度"),427,322,352,19,.86f);
        Number(FString::Printf(TEXT("%d%%"),FogAmount::Pending(Player.Inspection)),779,322,129,22,.93f);
        Meter(427,349,481,Player.Inspection,.92f,6,32);
        Text(TEXT("离开会中断检查"),427,391,481,16,.66f);
    }
    else
    {
        Number(FString::Printf(TEXT("%.0f"),Player.HP),427,236,143,62,.99f,0);
        Text(FString::Printf(TEXT("已损失生命 %.1f    /    %s"),100.-Player.HP,
            Player.bGlobalLock?TEXT("恢复锁定"):Player.Drain()>0.?TEXT("流失"):TEXT("稳定")),588,249,320,16,.8f,1);
        Meter(427,285,481,Player.HP*.01,.91f,6,16);
        const double Values[]={Player.Awareness,Player.Oxygen(),Player.Fatigue,Player.Shock,Player.Food,Player.Water,
            Player.Fear,Player.Dizziness,Player.Confusion,Player.Clarity,Player.Composure,Player.Abilities().Handling};
        const TCHAR* Names[]={TEXT("意识"),TEXT("氧气"),TEXT("疲劳"),TEXT("休克"),TEXT("饱腹"),TEXT("水分"),TEXT("恐惧"),
            TEXT("眩晕"),TEXT("混乱"),TEXT("清晰"),TEXT("镇定"),TEXT("操控")};
        for(int I=0;I<12;I++)Numeric(427+(I%3)*166,332+(I/3)*60,147,Names[I],Values[I]);
        Group(427,574,481,TEXT("异常状态"),FString::Printf(TEXT("生命流失 %.1f / 分"),Player.Drain()));
        Conditions(427,612,481);
    }
    Group(941,355,391,TEXT("最近记录"),Hidden?TEXT("检查后可见"):TEXT("训练场"));
    if(!Hidden)for(int I=0;I<FMath::Min(6,Player.Events.Num());I++)
        Text(Player.Events[I],941,410+I*32,391,15,.82f);
    Group(941,604,391,TEXT("模拟本人受伤"),TEXT("人偶不受影响"));
    Button(941,645,190,42,TEXT("模拟擦弹"),Act::SimNear,0,0,false,{},Player.Alive());
    Button(1141,645,191,42,TEXT("模拟受击"),Act::SimHit,0,0,false,{},Player.Alive());
}

void FClinicCanvas::Patient()const
{
    const auto& Profile=Bag.Profiles[Bag.Profile];
    Group(844,149,488,TEXT("人偶 · 命中模拟"),FString::Printf(TEXT("%s  穿透 %d  伤害 %d"),*Profile.Label,Profile.Pen,Profile.Damage));
    int Count=0;
    for(int I=0;I<=Clinic::Skin;I++)if(Clinic::Covers(S.Selection,I))Count++;
    const int Columns=FMath::Min(4,Count);
    int N=0;
    for(int I=0;I<=Clinic::Skin;I++)if(Clinic::Covers(S.Selection,I))
    {
        Button(844+(N%Columns)*(494.f/Columns),187+(N/Columns)*36,494.f/Columns-6,31,
            I==Clinic::Skin?TEXT("裸露"):Tables.Armor[I].Label,Act::Surface,I,0,S.Surface==I);
        N++;
    }
    Button(844,270,232,40,UI.bDirect?TEXT("点人偶直接命中"):TEXT("点人偶选择部位"),Act::None,0,0,
        UI.bDirect,TEXT("拖动旋转 · 点击切换选择或命中"),true,Tap::Direct);
    Button(1083,270,249,40,TEXT("模拟命中"),Act::Apply,0,0,true,{},S.Alive()&&S.Valid(S.Selection));
    if(S.bUnknown)
    {
        Group(844,335,488,TEXT("人偶 · 生命体征"),S.bInspecting?TEXT("检查中"):TEXT("伤情未知"));
        return;
    }
    Group(844,335,488,TEXT("人偶 · 生命体征"),FString::Printf(TEXT("损失 %.1f · 流失 %.1f / 分"),100.-S.HP,S.Drain()));
    const double Values[]={S.Awareness,S.Oxygen(),S.Fatigue,S.Shock,S.Food,S.Water,S.Fear,S.Dizziness,S.Confusion,S.Clarity,S.Composure,S.Abilities().Handling};
    const TCHAR* Names[]={TEXT("意识"),TEXT("氧气"),TEXT("疲劳"),TEXT("休克"),TEXT("饱腹"),TEXT("水分"),TEXT("恐惧"),
        TEXT("眩晕"),TEXT("混乱"),TEXT("清晰"),TEXT("镇定"),TEXT("操控")};
    for(int I=0;I<12;I++)Numeric(844+(I%4)*126,389+(I/4)*49,109,Names[I],Values[I]);
    Group(844,532,488,TEXT("异常状态"),FString::Printf(TEXT("防具 %.1f kg    ·    %s"),S.Weight(),S.bArmed?TEXT("连锁已激活"):TEXT("无连锁")));
    Conditions(844,571,488);
}
