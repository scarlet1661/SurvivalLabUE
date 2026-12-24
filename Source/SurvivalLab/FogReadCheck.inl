// Included by DisplayBench after the regular menu has been drawn.
// The same seven real pages are then exercised by the standard display route.
if(ReadCheck&&Stage>=4920&&Stage<4940)
{
    if(Stage<=4923)
    {
        const int Edge=Stage-4920;
        if(!Check(Page==EFogPage::Settings&&bLargePrint==bool(Edge%2)&&H->bReadLarge==bLargePrint,
            TEXT("label setting matches screen at next paint")))return;
        const auto* Button=H->Buttons.FindByPredicate([](const auto& B){return B.Key==EKeys::T;});
        if(!Check(Button&&Button->Size.X==200&&Button->Size.Y==44,TEXT("text control present at drawn size")))return;
        const auto Px=Physical(Button->P),Far=Physical(Button->P+Button->Size);
        const FVector2D P((Edge&1)?Far.X-2:Px.X+2,(Edge&2)?Far.Y-2:Px.Y+2);
        if(!Check(ProbePointer(GetWorld(),P,EProbe::Down,P)&&ProbePointer(GetWorld(),P,EProbe::Up,P),
            FString::Printf(TEXT("button corner %d sends down and up"),Edge)))return;
        Advance();return;
    }
    if(Stage==4924)
    {
        if(!Check(!bLargePrint&&!H->bReadLarge,TEXT("fourth corner toggled exactly once")))return;
        Press(EKeys::T);Advance(4927);return;
    }
    if(Stage==4927)
    {
        if(!Check(bLargePrint,TEXT("keyboard enables large text after four pointer toggles")))return;
        bLargePrint=false;CompassSetting(false);
        if(!Check(bLargePrint&&bCompass&&ViewDegrees==80,TEXT("read label choice from disk without affecting adjacent settings")))return;
        Press(EKeys::Escape);Advance(4925);return;
    }
    if(Stage==4925)
    {
        if(!Check(Page==EFogPage::Depot&&H->ReadSize(14)==16&&H->ReadSize(24)==24,
            TEXT("enlarge small captions, preserve titles")))return;
        Frame(H->Width>=1365&&H->Height>=767,TEXT("read-depot"));return;
    }
    if(Stage==4926)
    {
        if(Click(EKeys::F3))Advance(1250);
        return;
    }
    if(!Check(Page==EFogPage::Warehouse&&V->Ledger.Revision==0&&!H->Dragging(),TEXT("readout never changes real stock")))return;
    const auto* Mag=H->Board.Tiles.FindByPredicate([](const auto& A){return FogStore::IsMag(A.Kind)&&FogStore::Rounds(A.Kind)>=10;});
    if(!Check(Mag&&H->CellSide>0,TEXT("two digit magazine in stock")))return;
    const FVector2D P=Physical(H->ShelfAt+FVector2D(Mag->Cell%H->Board.Width+.5,Mag->Cell/H->Board.Width+.5)*H->CellSide);
    if(Stage==4930)
    {
        ProbePointer(GetWorld(),P,EProbe::Hover,P);
        Advance();return;
    }
    if(Stage==4931)
    {
        const auto Pos=(H->CursorPos-H->ShelfAt)/H->CellSide;
        Frame(ShelfTop==0&&Choice==0&&int(Pos.X)+int(Pos.Y)*H->Board.Width==Mag->Cell,TEXT("read-magazine"));return;
    }
    if(Stage==4932)
    {
        ProbePointer(GetWorld(),P,EProbe::WheelDown,P);
        Advance();
        return;
    }
    if(Stage==4933)
    {
        if(!Check(ShelfTop==3&&FMath::Abs((H->ShelfAt.Y-H->BoardAt.Y)-3*H->CellSide)<.02,TEXT("scroll changes both hit and paint origin")))return;
        ProbePointer(GetWorld(),P,EProbe::WheelUp,P);
        Advance();return;
    }
    if(Stage==4934)
    {
        if(Check(ShelfTop==0&&Choice==0,TEXT("wheel restores selected shelf without touching contents")))Advance(3);
        return;
    }
    Check(false,TEXT("unknown read check"));return;
}
