#include "ClinicCanvas.h"
#include "Engine/World.h"

void FClinicCanvas::Overlay()const
{
    if(UI.bDragging&&UI.Start.Tap==Tap::Item)
    {
        const auto* Item=Bag.Find(UI.Start.A);
        if(Item)
        {
            auto Ghost=*Item;Ghost.bTurn=UI.bTurn;
            if(UI.bSplit)Ghost.Count=1;
            const auto Span=Ghost.Span(Tables);
            const auto* Destination=UI.Find(UI.Cursor);
            if(Destination&&Destination->Tap==Tap::Grid)
            {
                Ghost.CaseId=Destination->A;Ghost.Cell=Destination->B;
                const auto Corner=Destination->Bounds.Min;
                const bool OK=Bag.Fits(Tables,Ghost,UI.bSplit?0:Item->Serial);
                Edge(Corner.X,Corner.Y,Span.X*51-2,Span.Y*51-2,OK?.98f:.51f,3.f);
                if(!OK)Line(Corner.X,Corner.Y,Corner.X+Span.X*51-2,Corner.Y+Span.Y*51-2,.96f,2.f);
            }
            Piece(Ghost,FMath::Clamp(float(UI.Cursor.X+12),0.f,1360.f-Span.X*44.f),
                FMath::Clamp(float(UI.Cursor.Y+12),0.f,758.f-Span.Y*44.f),Span.X*44,Span.Y*44,true);
        }
    }
    if(UI.bMenu)
    {
        if(const auto* Item=Bag.Find(UI.Item))
        {
            const float X=UI.MenuPoint.X,Y=UI.MenuPoint.Y;
            UI.Controls.Reset();
            Box(X,Y,193,231,.065f);Edge(X,Y,193,231,.549f);
            Text(Tables.Remedies[Item->Kind].Label,X+13,Y+21,168,16,.98f,0,true);
            const TCHAR* Names[]={TEXT("对人偶使用"),TEXT("转移"),TEXT("拆分"),TEXT("旋转"),TEXT("丢弃")};
            const Act Commands[]={Act::Packed,Act::Transfer,Act::Split,Act::Move,Act::Discard};
            for(int I=0;I<5;I++)
                Button(X+8,Y+41+I*36,177,32,Names[I],Commands[I],Item->Serial,0,false,{},!Item->bReserved&&(I!=2||Item->Count>1),Tap::Menu);
        }
    }
    if(UI.Confirm>=0&&UI.Confirm<=2)
    {
        UI.Controls.Reset();
        Box(0,0,1366,768,.01f,.8f);Box(413,262,540,231,.131f);Edge(413,262,540,231,.54f);
        const TCHAR* Describe[]={TEXT("清空人偶伤情与防具配置，保留课程和本人状态。"),
            TEXT("清空人偶伤情，恢复已选防具的全部耐久。"),TEXT("清空本人的训练装备、药品和课程进度，重置人偶。")};
        Text(TEXT("重置训练"),444,306,474,24,.96f,0,true);
        Text(Describe[UI.Confirm],444,366,474,17,.81f);
        Button(444,422,225,46,TEXT("返回"),Act::None,0,0,false,{},true,Tap::Cancel);
        Button(680,422,241,46,TEXT("确认重置"),Act::Reset,UI.Confirm,0,true,{},true,Tap::Reset);
    }
    const bool Noted=Control.NoteUntil>Control.GetWorld()->GetRealTimeSeconds()&&!Control.Feedback.IsEmpty();
    FString Note=Noted?Control.Feedback:UI.Help;
    if(!Noted&&!UI.bDragging&&!UI.bMenu)
    {
        const auto* Site=UI.Find(UI.Cursor);
        if(Site&&Site->Tap==Tap::Part&&Site->Hint.IsEmpty())
        {
            const auto& State=Control.Page==Page::Self?Player:S;
            const int Part=Site->A;
            Note=Tables.Regions[Part].Label+TEXT("    ")+(State.bUnknown?FString(TEXT("未知")):FString::Printf(
                TEXT("%.0f / %.0f    功能 %.0f    疼痛 %.0f    创伤 %.0f    %s"),State.Parts[Part].Health,State.Parts[Part].Maximum,
                State.Function(Part),State.Pain(Part),State.Parts[Part].Trauma,*State.Flags(Part)));
        }
    }
    if(Note.IsEmpty())
    {
        if(Control.Page==Page::Gear)Note=TEXT("拖放    /    R 旋转    /    Ctrl 单击转移    /    Ctrl 拖动拆分    /    右键操作");
        else if(Control.Page==Page::Self)Note=TEXT("本人检查    /    反引号快速打开");
        else if(Control.Page==Page::Course)Note=TEXT("上下选择    /    Enter 使用    /    Del 放下");
        else Note=TEXT("H 重出血     B 轻出血     F 骨折     S 肿胀     × 缺失     /     上下选择   Enter 确认");
    }
    Text(Note,34,735,933,16,Noted?.99f:.77f);
    if(S.Job.Active()&&Control.Page!=Page::Self)
    {
        Text(Tables.Remedies[S.Job.Item].Label+FString::Printf(TEXT("    %.1f s"),S.Job.Remaining/S.WorkSpeed()),982,733,197,16,.94f,1);
        Meter(985,751,194,1.-S.Job.Remaining/S.Job.Total,.91f,2);
        if(UI.Confirm<0&&!UI.bMenu)Button(1201,716,131,37,TEXT("停止处置"),Act::Cancel);
    }
    else if(Control.Page!=Page::Self&&Control.Page!=Page::Gear&&Control.Page!=Page::Course)
        Text(FString::Printf(TEXT("人偶    %d CR      /     无限 PTS"),S.Credit),980,735,352,16,.84f,1,true);
}
