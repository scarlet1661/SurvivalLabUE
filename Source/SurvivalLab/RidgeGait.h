#pragma once
#include "CoreMinimal.h"

struct FRidgePose;
struct FRidgeSteps;

// One distance clock for stance, toe-off, upper body and all the wearers
// of 06. Input phase zero is the first contact of the right boot.
namespace RidgeGait
{
    struct FMeasures
    {
        float Sway, Height, PelvisYaw, HipBank, ShoulderYaw, ChestPitch;
        float Arm, Forearm, ElbowWide, WristWide;
        float Bend, Recovery, Swing;
    };

    FMeasures Sample(float Phase, float Run, float Pace);
    float StrideLength(const FRidgePose& P, float Speed, float Low);
    float Stance(const FRidgePose& P, float Low);
    FVector Path(const FRidgePose& P, float Side, float Length, float Low, float Phase, float Duty, float T);
    double Clearance(float Pitch, float Bend);
    double BootSupport(const FQuat& Shoe, float Bend, bool Left);
    double StairSole(const FRidgeSteps& S,const FVector& At,const FQuat& Shoe,float Bend,bool Left,const FQuat* Shin=nullptr);
    void Roll(FRidgePose& P, int I, float Phase, float Duty, float Low, float Blend);
    void Settle(FRidgePose& P, int I, float Pitch);
    void FlexCrouch(FRidgePose& P, int I, float Low);
    void WalkDeck(FRidgePose& P, double Distance, float Length);
}
