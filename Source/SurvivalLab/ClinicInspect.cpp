#include "ClinicCanvas.h"
#include "ClinicForm.h"

void FClinicCanvas::Technique(float X,float Y,float W,float H,bool Cartridge)const
{
    const auto& Pad=S.Pads[UI.Armor];
    const auto& Profile=Bag.Profiles[Bag.Profile];
    FClinicForm Mesh;
    if(Cartridge)Mesh.Cartridge(Profile.Damage,Profile.Pen);
    else if(UI.Armor==Clinic::Helmet)Mesh.Helmet(Pad.Tier,Pad.Maximum);
    else Mesh.Plate(Pad.Tier,Pad.Maximum);
    const auto View=FRotator(UI.PartPitch,UI.PartYaw,0.).Quaternion();
    const FVector Sight=View.GetAxisX();
    const auto Light=View.RotateVector(FVector(.66,-.41,.73).GetSafeNormal());
    float Ratio=H/34.f;
    if(Cartridge)
    {
        // Fit the reference size to the viewing angle. Never normalize away the D scale.
        auto Extent=[](double Axis)
        {
            return 41.3*FMath::Abs(Axis)+10.*FMath::Sqrt(FMath::Max(0.,1.-Axis*Axis));
        };
        Ratio=FMath::Min3(17.,(W-48.)/Extent(View.GetAxisY().X),(H-76.)/Extent(View.GetAxisZ().X));
    }
    const auto Pivot=Cartridge?View.UnrotateVector(FBox(Mesh.Positions).GetCenter()):FVector::ZeroVector;
    const V Center(X+W*.5-Pivot.Y*Ratio,Y+H*.5+Pivot.Z*Ratio+(UI.Armor==Clinic::Helmet&&!Cartridge?H*.11:0.));
    Box(X,Y,W,H,.112f);
    for(int I=1;I<5;I++){Box(X+14,Y+I*H/5,10,1,.43f);Box(X+W-24,Y+I*H/5,10,1,.43f);}
    struct FSurface{double Depth;int Id;};
    TArray<FSurface> Sorted;
    for(int I=0;I<Mesh.Positions.Num();I+=4)
    {
        if((Mesh.Normals[I]|Sight)<-.01)continue;
        const bool Engraving=Mesh.MarkStart!=INDEX_NONE&&I>=Mesh.MarkStart;
        // The front panel and letters are nearly coplanar. A coarse facet's centroid
        // must not paint over the lettering. Never show it on the rear or at grazing angles.
        if(Engraving&&Sight.X<.2)continue;
        const double Depth=Sight|(Mesh.Positions[I]+Mesh.Positions[I+2]);
        Sorted.Add({Depth+(Engraving?100.:0.),I});
    }
    Sorted.Sort([](auto A,auto B){return A.Depth<B.Depth;});
    TArray<V> P;TArray<int> Faces;TArray<FColor> Tones;
    for(auto Polygon:Sorted)
    {
        const int I=Polygon.Id,K=P.Num();
        const auto& N=Mesh.Normals[I];
        const double Tone=Mesh.Tones[I].R;
        const double Rim=FMath::Pow(1.-FMath::Abs(N|Sight),3.);
        const float Lum=FMath::Clamp(.068+FMath::Sqrt(Tone)*(.51+.55*FMath::Max(0.,N|Light))+.195*Rim,.06,1.);
        for(int J=I;J<I+4;J++)
        {
            const auto Q=View.UnrotateVector(Mesh.Positions[J]);
            P.Add(Center+V(Q.Y,-Q.Z)*Ratio);
            Tones.Add(Gray(Lum).ToFColorSRGB());
        }
        Faces.Append({K,K+1,K+2,K,K+2,K+3});
    }
    Vertices(P,Faces,Tones);
    Text(Cartridge?Profile.Label:Tables.Armor[UI.Armor].Label,X+17,Y+23,W-34,16,.85f,0,true);
    Text(Cartridge?(Profile.Pen<10?TEXT("空心尖"):TEXT("实心尖")):
        FString::Printf(TEXT("%d 级    %.1f / %d"),Pad.Tier,Pad.Current,Pad.Maximum),X+17,Y+H-20,W-34,15,.73f,1);
    Register(X,Y,W,H,Tap::Preview,Act::None,0,0,0,0,TEXT("拖动查看轮廓与厚度，预览不参与命中判定"));
}

void FClinicCanvas::ArmorView()const
{
    const auto& Profile=Bag.Profiles[Bag.Profile];
    Group(34,149,364,TEXT("人偶防具"),FString::Printf(TEXT("%.2f kg"),S.Weight()));
    for(int I=0;I<S.Pads.Num();I++)
    {
        const auto& P=S.Pads[I];
        const float Y=184+I*35;
        const bool On=I==UI.Armor;
        Box(34,Y,364,32,On?.267f:Over(34,Y,364,32)?.212f:.14f);
        if(On)Box(34,Y,3,32,.9f);
        Text(Tables.Armor[I].Label,46,Y+16,98,16,.935f,0,true);
        Text(FString::Printf(TEXT("%d 级"),P.Tier),144,Y+16,52,15,.71f);
        Meter(198,Y+15,59,P.Current/P.Maximum,.892f,4);
        Number(FString::Printf(TEXT("%.0f"),P.Current),264,Y+16,38,18);
        Register(34,Y,275,32,Tap::Plate,Act::None,I);
        Button(313,Y+2,82,28,P.bOn?(P.Protects()?TEXT("已装"):TEXT("损毁")):TEXT("安装"),Act::TurnPad,I,0,P.Protects(),
            P.bOn?TEXT("单击卸下"):TEXT("单击安装"));
    }
    Button(34,651,364,40,TEXT("修复全部防具"),Act::Repair);
    const auto& Pad=S.Pads[UI.Armor];
    Button(430,146,198,33,TEXT("防具检视"),Act::None,0,0,!UI.bShell,{},true,Tap::Detail);
    Button(634,146,198,33,TEXT("弹药检视"),Act::None,1,0,UI.bShell,{},true,Tap::Detail);
    Technique(430,188,402,289,UI.bShell);
    const TCHAR* Views[]={TEXT("正面"),TEXT("侧面"),TEXT("背面"),TEXT("弹尖"),TEXT("侧面"),TEXT("底部")};
    for(int I=0;I<3;I++)
    {
        const bool Chosen=!UI.bSpin&&FMath::Abs(UI.PartPitch)<.1f&&FMath::Abs(FMath::UnwindDegrees(UI.PartYaw-I*90.f))<.1f;
        Button(430+I*95,485,89,32,Views[I+(UI.bShell?3:0)],Act::None,I*90,0,Chosen,{},true,Tap::DetailAngle);
    }
    Button(716,485,116,32,TEXT("自动旋转"),Act::None,0,0,UI.bSpin,{},true,Tap::Spin);
    Group(430,537,402,Tables.Armor[UI.Armor].Label,Pad.Protects()?TEXT("防护生效"):TEXT("无有效防护"));
    Field(430,575,402,TEXT("防护等级"),Pad.Tier,1,4,Act::Grade,UI.Armor);
    Field(430,615,402,TEXT("耐久上限"),Pad.Maximum,1,200,Act::Maximum,UI.Armor);
    Field(430,655,402,TEXT("当前耐久"),Pad.Current,0,int(Pad.Maximum),Act::Durability,UI.Armor);
    Group(866,149,466,TEXT("弹药配置"),TEXT("训练场共用"));
    for(int I=0;I<Bag.Profiles.Num();I++)Button(866+157*I,191,152,38,Bag.Profiles[I].Label,Act::Profile,I,0,Bag.Profile==I);
    Field(866,252,466,TEXT("穿透  P"),Profile.Pen,0,50,Act::Pen);
    Field(866,297,466,TEXT("伤害  D"),Profile.Damage,1,80,Act::Damage);
    Field(866,342,466,TEXT("跳弹率 %"),S.Ricochet,0,100,Act::Ricochet);
    Button(866,391,466,37,S.bThrough?TEXT("穿体测试    开"):TEXT("穿体测试    关"),Act::Through,0,0,S.bThrough,
        TEXT("正反面穿透只对另一侧防具结算，不会重复造成伤口"));
    Group(866,465,466,TEXT("命中位置"),Tables.Regions[S.Selection].Label);
    Text(S.Surface==Clinic::Skin?TEXT("裸露"):Tables.Armor[S.Surface].Label,866,528,270,22,.96f,0,true);
    Text(S.LastImpact,866,575,466,15,.78f);
    Button(866,647,221,43,TEXT("返回命中模拟"),Act::Page,int(Page::Range));
    Button(1094,647,238,43,TEXT("施加命中"),Act::Apply,0,0,true,{},S.Alive()&&S.Valid(S.Selection));
}
