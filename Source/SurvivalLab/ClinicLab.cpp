#include "ClinicCanvas.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "ClinicForm.h"

void FClinicCanvas::Experiment()const
{
    const FString Flags=S.Flags(S.Selection).TrimStartAndEnd();
    const FString Region=Tables.Regions[S.Selection].Label;
    Group(844,149,488,TEXT("设置人偶伤情"),Flags.IsEmpty()?Region:Region+TEXT("   /   ")+Flags);
    Field(844,188,488,TEXT("全身生命"),S.HP,1,100,Act::Health);
    Field(844,227,488,TEXT("部位上限"),S.Parts[S.Selection].Maximum,1,200,Act::Integrity);
    Button(844,273,118,34,TEXT("轻出血"),Act::Wound);
    Button(967,273,118,34,TEXT("重出血"),Act::Wound,1);
    Button(1090,273,118,34,TEXT("加重骨折"),Act::Break);
    Button(1213,273,119,34,TEXT("部位清零"),Act::Destroy);
    const auto* W=S.Parts[S.Selection].Wound(S.WoundId);
    Button(844,313,241,34,TEXT("伤口推进到 20 分钟"),Act::Age,0,0,false,TEXT("先选中一个伤口"),W!=nullptr);
    Button(1090,313,242,34,TEXT("触发肿胀"),Act::Swell,0,0,false,TEXT("选择未保护的重伤"),W&&!W->bProtected&&W->bHeavy&&!W->bSwollen);
    const TCHAR* Results[]={TEXT("普通跳弹"),TEXT("稀有跳弹"),TEXT("连锁正面"),TEXT("连锁负面")};
    for(int I=0;I<4;I++)Button(844+I*123,353,118,34,Results[I],Act::Bounce,I);
    Button(844,393,159,34,S.bMarks?TEXT("粒子   开"):TEXT("粒子   关"),Act::Particles,0,0,S.bMarks);
    Button(1008,393,159,34,TEXT("清除标记"),Act::Clear,0,0,false,{},!S.Marks.IsEmpty());
    Button(1172,393,160,34,S.bAuto?TEXT("自动复活   开"):TEXT("自动复活   关"),Act::Auto,0,0,S.bAuto);
    Group(844,450,488,TEXT("场景与本人"),TEXT("仅本次训练"));
    Button(844,491,118,33,TEXT("本人擦弹"),Act::SimNear);
    Button(967,491,118,33,TEXT("本人受击"),Act::SimHit);
    Button(1090,491,118,33,TEXT("爆震测试"),Act::Pulse);
    Button(1213,491,119,33,TEXT("闪光测试"),Act::Pulse,1);
    Button(844,530,159,33,TEXT("镜像动作"),Act::Grip,0,0,CastChecked<ARidgeCharacter>(Control.Target(false)->GetOwner())->Mirrored!=nullptr);
    Button(1008,530,159,33,S.Gait==EClinicGait::Rest?TEXT("尝试行走"):TEXT("停止行走"),Act::Walk,S.Gait==EClinicGait::Rest?1:0);
    Button(1172,530,160,33,TEXT("检查病例"),Act::Test,0,0,true,TEXT("检查实验规则 · 不消耗训练物品"));
    Group(844,588,488,TEXT("重置"),TEXT("保留实战与个人存档"));
    const TCHAR* Reset[]={TEXT("重置人偶"),TEXT("重置伤情 · 留防具"),TEXT("重置全部训练")};
    for(int I=0;I<3;I++)Button(844+164*I,632,159,43,Reset[I],Act::None,I,0,false,{},true,Tap::Confirm);
}

void FClinicCanvas::History()const
{
    const auto A=S.Abilities();
    bool Valid=false;
    for(int I=0;I<Clinic::ItemCount;I++)
        if(S.Credit>=Tables.Remedies[I].Cost&&S.Reject(I,S.Selection,S.WoundId).IsEmpty())Valid=true;
    const TCHAR* Codes[]={TEXT("移动"),TEXT("步行"),TEXT("匍匐"),TEXT("冲刺"),TEXT("跳跃"),TEXT("蹲伏"),TEXT("攀爬"),TEXT("跛行"),
        TEXT("持枪"),TEXT("受限"),TEXT("瞄准"),TEXT("换弹"),TEXT("左手"),TEXT("右手"),TEXT("可诊疗"),TEXT("坐姿"),
        TEXT("输注"),TEXT("处置中"),TEXT("失去意识"),TEXT("死亡")};
    const bool State[]={A.bMove,A.bWalk,A.bCrawl,A.bSprint,A.bSprint,A.bMove&&A.bWalk,A.bMove&&A.bWalk&&A.bLeft&&A.bRight,A.bLimp,
        A.bWeapon,A.bWeapon&&A.Handling<90,A.bAim,A.bReload,A.bLeft,A.bRight,Valid,S.bSeated,S.Station>0.,S.Job.Active(),!A.bAwake&&!S.bDead,S.bDead};
    Group(420,149,392,TEXT("行动能力"),S.Status());
    for(int I=0;I<20;I++)
    {
        const float X=420+I%4*99,Y=190+I/4*40;
        Box(X,Y,94,35,State[I]?.255f:.123f);
        if(State[I])Box(X+7,Y+12,4,11,.91f);
        Text(Codes[I],X+16,Y+17,74,15,State[I]?.98f:.579f,.5f,true);
        const FString Why=I==4?TEXT("诊断沿用冲刺条件，实际起跳还检查落地与姿势"):
            I==6?TEXT("此处显示双臂条件，训练攀爬也可用单手"):FString(Codes[I])+(State[I]?TEXT("   是"):TEXT("   否"));
        Register(X,Y,94,35,Tap::Order,Act::None,0,0,0,0,Why,false);
    }
    Group(420,418,392,TEXT("持续效果"));Timers(420,479,392);
    Group(420,541,392,TEXT("最近命中"),FString::Printf(TEXT("%d / 20"),S.Marks.Num()));
    if(!S.Marks.IsEmpty())
    {
        const auto& Point=S.Marks.Last();
        Text(S.LastImpact,420,598,392,15,.91f);
        Text(FString::Printf(TEXT("坐标    X %.1f    Y %.1f    Z %.1f"),Point.World.X,Point.World.Y,Point.World.Z),420,631,392,15,.77f);
        Text(TEXT("骨骼    ")+Point.Bone.ToString()+TEXT("   /   ")+(Point.Surface==Clinic::Skin?FString(TEXT("裸露")):Tables.Armor[Point.Surface].Label),420,664,392,15,.7f);
    }
    const TCHAR* TabsList[]={TEXT("全部事件"),TEXT("处置记录"),TEXT("所有伤口")};
    for(int I=0;I<3;I++)Button(844+164*I,148,159,38,TabsList[I],Act::None,I,0,UI.Tab==I,{},true,Tap::Log);
    if(UI.Tab==2){Wounds(844,207,488,10);return;}
    const auto& Entries=UI.Tab==1?S.Treated:S.Events;
    const int Start=FMath::Clamp(UI.Scroll,0,FMath::Max(0,Entries.Num()-11));
    Group(844,207,488,TEXT("最新在前"),FString::Printf(TEXT("%d / 100"),Entries.Num()));
    for(int I=0;I<11&&Start+I<Entries.Num();I++)
    {
        if(I%2==0)Box(844,247+I*36,488,35,.134f);
        Text(Entries[Start+I],854,264+I*36,468,15,I==0?.97f:.81f);
    }
    Button(844,655,236,36,TEXT("向前翻页"),Act::None,-11,0,false,{},Start>0,Tap::Wheel);
    Button(1087,655,245,36,TEXT("向后翻页"),Act::None,11,0,false,{},Start+11<Entries.Num(),Tap::Wheel);
}
