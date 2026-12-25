#pragma once

#include "CoreMinimal.h"

// A short, immutable description of the flight under the character. It
// lives in the evaluated pose so both meshes solve it without world queries.
struct FRidgeSteps
{
    FVector Down=FVector::ZeroVector;
    FVector Inset=FVector::ZeroVector;
    double Along=0.,Top=0.,Rise=0.,Depth=0.,Extent=0.;
    bool Active()const{return Depth>0.;}
    double Weight()const{return Active()?FMath::SmoothStep(-48.,12.,FMath::Min(Along,Extent-Along)):0.;}
    double U(const FVector& P)const{return Along+(P|Down);}
    double Level(double X)const
    {
        return Top-Rise*FMath::Clamp(FMath::FloorToDouble(X/Depth)+1.,0.,Extent/Depth);
    }
    double Nose(double X)const{return Top-Rise*FMath::Clamp(X,0.,Extent)/Depth;}
    static FRidgeSteps At(const FVector& Feet,const FQuat& Facing,const FString& Map);
    void Place(FVector& Ankle,const FVector& Anchor,double Open)const;
};
