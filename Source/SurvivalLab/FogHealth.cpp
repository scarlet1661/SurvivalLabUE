#include "RidgeController.h"
#include "FogAmounts.h"
#include "FogOrigin.h"
#include "RidgeCharacter.h"
#include "RidgeSession.h"
#include "FogRun.h"
#include "FogStyle.h"
#include "FogText.h"
#include "FogMarkers.h"

namespace
{
    using BodyRegion=FFogBodyState;
    struct FMarker
    {
        int32 Id;
        FVector2D Dot;
        float Width,Height,Ideal,Top;
        bool OnRight;
        float X=0;
    };

    // Work in display space after the character has rotated. Keep the vertical
    // order of each side's joints, including when a knee moves above a hip.
    void Spread(TArray<FMarker,TInlineAllocator<9>>& Markers,bool Right,float First,float Last)
    {
        TArray<int,TInlineAllocator<9>> Side;
        for(int I=0;I<Markers.Num();++I)if(Markers[I].OnRight==Right)Side.Add(I);
        Side.Sort([&](int A,int B)
        {
            if(Markers[A].Dot.Y!=Markers[B].Dot.Y)return Markers[A].Dot.Y<Markers[B].Dot.Y;
            return Markers[A].Id<Markers[B].Id;
        });
        float At=First;
        for(int I:Side)
        {
            auto& M=Markers[I];
            M.Top=FMath::Max(At,M.Ideal);
            At=M.Top+M.Height+7.f;
        }
        // Share displacement across overlapping neighbours instead of pushing
        // every lower tag all the way down when the subject lies horizontally.
        for(int Pass=0;Pass<3;++Pass)
        {
            At=Last;
            for(int I=Side.Num()-1;I>=0;--I)
            {
                auto& M=Markers[Side[I]];
                const float Room=At-M.Height;
                M.Top=FMath::Min(M.Top,Room);
                if(I>0)
                {
                    auto& P=Markers[Side[I-1]];
                    const float Gap=P.Top+P.Height+7.f;
                    if(Gap>=M.Top-.1f)
                    {
                        const float Delta=FMath::Max(0.f,M.Top-M.Ideal)*.44f;
                        P.Top-=Delta;M.Top-=Delta;
                    }
                }
                At=M.Top-7.f;
            }
            At=First;
            for(int I:Side)
            {
                auto& M=Markers[I];
                M.Top=FMath::Max(At,M.Top);
                At=M.Top+M.Height+7.f;
            }
        }
    }
}

void ARidgeHUD::HealthView(ARidgeController* PC,AFogRun* Run,float X,float T)
{
    using namespace FogStyle;
    using namespace FogStore;
    using B=FFogBodyState;
    const auto& W=Run->Player();
    const auto& State=W.Condition;
    const auto& Outfit=W.Worn;
    const float A=X+19,CX=X+438,CY=T+285,R=X+881;
    const FLinearColor Dry(.522f,.669f,.669f),FogTone(.021f,.079f,.084f);
    const FLinearColor DeepField(.004f,.011f,.014f),Orange(.955f,.657f,.345f);
    Buttons.Add({{A,T},{842,580},EKeys::F12});
    Wash(A,T,1259,580,DeepField,Carbon,true);
    Vignette(CX,CY,417,284,Opacity(FogTone,.96f));
    Vignette(CX,CY+182,210,89,Opacity(DeepField,.57f));
    // Faint registration crosses leave the joint leaders and wound symbols clear.
    for(int I=0;I<6;++I)for(int J=0;J<4;++J)
    {
        const float PX=A+69+I*140,PY=T+68+J*140;
        Panel(PX-3,PY,7,1,Opacity(Dry,.16f));
        Panel(PX,PY-3,1,7,Opacity(Dry,.16f));
    }
    Wash(R-12,T,417,576,Opacity(SeaInk,.74f),Opacity(Carbon,.12f),true);
    const auto Call=W.Body.Get()==PC->Runner()?UFogOrigin::Badge(*PC,W.Body->IsSilver()?TEXT("SILVER H"):TEXT("行动员 06")):FString(TEXT("行动员"));
    Type(TEXT("本人  /  ")+Call,A+12,T+20,184,16,Paper,Heavy);
    Type(FString::Printf(TEXT("%.1f kg"),W.WornMass()),A+204,T+20,88,17,Ash,Body);
    const auto& Record=State.Sim.S;
    const bool Hidden=State.Obscured();
    const float Loss=Hidden?0.f:float(Record.Drain()/60.);
    if(Loss>0)
    {
        Glyph(Icon::Pulse,R-211,T+8,24,Alert);
        Type(FString::Printf(TEXT("生命流失  %.2f / 秒"),Loss),R-183,T+20,160,17,Alert,Heavy,1);
    }
    FVector2D Anchor[WearSlots]{};
    OutfitSubject(PC,CX,CY,720,Anchor);
    Glyph(Icon::Mouse,CX-104,T+548,20,PC->bFitDrag?Warm:Ash);
    Type(TEXT("拖动旋转     /     Home  复位"),CX-76,T+559,196,15,Ash);
    if(Hidden)
    {
        Panel(R-15,T+4,1,574,Rule);
        Glyph(Icon::Pulse,R+2,T+179,26,Brass);
        Type(Record.bInspecting?TEXT("本人 · 检查中"):TEXT("本人 · 伤情未知"),R+42,T+192,247,27,Paper,Heavy);
        if(Record.bInspecting)Type(FString::Printf(TEXT("%d%%"),FogAmount::Pending(Record.Inspection)),R+293,T+192,92,20,Paper,Dial,1);
        Meter(R+2,T+226,390,5,float(Record.Inspection),Brass);
        Type(Record.bInspecting?TEXT("伤情未知 · 离开会中断检查"):TEXT("等待检查"),R+2,T+263,385,17,Ash);
        return;
    }
    HealthSupply(PC,Run,R,T);
    if(RegionPins.Num()!=B::Count||RegionJoints.Num()!=12||LivePins.Num()!=Slots||LiveSpan<=0)return;
    const bool Ready=!PC->bFitDrag;
    // Draw the equipment at the head/chest callout. Keep the condition of an
    // empty slot legible without putting an empty equipment tile on the actor.
    auto Section=[](int I){return I==B::Head?Helmet:I==B::Thorax?Vest:INDEX_NONE;};
    const int Focus=FMath::Clamp(PC->CareSite,0,int(B::Count)-1);
    TArray<FMarker,TInlineAllocator<9>> Marks;
    // When the feet and head separate horizontally, use the empty space above
    // and below the body. This also keeps the connector off the opposite leg.
    const bool Wide=bRegionsHorizontal;
    const bool HeadRight=RegionPins[B::Head].X>CX+58;
    for(int I=0;I<B::Count;++I)
    {
        const int Slot=Section(I);
        const bool GearOn=Slot>=0&&Outfit.Rank[Slot]>0;
        const bool Pair=I>=B::ArmL;
        const int Mate=Pair?B::ArmL+((I-B::ArmL)^1):I;
        const auto& Dot=RegionPins[I];
        bool Right=Pair?Dot.X>RegionPins[Mate].X||(Dot.X==RegionPins[Mate].X&&I>Mate):
            I==B::Thorax?!HeadRight:HeadRight;
        if(Wide)Right=Pair?Dot.Y>RegionPins[Mate].Y||(Dot.Y==RegionPins[Mate].Y&&I>Mate):I==B::Thorax;
        const float Tall=GearOn?(I==B::Head?90.f:111.f):48.f;
        const float Span=GearOn?183.f:Wide?132.f:142.f;
        const float Lift=I==B::Head?(W.Body->Pose.Prone>.55f?-91.f:-24.f):I==B::Thorax?-30.f:I==B::Abdomen?24.f:I>=B::ShinL?6.f:-4.f;
        Marks.Add({I,Dot,Span,Tall,float(Dot.Y)+Lift-25,0,Right});
    }
    if(!Wide)
    {
        Spread(Marks,false,T+44,T+531);
        Spread(Marks,true,T+44,T+531);
        for(auto& M:Marks)
        {
            const float Dir=M.OnRight?1.f:-1.f;
            float Reach=float((M.Dot.X-CX)*Dir)+85.f;
            for(const auto Point:RegionPins)
                if(Point.Y>=M.Top-18&&Point.Y<=M.Top+M.Height+18)Reach=FMath::Max(Reach,float((Point.X-CX)*Dir)+32.f);
            for(const auto Point:RegionJoints)
                if(Point.Y>=M.Top-26&&Point.Y<=M.Top+M.Height+26)Reach=FMath::Max(Reach,float((Point.X-CX)*Dir)+41.f);
            const float Offset=FMath::Clamp(Reach,M.Height>50?146.f:135.f,407.f-M.Width);
            M.X=CX+Dir*Offset-(M.OnRight?0:M.Width);
        }
    }
    else
    {
        for(int Row=0;Row<2;++Row)
        {
            TArray<int,TInlineAllocator<5>> Strip;
            for(const auto& M:Marks)if(int(M.OnRight)==Row)Strip.Add(M.Id);
            Strip.Sort([&](int I,int J){return Marks[I].Dot.X<Marks[J].Dot.X;});
            float NearX=A+13;
            for(int I:Strip)
            {
                auto& M=Marks[I];
                M.Top=T+(Row?416.f:140.f-M.Height);
                M.X=FMath::Max(NearX,float(M.Dot.X)-M.Width*.5f);
                NearX=M.X+M.Width+15;
            }
            float FarX=R-31;
            for(int I=Strip.Num()-1;I>=0;--I)
            {
                auto& M=Marks[Strip[I]];
                M.X=FMath::Min(M.X,FarX-M.Width);
                FarX=M.X-15;
            }
            NearX=A+9;
            for(int I:Strip)
            {
                auto& M=Marks[I];
                M.X=FMath::Max(NearX,M.X);NearX=M.X+M.Width+15;
            }
        }
        for(auto& M:Marks)M.OnRight=M.Dot.X<=M.X+M.Width*.5f;
    }
    FogInk::FFieldInk Stroke(*this,*Canvas);
    auto Ring=[&](FVector2D Loc,float Radius,FLinearColor Tone,float Thickness)
    {
        for(int I=0;I<20;++I)
        {
            const float Angle=UE_TWO_PI*.05f*I,End=Angle+UE_TWO_PI*.05f;
            Stroke.Line(Loc.X+FMath::Cos(Angle)*Radius,Loc.Y+FMath::Sin(Angle)*Radius,
                        Loc.X+FMath::Cos(End)*Radius,Loc.Y+FMath::Sin(End)*Radius,Tone,Thickness);
        }
    };
    // The dot is the exact projected joint. A separate large, transparent
    // target keeps a mouse press usable even on a narrow shin or sleeve.
    auto Target=[&](const FVector2D& Pos,int Id,double Size)
    {
        Buttons.Add({Pos-FVector2D(Size*.5,Size*.5),{Size,Size},EKeys::F11,Id});
    };
    for(const auto& Label:Marks)Target(Label.Dot,Label.Id,Label.Id<B::ArmL?42.:31.);
    for(int Side=0;Side<2;++Side)for(int J=0;J<4;++J)
    {
        const int K=6*Side+(J<2?J:J+1);
        for(int I=0;I<=5;++I)
            Target(FMath::Lerp(RegionJoints[K],RegionJoints[K+1],I*.2),Side+(J<2?B::ArmL:J==2?B::ThighL:B::ShinL),28.);
    }
    // One shared hit test for highlighting, selection and click-vs-turn.
    int Hover=INDEX_NONE;
    double Nearest=DBL_MAX;
    if(Ready)for(const auto& Btn:Buttons)if(Btn.Key==EKeys::F11&&Over(Btn.P.X,Btn.P.Y,Btn.Size.X,Btn.Size.Y))
    {
        const double Dist=(Btn.P+Btn.Size*.5-CursorPos).SizeSquared();
        if(Dist<Nearest){Nearest=Dist;Hover=Btn.Index;}
    }
    if(Ready)for(const auto& M:Marks)
        if(Over(M.X,M.Top,M.Width,M.Height)){Hover=M.Id;break;}
    const int Strong=Focus;
    FogMarks::FLeaders Links;
    for(int Pass=0;Pass<2;++Pass)for(const auto& M:Marks)
    {
        const int Site=M.Id;
        const bool Active=Site==Focus;
        if(Active!=(Pass==1))continue;
        const auto& Injury=State.Injuries[Site];
        const bool Hurt=Injury.Present();
        const bool Serious=Injury.Major>0||Injury.Disabled();
        const int Slot=Section(Site);
        const int Rank=Slot>=0?Outfit.Rank[Slot]:0;
        const bool ShowGear=Rank>0;
        const float Dir=M.OnRight?1.f:-1.f;
        const float LeftX=M.X,EndX=LeftX+(M.OnRight?0:M.Width);
        const float Y=M.Top,Base=Y+26;
        const bool Hot=Ready&&Hover==Site;
        const bool Bright=Strong==Site;
        const auto Accent=Serious?Alert:Bright?Orange:Hurt?Warm:Dry;
        const auto Ink=Opacity(Accent,Active||Hot?1.f:Hurt?.86f:.56f);
        const float Rad=Bright?6.2f:Hurt?4.6f:3.1f;
        Buttons.Add({{LeftX,Y},{M.Width,ShowGear?42.f:M.Height},EKeys::F9,Site});
        if(Active||Hot)
        {
            const auto Tone=Active?Brass:Dry;
            Wash(LeftX,Y-2,M.Width,M.Height+4,Opacity(Tone,M.OnRight?.13f:.008f),Opacity(Tone,M.OnRight?.008f:.13f));
        }
        const float ElbowX=EndX-Dir*(Wide?6.f:19.f);
        const FVector2D Start=M.Dot+(FVector2D(ElbowX,Base)-M.Dot).GetSafeNormal()*(Rad+2);
        Links.Add({Start,{ElbowX,Base},{EndX,Base}},Accent,Bright);
        Stroke.Line(EndX,Base,EndX+M.Width*Dir,Base,Opacity(Ink,Active||Hot?.80f:.28f),1);
        Ring(M.Dot,Rad+1,Opacity(DeepField,.94f),2.9f);
        Ring(M.Dot,Rad,Opacity(Accent,Bright||Hurt?1.f:.56f),Bright?1.9f:1.25f);
        if(Hurt&&Injury.Bleed>0.f)
        {
            const float Phase=FMath::Clamp(State.Phase,0.f,1.f);
            Ring(M.Dot,Rad+3.f+5.f*Phase,Opacity(Alert,.72f*(1.f-Phase)),1.7f);
        }
        if(Hurt||Active||Hot)Panel(M.Dot.X-1.5f,M.Dot.Y-1.5f,3,3,Accent);
        Type(B::Name(Site),LeftX+6,Y+12,M.Width-12,Active||Hot?20:18,Active||Hot?Ivory:Hurt?Paper:Dry,Heavy,M.OnRight?0.f:1.f);
        const float StartBar=M.OnRight?LeftX+M.Width-69:LeftX+6;
        Meter(StartBar,Y+11,61,4,1.f-.01f*Injury.LocalHarm,Hurt?Accent:Moss,5);
        if(Hurt)Type(Injury.StateText(),LeftX+6,Y+39,M.Width-12,15,Serious?Alert:Warm,Heavy,M.OnRight?0.f:1.f);
        else if(Active)Type(TEXT("正常"),LeftX+6,Y+39,M.Width-12,14,Moss,Body,M.OnRight?0.f:1.f);
        if(!ShowGear)continue;
        const int Item=Kind(Slot,Rank);
        const auto& Spec=Outfit.Details[Slot];
        const float TopY=Y+((Hurt||Active)?49:31);
        const float MX=M.OnRight?LeftX+3:LeftX+M.Width-48;
        const float TX=M.OnRight?LeftX+54:LeftX+2;
        const float BoxH=Slot==Vest?60.f:40.f;
        Buttons.Add({{LeftX,TopY-2},{M.Width,BoxH},EKeys::F8,Slot});
        if(Ready&&Over(LeftX,TopY-2,M.Width,BoxH))Panel(LeftX,TopY-2,M.Width,BoxH,Opacity(Moss,.11f));
        Model(FogStore::Model(Item),MX,TopY-3,44);
        Type(FogStore::Label(Item),TX,TopY+7,126,15,Paper,Heavy,M.OnRight?0.f:1.f);
        const int Max=Endurance(Item);
        Type(FString::Printf(TEXT("%d 级    %d / %d"),Effective(Item,Spec.Wear),Max-Spec.Wear,Max),TX,TopY+29,126,15,
            Spec.Wear>=Max?Alert:Spec.Wear*2>=Max?Warm:Ash,Body,M.OnRight?0.f:1.f);
        if(Slot==Vest)
        {
            auto Part=[&](const FFogInsert& P,const TCHAR* Prefix)
            {return FString(Prefix)+(P.Rank?FString::Printf(TEXT(" %d级  %d"),Effective(PlateKind(P.Rank),P.Wear),P.Left()):TEXT(" 空"));};
            Type(Part(Spec.Front,TEXT("前板"))+TEXT("    ")+Part(Spec.Back,TEXT("后板")),LeftX+4,TopY+51,M.Width-8,14,Ash,Body,M.OnRight?0.f:1.f);
        }
    }
    Links.Draw(Stroke,false);
    Stroke.Render();
}

void ARidgeHUD::HealthSupply(ARidgeController* PC,AFogRun* Run,float R,float T)
{
    using namespace FogStyle;
    using namespace FogStore;
    using B=FFogBodyState;
    const auto& W=Run->Player();
    const auto& State=W.Condition;
    const auto& V=W.Body->Vitals->Status;
    const auto& Uniform=W.Worn;
    const int Site=FMath::Clamp(PC->CareSite,0,int(B::Count)-1);
    const auto& Injury=State.Injuries[Site];
    const auto Amber=FLinearColor(.97f,.68f,.35f);
    Panel(R-15,T+4,1,574,Rule);
    Type(FString(TEXT("本人 · "))+B::Name(Site),R,T+18,178,23,Ivory,Heavy);
    Type(Injury.StateText(),R+181,T+18,215,17,Injury.Present()?Warm:Moss,Heavy,1);
    Type(FString::Printf(TEXT("受损  %d      骨损  %d      疼痛  %d      肿胀  %d      暴露  %d"),
         Injury.LocalHarm,Injury.Breaks,int(Injury.Pain),int(Injury.Swelling),int(Injury.Exposure)),R+2,T+52,395,15,Ash);
    Meter(R+1,T+68,394,4,1.f-Injury.LocalHarm*.01f,Injury.Disabled()?Alert:Injury.Present()?Warm:Moss);
    const float Values[]={W.Link,V.Stamina,V.Hydration,State.Food,State.PainLevel(),State.Stress};
    const TCHAR* Names[]={TEXT("健康"),TEXT("体力"),TEXT("水分"),TEXT("饱腹"),TEXT("疼痛"),TEXT("紧张")};
    for(int I=0;I<6;++I)
    {
        const float X=R+136*(I%3),Y=T+97+41*(I/3);
        const bool Warn=I<4?Values[I]<27:Values[I]>65;
        Wash(X,Y-16,123,34,Opacity(Warn?Alert:SteelPlate,Warn?.134f:.71f),Ghost);
        Type(Names[I],X+3,Y,60,16,Paper);
        Type(LexToString(FMath::RoundToInt(Values[I])),X+58,Y-1,61,23,Warn?Alert:Ivory,EFogFace::Watch,1);
        Meter(X+3,Y+14,116,3,Values[I]*.01f,Warn?Alert:I>=4?Warm:I==2?Steel:Moss);
    }
    FString Timers;
    auto Append=[&](const TCHAR* Word,float Seconds)
    {
        if(Seconds>0)Timers+=FString::Printf(TEXT("%s %d 秒    "),Word,FMath::CeilToInt(Seconds));
    };
    Append(TEXT("镇痛"),State.Analgesia);Append(TEXT("强化"),State.Boost);
    const FString Vision=State.VisionHint();
    if(!Vision.IsEmpty())Timers+=Vision+TEXT("  ");
    if(State.Nausea>0&&!Vision.StartsWith(TEXT("饮剂")))Append(TEXT("饮剂"),State.Nausea);
    Append(TEXT("缓压"),State.Smoke);
    Type(Timers.IsEmpty()?FString::Printf(TEXT("心率   %d BPM      持枪耐力   %d"),FMath::RoundToInt(State.Beat),FMath::RoundToInt(State.Hold)):Timers,
        R+3,T+174,391,15,Timers.IsEmpty()?Ash:Moss);
    Type(TEXT("补给"),R+3,T+209,87,18,Ivory,Heavy);
    const bool Ready=W.Count(0)>W.ProtectedCount(0)&&W.Count(2)>W.ProtectedCount(2);
    Box(R+239,T+191,157,35,TEXT("X    制急救包"),EKeys::X,Ready);
    constexpr int Items[]={Patch,FogStore::Water,CareGauze,CareSeal,CareBrace,CareRelief,CareAntibiotic,CareTonic,CareRation,CareSpirit,CareTobacco,CareFlush};
    const int Selected=PC->CarePick;
    if(IsCare(Selected))Type(FogStore::Label(Selected),R+92,T+209,135,16,Moss,Heavy);
    int Shown=0;
    for(int K:Items)
    {
        const int Count=W.AvailableCare(K);
        if(!Count&&K!=Selected)continue;
        const float X=R+(Shown%6)*67,Y=T+232+(Shown/6)*77;
        ++Shown;
        const bool Hot=Over(X,Y,62,73),On=K==Selected;
        const bool Usable=W.CanUseCare(K,Site);
        const float Light=Highlight(X,Y,Hot);
        Wash(X,Y,62,73,On?SelectedInk:Usable?SteelPlate:Shade,Carbon,true);
        if(Light>0.f)Wash(X,Y,62,73,Ghost,Opacity(Brass,.22f*Light),true);
        if(On||Usable)Panel(X+1,Y+71,60,On?3:1,On?Amber:Moss);
        Model(FogStore::Model(K),X+5,Y+1,48);
        Type(FogText::CareLabel(K),X,Y+59,62,14,On?Ivory:Usable?Paper:Ash,On?Heavy:Body,.5f);
        const FString Digits=LexToString(Count);
        const float NumberW=FMath::Max(17.f,float(TypeWidth(Digits,16,Dial))+6.f);
        Panel(X+61-NumberW,Y+28,NumberW,18,Shade);
        Type(Digits,X+64-NumberW,Y+37,NumberW-6,16,Count?Ivory:Warm,Dial,1);
        Buttons.Add({{X,Y},{62,73},EKeys::F10,K});
    }
    if(Shown<7)
    {
        if(W.LastFamily>=0||W.LastFamily==-2||W.LastFamily==Fog::KnifeHit)
        {
            Wash(R,T+318,396,56,Opacity(W.LastDamage>0?Alert:Moss,.072f),Ghost);
            Type(FString::Printf(TEXT("上次受击   %s    /    %s    /    %s"),ZoneName(EFogZone(W.LastZone)),
                W.LastFamily==Fog::KnifeHit?TEXT("工具刀"):W.LastFamily==-2?TEXT("手雷"):Series(W.LastFamily).Name,W.LastStopped?W.bLastThrough?TEXT("穿透"):TEXT("防护生效"):TEXT("无减免")),
                R+3,T+335,394,15,Paper,Heavy);
            Type(FString::Printf(TEXT("健康 −%d      防具减免 %d"),W.LastDamage,W.LastStopped),R+3,T+361,394,15,Warm);
        }
        else if(Ready)Type(TEXT("可制作急救包"),R+3,T+342,392,15,Moss);
    }
    Panel(R+1,T+389,395,1,Rule);
    const bool Has=W.AvailableCare(Selected)>0;
    const bool Can=W.CanUseCare(Selected,Site);
    const auto& Dose=Product(IsCare(Selected)?Selected:Patch);
    if(W.Activity!=EFogActivity::Mend)FogText::Note(*this,Dose.Effect,R+3,T+409,394,15,Paper,Heavy);
    const float Took=Dose.Time*(Uniform.Pouches.Contains(Selected)?.83f:1.f);
    if(W.Activity==EFogActivity::Mend)
    {
        const FString Current=FString::Printf(TEXT("本人 · %s   /   %s · %s ×1"),
            B::Name(W.DressingSite),W.bFromPocket?TEXT("快取"):TEXT("背包"),*FogStore::Label(W.DressingItem));
        Wash(R,T+432,396,136,SteelPlate,Carbon,true);
        Type(Current,R+8,T+460,380,17,Moss,Heavy);
        Type(FString::Printf(TEXT("剩余 %.1f 秒    ·    完成扣 1 件，中断不扣"),FogAmount::Tenths(W.ActivityLeft)),R+8,T+503,380,16,Paper);
        ActionTrack(R+8,T+533,380,4,1.f-W.ActivityLeft/FMath::Max(.01f,W.ActivityTime),Moss);
        return;
    }
    FString Info;
    if(!Has)Info=FString::Printf(TEXT("本人 · %s    缺少%s"),B::Name(Site),*FogStore::Label(Selected));
    else if(!Can)Info=FString::Printf(TEXT("本人 · %s    当前不适用"),B::Name(Site));
    else Info=FString::Printf(TEXT("%s ×1    %.1f 秒    受击中断不扣"),Uniform.Pouches.Contains(Selected)?TEXT("快取"):TEXT("背包"),Took);
    Type(Info,R+3,T+444,394,15,Can?Moss:Warm);
    const bool Clean=W.CanUseCare(CareFlush,Site)&&Selected!=CareFlush;
    Box(R,T+463,Clean?240:396,45,FString(TEXT("Enter   "))+Dose.Action,EKeys::Enter,Can);
    if(Clean)Box(R+248,T+463,148,45,TEXT("Y   清理"),EKeys::Y,true);
    Box(R,T+520,193,48,TEXT("4    紧急处理"),EKeys::Four);
    Box(R+201,T+520,195,48,TEXT("T    补水"),EKeys::T);
}
