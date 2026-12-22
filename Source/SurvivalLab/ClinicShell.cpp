#include "ClinicShell.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/MemoryReader.h"
#if WITH_EDITOR
#include "Rendering/SkeletalMeshModel.h"
#include "Rendering/SkeletalMeshLODModel.h"
#include "Serialization/MemoryWriter.h"
#endif

namespace
{
    constexpr uint32 ShellFormat=0x534c4101;
}
int FClinicShell::Part(FName Bone)
{
    if(Bone==TEXT("Head")||Bone==TEXT("Neck"))return Clinic::Head;
    if(Bone==TEXT("Chest"))return Clinic::Chest;
    if(Bone==TEXT("Spine")||Bone==TEXT("Pelvis"))return Clinic::Belly;
    if(Bone==TEXT("Arm_L")||Bone==TEXT("Forearm_L")||Bone==TEXT("Hand_L"))return Clinic::LeftArm;
    if(Bone==TEXT("Arm_R")||Bone==TEXT("Forearm_R")||Bone==TEXT("Hand_R"))return Clinic::RightArm;
    if(Bone==TEXT("Thigh_L"))return Clinic::LeftThigh;
    if(Bone==TEXT("Thigh_R"))return Clinic::RightThigh;
    if(Bone==TEXT("Shin_L")||Bone==TEXT("Foot_L"))return Clinic::LeftCalf;
    if(Bone==TEXT("Shin_R")||Bone==TEXT("Foot_R"))return Clinic::RightCalf;
    return -1;
}
int FClinicShell::Surface(int Region,FName Bone,const FVector& Rest,const FVector& Travel)
{
    if(Region==Clinic::Head)return Bone==TEXT("Neck")?Clinic::Skin:Clinic::Helmet;
    if(Region==Clinic::Belly||Region==Clinic::Chest)
    {
        if(FMath::Abs(Rest.Y)>10.&&FMath::Abs(Travel.Y)>FMath::Abs(Travel.X))return Clinic::Side;
        return Clinic::Face(Region,Travel.X>0.);
    }
    if(Region==Clinic::LeftArm||Region==Clinic::RightArm)
        return Rest.Z>124.?Clinic::Shoulder:Clinic::Skin;
    if(Bone==TEXT("Foot_L")||Bone==TEXT("Foot_R"))return Clinic::Foot;
    return Clinic::Leg;
}
FTransform FClinicShell::Reference(const USkeletalMesh* Mesh,FName Bone)
{
    const auto& Skel=Mesh->GetRefSkeleton();
    const auto& Refs=Skel.GetRefBonePose();
    FTransform Rest;
    for(int I=Skel.FindBoneIndex(Bone);I!=INDEX_NONE;I=Skel.GetParentIndex(I))Rest*=Refs[I];
    return Rest;
}

FTransform FClinicShell::Anchor(const USkeletalMeshComponent& Body,FName Bone)
{
    return Reference(Body.GetSkeletalMeshAsset(),Bone).Inverse()*Body.GetSocketTransform(Bone);
}
#if WITH_EDITOR
bool FClinicShell::Save(const USkeletalMesh* Mesh,const FString& File)
{
    if(!Mesh||!Mesh->GetImportedModel()||!Mesh->GetImportedModel()->LODModels.Num())return false;
    const auto& Lod=Mesh->GetImportedModel()->LODModels[0];
    TMap<FName,FSection> Groups;
    for(const auto& Section:Lod.Sections)
    {
        TMap<int32,uint32> Index;
        for(uint32 T=0;T<Section.NumTriangles;T++)
        {
            FSection* Slice=nullptr;
            for(uint32 V=0;V<3;V++)
            {
                const int32 Original=int32(Lod.IndexBuffer[Section.BaseIndex+3*T+V])-int32(Section.BaseVertexIndex);
                if(!Section.SoftVertices.IsValidIndex(Original))return false;
                const auto& Vertex=Section.SoftVertices[Original];
                if(Vertex.InfluenceWeights[1]!=0)return false;
                const FName Bone=Mesh->GetRefSkeleton().GetBoneName(Section.BoneMap[Vertex.InfluenceBones[0]]);
                if(Part(Bone)<0||(Slice&&Slice->Bone!=Bone))return false;
                if(!Slice)
                {
                    Slice=&Groups.FindOrAdd(Bone);
                    Slice->Bone=Bone;
                }
                if(!Index.Contains(Original))Index.Add(Original,Slice->Points.Add(Vertex.Position));
                Slice->Tri.Add(Index[Original]);
            }
        }
    }
    TArray<uint8> Bytes;
    FMemoryWriter Writer(Bytes);
    uint32 Format=ShellFormat,Num=Groups.Num();Writer<<Format<<Num;
    if(Num!=17)return false;
    for(auto& Pair:Groups)
    {
        FString Key=Pair.Key.ToString();
        Writer<<Key<<Pair.Value.Points<<Pair.Value.Tri;
    }
    return !Writer.IsError()&&FFileHelper::SaveArrayToFile(Bytes,*File);
}
#endif

bool FClinicShell::Load()
{
    Sections.Reset();
    TArray<uint8> Bytes;
    if(!FFileHelper::LoadFileToArray(Bytes,*(FPaths::ProjectContentDir()/TEXT("ClinicTables/Dummy.skin"))))return false;
    FMemoryReader Reader(Bytes);
    uint32 Format=0,Num=0;Reader<<Format<<Num;
    if(Format!=ShellFormat||Num!=17)return false;
    TSet<FName> Used;
    TArray<FSection> Cache;
    for(uint32 I=0;I<Num;I++)
    {
        auto& Sec=Cache.AddDefaulted_GetRef();
        FString Key; Reader<<Key<<Sec.Points<<Sec.Tri;
        Sec.Bone=FName(*Key);
        Sec.Region=Part(Sec.Bone);
        if(Reader.IsError()||Sec.Points.IsEmpty()||Sec.Tri.Num()<3||Sec.Tri.Num()%3||
           Sec.Region<0||Used.Contains(Sec.Bone))return false;
        Used.Add(Sec.Bone);
        for(auto V:Sec.Points)
        {
            if(V.ContainsNaN()||V.SizeSquared()>240*240)return false;
            Sec.Bounds+=FVector(V);
        }
        for(uint32 V:Sec.Tri)if(V>=uint32(Sec.Points.Num()))return false;
    }
    if(!Reader.AtEnd())return false;
    // Project the six seams onto indexed skin once, never search triangles per particle.
    for(int I=Clinic::LeftArm;I<Clinic::RegionCount;++I)
    {
        const double Side=I%2?-1.:1.;
        auto& Spot=Remaining[I];
        Spot.Bone=I<=Clinic::RightArm?TEXT("Chest"):I<=Clinic::RightThigh?TEXT("Pelvis"):
            I==Clinic::LeftCalf?TEXT("Thigh_L"):TEXT("Thigh_R");
        const FVector Seam=I<=Clinic::RightArm?FVector(6.,Side*15.,136.):
            I<=Clinic::RightThigh?FVector(5.,Side*10.,91.):FVector(4.,Side*11.,55.);
        double Best=DBL_MAX;
        for(const auto& Sec:Cache)if(Sec.Bone==Spot.Bone)
            for(uint32 Index:Sec.Tri)
            {
                const FVector V(Sec.Points[Index]);
                const double Distance=FVector::DistSquared(V,Seam);
                if(Distance<Best){Best=Distance;Spot.Rest=V;}
            }
        if(Best==DBL_MAX)return false;
    }
    Sections=MoveTemp(Cache);return true;
}

bool FClinicShell::Touch(const USkeletalMeshComponent& Body,const FVector& Start,const FVector& End,
    const FClinicRecord& Record,FClinicContact& Contact,int OnlyPart)const
{
    if(!Body.GetSkeletalMeshAsset()||Start.ContainsNaN()||End.ContainsNaN()||End.Equals(Start))return false;
    const FVector Unit=(End-Start).GetSafeNormal();
    double Best=(End-Start).Size();
    bool Found=false;
    for(const auto& Sec:Sections)
    {
        if(!Record.Valid(Sec.Region)||(OnlyPart>=0&&OnlyPart!=Sec.Region))continue;
        const FTransform Frame=Anchor(Body,Sec.Bone);
        const FVector A=Frame.InverseTransformPosition(Start);
        const FVector B=Frame.InverseTransformPosition(Start+Best*Unit);
        if(!FMath::LineBoxIntersection(Sec.Bounds.ExpandBy(.01),A,B,B-A))continue;
        for(int I=0;I<Sec.Tri.Num();I+=3)
        {
            FVector Rest,Normal;
            if(!FMath::SegmentTriangleIntersection(A,B,FVector(Sec.Points[Sec.Tri[I]]),
                FVector(Sec.Points[Sec.Tri[I+1]]),FVector(Sec.Points[Sec.Tri[I+2]]),Rest,Normal))continue;
            const FVector World=Frame.TransformPosition(Rest);
            const double Along=(World-Start)|Unit;
            if(Along<0.||Along>=Best)continue;
            Found=true;Best=Along;
            Contact.Region=Sec.Region;Contact.Bone=Sec.Bone;Contact.Incoming=Unit;
            Contact.Surface=Surface(Sec.Region,Sec.Bone,Rest,B-A);
            const FTransform Socket=Body.GetSocketTransform(Sec.Bone);
            Contact.Local=Socket.InverseTransformPosition(World);
            FVector Outward=Frame.TransformVectorNoScale(Normal).GetSafeNormal();
            if((Outward|Unit)>0.)Outward=-Outward;
            Contact.LocalNormal=Socket.InverseTransformVectorNoScale(Outward);
            Contact.World=World;
            if(const auto* Owner=Body.GetOwner())Contact.Velocity=Owner->GetVelocity();
        }
    }
    return Found;
}

bool FClinicShell::At(const USkeletalMeshComponent& Body,const FClinicRecord& Record,int Region,int Face,FClinicContact& Out)const
{
    if(!Record.Valid(Region)||!Clinic::Covers(Region,Face))return false;
    static const FName Middle[]={TEXT("Head"),TEXT("Chest"),TEXT("Spine"),TEXT("Arm_L"),TEXT("Arm_R"),
        TEXT("Thigh_L"),TEXT("Thigh_R"),TEXT("Shin_L"),TEXT("Shin_R")};
    const FName Bone=Face==Clinic::Foot?(Region==Clinic::LeftCalf?TEXT("Foot_L"):TEXT("Foot_R")):Middle[Region];
    for(const auto& Sec:Sections)if(Sec.Bone==Bone)
    {
        const FTransform Frame=Anchor(Body,Sec.Bone);
        FVector Axis=FVector::ForwardVector;
        if(Face==Clinic::Side)Axis=FVector::RightVector;
        if((Face>=Clinic::Rear&&Face<=Clinic::Rear3)||Face==Clinic::AbdRear)Axis=-Axis;
        FVector Center=Sec.Bounds.GetCenter();
        if(Face==Clinic::Shoulder)Center.Z=132.;
        if(!Touch(Body,Frame.TransformPosition(Center+Axis*30.),Frame.TransformPosition(Center-Axis*30.),Record,Out,Region))
            return false;
        Out.Surface=Face;return true;
    }
    return false;
}
