#include "ClinicBoard.h"
#include "ClinicControl.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Widgets/SWidget.h"

void UClinicBoard::ClearGesture()
{
    bDragging=bDown=bSplit=bControl=bTurn=false;Start=FClinicHot();
}
void UClinicBoard::SwitchPage()
{
    ClearGesture();bMenu=false;Tip=-1;Confirm=-1;Scroll=0;Tab=0;
    Help.Reset();Controls.Reset();bReady=false;
    if(Input->Page==EClinicPage::Closed)Release();
}

const FClinicHot* UClinicBoard::Find(FVector2D At)const
{
    for(int I=Controls.Num()-1;I>=0;--I)
        if(Controls[I].Bounds.IsInside(At))return &Controls[I];
    return nullptr;
}
const FClinicHot* UClinicBoard::Find(EClinicAction Action,int A)const
{
    for(const auto& H:Controls)if(H.Is(Action,A))return &H;
    return nullptr;
}
void UClinicBoard::Move(FVector2D At)
{
    Cursor=At;
    if(!bDown)return;
    if(!bDragging&&(At-DownAt).Size()>4.)bDragging=true;
    if(!bDragging)return;
    const auto Shift=At-Pointer;
    Pointer=At;
    if(Start.Tap==EClinicTap::Orbit)
    {
        Orbit=FMath::UnwindDegrees(Orbit-float(Shift.X)*.63f);
        Pitch=FMath::Clamp(Pitch+float(Shift.Y)*.56f,-65.f,85.f);
    }
    if(Start.Tap==EClinicTap::Preview)
    {
        bSpin=false;PartYaw=FMath::UnwindDegrees(PartYaw-float(Shift.X)*.66f);
        PartPitch=FMath::Clamp(PartPitch+float(Shift.Y)*.63f,-89.f,89.f);
    }
}
void UClinicBoard::Press(FVector2D At,bool Context)
{
    ClearGesture();Tip=-1;
    Cursor=DownAt=Pointer=At;
    const auto* Site=Find(At);
    if(bMenu&&(!Site||Site->Tap!=EClinicTap::Menu)){bMenu=false;return;}
    if(!Site)return;
    if(!Site->bEnabled)
    {
        Input->Feedback=Site->Hint;Input->NoteUntil=GetWorld()->GetRealTimeSeconds()+2.1;return;
    }
    if(Site->Tap==EClinicTap::Item)
    {
        if(const auto* Part=Input->Locker()->Kit.Find(Site->A))
        {
            Item=Part->Serial;bTurn=Part->bTurn;
            bControl=FSlateApplication::Get().GetModifierKeys().IsControlDown()||GetOwningPlayer()->IsInputKeyDown(EKeys::LeftControl)||
                GetOwningPlayer()->IsInputKeyDown(EKeys::RightControl);
            bSplit=bControl&&Part->Count>1;
            if(Context)
            {
                bMenu=true;MenuPoint=FVector2D(FMath::Min(At.X,1154.),FMath::Min(At.Y,499.));return;
            }
        }
    }
    if(Context)return;
    bDown=true;Start=*Site;
}
void UClinicBoard::Drop(FVector2D At)
{
    if(!bDown)return;
    Move(At);
    const auto Source=Start;
    const auto* Site=Find(At);
    const bool Drag=bDragging;
    const int Flags=(bTurn?1:0)+(bSplit?2:0);
    const bool Fast=bControl;
    ClearGesture();
    using Tap=EClinicTap;
    using Act=EClinicAction;
    if(Source.Tap==Tap::Track)
    {
        const double T=Clinic::Sat((At.X-Source.Bounds.Min.X)/Source.Bounds.GetSize().X);
        const int Value=FMath::RoundToInt(Source.B+T*(Source.C-Source.B));
        Input->Send(Source.Action,Source.A<0?Value:Source.A,Source.A<0?0:Value);
        return;
    }
    if(!Site||!Site->bEnabled)return;
    if(Drag&&Source.Tap==Tap::Item)
    {
        if(Site->Tap==Tap::Grid||Site->Tap==Tap::Item)
        {
            const int Dest=Site->Tap==Tap::Grid?Site->A:Site->B;
            const int Cell=Site->Tap==Tap::Grid?Site->B:Site->C;
            Input->Send(Act::Move,Source.A,Dest,Cell,Flags);
        }
        else if(Site->Tap==Tap::Part&&Input->Page==EClinicPage::Care)Use(Source.A,Site->A);
        return;
    }
    if(Drag||Site->Bounds.Min!=Source.Bounds.Min||Site->Tap!=Source.Tap||Source.Action!=Site->Action||Site->A!=Source.A)return;
    if(Source.Tap==Tap::Item&&Fast){Input->Send(Act::Transfer,Source.A);return;}
    Activate(Source);
}
void UClinicBoard::Use(int Serial,int Part)
{
    const auto* Actor=Input->Target(false);
    const auto* Stack=Input->Locker()->Kit.Find(Serial);
    if(!Actor||!Stack||Stack->bReserved)return;
    if(Input->Page==EClinicPage::Gear)
    {
        Item=Serial;Input->Open(EClinicPage::Care);return;
    }
    if(Input->Page!=EClinicPage::Care)return;
    const auto& S=Actor->Exam;
    int TargetPart=Part<0?S.Selection:Part,Id=Part<0?S.WoundId:-1;
    // Keep the region and wound from the preview. Never switch limbs in transit.
    if(S.bUnknown||!S.Match(Stack->Kind,TargetPart,Id,Part>=0))
    {
        Input->Feedback=TEXT("请核对人偶的伤口与训练药品");
        Input->NoteUntil=GetWorld()->GetRealTimeSeconds()+2.1;return;
    }
    Input->Feedback.Reset();
    Input->Send(EClinicAction::Packed,Serial,TargetPart,Id,1);
}
void UClinicBoard::ReadRay(FVector2D At)
{
    if(ScreenSpan<=0.)return;
    const double Unit=ScreenSpan/392.;
    FClinicOrder Pick;
    Pick.Action=EClinicAction::PickImpact;Pick.A=bDirect?1:0;
    Pick.Start=LookFrom+CameraAxis.Quaternion().GetAxisY()*((At.X-616.)*Unit)+
        CameraAxis.Quaternion().GetAxisZ()*((394.-At.Y)*Unit);
    Pick.Axis=CameraAxis.Vector();
    Input->Issue(Pick);
}

void UClinicBoard::Activate(const FClinicHot& H)
{
    using Tap=EClinicTap;
    using Act=EClinicAction;
    auto* PC=CastChecked<ARidgeController>(Input->GetOwner());
    const auto* Doll=Input->Target(false);
    if(!Doll)return;
    const auto& S=Doll->Exam;
    bMenu=false;
    switch(H.Tap)
    {
    case Tap::Order:
        if(H.Action==Act::Page){Input->Open(EClinicPage(H.A));return;}
        if(H.Action==Act::Packed||H.Action==Act::Buy)
        {
            Input->Feedback.Reset();
            Input->Send(H.Action,H.A,H.B,H.C,1);
        }
        else if(H.Action!=Act::None)Input->Send(H.Action,H.A,H.B,H.C,H.D);
        break;
    case Tap::Part:
        Input->FocusedPart=H.A;
        if(Input->Page!=EClinicPage::Self)Input->Send(Act::SelectPart,H.A);
        Scroll=0;break;
    case Tap::Orbit:ReadRay(Cursor);break;
    case Tap::View:Orbit=H.A;Pitch=H.B;Zoom=1.f;break;
    case Tap::Direct:bDirect=!bDirect;break;
    case Tap::Preview:break;
    case Tap::Spin:bSpin=!bSpin;break;
    case Tap::Plate:
        Armor=H.A;
        if(bShell){bShell=bSpin=false;PartYaw=19.f;PartPitch=9.f;}
        break;
    case Tap::Supply:Supply=H.A;break;
    case Tap::Use:Input->Send(Act::Buy,Supply,S.Selection,S.WoundId);break;
    case Tap::Item:Item=H.A;break;
    case Tap::Course:
        PC->Selected=H.A;
        if(H.B)PC->Runner()->ServerItem(ERidgeItem(H.A),H.B==2);break;
    case Tap::Log:Tab=H.A;Scroll=0;break;
    case Tap::Wheel:Scroll=FMath::Max(0,Scroll+H.A);break;
    case Tap::Detail:bSpin=false;bShell=H.A!=0;PartYaw=bShell?90.f:19.f;PartPitch=bShell?0.f:9.f;break;
    case Tap::DetailAngle:bSpin=false;PartYaw=H.A;PartPitch=0.f;break;
    case Tap::Menu:
        if(H.Action==Act::Packed)Use(Item);
        else if(H.Action==Act::Move)
        {
            if(const auto* Stack=Input->Locker()->Kit.Find(Item))
                Input->Send(Act::Move,Item,Stack->CaseId,Stack->Cell,Stack->bTurn?0:1);
        }
        else Input->Send(H.Action,Item);
        break;
    case Tap::Confirm:Confirm=H.A;break;
    case Tap::Reset:Input->Send(Act::Reset,Confirm);Confirm=-1;Item=0;Scroll=0;break;
    case Tap::Cancel:Confirm=-1;break;
    default:break;
    }
}
bool UClinicBoard::Handle(FKey Key,bool Down,ARidgeController& PC)
{
    using Act=EClinicAction;
    using Page=EClinicPage;
    if(Key==EKeys::LeftMouseButton||Key==EKeys::RightMouseButton)
    {
        auto P=Down?PC.PointerDownAt:PC.PointerUpAt;
        if(P.X<0.)return true;
        P=Relative(P);
        if(Down)Press(P,Key==EKeys::RightMouseButton);
        else if(Key==EKeys::LeftMouseButton)Drop(P);
        return true;
    }
    if(!Down)return true;
    if(Confirm>=0)
    {
        if(Key==EKeys::Escape)Confirm=-1;
        return true;
    }
    if(bMenu){if(Key==EKeys::Escape)bMenu=false;return true;}
    const auto Current=Input->Page;
    if(Key==EKeys::Tab||Key==EKeys::Escape){Input->Open(Page::Closed);return true;}
    if(Key==EKeys::B){Input->Open(Page::Care);return true;}
    if(Key==EKeys::C){Input->Open(Page::Course);return true;}
    if(Key==EKeys::Tilde){Input->Open(Page::Self);return true;}
    if(Key==EKeys::F7){Input->Open(Page::Range);return true;}
    if(Key==EKeys::H||Key==EKeys::Left||Key==EKeys::Right)
    {
        Input->Open(Current==Page::Gear?Page::Care:Page::Gear);return true;
    }
    const bool Gear=Current==Page::Gear;
    const bool Practice=Current==Page::Course;
    if(Key==EKeys::R&&bDown&&Start.Tap==EClinicTap::Item){bTurn=!bTurn;bDragging=true;return true;}
    if(Key==EKeys::R&&Gear&&Item>0)
    {
        FClinicHot Toggle;Toggle.Tap=EClinicTap::Menu;Toggle.Action=Act::Move;Activate(Toggle);return true;
    }
    if(Practice&&(Key==EKeys::Up||Key==EKeys::Down||Key==EKeys::MouseScrollUp||Key==EKeys::MouseScrollDown))
    {
        PC.Selected=(PC.Selected+(Key==EKeys::Up||Key==EKeys::MouseScrollUp?-1:1)+int(ERidgeItem::Count))%int(ERidgeItem::Count);
        return true;
    }
    if(Key==EKeys::MouseScrollDown||Key==EKeys::MouseScrollUp)
    {
        const auto* At=Find(Cursor);
        const int Step=Key==EKeys::MouseScrollUp?1:-1;
#if !UE_BUILD_SHIPPING
        if(FParse::Param(FCommandLine::Get(),TEXT("RidgeClinicUI")))
            UE_LOG(LogTemp,Display,TEXT("CLINIC_SCROLL pos=%s over=%d step=%d"),*Cursor.ToString(),At?int(At->Tap):-1,Step);
#endif
        if(At&&At->Tap==EClinicTap::Orbit)Zoom=FMath::Clamp(Zoom+Step*.13f,.72f,3.8f);
        else Scroll=FMath::Clamp(Scroll-Step,0,500);
        return true;
    }
    const bool HasBody=!Gear&&!Practice&&Current!=Page::Armor;
    if(HasBody&&(Key==EKeys::Up||Key==EKeys::Down))
    {
        // Only preview until confirmation. A wound click or 3D pick can have changed the target.
        const auto* Doll=Input->Target(false);
        if(!Doll)return true;
        const int FromPart=Tip>=0?Tip:Current==Page::Self?Input->FocusedPart:Doll->Exam.Selection;
        Tip=(FromPart+(Key==EKeys::Up?8:1))%9;
        return true;
    }
    if(Key==EKeys::Enter||Key==EKeys::SpaceBar||Key==EKeys::Delete)
    {
        const bool Delete=Key==EKeys::Delete;
        if(HasBody&&!Delete&&Tip>=0)
        {
            FClinicHot RegionKey;
            RegionKey.Tap=EClinicTap::Part;
            RegionKey.A=Tip;Tip=-1;
            Activate(RegionKey);
        }
        else if((Gear||Current==Page::Care)&&Item&&Input->Locker()->Kit.Find(Item))
        {
            if(Delete)Input->Send(Act::Discard,Item);else Use(Item);
        }
        else if(Practice)
            PC.Runner()->ServerItem(ERidgeItem(PC.Selected),Delete);
    }
    return true;
}

bool UClinicControl::Key(FKey K,bool Down)
{
    if(!Here())return false;
    auto* PC=CastChecked<ARidgeController>(GetOwner());
    if(PC->bMenu||PC->bHelp||PC->bChangingWorld)return false;
    if(Page!=EClinicPage::Closed&&Board)return Board->Handle(K,Down,*PC);
    if(Down&&(K==EKeys::Tilde||K==EKeys::F7||K==EKeys::B||K==EKeys::Tab))
    {
        Open(K==EKeys::Tilde?EClinicPage::Self:K==EKeys::F7?EClinicPage::Range:K==EKeys::B?EClinicPage::Care:EClinicPage::Gear);
        return true;
    }
    auto* Body=Target(true);
    if(!Body||Body->Drive.Slot<0)return false;
    if(K==EKeys::RightMouseButton&&(!Down||PC->bCaptured))
    {
        if(Down)PC->bSprintLock=PC->bTapSprint=false;
        Send(EClinicAction::Aim,Down?1:0);return true;
    }
    if(K==EKeys::LeftMouseButton&&(!Down||PC->bCaptured))
    {
        bTrigger=Down;
        if(Down)
        {
            Send(EClinicAction::Fire);
            RepeatAt=GetWorld()->GetRealTimeSeconds()+(Body->Drive.Slot==0?.10:.085);
        }
        return true;
    }
    if(K==EKeys::R&&Down){Send(EClinicAction::Reload);return true;}
    if(K==EKeys::Four&&Down){Send(EClinicAction::Slot,-1);return true;}
    return false;
}
