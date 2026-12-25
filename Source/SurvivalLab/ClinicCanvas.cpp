#include "ClinicCanvas.h"
#include "RidgeController.h"
#include "FogCopyAudit.h"
#include "Framework/Application/SlateApplication.h"
#include "Fonts/FontMeasure.h"
#include "Rendering/DrawElements.h"
#include "Rendering/SlateRenderer.h"
#include "Styling/CoreStyle.h"
#include "Engine/Font.h"
#include "Engine/Texture.h"
#include "Engine/TextureRenderTarget2D.h"

FLinearColor FClinicCanvas::Gray(float Value,float Alpha)
{
    const float Linear=FMath::Pow(FMath::Clamp(Value,0.f,1.f),2.2f);
    return FLinearColor(Linear,Linear,Linear,Alpha);
}
bool FClinicCanvas::Over(float X,float Y,float W,float H)const
{
    return UI.Cursor.X>=X&&UI.Cursor.X<X+W&&UI.Cursor.Y>=Y&&UI.Cursor.Y<Y+H;
}
void FClinicCanvas::Box(float X,float Y,float W,float H,float Ink,float Alpha)const
{
    if(W<=0||H<=0)return;
    FSlateDrawElement::MakeBox(List,Base++,Geo.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(FVector2f(X,Y))),
        FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")),ESlateDrawEffect::None,Gray(Ink,Alpha));
}
void FClinicCanvas::Image(float X,float Y,float W,float H,UTexture* Texture)const
{
    if(!Texture)return;
    FSlateBrush Frame;Frame.DrawAs=ESlateBrushDrawType::Image;
    Frame.SetResourceObject(Texture);
    FSlateDrawElement::MakeBox(List,Base++,Geo.ToPaintGeometry(FVector2f(W,H),FSlateLayoutTransform(FVector2f(X,Y))),
        &Frame,ESlateDrawEffect::IgnoreTextureAlpha,FLinearColor::White);
}
void FClinicCanvas::Edge(float X,float Y,float W,float H,float Ink,float Stroke)const
{
    Box(X,Y,W,Stroke,Ink);Box(X,Y+H-Stroke,W,Stroke,Ink);
    Box(X,Y+Stroke,Stroke,H-Stroke*2,Ink);Box(X+W-Stroke,Y+Stroke,Stroke,H-Stroke*2,Ink);
}
void FClinicCanvas::Line(float X,float Y,float ToX,float ToY,float Ink,float Thick)const
{
    FSlateDrawElement::MakeLines(List,Base++,Geo.ToPaintGeometry(),TArray<FVector2f>{{X,Y},{ToX,ToY}},ESlateDrawEffect::None,Gray(Ink),true,Thick);
}
void FClinicCanvas::Path(const TArray<V>& P,float Ink,float Thick)const
{
    if(P.Num()<2)return;
    TArray<FVector2f> Small;Small.Reserve(P.Num());
    for(auto Pos:P)Small.Add(FVector2f(Pos));
    FSlateDrawElement::MakeLines(List,Base++,Geo.ToPaintGeometry(),MoveTemp(Small),ESlateDrawEffect::None,Gray(Ink),true,Thick);
}
void FClinicCanvas::Vertices(TConstArrayView<V> Points,TConstArrayView<int32> Indices,TConstArrayView<FColor> Colors)const
{
    if(Points.IsEmpty())return;
    const auto& Matrix=Geo.GetAccumulatedRenderTransform();
    TArray<FSlateVertex> Verts;Verts.Reserve(Points.Num());
    TArray<SlateIndex> Tri;Tri.Reserve(Indices.Num());
    for(int I=0;I<Points.Num();I++)Verts.Add(FSlateVertex::Make<ESlateVertexRounding::Disabled>(
        Matrix,FVector2f(Points[I]),FVector2f(.5f,.5f),Colors[I]));
    for(int Id:Indices)Tri.Add(SlateIndex(Id));
    const auto White=FSlateApplication::Get().GetRenderer()->GetResourceHandle(*FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")));
    FSlateDrawElement::MakeCustomVerts(List,Base++,White,Verts,Tri,nullptr,0,0);
}
void FClinicCanvas::Fill(const TArray<V>& P,float Ink)const
{
    TArray<int32> IDs;
    for(int I=2;I<P.Num();I++)IDs.Append({0,I-1,I});
    TArray<FColor> Colors;Colors.Init(Gray(Ink).ToFColorSRGB(),P.Num());
    Vertices(P,IDs,Colors);
}
void FClinicCanvas::Write(const FString& Label,float X,float Mid,float W,float Size,float Ink,float Align,const TCHAR* Font)const
{
    if(Label.IsEmpty()||W<2)return;
    UI.Labels.Add(Label);
    if(const auto* HUD=UI.Screen.Get())Size=HUD->ReadSize(Size);
    const auto Measure=FSlateApplication::Get().GetRenderer()->GetFontMeasureService();
    const float Unit=Font[0]=='N'?.812f:.693f;
    FSlateFontInfo Info(UI.Typeface.Get(),Size*Unit,FName(Font));
    auto Extent=Measure->Measure(Label,Info);
    float Fit=FMath::Min(1.f,W/FMath::Max(1.f,float(Extent.X)));
#if WITH_EDITOR
    if(FogCopy::Enabled())FogCopy::Record(TEXT("Clinic"),int32(Control.Page),-1,Label,X,Mid,W,Size,Fit);
#endif
    const auto ScreenPoint=FVector2f(X+(W-float(Extent.X)*Fit)*Align,Mid-float(Extent.Y)*Fit*.5f);
#if WITH_EDITOR
    if(FogCopy::Requested==GFrameCounter)
        FogCopy::LineBox(TEXT("Clinic"),int32(Control.Page),Label,UI.Absolute(FVector2D(ScreenPoint)),
            FVector2D(Extent)*double(Fit*UI.Scale),Fit,Size*Fit*UI.Scale);
#endif
    FSlateDrawElement::MakeText(List,Base++,Geo.ToPaintGeometry(FVector2f(Extent),FSlateLayoutTransform(Fit,ScreenPoint)),
        Label,Info,ESlateDrawEffect::None,Gray(Ink));
}
void FClinicCanvas::Text(const FString& Label,float X,float Mid,float W,float Size,float Ink,float Align,bool Bold)const
{
    Write(Label,X,Mid,W,Size,Ink,Align,Bold?TEXT("Heavy"):TEXT("Text"));
}
void FClinicCanvas::Number(const FString& Label,float X,float Mid,float W,float Size,float Ink,float Align)const
{
    Write(Label,X,Mid,W,Size,Ink,Align,TEXT("Numeric"));
}
void FClinicCanvas::Meter(float X,float Y,float W,float Value,float Tone,float H,int Segments)const
{
    const float Gap=Segments>1?2.f:0.f;
    const float Block=(W+Gap)/Segments;
    for(int I=0;I<Segments;I++)
    {
        Box(X+Block*I,Y,Block-Gap,H,.243f);
        Box(X+Block*I,Y,(Block-Gap)*FMath::Clamp(Value*Segments-I,0.f,1.f),H,Tone);
    }
}
void FClinicCanvas::Register(float X,float Y,float W,float H,Tap What,Act Op,int A,int B,int C,int D,const FString& Hint,bool Enabled)const
{
    auto& Hit=UI.Controls.AddDefaulted_GetRef();
    Hit.Bounds=FBox2D(V(X,Y),V(X+W,Y+H));Hit.Tap=What;Hit.Action=Op;
    Hit.A=A;Hit.B=B;Hit.C=C;Hit.D=D;Hit.bEnabled=Enabled;Hit.Hint=Hint;
    if(Over(X,Y,W,H)&&!Hint.IsEmpty())UI.Help=Hint;
}
void FClinicCanvas::Button(float X,float Y,float W,float H,const FString& Label,Act Op,int A,int B,bool Active,
    const FString& Hint,bool Enabled,Tap What,int C,int D)const
{
    const bool Hover=Over(X,Y,W,H)&&Enabled;
    const bool Picked=Active&&Enabled;
    Box(X,Y,W,H,Picked?.897f:Hover?.326f:Enabled?.194f:.136f);
    if(Enabled&&W>38.f)
    {
        Box(X,Y,W,1,Picked?1.f:Hover?.635f:.296f);
        if(Picked)Box(X+4,Y+5,2,H-10,.18f);
    }
    if(Hover)Edge(X,Y,W,H,Picked?.34f:.86f);
    Text(Label,X+5,Y+H*.5f,W-10,H>36?17:15,Active&&Enabled?.065f:Enabled?.932f:.465f,.5f,true);
    Register(X,Y,W,H,What,Op,A,B,C,D,Hint,Enabled);
}
void FClinicCanvas::Group(float X,float Y,float W,const FString& Label,const FString& Extra)const
{
    Box(X,Y+25,W,1,.31f);
    Box(X,Y+24,FMath::Min(W*.19f,40.f),2,.78f);
    Text(Label,X,Y+9,W*.55f,18,.96f,0,true);
    Text(Extra,X+W*.55f,Y+10,W*.45f,15,.796f,1);
}
void FClinicCanvas::Numeric(float X,float Y,float W,const FString& Label,double Value,int Max)const
{
    Text(Label,X,Y,W*.6f,16,.73f);
    Number(FString::Printf(TEXT("%.0f"),Value),X+W*.6f,Y,W*.4f,22);
    Meter(X,Y+16,W,float(Value/Max),.795f,2.5f);
}
void FClinicCanvas::Field(float X,float Y,float W,const FString& Label,float Value,int Min,int Max,Act Op,int Key)const
{
    const int Read=FMath::RoundToInt(Value);
    auto Stepper=[&](int V,float L,const TCHAR* T,bool OK)
    {Button(L,Y,30,31,T,Op,Key<0?V:Key,Key<0?0:V,false,{},OK);};
    Text(Label,X,Y+15,90,16,.8f);
    Stepper(Read-1,X+95,TEXT("−"),Value>Min);
    const float Width=W-221;
    Box(X+136,Y+14,Width,4,.26f);
    const float Ratio=FMath::Clamp((Value-Min)/(Max-Min),0.f,1.f);
    Box(X+136,Y+14,Width*Ratio,4,.77f);Box(X+133+Width*Ratio,Y+7,6,18,.96f);
    Register(X+136,Y,Width,31,Tap::Track,Op,Key,Min,Max);
    Stepper(Read+1,X+W-75,TEXT("+"),Value<Max);
    Number(FString::Printf(TEXT("%d"),Read),X+W-43,Y+15,43,20);
}
void FClinicCanvas::SetPage(float X,float Y,float W,const FString& Label,Page Panel)const
{
    Button(X,Y,W,36,Label,Act::Page,int(Panel),0,Panel==Control.Page);
}
