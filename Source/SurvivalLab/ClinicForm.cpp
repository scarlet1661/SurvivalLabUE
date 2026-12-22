#include "ClinicForm.h"
#include "ProceduralMeshComponent.h"

void FClinicForm::Skin(UProceduralMeshComponent& Part)const
{
    Part.CreateMeshSection_LinearColor(0,Positions,Faces,Normals,{},Tones,{},false);
    Part.SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_Silver_Body.M_Silver_Body")));
}
void FClinicForm::Quad(FVector A,FVector B,FVector C,FVector D,float Tone)
{
    FVector N=((B-A)^(D-A)).GetSafeNormal();
    if(N.IsNearlyZero())N=((C-B)^(D-B)).GetSafeNormal();
    const int I=Positions.Num();
    for(const auto& P:{A,B,C,D})
    {
        Positions.Add(P);
        Normals.Add(N);
        Tones.Emplace(Tone,Tone,Tone,.56f);
    }
    // Unreal uses clockwise front faces. The analytical normals are outward.
    Faces.Append({I,I+2,I+1,I,I+3,I+2});
}
float FClinicForm::ToneAt(int Tier)
{
    static const float TonesByTier[]={.86f,.45f,.174f,.038f};
    return TonesByTier[FMath::Clamp(Tier-1,0,3)];
}
double FClinicForm::Depth(double Maximum){return .69+.014*Maximum;}

void FClinicForm::Plate(int Level,double Maximum)
{
    // Front is +X. Cut upper corners and a shallow transverse bend follow the ribcage.
    const FVector2D Outline[]={{-8,-11},{8,-11},{9.9,-9.2},{9.9,5.4},{6.,11.},{-6.,11.},{-9.9,5.4},{-9.9,-9.2}};
    const float Base=ToneAt(Level);
    const double D=Depth(Maximum);
    auto Point=[](FVector2D P,double X,double R)
    {return FVector(X-.010*P.X*P.X*R*R,P.X*R,P.Y*R);};
    for(int I=0;I<8;I++)
    {
        const auto U=Outline[I],V=Outline[(I+1)%8];
        const auto Link=[&](double X1,double R1,double X2,double R2,float Tone)
        {Quad(Point(U,X1,R1),Point(V,X1,R1),Point(V,X2,R2),Point(U,X2,R2),Tone);};
        Link(-D,0.,-D,.96,Base*.55f);
        Link(-D,.96,.0,1.,Base*.68f);
        Link(.0,1.,.16,.98,.046f);
        Link(.16,.98,.22,.965,Base*1.07f);
        Link(.22,.965,.22,.93,Base*.80f);
        Link(.22,.93,.33,.917,Base*1.05f);
        Link(.33,.917,.33,.46,Base);
        Link(.33,.46,.33,0.,Base);
    }
    // Edge index marks are part of the plate, never part of the patient mesh.
    MarkStart=Positions.Num();
    for(int I=0;I<Level;I++)
    {
        const double Y=-5.8+I*1.45;
        Quad({.49,Y,-8},{.49,Y+.81,-8},{.49,Y+.81,-6.45},{.49,Y,-6.45},Base>.25?.042f:.64f);
    }
    // Vector engraving, in plate space, stays on its strike side while orbiting.
    const int Letters[10][7]={
        {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{30,17,17,30,20,18,17},
        {31,4,4,4,4,4,31},{17,18,20,24,20,18,17},{31,16,16,30,16,16,31},
        {31,16,16,30,16,16,16},{14,17,17,31,17,17,17},{15,16,16,16,16,16,15},{31,16,16,30,16,16,31}};
    for(int I=0;I<10;I++)for(int R=0;R<7;R++)for(int C=0;C<5;C++)if(Letters[I][R]&(16>>C))
    {
        const double Y=(I*6+C+(I>=6?4:0)-32)*.194,Z=2.6-R*.24;
        const double X=.38-.0065*Y*Y;
        Quad({X,Y,Z},{X,Y+.196,Z},{X,Y+.196,Z+.245},{X,Y,Z+.245},Base>.25f?.041f:.66f);
    }
}
void FClinicForm::Lathe(TConstArrayView<FVector2D> Rings,float Tone,int Slices)
{
    auto Point=[](FVector2D P,double T){return FVector(P.X,P.Y*FMath::Cos(T),P.Y*FMath::Sin(T));};
    for(int I=1;I<Rings.Num();I++)for(int J=0;J<Slices;J++)
    {
        const double A=J*2.*UE_DOUBLE_PI/Slices,B=(J+1)*2.*UE_DOUBLE_PI/Slices;
        const auto R=Rings[I-1],S=Rings[I];
        Quad(Point(R,A),Point(R,B),Point(S,B),Point(S,A),Tone);
    }
}
void FClinicForm::Cartridge(int Damage,int Pen)
{
    const FVector2D Sleeve[]={{-19,0},{-19,4.6},{-18.7,4.96},{-17.7,4.96},{-17.43,4.18},{-16.3,4.18},
        {-15.51,4.96},{4.,4.72},{7.2,3.35},{11.2,3.35},{11.38,3.18},{11.38,0}};
    Lathe(Sleeve,.56f);
    const FVector2D Core[]={{11.38,0},{11.38,3.01},{14.,3.01},{18.,2.43},{21.3,1.4},{22.,Pen<10?1.22:.42}};
    Lathe(Core,.32f);
    if(Pen<10)
    {
        const FVector2D Cavity[]={{22.,1.22},{22.,.9},{20.,.72},{20.,0}};
        Lathe(Cavity,.035f);
    }
    else
    {
        const FVector2D Cap[]={{22.,.42},{22.05,0}};
        Lathe(Cap,.26f);
    }
    const FVector2D Band[]={{12.15,3.04},{13.46,3.04}};
    Lathe(Band,.79f-.015f*FMath::Clamp(Pen,0,50));
    const FVector2D Base[]={{-19.15,0},{-19.15,1.95},{-19.1,2.11},{-19.1,2.58},{-19,2.66}};
    Lathe(Base,.29f);
    const double Scale=.85+.15*(Damage-1.)/79.;
    for(auto& P:Positions)P*=Scale;
}
void FClinicForm::Helmet(int Level,double Maximum)
{
    auto At=[&](double Angle,double Elev,double Radius)
    {
        const double R=FMath::Cos(Elev);
        const double Drop=FMath::Min(0.,FMath::Cos(Angle)-.20)*5.;
        return FVector(-.45+10.95*R*FMath::Cos(Angle),9.76*R*FMath::Sin(Angle),
            13.*FMath::Sin(Elev)+R*Drop)*Radius;
    };
    const double Weight=1.+Depth(Maximum)*.058;
    for(int I=0;I<36;I++)
    {
        const double A=I*UE_DOUBLE_PI/18.,B=(I+1)*UE_DOUBLE_PI/18.;
        Quad(At(A,.025,.93),At(B,.025,.93),At(B,.025,Weight),At(A,.025,Weight),.045f);
        for(int J=0;J<12;J++)
        {
            const double L=J*UE_DOUBLE_PI/24.,U=(J+1)*UE_DOUBLE_PI/24.;
            Quad(At(A,L,Weight),At(B,L,Weight),At(B,U,Weight),At(A,U,Weight),J==0?.057f:ToneAt(Level));
        }
    }
}
