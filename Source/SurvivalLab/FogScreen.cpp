#include "FogScreen.h"
#include "RidgeController.h"
#include "FogRecord.h"
#include "FogRun.h"
#include "FogStyle.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/GameUserSettings.h"
#include "GenericPlatform/GenericApplication.h"
#include "Misc/ConfigCacheIni.h"
#include "UnrealClient.h"
#include "Widgets/SWindow.h"

namespace
{
    void Request(const FFogScreen::FMode& Mode)
    {
        UGameUserSettings::RequestResolutionChange(Mode.Size.X,Mode.Size.Y,Mode.Mode,false);
    }
    FString VideoPath()
    {
        // GGameUserSettingsIni names the cache branch in UE 5.9.
        return FConfigCacheIni::GetDestIniFilename(*GGameUserSettingsIni,nullptr,*FPaths::GeneratedConfigDir());
    }
    bool VideoSaved(const FFogScreen::FMode& Mode)
    {
        FConfigFile Data;
        Data.Read(VideoPath());
        const TCHAR* Group=TEXT("/Script/Engine.GameUserSettings");
        int32 W=0,H=0,State=-1;
        return Data.GetInt(Group,TEXT("ResolutionSizeX"),W)&&W==Mode.Size.X&&
            Data.GetInt(Group,TEXT("ResolutionSizeY"),H)&&H==Mode.Size.Y&&
            Data.GetInt(Group,TEXT("LastUserConfirmedResolutionSizeX"),W)&&W==Mode.Size.X&&
            Data.GetInt(Group,TEXT("LastUserConfirmedResolutionSizeY"),H)&&H==Mode.Size.Y&&
            Data.GetInt(Group,TEXT("FullscreenMode"),State)&&State==int32(Mode.Mode)&&
            Data.GetInt(Group,TEXT("LastConfirmedFullscreenMode"),State)&&State==int32(Mode.Mode);
    }
}

FString FFogScreen::FMode::Label()const
{
    if(Size.X<=0||Size.Y<=0)return TEXT("未连接显示器");
    const auto* Type=Mode==EWindowMode::Windowed?TEXT("窗口"):Mode==EWindowMode::WindowedFullscreen?TEXT("无边框"):TEXT("全屏");
    return FString::Printf(TEXT("%s   %d × %d"),Type,Size.X,Size.Y);
}

FFogScreen::FMode FFogScreen::Current(ARidgeController& PC)
{
    const auto* Client=PC.GetWorld()->GetGameViewport();
    if(Client&&Client->Viewport)return {Client->Viewport->GetSizeXY(),Client->Viewport->GetWindowMode()};
    return {};
}

TArray<FFogScreen::FMode> FFogScreen::Options(FIntPoint Desktop,FIntPoint Work)
{
    TArray<FMode> Out;
    if(Desktop.X<=0||Desktop.Y<=0)return Out;
    Out.Add(FMode{Desktop,EWindowMode::WindowedFullscreen});
    // Leave room for the Windows title bar, borders and taskbar.
    const FIntPoint Room(FMath::Min(Desktop.X,Work.X)-32,FMath::Min(Desktop.Y,Work.Y)-80);
    for(const FIntPoint Size:{FIntPoint(960,540),FIntPoint(1152,648),FIntPoint(1280,720),FIntPoint(1366,768),
        FIntPoint(1440,810),FIntPoint(1600,900),FIntPoint(1920,1080),FIntPoint(2560,1440),FIntPoint(3200,1800),FIntPoint(3840,2160)})
        if(Size.X<=Room.X&&Size.Y<=Room.Y)Out.Add(FMode{Size,EWindowMode::Windowed});
    return Out;
}
TArray<FFogScreen::FMode> FFogScreen::Available(ARidgeController& PC)
{
    FDisplayMetrics Metrics;
    FDisplayMetrics::RebuildDisplayMetrics(Metrics);
#if !UE_BUILD_SHIPPING
    // UE's null display tracks the requested window one-for-one. A fixed
    // virtual desktop lets the offscreen test exercise real viewport changes.
    if(PC.bTesting&&Metrics.MonitorInfo.IsEmpty()&&FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&
        FParse::Param(FCommandLine::Get(),TEXT("RidgeScreen")))
        return Options({1920,1080},{1920,1040});
#endif
    auto Extent=[](const FPlatformRect& R){return FIntPoint(R.Right-R.Left,R.Bottom-R.Top);};
    if(auto* Client=PC.GetWorld()->GetGameViewport())
    {
        if(auto Window=Client->GetWindow())
        {
            const auto Middle=FVector2D(Window->GetPositionInScreen())+FVector2D(Window->GetSizeInScreen())*.5;
            for(const auto& M:Metrics.MonitorInfo)
            {
                const auto& R=M.DisplayRect;
                if(Middle.X>=R.Left&&Middle.X<R.Right&&Middle.Y>=R.Top&&Middle.Y<R.Bottom)
                    return Options(Extent(R),Extent(M.WorkArea));
            }
        }
    }
    return Options({Metrics.PrimaryDisplayWidth,Metrics.PrimaryDisplayHeight},Extent(Metrics.PrimaryDisplayWorkAreaRect));
}

void FFogScreen::Begin(ARidgeController& PC,bool Reset)
{
    if(Open())return;
    Message.Reset();Before=Selected=Current(PC);
    Page=Reset?EPage::Defaults:EPage::Display;
    if(Reset)return;
    Choices=Available(PC);
    if(Choices.IsEmpty())Message=TEXT("无法确认屏幕尺寸，保持原设置");
    else if(!Choices.Contains(Selected))Selected=Choices[0];
}

void FFogScreen::Undo(ARidgeController& PC,const TCHAR* Why)
{
    if(!Preview())return;
    Until=0.;Page=EPage::Display;
    Choices=Available(PC);
    const bool Missing=Before.Mode==EWindowMode::Windowed&&!Choices.IsEmpty()&&
        (Before.Size.X>Choices[0].Size.X||Before.Size.Y>Choices[0].Size.Y);
    Selected=Missing?Choices[0]:Before;
    Request(Selected);
    Message=Missing?TEXT("原分辨率已超出屏幕，已切换为无边框"):Why;
}

void FFogScreen::Close(ARidgeController& PC)
{
    if(Preview())Undo(PC,TEXT("已还原"));
    Page=EPage::Closed;Message.Reset();Choices.Reset();
}
void FFogScreen::Update(ARidgeController& PC)
{
    if(!PC.bMenu&&PC.Page!=EFogPage::Pause&&PC.Page!=EFogPage::Settings){Close(PC);return;}
    if(Preview()&&FPlatformTime::Seconds()>=Until)Undo(PC,TEXT("未确认，已还原"));
}

void FFogScreen::Key(ARidgeController& PC,FKey K)
{
    const bool WasPreview=Preview();
    Update(PC);
    if(!Open()||(WasPreview&&!Preview()))return;
    const bool Back=K==EKeys::Escape||K==EKeys::RightMouseButton;
    const bool Yes=K==EKeys::Enter;
    if(Page==EPage::Defaults)
    {
        if(Yes)
        {
            PC.ViewDegrees=80;
            PC.Sensitivity=1.f;
            if(auto* V=PC.Voyage())V->Sensitivity=1.f;
            PC.SetMix(1.f);
            PC.bCompass=true;PC.bDepartureHints=true;PC.bLargePrint=false;
            PC.SaveDisplay();
        }
        if(Back||Yes)Close(PC);
        return;
    }
    if(Preview())
    {
        if(Back){Undo(PC,TEXT("已取消预览，恢复原画面"));return;}
        if(!Yes)return;
        if(!Available(PC).Contains(Selected)){Undo(PC,TEXT("屏幕已改变，已还原"));return;}
        if(Current(PC)!=Selected){Message=TEXT("窗口尚未就绪，暂不能保存");return;}
        auto* Settings=UGameUserSettings::GetGameUserSettings();
        if(!Settings){Undo(PC,TEXT("无法读取设置，已还原"));return;}
#if !UE_BUILD_SHIPPING
        if(PC.bTesting)
        {
            const FString Isolated=FPaths::ChangeExtension(PC.AppearanceFile(),TEXT("screen.ini"));
            if(!FPaths::IsSamePath(Isolated,VideoPath()))
            {Undo(PC,TEXT("测试未隔离，已还原"));return;}
        }
#endif
        // No preference file is touched while the preview is running.
        const auto OldSize=Settings->GetScreenResolution();
        const auto OldMode=Settings->GetFullscreenMode();
        Settings->SetScreenResolution(Selected.Size);
        Settings->SetFullscreenMode(Selected.Mode);
        Settings->ConfirmVideoMode();
        Settings->SaveSettings();
        GConfig->Flush(false,GGameUserSettingsIni);
        if(!VideoSaved(Selected))
        {
            Settings->SetScreenResolution(OldSize);
            Settings->SetFullscreenMode(OldMode);
            Settings->ConfirmVideoMode();
            Settings->SaveSettings();
            Undo(PC,TEXT("未能保存，已恢复原画面"));return;
        }
        Page=EPage::Closed;Until=0.;Choices.Reset();
        return;
    }
    if(Back||K==EKeys::F4){Close(PC);return;}
    if(Choices.IsEmpty())return;
    if(K==EKeys::R){Selected=Choices[0];Message.Reset();return;}
    if(K==EKeys::Left||K==EKeys::Right||K==EKeys::MouseScrollUp||K==EKeys::MouseScrollDown)
    {
        const bool Prev=K==EKeys::Left||K==EKeys::MouseScrollUp;
        const int32 Pick=FMath::Max(0,Choices.IndexOfByKey(Selected));
        Selected=Choices[(Pick+Choices.Num()+(Prev?-1:1))%Choices.Num()];
        Message.Reset();return;
    }
    if(!Yes)return;
    Before=Current(PC);
    Choices=Available(PC);
    if(!Choices.Contains(Selected)||Before.Size.X<=0||Before.Size.Y<=0)
    {Message=TEXT("尺寸超出当前屏幕，请重新选择");return;}
    if(Before==Selected){Message=TEXT("已经是当前画面");return;}
    if(PC.GetWorld()->WorldType==EWorldType::PIE){Message=TEXT("请在独立游戏窗口中调整");return;}
    Message.Reset();
    Page=EPage::Preview;Until=FPlatformTime::Seconds()+15.;
    Request(Selected);
}

void ARidgeController::StepMix(float Step)
{
    const int32 Level=FMath::Clamp(FMath::RoundToInt((Volume+Step)*100.f),0,100);
    if(Volume==Level/100.f&&!bSettingsUnsaved)return;
    SetMix(Level/100.f);
    SaveDisplay();
}

bool ARidgeController::SettingsInput(FKey K)
{
    if(VideoSheet.Open())
    {
        if(K==EKeys::LeftMouseButton)OnClick();
        else VideoSheet.Key(*this,K);
        return true;
    }
    if(K==EKeys::F4||K==EKeys::R)VideoSheet.Begin(*this,K==EKeys::R);
    else if(K==EKeys::Y){bReduceMotion=!bReduceMotion;SaveDisplay();}
    else if(K==EKeys::O)CompassSetting(true);
    else if(K==EKeys::H){bDepartureHints=!bDepartureHints;SaveDisplay();}
    else if(K==EKeys::Left||K==EKeys::Right)StepSensitivity(K==EKeys::Right);
    else if(K==EKeys::Down||K==EKeys::MouseScrollDown)StepMix(-.1f);
    else if(K==EKeys::Up||K==EKeys::MouseScrollUp)StepMix(.1f);
    else return ViewKey(K);
    return true;
}

void ARidgeHUD::Preferences(ARidgeController* PC,AFogRun* Run)
{
    using namespace FogStyle;
    if(PC->VideoSheet.Open()){ScreenPanel(PC);return;}
    const float X=(Width-1040)*.5f,Y=(Height-596)*.5f,L=X+34,R=X+692;
    const auto Marked=[&](float At,float Row,FString LabelText,bool On,FKey Key)
    {Box(At,Y+Row,146,43,LabelText+(On?TEXT("  开"):TEXT("  关")),Key,On);};
    PaperWindow(X,Y,1040,596,Run?TEXT("行动暂停"):TEXT("行动设置"),
        Run?(Run->R().bPractice?TEXT("无损演练"):TEXT("正式行动")):TEXT("船舱"));
    Type(TEXT("操作与声音"),L,Y+114,211,20,Ivory,Heavy);
    Type(PC->bSettingsUnsaved?TEXT("已生效，未能保存"):TEXT("调整后立即生效并保存"),L+212,Y+114,398,16,PC->bSettingsUnsaved?Alert:Moss,Body,1);
    Controls(L,Y+135,611,PC);
    Panel(L,Y+303,610,1,Rule);
    Type(TEXT("辅助显示"),L,Y+329,173,19,Ivory,Heavy);
    Marked(L,351,TEXT("O   指南针"),PC->bCompass,EKeys::O);
    Box(L+154,Y+351,146,43,PC->bLargePrint?TEXT("T   文字    加大"):TEXT("T   文字    标准"),EKeys::T,PC->bLargePrint);
    Marked(L+308,351,TEXT("H   出发提示"),PC->bDepartureHints,EKeys::H);
    Box(L+462,Y+351,148,43,PC->bReduceMotion?TEXT("Y   动效   减少"):TEXT("Y   动效   标准"),EKeys::Y,PC->bReduceMotion);
    Panel(L,Y+412,610,1,Rule);
    Type(TEXT("窗口与分辨率"),L,Y+442,250,19,Ivory,Heavy);
    Type(FFogScreen::Current(*PC).Label(),L+255,Y+442,353,18,Paper,Heavy,1);
    Box(L,Y+467,610,43,TEXT("F4   选择画面尺寸   /   先预览再确认"),EKeys::F4);
    Type(TEXT("保留按键和画面尺寸"),L,Y+547,220,16,Ash);
    Box(L+228,Y+526,382,42,TEXT("R   恢复默认值…"),EKeys::R);
    Panel(X+667,Y+100,1,464,Rule);
    const float W=314;
    Type(Run?TEXT("本次行动"):TEXT("快捷操作"),R,Y+115,W,20,Ivory,Heavy);
    if(Run)
    {
        const auto& Self=Run->Player();
        Type(FString(Fog::FieldName(Run->R().MapId))+TEXT("   /   ")+Fog::Time(Run->TimeLeft()),R,Y+153,W,19,Warm,Heavy);
        Type(FString::Printf(TEXT("%d 件物资    /    %d 区"),Self.Cargo.Num(),Self.CountAreas()),R,Y+182,W,16,Paper);
    }
    else
    {
        Type(TEXT("按键设置可单独恢复。"),R,Y+155,W,16,Paper);
        Type(TEXT("已占用的按键需确认交换。"),R,Y+183,W,16,Paper);
    }
    Box(R,Y+216,W,48,TEXT("K   按键设置"),EKeys::K);
    if(Run)
    {
        Box(R,Y+277,W,46,TEXT("F1   操作指南"),EKeys::F1);
        Box(R,Y+336,W,46,TEXT("F6   暂存本局并回训练场"),EKeys::F6);
        Type(TEXT("暂存仅在本次运行中有效"),R,Y+403,W,16,Ash,Body,.5f);
    }
    Box(R,Y+444,W,45,Run?TEXT("Home   放弃行动…"):TEXT("Home   退出游戏…"),EKeys::Home);
    ActionButton(R,Y+508,W,60,Run?TEXT("Enter   继续行动"):TEXT("Enter   返回"),EKeys::Enter);
}

void ARidgeHUD::ScreenPanel(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto& Sheet=PC->VideoSheet;
    const bool Confirm=Sheet.Preview(),Reset=Sheet.Page==FFogScreen::EPage::Defaults;
    const float X=(Width-778)*.5f,Y=(Height-(Reset?342:463))*.5f,A=X+34;
    Buttons.Reset();
    PaperWindow(X,Y,778,Reset?342:463,Reset?TEXT("恢复常规设置"):TEXT("窗口与分辨率"),
        Reset?TEXT("等待确认"):Confirm?TEXT("预览中"):TEXT("选择尺寸"));
    if(Reset)
    {
        Type(TEXT("灵敏度 1.0     /     音量 100%     /     视野 80°"),A,Y+123,708,20,Ivory,Heavy);
        Type(TEXT("标准文字，开启指南针和出发提示"),A,Y+164,708,18,Paper);
        Type(TEXT("保留按键、画面尺寸与动效选择"),A,Y+205,708,17,Moss);
        Box(A,Y+254,307,54,TEXT("Esc   取消"),EKeys::Escape);
        ActionButton(A+323,Y+254,386,54,TEXT("Enter   确认恢复"),EKeys::Enter);
        return;
    }
    Type(Confirm?TEXT("原画面"):TEXT("当前画面"),A,Y+125,160,18,Paper);
    Type((Confirm?Sheet.Before:FFogScreen::Current(*PC)).Label(),A+162,Y+125,546,20,Paper,Heavy,1);
    Panel(A,Y+154,710,97,SteelPlate);
    Type(Sheet.Selected.Label(),A+89,Y+203,532,27,Ivory,Heavy,.5f);
    if(!Confirm)
    {
        Box(A+14,Y+174,69,56,TEXT("上一项"),EKeys::Left);
        Box(A+627,Y+174,69,56,TEXT("下一项"),EKeys::Right);
        Box(A,Y+270,285,45,TEXT("R   跟随屏幕尺寸"),EKeys::R);
        Type(TEXT("仅列出放得下的窗口尺寸"),A+289,Y+293,417,16,Ash,Body,1);
    }
    else
    {
        const float Remaining=FMath::Clamp(float(Sheet.Until-FPlatformTime::Seconds()),0.f,15.f);
        Type(FString::Printf(TEXT("%d 秒后恢复原画面"),FMath::CeilToInt(Remaining)),A,Y+290,286,19,Warm,Heavy);
        Meter(A+283,Y+287,426,7,Remaining/15.f,Brass,15);
    }
    const FString Hint=Sheet.Message.IsEmpty()?(Confirm?TEXT("切换窗口或按 Esc 会还原"):TEXT("预览 15 秒，确认后保存")):Sheet.Message;
    Type(Hint,A,Y+343,707,17,Sheet.Message.IsEmpty()?Paper:Warm);
    Box(A,Y+378,309,54,Confirm?TEXT("Esc   还原"):TEXT("Esc   返回"),EKeys::Escape);
    ActionButton(A+326,Y+378,384,54,Confirm?TEXT("Enter   保留画面"):TEXT("Enter   预览"),EKeys::Enter);
}
