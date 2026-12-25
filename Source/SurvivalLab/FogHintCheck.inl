// Offscreen only. Remaps live for this process and never touch the user's bindings.
if(FParse::Param(FCommandLine::Get(),TEXT("RidgeContextHints")))
{
    if(!Check(FParse::Param(FCommandLine::Get(),TEXT("RenderOffscreen"))&&
        V->SlotName(0).StartsWith(TEXT("Test_Fog_Hints_"))&&V->Slot<0&&!V->Ledger.Revision&&
        !V->Suspended(),TEXT("hint drill on a fresh, untouched slot")))return;
    if(Stage==0)
    {
        if(!Check(FieldBindings.IsEmpty()&&Page==EFogPage::Depot,TEXT("fresh isolated bindings")))return;
        FieldBindings={{EKeys::Escape,EKeys::NumPadFour},{EKeys::R,EKeys::NumPadFive},{EKeys::J,EKeys::NumPadEight}};
        Press(EKeys::Tab);Advance();return;
    }
    if(!Check(Page==EFogPage::Warehouse&&V->Ledger.Placed(),TEXT("hint drill stays in locker")))return;
    const int I=V->Ledger.Shelves.IndexOfByPredicate([](const auto& A){return A.Kind==FogStore::Kind(FogStore::Primary,1);});
    if(!Check(I>=0,TEXT("find original rifle")))return;
    const auto& T=V->Ledger.Shelves[I];
    const FVector2D P=Physical(H->BoardAt+FVector2D(T.Cell%16+.5,T.Cell/16+.5)*H->CellSide);
    const FVector2D D=P+FVector2D(1,7)*H->CellSide*H->Scale;
    auto Hover=[&](FVector2D At){return ProbePointer(GetWorld(),At,EProbe::Hover,D);};
    auto Begin=[&](){return ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),D,EProbe::Move,P);};
    auto End=[&](){return ProbePointer(GetWorld(),D,EProbe::Up,D);};
    switch(Stage)
    {
    case 1:
        if(!Check(!bPointerHints&&KeyName(EKeys::J)==TEXT("Num8")&&KeyName(EKeys::R)==TEXT("Num5")&&H->CellSide>0,
            TEXT("keyboard mode displays mapped sort and reload")))return;
        PickRow(INDEX_NONE);Hover(D);Advance();return;
    case 2:Frame(Choice<0&&!H->Dragging(),TEXT("hint-blank"));return;
    case 3:Hover(P);Advance();return;
    case 4:Frame(bPointerHints&&(H->CursorPos-H->BoardAt).Size()<H->CellSide*2,TEXT("hint-hover"));return;
    case 5:if(Check(Begin(),TEXT("actual drag down and move")))Advance();return;
    case 6:
        if(!Check(H->Dragging()&&GridDragHint().Contains(TEXT("右键")),TEXT("mouse cancel while holding rifle")))return;
        Frame(true,TEXT("hint-drag"));return;
    case 7:Press(EKeys::R);Advance();return;
    case 8:
        Frame(!bPointerHints&&H->Dragging()&&H->bTurnTile!=T.bTurned&&GridDragHint().Contains(TEXT("R 旋转"))&&
              GridDragHint().Contains(TEXT("Num4"))&&!GridDragHint().Contains(TEXT("Num5")),TEXT("hint-turn"));return;
    case 9:Press(EKeys::NumPadFour);Advance();return;
    case 10:
        if(!Check(!H->Dragging()&&End()&&Page==EFogPage::Warehouse,TEXT("reassigned cancel leaves locker intact")))return;
        Hover(P);Inject(EKeys::LeftAlt,true);Advance();return;
    case 11:
        if(Check(ProbePointer(GetWorld(),P,EProbe::Down,P,EKeys::RightMouseButton)&&
            ProbePointer(GetWorld(),P,EProbe::Up,P,EKeys::RightMouseButton),TEXT("Alt and right click from locker")))Advance();
        return;
    case 12:
        Inject(EKeys::LeftAlt,false);
        Frame(H->IndexItem==T.Kind&&!H->ItemMenu.Open(),TEXT("hint-index"));return;
    case 13:Press(EKeys::NumPadFour);Advance();return;
    case 14:
        if(!Check(H->IndexItem<0&&!H->Dragging(),TEXT("mapped key exits index to locker")))return;
        Hover(P);Advance();return;
    case 15:if(Check(Begin(),TEXT("drag again before focus loss")))Advance();return;
    case 16:
        if(!Check(H->Dragging(),TEXT("holding item")))return;
        // LostFocus ignores platform calls during the test run. Replay its
        // focus flag and held-state reset without deactivating the user's app.
        NewsFocus(true);ResetHeld();Advance();return;
    case 17:
        Frame(!H->Dragging()&&GridDragHint().IsEmpty()&&H->CursorPos.X<0,TEXT("hint-away"));return;
    case 18:NewsFocus(false);End();Advance();return;
    case 19:
        if(!Check(!H->Dragging()&&!H->ItemMenu.Open()&&H->Board.Tiles==V->Ledger.Shelves&&PressedBindings.IsEmpty(),
            TEXT("focus restoration leaves same items and no held mapping")))return;
        EndBench();return;
    default:Check(false,TEXT("unexpected hint step"));return;
    }
}
