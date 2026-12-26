    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeScreen"))&&
        FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&V->SlotName(0).StartsWith(TEXT("Test_Fog_")))
    {
        using Sheet=FFogScreen;
        auto& Panel=VideoSheet;
        const bool Cold=FParse::Param(FCommandLine::Get(),TEXT("RidgeScreenRead"));
        const bool ScreenOnly=FParse::Param(FCommandLine::Get(),TEXT("RidgeScreenOnly"));
        const bool Across=FMath::IsNearlyEqual(Sensitivity,1.1f)&&ViewDegrees==100&&!bCompass&&!bDepartureHints&&bLargePrint;
        const bool Fresh=Sensitivity==1.f&&ViewDegrees==80&&bCompass&&bDepartureHints&&!bLargePrint&&Volume==1.f;
        const auto Swapped=[&](){return FieldBindings.FindRef(EKeys::Zero)==EKeys::Z&&FieldBindings.FindRef(EKeys::Z)==EKeys::Zero;};
        const auto Sample=Sheet::FMode{FIntPoint(1280,720),EWindowMode::Windowed};
        const auto Current=Sheet::Current(*this);
        const auto SelectSample=[&]()
        {
            if(!Check(Panel.Choices.Contains(Sample),FString::Printf(TEXT("720p option is available (%d choices)"),Panel.Choices.Num())))return false;
            for(int32 I=0;I<Panel.Choices.Num()&&Panel.Selected!=Sample;++I)Hotkey(EKeys::Right);
            return Check(Panel.Selected==Sample,TEXT("walk choices with arrows"));
        };
        if(InFog())
        {
            auto* Active=Fog();
            if(!Active||!Active->bReady||Active->R().Runners.IsEmpty())return;
            switch(Stage)
            {
            case 0:
                if(Elapsed<.61f)return;
                if(!Check(Active->R().bPractice&&Across&&Volume==.85f&&Swapped(),TEXT("controls, aids and audio survived deployment")))return;
                Hotkey(EKeys::Escape);Advance();return;
            case 1:Frame(Page==EFogPage::Pause,TEXT("settings-field"));return;
            case 2:if(Click(EKeys::Up))Advance();return;
            case 3:
                if(!Check(Across&&Volume==.95f&&V->Volume==Volume&&!bSettingsUnsaved,TEXT("pause raises and saves volume")))return;
                if(Click(EKeys::F4))Advance();return;
            case 4:
                if(!Check(Panel.Open()&&Panel.Before==Current,TEXT("pause has the same display options")))return;
                Hotkey(EKeys::Escape);Hotkey(EKeys::Enter);Advance();return;
            case 5:
                Check(!Panel.Open()&&Page==EFogPage::Field&&Across&&Volume==.95f,TEXT("close just the sheet then resume field"));
                EndBench();return;
            default:Check(false,TEXT("unexpected settings field stage"));return;
            }
        }
        switch(Stage)
        {
        case 0:
            if(Elapsed<.7f)return;
            if(Cold)
            {
                if(!Check(bReduceMotion&&Across&&Volume==.95f&&Swapped()&&!bSettingsUnsaved,TEXT("new process retained field volume, FOV, pointing, swapped keys and aids")))return;
                if(!ScreenOnly&&!Check(Current==Sample,FString::Printf(TEXT("restart uses confirmed window %s"),*Current.Label())))return;
            }
            else if(!Check(Fresh&&FieldBindings.IsEmpty(),TEXT("clean player settings")))return;
            if(Click(EKeys::P,-1,true))Advance();return;
        case 1:
            if(!Check(Page==EFogPage::Settings,TEXT("open from cabin strip")))return;
            if(Cold){Frame(Across,TEXT("settings-reopen"),45);return;}
            Frame(Fresh,TEXT("settings-start"));return;
        case 2:
            if(Click(EKeys::Right))Advance();return;
        case 3:
            if(!Check(Sensitivity==1.1f&&Sensitivity==V->Sensitivity,TEXT("one pointer click changes look speed")))return;
            Hotkey(EKeys::T);Hotkey(EKeys::H);Hotkey(EKeys::O);Hotkey(EKeys::Down);
            if(!Check(Volume==.9f,TEXT("volume step down")))return;
            StepMix(-.05f);if(Click(EKeys::Equals,100))Advance();return;
        case 4:
            if(!Check(Across&&Volume==.85f&&!bSettingsUnsaved,TEXT("all regular settings change and persist")))return;
            if(Click(EKeys::Y))Advance(401);return;
        case 401:
            if(!Check(bReduceMotion&&H->ItemSignals.bReduced&&H->OpenPaper==1.f&&H->HotEdges.IsEmpty(),TEXT("reduced motion snaps controls and avoids hover tween")))return;
            TakeFrame(TEXT("settings-motion"));Advance(402);return;
        case 402:if(Click(EKeys::R))Advance(5);return;
        case 5:Frame(Panel.Open()&&Across,TEXT("settings-restore"));return;
        case 6:
            Hotkey(EKeys::Escape);
            if(!Check(!Panel.Open()&&Across&&Volume==.85f,TEXT("cancel leaves preferences untouched")))return;
            Hotkey(EKeys::R);Hotkey(EKeys::Enter);Advance();return;
        case 7:
            if(!Check(bReduceMotion&&!Panel.Open()&&Fresh&&!bSettingsUnsaved,TEXT("confirm restores defaults")))return;
            Hotkey(EKeys::T);Hotkey(EKeys::H);Hotkey(EKeys::O);Hotkey(EKeys::Down);StepMix(-.05f);Hotkey(EKeys::Right);
            for(int32 I=0;I<4;++I)Hotkey(EKeys::Equals);
            if(Click(EKeys::K))Advance();return;
        case 8:
            if(!Check(Across&&EditingKeys(),TEXT("open key sheet")))return;
            if(Click(EKeys::F10,0))Advance();return;
        case 9:Press(EKeys::Z);Advance();return;
        case 10: // physical key capture goes through InputKey, like a player's Z press.
            Frame(SwapFrom==EKeys::Zero&&SwapWith==EKeys::Z&&KeyFeedback.Contains(TEXT("拔刀"))&&
            KeyFeedback.Contains(TEXT("趴"))&&FieldBindings.IsEmpty(),TEXT("settings-conflict"));return;
        case 11:
            Hotkey(EKeys::Escape);
            if(!Check(EditingKeys()&&!SwapFrom.IsValid()&&FieldBindings.IsEmpty(),TEXT("cancel conflict preserves exact mapping")))return;
            KeyPanelAction(0);Press(EKeys::Z);Advance();return;
        case 12:if(Click(EKeys::F10,-3))Advance();return;
        case 13:
            if(!Check(Swapped()&&!SwapFrom.IsValid(),TEXT("explicit exchange preserves both actions")))return;
            Hotkey(EKeys::Escape);Advance();return;
        case 14:
        {
            const auto Small=Sheet::Options({1280,720},{1280,680});
            if(!Check(!EditingKeys()&&Small.Num()==2&&Small[0].Mode==EWindowMode::WindowedFullscreen&&
                Small[1].Size==FIntPoint(960,540)&&Sheet::Options({0,0},{0,0}).IsEmpty(),TEXT("omit oversized windows and unknown displays")))return;
            if(Click(EKeys::F4))Advance();return;
        }
        case 15:
            if(!Check(Panel.Page==Sheet::EPage::Display&&Panel.Before==Current,TEXT("size sheet starts at current view")))return;
            Panel.Selected.Size=FIntPoint(9999,8888);Hotkey(EKeys::Enter);
            if(!Check(!Panel.Preview()&&!Panel.Message.IsEmpty(),TEXT("stale oversized option cannot preview")))return;
            Hotkey(EKeys::R);if(!SelectSample())return;
            Frame(!Panel.Preview()&&Current!=Sample,TEXT("settings-pick"));return;
        case 16:if(Click(EKeys::Enter))Advance();return;
        case 17:
            if(Elapsed<.63f)return;
            if(!Check(Panel.Preview()&&Current==Sample,FString::Printf(TEXT("reached preview %s before %s"),*Current.Label(),*Panel.Before.Label())))return;
            Frame(Panel.Until>FPlatformTime::Seconds(),TEXT("settings-preview"));return;
        case 18:
            Hotkey(EKeys::H);Hotkey(EKeys::Down);
            if(!Check(!bDepartureHints&&Volume==.85f,TEXT("preview blocks ordinary shortcuts")))return;
            Hotkey(EKeys::Escape);Advance();return;
        case 19:
            if(Elapsed<.63f)return;
            if(!Check(!Panel.Preview()&&Panel.Before==Current&&Panel.Open(),FString::Printf(TEXT("escape restored previous window %s expected %s %s"),*Current.Label(),*Panel.Before.Label(),*Panel.Message)))return;
            if(!SelectSample())return;
            Hotkey(EKeys::Enter);Advance();return;
        case 20:
            if(Elapsed<.63f)return;
            if(!Check(Panel.Preview()&&Current==Sample,TEXT("second preview active")))return;
            if(!FParse::Param(FCommandLine::Get(),TEXT("RidgeWaitScreen")))Panel.Until=FPlatformTime::Seconds()-.01;
            Advance();return;
        case 21:
            if(Elapsed<.63f||FPlatformTime::Seconds()<=Panel.Until+.4)return;
            Advance(201);return;
        case 201:
            if(Elapsed<.32f)return;
            if(!Check(!Panel.Preview()&&Panel.Before==Current&&!Panel.Message.IsEmpty(),TEXT("deadline undoes video mode")))return;
            Frame(Across,TEXT("settings-return"),22);return;
        case 22:
            if(ScreenOnly){Hotkey(EKeys::Escape);Advance(25);return;}
            if(!SelectSample())return;
            Hotkey(EKeys::Enter);Advance(220);return;
        case 220:
            if(Elapsed<.63f)return;
            if(!Check(Panel.Preview()&&Current==Sample,TEXT("preview before focus loss")))return;
            LostFocus();Advance();return;
        case 221:
            if(Elapsed<.63f)return;
            if(!Check(!Panel.Preview()&&Panel.Before==Current&&Panel.Message.Contains(TEXT("切换窗口")),TEXT("focus callback undoes preview")))return;
            if(!SelectSample())return;
            Hotkey(EKeys::Enter);Advance(23);return;
        case 23:
            if(Elapsed<.63f)return;
            if(!Check(Panel.Preview()&&Current==Sample,TEXT("final preview matches requested pixels")))return;
            if(Click(EKeys::Enter))Advance();return;
        case 24:
            if(!Check(!Panel.Open()&&Current==Sample,FString::Printf(TEXT("retained confirmed window %s"),*Panel.Message)))return;
            Frame(Across&&Swapped(),TEXT("settings-confirm"));return;
        case 25:
            Hotkey(EKeys::Escape);Advance();return;
        case 26:
            if(!V->bPractice)Hotkey(EKeys::G);
            if(!Check(Page==EFogPage::Depot&&V->bPractice,TEXT("no charge for settings rehearsal")))return;
            Hotkey(EKeys::Enter);Advance();return;
        case 45:
            Hotkey(EKeys::R);Hotkey(EKeys::Enter);Advance();return;
        case 46:
            if(!Check(Fresh&&Swapped()&&(!ScreenOnly?Current==Sample:true),TEXT("restore without resetting key or screen choices")))return;
            Hotkey(EKeys::K);KeyPanelAction(-2);KeyPanelAction(-2);
            if(!Check(FieldBindings.IsEmpty(),TEXT("separate reset for bindings")))return;
            EndBench();return;
        default:if(Elapsed>6.f)Check(false,TEXT("field entry timeout"));return;
        }
    }
