#include "RidgeController.h"
#include "ClinicAudit.h"
#include "ClinicShell.h"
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
            Sample.S.Parts[Clinic::LeftArm].bLost=true;
            FClinicContact Lost;
            Require(!Tables->Shell->At(*Body,Sample.S,Clinic::LeftArm,Clinic::Skin,Lost),TEXT("a lost arm cannot be hit again"));
        }
    }
    EndBench();
}
#endif
