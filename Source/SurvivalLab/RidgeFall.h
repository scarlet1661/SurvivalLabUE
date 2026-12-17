#pragma once
class USkeletalMeshComponent;
class UPhysicsAsset;
namespace RidgeFall
{
    UPhysicsAsset* BuildFallAsset(USkeletalMeshComponent* Body,bool Pack,bool Helmet);
}
