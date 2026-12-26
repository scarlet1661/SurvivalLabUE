#include "RidgeController.h"
#include "FogGridLayers.h"
#if WITH_EDITOR
#include "FogCabin.h"
#include "FogRecord.h"
#endif
#include "FogStyle.h"
#include "Engine/Canvas.h"
#include "CanvasItem.h"
#include "GlobalRenderResources.h"

#include "Engine/Texture2D.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Fonts/SlateFontInfo.h"
#include "Misc/Paths.h"
#include "Misc/App.h"
#include "FogCopyAudit.h"
#if WITH_EDITOR
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#endif

namespace
{
    // Measure with the exact same font, metrics and scale that Canvas will render.
    class FDispatchLine final : public FCanvasTextStringViewItem
    {
    public:
        using FCanvasTextStringViewItem::FCanvasTextStringViewItem;
        using FCanvasTextStringViewItem::GetTextSize;
    };
}

void ARidgeHUD::SetupArtwork()
{
    if(GetNetMode()==NM_DedicatedServer)return;
    if(FApp::CanEverRender())
    {
        // Reuse a 64 KiB single-mip falloff. Each vignette used to generate
        // and submit a fresh 20×20 mesh of translucent triangles every frame.
        constexpr int32 N=128;
        TArray64<uint8> Pixels;
        Pixels.Init(255,N*N*4);
        for(int R=0;R<N;++R)
            for(int I=0;I<N;++I)
            {
                const float U=(2*I+1.f)/N-1.f,V=(2*R+1.f)/N-1.f;
                const float Weight=FMath::Max(0.f,1.f-U*U-V*V);
                Pixels[(R*N+I)*4+3]=uint8(FMath::RoundToInt(255.f*Weight*Weight));
            }
        ReadoutFalloff=UTexture2D::CreateTransient(N,N,PF_B8G8R8A8,NAME_None,Pixels);
        ensure(ReadoutFalloff);
    }
    Symbols=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Ridge/Dispatch/T_Signals.T_Signals"));
    TideChart=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Ridge/Dispatch/T_TideChart.T_TideChart"));
    if(GetNetMode()==NM_Standalone)
    {
        RidgePlan=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Ridge/Dispatch/T_RidgePlan.T_RidgePlan"));
        BasinPlan=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Ridge/Dispatch/T_BasinPlan.T_BasinPlan"));
    }
    const FString Path=FPaths::ProjectContentDir()/TEXT("FogFonts");
    const TCHAR* Files[]={TEXT("DispatchMedium.ttf"),TEXT("DispatchHeavy.ttf"),TEXT("BarlowCondensed-Bold.ttf"),TEXT("Rajdhani-SemiBold.ttf")};
    for(const auto* File:Files)
        if(!FPaths::FileExists(Path/File))
        {
            UE_LOG(LogTemp,Error,TEXT("Missing dispatch typeface %s"),File);
            return;
        }
    DispatchFont=NewObject<UFont>(this,NAME_None,RF_Transient);
    DispatchFont->FontCacheType=EFontCacheType::Runtime;
    auto& Family=DispatchFont->GetMutableInternalCompositeFont().DefaultTypeface;
    Family.Fonts.Reset();
    const FName Weights[]={TEXT("Text"),TEXT("Heavy"),TEXT("Numeric"),TEXT("Watch")};
    static_assert(UE_ARRAY_COUNT(Weights)==UE_ARRAY_COUNT(Files));
    for(int I=0;I<int(UE_ARRAY_COUNT(Weights));++I)
        Family.AppendFont(Weights[I],Path/Files[I],EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
    UE_LOG(LogTemp,Display,TEXT("DISPATCH_UI type=%d symbols=%d plans=%d"),
        Family.Fonts.Num(),Symbols!=nullptr,int(RidgePlan!=nullptr)+int(BasinPlan!=nullptr));
}

static FSlateFontInfo DispatchFace(UFont* Font,float Scale,float Size,EFogFace Face)
{
    static const FName Styles[]={TEXT("Text"),TEXT("Heavy"),TEXT("Numeric"),TEXT("Watch")};
    const float Points=FMath::Max(6.f,Scale*Size*(Face==EFogFace::Number?.808f:Face==EFogFace::Watch?.826f:(Size<=18.f?.729f:.699f)));
    return FSlateFontInfo(Font?Font:GEngine->GetLargeFont(),Points,
        Font?Styles[static_cast<int>(Face)]:FName(TEXT("Regular")));
}

double ARidgeHUD::TypeWidth(const FString& Text,float Size,EFogFace Face)const
{
    if(Text.IsEmpty())return 0.;
    Size=ReadSize(Size);
    const auto Info=DispatchFace(DispatchFont.Get(),Scale,Size,Face);
    FDispatchLine Line(FVector2D::ZeroVector,FStringView(Text),Info,FLinearColor::White);
    return Line.GetTextSize(1.f).X/Scale;
}

void ARidgeHUD::Type(const FString& Text,float X,float MidY,float W,float Size,FLinearColor Tint,EFogFace Face,float Align)
{
    if(Text.IsEmpty()||!Canvas||W<=0.f)return;
    Size=ReadSize(Size);
    const auto Info=DispatchFace(DispatchFont.Get(),Scale,Size,Face);
    FDispatchLine Line(FVector2D::ZeroVector,FStringView(Text),Info,Tint);
    const FVector2D Extent=Line.GetTextSize(1.f);
    const double MaxPx=W*Scale;
    const double Fit=FMath::Min(1.,MaxPx/FMath::Max(Extent.X,1.));
#if WITH_EDITOR
    if(FogCopy::Enabled())
    {
        if(const auto* OwnerPC=Cast<ARidgeController>(PlayerOwner))
            FogCopy::Record(TEXT("Fog"),int32(OwnerPC->Page),OwnerPC->Stage,Text,X,MidY,W,Size,Fit);
    }
    // Only the isolated UI checks opt in. Measure the real composed string,
    // including suffixes, with the same font fallback that will draw it.
    static const bool Audit=FParse::Param(FCommandLine::Get(),TEXT("RidgeTypeAudit"));
    if(Audit&&(Fit<.90||Size*Fit<13.9))
    {
        static TSet<FString> Seen;
        const FString Key=FString::Printf(TEXT("%.0f %.0f %.0f %s"),W,Size,Extent.X/Scale,*Text);
        if(!Seen.Contains(Key))
        {
            Seen.Add(Key);
            UE_LOG(LogTemp,Display,TEXT("RIDGE_TYPE %.1f %d %.0f %.0f %s"),
                Size*Fit,int(Face),X,MidY,*Key);
        }
    }
#endif
    Line.Scale=FVector2D(Fit,Fit);
    Line.Position=FVector2D(FMath::RoundToDouble(Left+X*Scale+(MaxPx-Extent.X*Fit)*Align),
        FMath::RoundToDouble(Top+MidY*Scale-Extent.Y*Fit*.5));
#if WITH_EDITOR
    if(FogCopy::Requested==GFrameCounter)
        if(const auto* OwnerPC=Cast<ARidgeController>(PlayerOwner))
        {
            const AFogCabin* Cabin=OwnerPC->Quarters.Get();
            const bool Inside=OwnerPC->Page==EFogPage::Field&&Cabin&&Cabin->Inside();
            FogCopy::LineBox(Inside?TEXT("Cabin"):TEXT("Fog"),Inside?int32(Cabin->Panel):int32(OwnerPC->Page),
                Text,Line.Position,Extent*Fit,Fit,Size*Scale*Fit);
        }
#endif
    FogSheet::FScope Words(Canvas,FogSheet::Text);
    Canvas->DrawItem(Line);
}

bool ARidgeHUD::Over(float X,float Y,float W,float H)const
{
    return CursorPos.X>=X&&CursorPos.Y>=Y&&CursorPos.X<X+W&&CursorPos.Y<Y+H;
}

void ARidgeHUD::Glyph(EFogGlyph Id,float X,float Y,float D,FLinearColor Tint)
{
    if(!Symbols||D<=0.f)return;
    const int Index=int(Id);
    DrawTexture(Symbols,FMath::RoundToFloat(Left+X*Scale),FMath::RoundToFloat(Top+Y*Scale),
        D*Scale,D*Scale,(Index%8)*.125f,(Index/8)*.125f,.125f,.125f,Tint);
}

// The cropped survey print is only ever a paper texture. Navigation and
// location pins keep using the live, calibrated plans.
void ARidgeHUD::BenchCloth(float X,float Y,float W,float H)
{
    using namespace FogStyle;
    if(W<1||H<1)return;
    if(!ServiceMat)ServiceMat=LoadObject<UTexture2D>(nullptr,TEXT("/Game/Ridge/Dispatch/T_ServiceMat.T_ServiceMat"));
    if(!ServiceMat){Wash(X,Y,W,H,SteelPlate,Shade,true);return;}
    const float U=FMath::Min(1.f,W/(2.f*H)),V=FMath::Min(1.f,H*2.f/W);
    DrawTexture(ServiceMat,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,
        (1.f-U)*.5f,(1.f-V)*.5f,U,V,FLinearColor(1.43f,1.37f,1.33f));
    Vignette(X+.5f*W,Y+.46f*H,W*.5f,H*.46f,FLinearColor(.49f,.59f,.54f,.17f));
    Wash(X,Y,W,H*.22f,Opacity(Carbon,.52f),Opacity(Carbon,0.f),true);
    Wash(X,Y+H*.78f,W,H*.22f,Opacity(Carbon,0.f),Opacity(Carbon,.54f),true);
}

void ARidgeHUD::ChartPrint(float X,float Y,float W,float H,float Alpha,float Row,float Column)
{
    if(!TideChart||W<1||H<1||Alpha<=0.f)return;
    const float U=FMath::Min(1.f,W/(2.f*H)),V=FMath::Min(1.f,H*2.f/W);
    DrawTexture(TideChart,Left+X*Scale,Top+Y*Scale,W*Scale,H*Scale,
        (1.f-U)*Column,(1.f-V)*Row,U,V,FLinearColor(1.f,1.f,1.f,Alpha));
}

void ARidgeHUD::LedgerLeaf(float X,float Y,float W,float H,FLinearColor Base,FLinearColor Edge,float Alpha)
{
    using namespace FogStyle;
    Wash(X,Y,W,H,Base,Carbon);
    Wash(X,Y,W,H,Opacity(Edge,Alpha),Opacity(Edge,0.f));
    Panel(X,Y,W,1,Opacity(Edge,.33f));
    Panel(X,Y,3,H,Edge);
}

// Only colour, light and inset rules move. All hit boxes remain at their
// final positions even on the frame in which a keyboard shortcut opens a tab.
void ARidgeHUD::StepPaper(EFogPage Page)
{
    const int32 Next=int32(Page)+(IndexItem>=0?256:0);
    const auto* LocalPC=Cast<ARidgeController>(PlayerOwner);
    ItemSignals.Next(GetWorld()->GetRealTimeSeconds(),LocalPC&&LocalPC->bReduceMotion,SheetId!=Next);
    if(SheetId!=Next)
    {
        HotEdges.Reset();
        OpenPaper=0.f;
        SheetId=Next;
    }
    if(ItemSignals.bReduced){OpenPaper=1.f;HotEdges.Reset();return;}
    OpenPaper=FMath::Min(1.f,OpenPaper+float(FApp::GetDeltaTime())*7.f);
    for(int32 I=HotEdges.Num()-1;I>=0;--I)
    {
        if(HotEdges[I].Seen)HotEdges[I].Seen=false;
        else HotEdges.RemoveAtSwap(I,1,EAllowShrinking::No);
    }
}

float ARidgeHUD::Highlight(float X,float Y,bool Inside)
{
    if(ItemSignals.bReduced)return Inside?1.f:0.f;
    const FVector2D At(X,Y);
    const float Dt=float(FApp::GetDeltaTime());
    for(auto& Edge:HotEdges)
    {
        if(Edge.Position!=At)continue;
        if(!Edge.Seen)Edge.Light=FMath::Clamp(Edge.Light+Dt*(Inside?8.5f:-6.f),0.f,1.f);
        Edge.Seen=Edge.Light>0.f;
        return FMath::SmoothStep(0.f,1.f,Edge.Light);
    }
    if(!Inside)return 0.f;
    const float Initial=FMath::Clamp(Dt*8.5f,.19f,1.f);
    HotEdges.Add({At,Initial,true});
    return FMath::SmoothStep(0.f,1.f,Initial);
}

void ARidgeHUD::Meter(float X,float Y,float W,float H,float Amount,FLinearColor Tone,int32 Steps)
{
    const float Gap=Steps>10?2.f:3.f;
    const float Unit=(W+Gap)/FMath::Max(1,Steps);
    const float Active=FMath::Clamp(Amount,0.f,1.f)*Steps;
    for(int I=0;I<Steps;++I)
    {
        const float P=X+I*Unit,Fill=FMath::Clamp(Active-I,0.f,1.f);
        if(Fill<1.f)Panel(P,Y,Unit-Gap,H,FogStyle::Rule);
        if(Fill>0.f)Panel(P,Y,(Unit-Gap)*Fill,H,Tone);
    }
}

void ARidgeHUD::KeyTag(float X,float MidY,float W,const FString& Text,bool Bright)
{
    using namespace FogStyle;
    // Inset edge at the top and a deeper lower lip keep key caps legible
    // at 720p without relying on a bright box around every key.
    Panel(X,MidY-11,W,23,Bright?Warm:Opacity(Ash,.49f));
    Panel(X+1,MidY-10,W-2,19,Bright?Brass:Dark);
    const float Inset=Text.Len()>=4?1.f:2.f;
    Type(Text,X+Inset,MidY-.5f,W-2*Inset,14,Bright?Dark:Ivory,Heavy,.5f);
}

void ARidgeHUD::ChartArrow(FVector2D P,float Heading,bool Full,bool Lost)
{
    using namespace FogStyle;
    if(!Canvas||!GWhiteTexture)return;
    const double A=FMath::DegreesToRadians(Heading);
    const FVector2D D(FMath::Cos(A),FMath::Sin(A)),N(-D.Y,D.X);
    const double Radius=Full?13.:7.;
    auto Local=[&](double Forward,double Cross)
    {
        return FVector2D(Left,Top)+(P+D*Forward+N*Cross)*Scale;
    };
    // A dark keyline behind the two vanes keeps the nose off white lane paint.
    for(bool Outline:{true,false})
    {
        const double Rim=Outline?(Full?2.5:1.6):0.;
        FCanvasUVTri L{},R{};
        L.V0_Pos=R.V0_Pos=Local(Radius+Rim*1.55,0);
        L.V1_Pos=Local(-.64*Radius-Rim,-.7*Radius-Rim);
        L.V2_Pos=R.V1_Pos=Local(-.36*Radius-Rim,0);
        R.V2_Pos=Local(-.64*Radius-Rim,.7*Radius+Rim);
        L.V0_Color=L.V1_Color=L.V2_Color=Outline?Dark:Lost?Alert:Ivory;
        R.V0_Color=R.V1_Color=R.V2_Color=Outline?Dark:Lost?RareTint:Moss;
        FCanvasTriangleItem Vanes(L,GWhiteTexture);
        Vanes.TriangleList.Add(R);
        Vanes.BlendMode=SE_BLEND_Translucent;
        Canvas->DrawItem(Vanes);
    }
}

void ARidgeHUD::Plate(float X,float Y,float W,float H,FLinearColor Tint,float Cut)
{
    // One clipped lower corner. The edge and the face meet without alpha overlap.
    Cut=FMath::Clamp(Cut,0.f,FMath::Min(W,H));
    if(Cut<1||!GWhiteTexture){Panel(X,Y,W,H,Tint);return;}
    Panel(X,Y,W,H-Cut,Tint);
    Panel(X,Y+H-Cut,W-Cut,Cut,Tint);
    FCanvasUVTri T{};
    T.V0_Pos=FVector2D(Left+(X+W-Cut)*Scale,Top+(Y+H-Cut)*Scale);
    T.V1_Pos=T.V0_Pos+FVector2D(Scale*Cut,0);
    T.V2_Pos=T.V0_Pos+FVector2D(0,Scale*Cut);
    T.V0_Color=T.V1_Color=T.V2_Color=Tint;
    FCanvasTriangleItem Fill(T,GWhiteTexture);
    Fill.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Fill);
}

void ARidgeHUD::Wash(float X,float Y,float W,float H,FLinearColor A,FLinearColor B,bool Vertical)
{
    if(W<=0||H<=0||!Canvas||!GWhiteTexture)return;
    FCanvasUVTri Upper{},Lower{};
    const FVector2D TL(Left+X*Scale,Top+Y*Scale),BR=TL+FVector2D(W*Scale,H*Scale);
    const FVector2D BL(TL.X,BR.Y),TR(BR.X,TL.Y);
    Upper.V0_Pos=TL; Upper.V1_Pos=TR; Upper.V2_Pos=BR;
    Lower.V0_Pos=TL; Lower.V1_Pos=BR; Lower.V2_Pos=BL;
    Upper.V0_Color=Lower.V0_Color=A;Upper.V2_Color=Lower.V1_Color=B;
    Upper.V1_Color=Vertical?A:B;Lower.V2_Color=Vertical?B:A;
    FCanvasTriangleItem Fade(Upper,GWhiteTexture);
    Fade.TriangleList.Add(Lower);
    Fade.BlendMode=SE_BLEND_Translucent;
    Canvas->DrawItem(Fade);
}

// A soft falloff based on distance to the readout, without a rectangular panel.
void ARidgeHUD::Vignette(float X,float Y,float W,float H,FLinearColor Tone)
{
    if(!ReadoutFalloff||W<=0.f||H<=0.f||!Canvas||Tone.A<=0.f)return;
    DrawTexture(ReadoutFalloff,Left+(X-W)*Scale,Top+(Y-H)*Scale,2*W*Scale,2*H*Scale,
                0.f,0.f,1.f,1.f,Tone,BLEND_Translucent);
}
void ARidgeHUD::Mark(float X,float Y,float D,FLinearColor Tint)
{
    Glyph(EFogGlyph::Ridge,X,Y,D,Tint);
}
void ARidgeHUD::CargoIcon(int32 Id,float X,float Y,float D,FLinearColor C)
{
    const float U=D/32;
    auto Edge=[&](float A,float B,float P,float Q,float Z=1.85f)
    {Ink(X+A*U,Y+B*U,X+P*U,Y+Q*U,C,FMath::Max(1.15f,Z*U));};
    auto Frame=[&](float L,float T,float R,float B)
    { Edge(L,T,R,T);Edge(R,T,R,B);Edge(R,B,L,B);Edge(L,B,L,T); };
    auto Ring=[&](float A,float B,float R,float S)
    {
        for(int I=0;I<20;++I)
        {
            const float Arc=I*PI*.1f,Next=(I+1)*PI*.1f;
            Edge(A+R*FMath::Cos(Arc),B+S*FMath::Sin(Arc),A+R*FMath::Cos(Next),B+S*FMath::Sin(Next));
        }
    };
    switch(Id)
    {
        case 0:
            Ring(15,6,10,3);Edge(7,9,7,25);Edge(23,9,23,25);
            for(int I=0;I<4;++I)Edge(7,11+I*4,23,14+I*4,1.25f);
            Edge(4,25,7,28);Edge(7,28,23,28);Edge(23,28,26,25);break;
        case 1:
            Frame(5,3,27,29);Ring(16,13,6,6);Edge(8,21,24,21);Edge(11,25,21,25);break;
        case 2:
            Frame(6,7,26,28);Edge(8,4,13,4,3);Edge(19,4,24,4,3);
            Edge(11,16,17,16);Edge(14,13,14,19);Edge(20,16,24,16);break;
        case 3:
            Ring(15,16,12,12);Ring(15,16,8,8);Edge(11,15,14,11);Edge(13,17,17,12);break;
        case 4:
            Frame(4,4,28,28);Ring(16,15,8,8);Edge(16,15,21,11);Edge(13,25,19,25);break;
        case 5:
            Edge(2,16,6,16);Edge(26,16,30,16);
            for(int I=0;I<5;++I)Ring(8+I*4,16,3,9);break;
        case 6:
            Edge(6,11,13,3);Edge(13,3,25,10);Edge(25,10,22,25);
            Edge(22,25,11,29);Edge(11,29,6,11);Edge(13,3,11,29);Edge(6,11,25,10);Edge(11,11,22,25);break;
        default:
            Frame(2,8,30,26);Edge(2,15,30,15);Edge(10,5,22,5,3);Frame(6,13,10,18);Frame(22,13,26,18);break;
    }
}

void ARidgeHUD::SelectRow(float X,float Y,float W,float H,int32 Item,int32 ChoiceIndex)
{
    using namespace FogStyle;
    const bool Hover=Over(X,Y,W,H),Current=Item==ChoiceIndex;
    const float Light=Highlight(X,Y,Hover);
    if(Current||Light>0.f)
    {
        const auto Tone=Current?Brass:SeaGlass;
        Wash(X,Y,W,H,Current?SelectedInk:Opacity(TabFill,.22f+.73f*Light),Opacity(Shade,.65f));
        Panel(X,Y,3,H,Opacity(Tone,Current?1.f:Light));
        Panel(X+3,Y,W-3,1,Opacity(Tone,Current?.48f:Light*.59f));
        Panel(X,Y+H-1,W,1,Opacity(Tone,Current?.29f:Light*.44f));
    }
    else Panel(X,Y+H-1,W,1,Faint);
    Buttons.Add({{X,Y},{W,H},EKeys::F9,Item});
}

void ARidgeHUD::ActionButton(float X,float Y,float W,float H,const FString& Text,FKey Key)
{
    using namespace FogStyle;
    const bool Hover=Over(X,Y,W,H);
    FString LabelText=Text;
    const auto Hot=Key==EKeys::Enter?TEXT("Enter"):Key==EKeys::F6?TEXT("F6"):Key==EKeys::F?TEXT("F"):TEXT("");
    const bool Show=Hot[0]&&LabelText.RemoveFromStart(Hot);
    LabelText.TrimStartAndEndInline();
    const float Light=Highlight(X,Y,Hover);
    const FLinearColor Sun=FMath::Lerp(Brass,FLinearColor(1.f,.755f,.302f),Light);
    Plate(X,Y,W,H,Sun,12);
    Wash(X,Y,W,H-12,Opacity(Warm,.51f),Opacity(Warm,0),true);
    Panel(X,Y,W,1,Opacity(Ivory,.79f));
    const float Enter=FMath::SmoothStep(0.f,1.f,OpenPaper);
    Panel(X,Y+H-3,(W-12)*Enter,3,Opacity(Dark,.33f));
    const bool Compact=W<=190.f&&H<=44.f;
    float A=X+(Compact?12:18);
    const float C=Y+H*.5f;
    if(Show)
    {
        const float Pad=Key==EKeys::Enter?52.f:32.f;
        Panel(A,C-12,Pad,24,Dark);
        Type(Hot,A,C,Pad,15,Ivory,Heavy,.5f);
        A+=Pad+16;
    }
    const float Arrow=Compact?20:26;
    const float Edge=Compact?34:45;
    Type(LabelText,A,C,X+W-A-Edge-6,H>=59?25:Compact?18:20,Dark,Heavy);
    if(!Compact)
    {
        const float Divide=X+W-Edge-2;
        Panel(Divide,C-Arrow*.54f,1,Arrow*1.08f,Opacity(Dark,.18f+.16f*Light));
    }
    Glyph(Icon::Choice,X+W-Edge+(Compact?0:6)+3*Light,C-Arrow*.5f,Arrow,Dark);
    Buttons.Add({{X,Y},{W,H},Key});
}

void ARidgeHUD::PaperWindow(float X,float Y,float W,float H,const FString& Name,const FString& Code)
{
    using namespace FogStyle;
    const float Reveal=FMath::SmoothStep(0.f,1.f,OpenPaper);
    Panel(0,0,Width,Height,Opacity(Veil,.65f+.14f*Reveal));
    Plate(X,Y+8,W,H,Opacity(Dark,.48f),17);
    Plate(X,Y,W,H,Carbon,17);
    Wash(X,Y+78,W,FMath::Min(H-95.f,152.f),Opacity(SeaInk,.46f),Ghost,true);
    // Folded survey paper, guarded by a dark band under the text.
    Wash(X,Y,W,77,SeaInk,Shade);
    ChartPrint(X,Y,W,77,.55f,.5f);
    Wash(X,Y,W,77,Opacity(SeaInk,.21f),Opacity(Carbon,.63f));
    Panel(X,Y,4,77,Brass);
    Mark(X+24,Y+16,45,Brass);
    Type(Name,X+85,Y+39,253,32,Ivory,Heavy);
    Type(Code,X+358,Y+40,FMath::Max(W-548.f,155.f),16,Paper);
    Panel(X,Y+77,W,1,Rule);
    Panel(X,Y+76,64.f+146.f*Reveal,2,Brass);
}
