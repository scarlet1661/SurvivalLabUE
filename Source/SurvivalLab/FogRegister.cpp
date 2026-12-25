#include "FogOrigin.h"
#include "RidgeController.h"

namespace
{
    const FKey Digits[]={EKeys::Zero,EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five,EKeys::Six,EKeys::Seven,EKeys::Eight,EKeys::Nine};
    const FKey PadDigits[]={EKeys::NumPadZero,EKeys::NumPadOne,EKeys::NumPadTwo,EKeys::NumPadThree,EKeys::NumPadFour,
        EKeys::NumPadFive,EKeys::NumPadSix,EKeys::NumPadSeven,EKeys::NumPadEight,EKeys::NumPadNine};
}
void UFogOrigin::EnrollKey(ARidgeController& PC,FKey Button)
{
    using namespace FogOrigin;
    if(Bound())return;
    if(Beat==EBeat::Approve)
    {
        if(Button==EKeys::BackSpace||Button==EKeys::Escape){Move(EBeat::Enroll);return;}
        if(Button!=EKeys::Enter||Age<.3f)return;
        Identity=FGuid::NewGuid();
        bJoinedLate=bOptional;
        if(!Store(PC,true))
        {
            Identity.Invalidate();
            Trouble=TEXT("登记未保存，请重试。");
            return;
        }
        if(Path){Leave(PC);return;}
        if(!bOptional&&PC.bStartDepot&&PC.FirstReel())
        {
            Move(EBeat::Off);
            PC.PlayNews(false);
        }
        else Move(EBeat::Notice);
        return;
    }
    if(Button==EKeys::Enter)
    {
        if(Alias.IsEmpty())Trouble=TEXT("请填写登记名");
        else Move(EBeat::Approve);
        return;
    }
    if(Button==EKeys::BackSpace)
    {
        if(!Alias.IsEmpty())
        {
            Alias.LeftChopInline(1);
            Trouble.Reset();
        }
        return;
    }
    const auto Letter=Button.GetFName().ToString().ToUpper();
    TCHAR C=0;
    if(Letter.Len()==1&&Letter[0]>='A'&&Letter[0]<='Z')C=Letter[0];
    else for(int I=0;I<10;++I)if(Button==Digits[I]||Button==PadDigits[I])
    {
        if(Alias.IsEmpty()){Trouble=TEXT("首位须为英文字母");return;}
        C='0'+I;
        break;
    }
    if(!C)
    {
        const uint32 *Code=nullptr,*Character=nullptr;
        FInputKeyManager::Get().GetCodesFromKey(Button,Code,Character);
        if(Button==EKeys::SpaceBar||(Character&&*Character>=32&&*Character!=127))
            Trouble=TEXT("只允许英文字母和数字");
        return;
    }
    if(Alias.Len()>=AliasLimit)
    {
        Trouble=FString::Printf(TEXT("最多 %d 位"),AliasLimit);
        return;
    }
    Trouble.Reset();
    Alias.AppendChar(C);
}

void UFogOrigin::DrawEnrollment(ARidgeHUD& H,ARidgeController& PC)
{
    using namespace FogStyle;
    const bool Check=Beat==FogOrigin::EBeat::Approve;
    H.Left=H.Top=0;
    H.Wash(0,0,H.Width,H.Height,FLinearColor(.04f,.075f,.083f),Dark,true);
    TGuardValue<float> A(H.Left,(H.Width-1366)*.5f*H.Scale),B(H.Top,(H.Height-768)*.5f*H.Scale);
    const auto Ink=FLinearColor(.043f,.061f,.058f);
    const FLinearColor Ticket(.72f,.712f,.616f);
    auto Keycap=[&](float X,float Y,float W,float D,FKey K,const FString& Text,bool Accent=false,bool Locked=false)
    {
        const FVector2D Min(H.Left+X*H.Scale,H.Top+Y*H.Scale),Max=Min+FVector2D(W,D)*H.Scale,Mouse=H.CursorPos*H.Scale;
        const bool Over=!Locked&&Mouse.X>=Min.X&&Mouse.X<Max.X&&Mouse.Y>=Min.Y&&Mouse.Y<Max.Y;
        if(!Locked)Targets.Add({Min,Max,K});
        H.Panel(X,Y,W,D,Locked?Dark:Over?Ivory:Accent?Warm:SteelPlate);
        H.Panel(X,Y+D-2,W,2,Opacity(Over?Warm:Rule,.65f));
        H.Type(Text,X+5,Y+D*.5f,W-10,19,Locked?Ash:Over||Accent?Ink:Paper,Heavy,.5f);
    };
    const float X=104,Y=142;
    H.Type(TEXT("泊灯号    /    个人档案"),X,92,426,23,Ivory,Heavy);
    H.Type(bOptional?TEXT("补录    /    本机"):TEXT("初次报到    /    本机"),824,92,438,17,Warm,Heavy,1);
    H.Panel(X,Y,432,475,Ticket);
    H.Panel(X,Y,432,78,Ink);
    H.Glyph(Icon::Pulse,X+24,Y+22,34,Warm);
    H.Type(TEXT("栖潮湾    船员登记联"),X+82,Y+39,333,23,Paper,Heavy);
    H.Type(TEXT("登记名"),X+35,Y+138,340,18,Ink,Heavy);
    H.Type(Alias.IsEmpty()?TEXT("未填写"):Alias,X+35,Y+202,364,39,Alias.IsEmpty()?Opacity(Ink,.45f):Ink,Heavy);
    const bool Warn=!Check&&!Trouble.IsEmpty();
    const FLinearColor Rust(.28f,.03f,.012f);
    H.Panel(X+35,Y+241,360,Warn?3:2,Warn?Rust:Opacity(Ink,.65f));
    if(Warn)H.Type(Trouble,X+35,Y+270,272,18,Rust,Heavy);
    H.Type(FString::Printf(TEXT("%d  /  %d"),Alias.Len(),FogOrigin::AliasLimit),X+315,Y+270,80,16,Ink,Heavy,1);
    H.Type(TEXT("登记名仅保存在本机"),X+35,Y+337,370,20,Ink);
    for(int I=0;I<41;++I)H.Panel(X+13+I*10,Y+389,5,1,Opacity(Ink,.4f));
    H.Type(TEXT("泊灯号    /    档案室留存"),X+35,Y+432,370,17,Ink,Heavy);
    const float L=609;
    H.Type(Check?TEXT("核对登记名"):TEXT("填写登记名"),L,182,645,33,Ivory,Heavy);
    H.Type(Check?TEXT("确认后登记名与编号不可更改"):FString::Printf(TEXT("英文字母开头，可加数字，最多 %d 位"),FogOrigin::AliasLimit),L,240,655,19,Paper);
    if(!Check)
    {
        constexpr auto Layout=TEXT("QWERTYUIOPASDFGHJKLZXCVBNM");
        for(int I=0;I<26;++I)
        {
            const int Row=I<10?0:I<19?1:2,Column=I-(Row==0?0:Row==1?10:19);
            const FString Name=FString::Chr(Layout[I]);
            Keycap(L+Row*22+Column*65,294+Row*59,58,51,FKey(FName(*Name)),Name);
        }
        for(int I=0;I<10;++I)Keycap(L+I*65,471,58,51,Digits[(I+1)%10],FString::FromInt((I+1)%10),false,Alias.IsEmpty());
    }
    else
    {
        H.Panel(L,295,645,196,Opacity(SteelPlate,.6f));H.Panel(L,295,3,196,Warm);
        H.Type(TEXT("本机档案"),L+25,342,565,21,Warm,Heavy);
        H.Type(TEXT("报到后显示当班呼号。"),L+25,396,604,20,Ivory);
        H.Type(bOptional?TEXT("保留原有经历、物资和设置。"):TEXT("无需真名，不影响配装。"),L+25,438,604,19,Paper);
    }
    Keycap(L,559,244,58,EKeys::BackSpace,Check?TEXT("退格    返回修改"):TEXT("退格    删一字"));
    Keycap(L+259,559,384,58,EKeys::Enter,Check?TEXT("Enter    确认登记"):TEXT("Enter    核对登记名"),true,Alias.IsEmpty());
    if(bOptional)Keycap(X,650,229,47,EKeys::End,TEXT("End    稍后补录"));
    if(Check)H.Type(Trouble,L,674,650,18,Alert,Heavy);
    if(PC.bAway)
    {
        Targets.Reset();
        H.Panel(0,0,1366,768,Opacity(Dark,.86f));H.Type(TEXT("窗口已切出"),480,384,406,24,Paper,Heavy,.5f);
    }
}
