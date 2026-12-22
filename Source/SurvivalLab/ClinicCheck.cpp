#include "RidgeController.h"
#include "ClinicAudit.h"
#include "ClinicShell.h"
#include "ClinicRig.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "ClinicSim.h"
#include "RidgeCharacter.h"
#include "Components/SkeletalMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Engine/World.h"

#if !UE_BUILD_SHIPPING
void ARidgeController::ClinicBench()
{
    if(Elapsed<.35f)return;
#if WITH_EDITOR
    if(FParse::Param(FCommandLine::Get(),TEXT("RidgeBakeDummy")))
    {
        auto* Patient=Runner()?Runner()->Partner():nullptr;
        Require(Patient&&FClinicShell::Save(Patient->GetMesh()->GetSkeletalMeshAsset(),
            FPaths::ProjectSavedDir()/TEXT("RidgeTests/Dummy.skin")),TEXT("serialize rigid LOD0 patient geometry"));
        EndBench();return;
    }
#endif
    const auto* Tables=GetWorld()->GetSubsystem<UClinicRules>();
    Require(Tables&&Tables->bReady,TEXT("training data tables are present and valid"));
    if(Tables&&Tables->bReady)
    {
        Clinic::Audit(Tables->Data,[this](bool Good,const TCHAR* Name){Require(Good,Name);});
        auto* Doll=Runner()?Runner()->Partner():nullptr;
        Require(Doll&&Doll->GetMesh()&&Tables->Shell,TEXT("patient and its real mesh are ready"));
        FClinicSim Sample;Sample.Start(Tables->Data,true,38);
        if(Doll&&Doll->GetMesh()&&Tables->Shell)
        {
            const auto* Body=Doll->GetMesh();
            for(int Part=0;Part<Clinic::RegionCount;Part++)
            {
                FClinicContact Mark;
                const bool Hit=Tables->Shell->At(*Body,Sample.S,Part,Clinic::Face(Part),Mark);
                Require(Hit&&Mark.Region==Part&&!Mark.Bone.IsNone()&&
                    Body->GetSocketTransform(Mark.Bone).TransformPosition(Mark.Local).Equals(Mark.World,.001),
                    *FString::Printf(TEXT("real surface to bone and back, region %d"),Part));
            }
            for(bool Back:{true,false})
            {
                FClinicContact Hit;
                const auto Travel=FClinicShell::Anchor(*Body,TEXT("Chest"));
                const double D=Back?-65.:65.;
                Require(Tables->Shell->Touch(*Body,Travel.TransformPosition({D,0,132}),Travel.TransformPosition({-D,0,132}),Sample.S,Hit)&&
                    Hit.Region==Clinic::Chest&&Hit.Surface==(Back?Clinic::Rear:Clinic::Front),Back?TEXT("back plate faces a rear ray"):TEXT("front plate faces a front ray"));
            }
            auto* Trial=NewObject<UClinicRig>(Doll);
            auto& Record=Sample.S;
            Record.bPaused=false;Record.bMarks=true;
            FClinicContact SideHit;
            const auto ChestFrame=FClinicShell::Anchor(*Body,TEXT("Chest"));
            Require(Tables->Shell->Touch(*Body,ChestFrame.TransformPosition({2,-60,131}),
                ChestFrame.TransformPosition({2,60,131}),Record,SideHit,Clinic::Chest)&&SideHit.Surface==Clinic::Side,
                TEXT("left chest surface ray"));
            Sample.RecordImpact(SideHit,true,20,7);
            Trial->Injury(*Doll,Record,0.f);
            Require(Trial->Sparks&&Trial->Sparks->GetInstanceCount()==6&&Trial->Burst==6,TEXT("blocked contact produces six light specks"));
            FTransform Ring;
            Require(Trial->Rim&&Trial->Rim->GetInstanceTransform(0,Ring,true)&&
                ((Ring.GetLocation()-SideHit.World)|SideHit.Incoming)<-.1,TEXT("side mark projects toward exposed surface"));
            Sample.RecordImpact(SideHit,false,20,54);
            Trial->Injury(*Doll,Record,0.f);
            Require(Trial->Dust&&Trial->Dust->GetInstanceCount()==18&&Trial->Burst==18,TEXT("unblocked contact produces eighteen dark specks"));
            for(int I=0;I<22;++I)Sample.RecordImpact(SideHit,true,20,7);
            Trial->Injury(*Doll,Record,0.f);
            Require(Record.Marks.Num()==20&&Record.Marks[0].Ticket==5&&Record.Marks.Last().Ticket==24&&
                Trial->Rim&&Trial->Rim->GetInstanceCount()==20,TEXT("only newest twenty surface markers survive"));
            Record.bMarks=false;Trial->Injury(*Doll,Record,.02f);
            Require(Trial->Flecks.IsEmpty()&&Trial->Rim&&Trial->Rim->GetInstanceCount()==20,
                TEXT("turning off particles leaves markers in place"));
            Record.Marks.Reset();Record.bMarks=true;
            Trial->Injury(*Doll,Record,.02f);
            Require(Trial->Rim&&!Trial->Rim->GetInstanceCount()&&Trial->Flecks.IsEmpty(),TEXT("clear does not replay previously hidden bursts"));
            for(bool Heavy:{false,true})
            {
                auto* Injury=Sample.Wound(Clinic::Chest,Heavy,&SideHit);
                const int Baseline=Trial->Count,Frames=Heavy?72:108;
                for(int I=0;I<Frames;++I)Trial->Injury(*Doll,Record,Heavy?1.f/24.f:1.f/20.f);
                const int Spawned=Trial->Count-Baseline;
                Require(FMath::Abs(Spawned-(Heavy?30:20))<=1,
                    FString::Printf(TEXT("fixed-time wound cadence heavy=%d count=%d"),int(Heavy),Spawned));
                if(Injury)Injury->bBleeding=false;
                Trial->Injury(*Doll,Record,.5f);
                Require(Injury&&Trial->Count==Baseline+Spawned&&Trial->Flecks.IsEmpty()&&Trial->NextDrop.IsEmpty(),
                    TEXT("closing wound releases the emitter and stops new drops"));
            }
            for(int Region=Clinic::LeftArm;Region<=Clinic::RightCalf;++Region)
            {
                FClinicContact Site;Site.Region=Region;
                Record.Parts[Region].bLost=true;
                const auto World=UClinicRig::Location(*Body,Record,Site);
                const FName Parent=Region<=Clinic::RightArm?TEXT("Chest"):Region<=Clinic::RightThigh?TEXT("Pelvis"):
                    Region==Clinic::LeftCalf?TEXT("Thigh_L"):TEXT("Thigh_R");
                const FVector Rest=FClinicShell::Anchor(*Body,Parent).InverseTransformPosition(World);
                double Nearest=DBL_MAX;
                for(const auto& Section:Tables->Shell->Sections)if(Section.Bone==Parent)
                    for(const uint32 Index:Section.Tri)Nearest=FMath::Min(Nearest,FVector::Dist(Rest,FVector(Section.Points[Index])));
                Require(Nearest<.01&&Rest.Y*(Region%2?-1.:1.)>3.,FString::Printf(
                    TEXT("removed region %d uses same-side surviving skin, distance %.3f cm"),Region,Nearest));
                Record.Parts[Region].bLost=false;
            }
            Trial->Clear();
            Sample.S.Parts[Clinic::LeftArm].bLost=true;
            FClinicContact Lost;
            Require(!Tables->Shell->At(*Body,Sample.S,Clinic::LeftArm,Clinic::Skin,Lost),TEXT("a lost arm cannot be hit again"));
        }
    }
    EndBench();
}
#endif
