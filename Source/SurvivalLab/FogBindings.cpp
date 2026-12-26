#include "RidgeController.h"
#include "FogRun.h"
#include "FogCabin.h"
#include "FogCabinStores.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
    struct FBinding { FKey Action; const TCHAR* Name; int32 Group; };
    TConstArrayView<FBinding> FieldKeys()
    {
        // Construct after the platform registers the key names.
        static const FBinding Keys[]={
            {EKeys::Zero,TEXT("拔刀 / 收刀"),0},{EKeys::Three,TEXT("切换主武器"),0},
            {EKeys::LeftMouseButton,TEXT("射击"),0},{EKeys::RightMouseButton,TEXT("瞄准"),0},
            {EKeys::R,TEXT("换匣 / 压弹"),0},{EKeys::H,TEXT("换手"),0},
            {EKeys::One,TEXT("切换射击模式"),0},{EKeys::MiddleMouseButton,TEXT("自由观察"),0},
            {EKeys::Five,TEXT("破片手雷"),0},{EKeys::Six,TEXT("闪光弹"),0},
            {EKeys::Four,TEXT("急救 / 长按轮盘"),0},{EKeys::T,TEXT("补水"),0},
            {EKeys::F,TEXT("交互 / 搜索"),0},{EKeys::V,TEXT("按住拖拽"),0},
            {EKeys::Y,TEXT("使用工具"),0},{EKeys::G,TEXT("检查 / 手动摆放"),0},
            {EKeys::W,TEXT("前进"),1},{EKeys::S,TEXT("后退"),1},
            {EKeys::A,TEXT("向左"),1},{EKeys::D,TEXT("向右"),1},
            {EKeys::Z,TEXT("趴下 / 起身"),1},{EKeys::LeftShift,TEXT("蹲伏 / 滑跪"),1},
            {EKeys::SpaceBar,TEXT("跳跃 / 翻越"),1},{EKeys::CapsLock,TEXT("冲刺"),1},
            {EKeys::Q,TEXT("向左探身"),1},{EKeys::E,TEXT("向右探身"),1},
            {EKeys::X,TEXT("急行"),1},{EKeys::C,TEXT("蹲伏备用键"),1},
            {EKeys::Tab,TEXT("背包"),2},{EKeys::B,TEXT("健康"),2},
            {EKeys::U,TEXT("任务"),2},{EKeys::M,TEXT("区域地图"),2},
            {EKeys::O,TEXT("双击查看区域"),2},{EKeys::P,TEXT("暂停"),2},
            {EKeys::N,TEXT("动作镜头"),2},{EKeys::Two,TEXT("追踪撤离点"),2},
            {EKeys::Seven,TEXT("追踪委托"),2},{EKeys::Eight,TEXT("追踪中转箱"),2},
            {EKeys::Nine,TEXT("取出 / 收起手枪"),0},
        {EKeys::Escape,TEXT("返回 / 取消    Esc 保留"),2},
            {EKeys::J,TEXT("整理全柜"),2}
        };
        return MakeArrayView(Keys);
    }
    const FBinding* Definition(FKey Action)
    {
        return FieldKeys().FindByPredicate([&](const FBinding& B){return B.Action==Action;});
    }
    bool Bindable(FKey K)
    {
        return Definition(K)||K==EKeys::Semicolon||K==EKeys::Comma||
            K==EKeys::Period||K==EKeys::Slash||K==EKeys::Quote||K==EKeys::Backslash||
            K==EKeys::NumPadZero||K==EKeys::NumPadOne||K==EKeys::NumPadTwo||K==EKeys::NumPadThree||
            K==EKeys::NumPadFour||K==EKeys::NumPadFive||K==EKeys::NumPadSix||K==EKeys::NumPadSeven||
            K==EKeys::NumPadEight||K==EKeys::NumPadNine;
    }
    FString Caption(FKey K)
    {
        if(K==EKeys::LeftMouseButton)return TEXT("左键");
        if(K==EKeys::RightMouseButton)return TEXT("右键");
        if(K==EKeys::MiddleMouseButton)return TEXT("中键");
        if(K==EKeys::LeftShift)return TEXT("Shift");
        if(K==EKeys::SpaceBar)return TEXT("空格");
        if(K==EKeys::CapsLock)return TEXT("Caps");
        if(K==EKeys::Escape)return TEXT("Esc");
    if(K==EKeys::Tab)return TEXT("Tab");
    if(K==EKeys::Semicolon)return TEXT(";");
    if(K==EKeys::Comma)return TEXT(",");
    if(K==EKeys::Period)return TEXT(".");
    if(K==EKeys::Slash)return TEXT("/");
    if(K==EKeys::Quote)return TEXT("'");
    if(K==EKeys::Backslash)return TEXT("\\");
    static const FKey NumberPad[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,
        EKeys::NumPadFour,EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
    for(int32 I=0;I<UE_ARRAY_COUNT(NumberPad);++I)if(K==NumberPad[I])return FString::Printf(TEXT("Num%d"),I);
    return K.GetDisplayName(false).ToString();
    }
    FKey Assigned(const TMap<FKey,FKey>& Map,FKey A)
    {
        const auto* P=Map.Find(A);
        return P?*P:A;
    }
    // Accept only an entire one-to-one mapping, never a partially read profile.
    bool DecodeBindings(const FString& Path,TMap<FKey,FKey>& Out)
    {
        FConfigFile File;
        File.Read(Path);
        TMap<FKey,FKey> Map;
        TSet<FKey> Used;
        int32 Count=0;
        FKey Fallback;
        if(!File.GetInt(TEXT("Field"),TEXT("Count"),Count))return false;
        for(const auto& Entry:FieldKeys())
        {
            FString Value;
            const bool Custom=File.GetString(TEXT("Field"),*Entry.Action.ToString(),Value);
            const FKey Physical=Custom?FKey(FName(*Value)):Entry.Action;
            // Older saves allowed 9 as an otherwise free physical key. Keep
            // the complete original mapping, assigning only the new action.
            if((Physical==EKeys::Escape&&Entry.Action!=EKeys::Escape)||
            (Entry.Action==EKeys::Escape&&Custom&&Definition(Physical)))return false;
            // Locker actions must not steal a menu shortcut (including refill).
            if((Entry.Action==EKeys::J&&Physical!=EKeys::J&&Definition(Physical))||
               (Entry.Action!=EKeys::J&&Physical==EKeys::J))return false;
        if(!Custom&&Entry.Action==EKeys::Nine&&Used.Contains(Physical))
            {
                for(auto Spare:{EKeys::Semicolon,EKeys::Comma,EKeys::Period,EKeys::Slash,EKeys::Quote,EKeys::Backslash,
                    EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,
                    EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine})
                    if(!Used.Contains(Spare)){Fallback=Spare;break;}
                if(!Fallback.IsValid())for(const auto& Old:FieldKeys())
                    if(Old.Action!=EKeys::Escape&&!Used.Contains(Old.Action)){Fallback=Old.Action;break;}
                if(!Fallback.IsValid())return false;
                continue;
            }
            if(!Bindable(Physical)||Used.Contains(Physical))return false;
            Used.Add(Physical);
            if(Physical!=Entry.Action)Map.Add(Entry.Action,Physical);
        }
        if(Map.Num()!=Count||(Fallback.IsValid()&&Used.Contains(Fallback)))return false;
        if(Fallback.IsValid())Map.Add(EKeys::Nine,Fallback);
        Out=MoveTemp(Map);
        return true;
    }
}

bool ARidgeController::EditingKeys()const
{
    return KeyGroup!=INDEX_NONE&&(Page==EFogPage::Pause||Page==EFogPage::Settings);
}
FString ARidgeController::KeyName(FKey Action)const
{
    return Caption(Assigned(FieldBindings,Action));
}
void ARidgeController::LoadBindings()
{
    if(!IsLocalController())return;
    const FString Base=AppearanceFile();
    if(Base.IsEmpty())return;
    const FString Path=FPaths::ChangeExtension(Base,TEXT("keys.ini"));
    if(FPaths::FileExists(Path)&&!DecodeBindings(Path,FieldBindings))
    {
        KeyFeedback=TEXT("按键文件不完整或有冲突，沿用当前按键。");
        UE_LOG(LogTemp,Warning,TEXT("Rejected invalid Fogline field key bindings"));
    }
}
bool ARidgeController::SaveBindings(const TMap<FKey,FKey>& Proposed)
{
    const FString Base=AppearanceFile();
    if(Base.IsEmpty())return false;
    const FString Path=FPaths::ChangeExtension(Base,TEXT("keys.ini"));
    const FString Temp=Path+TEXT(".tmp");
    FConfigFile File;
    File.SetInt64(TEXT("Field"),TEXT("Count"),Proposed.Num());
    for(const auto& Entry:Proposed)File.SetString(TEXT("Field"),*Entry.Key.ToString(),*Entry.Value.ToString());
    FString Data;
    File.WriteToString(Data);
    TMap<FKey,FKey> Read;
    auto& Files=IFileManager::Get();
    if(!Data.IsEmpty()&&FFileHelper::SaveStringToFile(Data,*Temp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)&&
        DecodeBindings(Temp,Read)&&Read.OrderIndependentCompareEqual(Proposed)&&Files.Move(*Path,*Temp,true))
    {
        FieldBindings=MoveTemp(Read);
        return true;
    }
    Files.Delete(*Temp,false);
    UE_LOG(LogTemp,Warning,TEXT("Could not save field key bindings"));
    return false;
}
void ARidgeController::CancelKeyExchange()
{
    SwapFrom=SwapWith=SwapPhysical=EKeys::Invalid;
}

void ARidgeController::KeyPanelAction(int32 Command)
{
    if(Page!=EFogPage::Pause&&Page!=EFogPage::Settings)return;
    KeyFeedback.Reset();
    AwaitingKey=EKeys::Invalid;
    if(SwapFrom.IsValid())
    {
        if(Command==-3&&Assigned(FieldBindings,SwapWith)==SwapPhysical)
        {
            const FKey Original=Assigned(FieldBindings,SwapFrom);
            auto Candidate=FieldBindings;
            auto MoveKey=[&](FKey A,FKey B){if(A==B)Candidate.Remove(A);else Candidate.Add(A,B);};
            MoveKey(SwapFrom,SwapPhysical);MoveKey(SwapWith,Original);
            if(!SaveBindings(Candidate))KeyFeedback=TEXT("保存失败，保留原按键。");
            else KeyFeedback=FString(Definition(SwapFrom)->Name)+TEXT("   ")+Caption(SwapPhysical)+
                TEXT("     /     ")+Definition(SwapWith)->Name+TEXT("   ")+Caption(Original);
        }
        CancelKeyExchange();return;
    }
    if(Command==-2)
    {
        if(!bRestoreKeys){bRestoreKeys=true;KeyFeedback=TEXT("再次点恢复默认，重置全部操作。");return;}
        KeyFeedback=SaveBindings({})?TEXT("已恢复默认按键。"):TEXT("保存失败，保留原按键。");
    }
    else if(Command==-1){if(!bRestoreKeys)KeyGroup=INDEX_NONE;}
    else if(Command<=-10&&Command>=-13)KeyGroup=-10-Command;
    else if(FieldKeys().IsValidIndex(Command)&&FieldKeys()[Command].Group==KeyGroup)
        AwaitingKey=FieldKeys()[Command].Action;
    bRestoreKeys=false;
}
FString ARidgeController::GridDragHint()const
{
    // R is a grid command. The field reload binding does not apply here.
    if(bAway)return {};
    return TEXT("R 旋转    ")+(bPointerHints?FString(TEXT("右键")):KeyName(EKeys::Escape))+TEXT(" 取消");
}

bool ARidgeController::BindingEvent(const FInputKeyEventArgs& Event,FKey& Out)
{
    const FKey K=Event.Key;
    if(!bAway&&(Event.Event==IE_Pressed||Event.Event==IE_DoubleClick))
        bPointerHints=K.IsMouseButton()||K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown;
    if(const auto* Down=PressedBindings.Find(K))
    {
        Out=*Down;
        if(Event.Event==IE_Released)PressedBindings.Remove(K);
        return !Out.IsValid();
    }
    if(EditingKeys()&&AwaitingKey.IsValid()&&(Event.Event==IE_Pressed||Event.Event==IE_DoubleClick))
    {
        // The assigning key (including a mouse button) must not trigger an action.
        PressedBindings.Add(K,EKeys::Invalid);
        if(K==EKeys::Escape){AwaitingKey=EKeys::Invalid;KeyFeedback.Reset();return true;}
        const FKey NewKey=K==EKeys::BackSpace?AwaitingKey:K;
        if(!Bindable(NewKey))
        {
            KeyFeedback=TEXT("该键用于菜单或系统操作，请换一个键。");
            return true;
        }
        TMap<FKey,FKey> Next=FieldBindings;
        const FKey Old=Assigned(Next,AwaitingKey);
        const auto* Other=FieldKeys().FindByPredicate([&](const FBinding& B){return Assigned(Next,B.Action)==NewKey;});
        if((AwaitingKey==EKeys::J&&NewKey!=EKeys::J&&(Definition(NewKey)||(Other&&Other->Action!=EKeys::J)))||
           (AwaitingKey!=EKeys::J&&(NewKey==EKeys::J||(Other&&Other->Action==EKeys::J))))
        {
            KeyFeedback=TEXT("整理全柜可用 J、空闲小键盘数字或标点。");
            return true;
        }
        // Esc remains an unconditional way out. The extra back key must not displace
        // another action or leak a global Escape into a combat binding.
        if((AwaitingKey==EKeys::Escape&&NewKey!=EKeys::Escape&&(Definition(NewKey)||(Other&&Other->Action!=AwaitingKey)))||
           (Other&&Other->Action==EKeys::Escape&&AwaitingKey!=EKeys::Escape))
        {
            KeyFeedback=TEXT("请使用未占用的小键盘数字或标点。Esc 保留。");
            return true;
        }
        if(Other&&Other->Action!=AwaitingKey)
        {
            SwapFrom=AwaitingKey;SwapWith=Other->Action;SwapPhysical=NewKey;
            KeyFeedback=Caption(NewKey)+TEXT(" 已用于「")+Other->Name+TEXT("」。交换后    ")+
                Definition(SwapFrom)->Name+TEXT("  ")+Caption(NewKey)+TEXT("     /     ")+Other->Name+TEXT("  ")+Caption(Old);
        }
        else
        {
            if(AwaitingKey==NewKey)Next.Remove(AwaitingKey);
            else Next.Add(AwaitingKey,NewKey);
            if(Old!=NewKey&&!SaveBindings(Next))KeyFeedback=TEXT("保存失败，保留原按键。");
            else KeyFeedback=FString(Definition(AwaitingKey)->Name)+TEXT("   ")+Caption(NewKey);
        }
        AwaitingKey=EKeys::Invalid;
        return true;
    }
    if(FieldBindings.IsEmpty()||Event.Event==IE_Released||K==EKeys::Escape)return false;
    const auto* Run=Fog();
    const bool World=Run&&Page==EFogPage::Field&&!bBag&&!bHelp&&!bMenu&&!PersonalVitals;
    const bool Tabs=Run&&(LiveKit()||Page==EFogPage::Transfer||Page==EFogPage::FieldOrders||
        Page==EFogPage::District||Page==EFogPage::Instructions);
    if(K.IsMouseButton()&&(!World||(!bCaptured&&K==EKeys::LeftMouseButton)))return false;
    const FKey* Action=FieldBindings.FindKey(K);
    auto Active=[&](FKey A)
    {
        if(A==EKeys::J)return !Run&&(AtFittingDesk()||(Page==EFogPage::Field&&Quarters&&
            Quarters->Panel==ECabinPage::Drawer&&Quarters->Site==CabinStock::Locker));
        if(A==EKeys::Escape)return World||Page!=EFogPage::Field||PersonalVitals||bMenu||bBag||bHelp;
        if(World)return true;
        if(!Tabs||PersonalVitals)return false;
        if(A==EKeys::F)return Run->bReady&&!Run->R().Runners.IsEmpty()&&
            (Run->Player().Exit>=0||Run->Player().Activity==EFogActivity::PackRounds);
        if(A==EKeys::G)return Page==EFogPage::Transfer;
        return A==EKeys::Tab||A==EKeys::B||A==EKeys::U||A==EKeys::M||A==EKeys::P;
    };
    // Suppress a vacated tab key as well as routing its replacement. Local grid
    // shortcuts (sort, rotate, etc.) stay local and clicks send the logical action.
    if(Action&&Active(*Action))Out=*Action;
    else if(FieldBindings.Contains(K)&&Active(K))Out=EKeys::Invalid;
    if(Out!=K&&(Event.Event==IE_Pressed||Event.Event==IE_DoubleClick))PressedBindings.Add(K,Out);
    return !Out.IsValid();
}

void ARidgeHUD::KeyPanel(ARidgeController* PC)
{
    using namespace FogStyle;
    const float X=(Width-932)*.5f,Y=(Height-662)*.5f;
    PaperWindow(X,Y,932,662,TEXT("按键设置"),TEXT("行动区   /   舰上靶场"));
    const TCHAR* Groups[]={TEXT("战斗"),TEXT("移动"),TEXT("界面"),TEXT("聊天")};
    for(int32 I=0;I<4;++I)
    {
        Box(X+32+I*219,Y+93,211,46,Groups[I],EKeys::F10,PC->KeyGroup==I);
        Buttons.Last().Index=-10-I;
    }
    int32 Row=0;
    const auto Keys=FieldKeys();
    for(int32 I=0;I<Keys.Num();++I)
    {
        const FBinding& Entry=Keys[I];
        if(Entry.Group!=PC->KeyGroup)continue;
        const float A=X+32+(Row%2)*441,T=Y+155+(PC->KeyGroup==0?44:49)*(Row/2);
        const bool Active=PC->AwaitingKey==Entry.Action;
        const bool OverRow=Over(A,T,427,44);
        Panel(A,T,427,44,Active?SelectedInk:OverRow?TabFill:Shade);
        if(PC->FieldBindings.Contains(Entry.Action)||Active)Panel(A,T,3,44,Active?Brass:Moss);
        Type(Entry.Name,A+15,T+22,249,18,Active?Warm:Ivory,Body);
        KeyTag(A+282,T+22,128,Active?TEXT("按下新键"):PC->KeyName(Entry.Action),OverRow||Active);
        Buttons.Add({{A,T},{427,44},EKeys::F10,I});
        ++Row;
    }
    if(!Row)
    {
        Glyph(Icon::Radio,X+64,Y+236,45,Ash);
        Type(TEXT("聊天未开放"),X+132,Y+246,600,23,Ivory,Heavy);
        Type(TEXT("当前版本未接入聊天频道。"),X+132,Y+282,600,18,Paper);
    }
    Panel(X+32,Y+555,868,1,Rule);
    if(PC->SwapFrom.IsValid())
    {
        Buttons.Reset();
        Type(PC->KeyFeedback,X+34,Y+576,862,17,Warm,Heavy);
        Box(X+32,Y+599,380,42,TEXT("Esc   保留原按键"),EKeys::F10);
        Buttons.Last().Index=-1;
        Box(X+429,Y+599,471,42,TEXT("Enter   交换两项并保存"),EKeys::F10,true);
        Buttons.Last().Index=-3;
        return;
    }
    const FString Help=PC->AwaitingKey.IsValid()?TEXT("按新键，冲突时需确认    Backspace 恢复此项    Esc 取消"):
        PC->KeyGroup==3?TEXT("Tab 切换分类"):PC->bPointerHints?TEXT("点击要修改的操作"):TEXT("Tab 切换分类，点选操作改键");
    Type(PC->KeyFeedback.IsEmpty()?Help:PC->KeyFeedback,X+34,Y+576,862,16,PC->KeyFeedback.IsEmpty()?Paper:Warm);
    Box(X+32,Y+599,380,42,PC->bRestoreKeys?TEXT("确认恢复全部默认按键"):TEXT("恢复默认按键"),EKeys::F10,PC->bRestoreKeys);
    Buttons.Last().Index=-2;
    Box(X+429,Y+599,471,42,PC->AwaitingKey.IsValid()?TEXT("按 Esc 取消改键"):PC->bRestoreKeys?TEXT("Esc   取消恢复"):TEXT("Esc   返回设置"),EKeys::F10);
    Buttons.Last().Index=-1;
}
