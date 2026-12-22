#pragma once
#include "ClinicBoard.h"

// Logical coordinates are shared by the UMG painter, mouse hit testing,
// drag destinations and the orthographic probe.
struct FClinicCanvas
{
    using Act=EClinicAction;
    using Tap=EClinicTap;
    using Page=EClinicPage;
    const UClinicBoard& UI;
    UClinicControl& Control;
    const FClinicRecord& S;
    const FClinicRecord& Player;
    const FClinicBag& Bag;
    const FClinicTuning& Tables;
    const FGeometry& Geo;
    FSlateWindowElementList& List;
    mutable int Base=0;
    void Write(const FString& Label,float X,float Mid,float W,float Size,float Ink,float Align,const TCHAR* Font)const;
    using V=FVector2D;
    static FLinearColor Gray(float Value,float Alpha=1.f);
    bool Over(float X,float Y,float W,float H)const;
    void Box(float X,float Y,float W,float H,float Ink,float Alpha=1.f)const;
    void Edge(float X,float Y,float W,float H,float Ink,float Stroke=1.f)const;
    void Line(float X,float Y,float ToX,float ToY,float Ink,float Thick=1.f)const;
    void Path(const TArray<V>& P,float Ink,float Thick=1.f)const;
    void Text(const FString& Label,float X,float Mid,float W,float Size=16,float Ink=.92f,float Align=0,bool Bold=false)const;
    void Number(const FString& Label,float X,float Mid,float W,float Size=22,float Ink=.94f,float Align=1)const;
    void Image(float X,float Y,float W,float H,UTexture* Texture)const;
    void Vertices(TConstArrayView<V> Points,TConstArrayView<int32> Indices,TConstArrayView<FColor> Colors)const;
    void Fill(const TArray<V>& P,float Ink)const;
    void Meter(float X,float Y,float W,float Value,float Tone=.9f,float H=3.f,int Segments=1)const;
    void Register(float X,float Y,float W,float H,Tap What,Act Op,int A=0,int B=0,int C=0,int D=0,const FString& Hint={},bool Enabled=true)const;
    void Button(float X,float Y,float W,float H,const FString& Label,Act Op,int A=0,int B=0,bool Active=false,
        const FString& Hint={},bool Enabled=true,Tap What=Tap::Order,int C=0,int D=0)const;
    void Group(float X,float Y,float W,const FString& Label,const FString& Extra={})const;
    void Field(float X,float Y,float W,const FString& Label,float Value,int Min,int Max,Act Op,int Key=-1)const;
    void Numeric(float X,float Y,float W,const FString& Label,double Value,int Max=100)const;
    void Render();
    void Tabs()const;
    void Body()const;
    void Personal()const;
    struct FIndicator {int Count;const TCHAR* Tag;const TCHAR* Hint;};
    using FIndicators=TArray<FIndicator,TInlineAllocator<24>>;
    static FIndicators Indicators(const FClinicRecord& Record);
    void Conditions(float X,float Y,float W)const;
    void Live()const;
    void Details(float X,float Y,float W)const;
    void Patient()const;
    void Therapy(bool Packed)const;
    void Recovery()const;
    void Experiment()const;
    void ArmorView()const;
    void Technique(float X,float Y,float W,float H,bool Shell)const;
    void History()const;
    void Gear()const;
    void Course()const;
    void Container(int CaseId,float X,float Y,float Side)const;
    void Icon(int Item,float X,float Y,float Span,float Ink)const;
    void Piece(const FClinicStack& Item,float X,float Y,float W,float H,bool Carry=false)const;
    void Overlay()const;
    void Wounds(float X,float Y,float W,int Count)const;
    void Timers(float X,float Y,float W)const;
    void SetPage(float X,float Y,float W,const FString& Label,Page Panel)const;
};
