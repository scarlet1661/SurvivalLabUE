#include "ClinicBoard.h"
#include "ClinicCanvas.h"
#include "ClinicRig.h"
#include "RidgeCharacter.h"
#include "RidgeController.h"
#include "RidgeSession.h"
#include "FogRecord.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Engine/Font.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "ProceduralMeshComponent.h"
#include "Slate/WidgetRenderer.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SNullWidget.h"

TSharedRef<SWidget> UClinicBoard::RebuildWidget()
{
    return SNew(SBox).WidthOverride(1366.f).HeightOverride(768.f).Visibility(EVisibility::HitTestInvisible);
}

void UClinicBoard::Release()
{
    CachedRoot.Reset();
    if(Painter){BeginCleanup(Painter);Painter=nullptr;}
    if(IsValid(Backdrop))Backdrop->DestroyComponent();
    Backdrop=nullptr;
    CanvasTarget=nullptr;
    Controls.Reset();Labels.Reset();Help.Reset();
    ClearGesture();bReady=false;
}
void UClinicBoard::BeginDestroy(){Release();Super::BeginDestroy();}

int32 UClinicBoard::NativePaint(const FPaintArgs& Args,const FGeometry& Geo,const FSlateRect& Clip,
    FSlateWindowElementList& Elements,int32 Layer,const FWidgetStyle& Style,bool ParentEnabled)const
{
    Layer=Super::NativePaint(Args,Geo,Clip,Elements,Layer,Style,ParentEnabled);
    Controls.Reset();Labels.Reset();Help.Reset();
    if(!Input||!Typeface||!Input->Here())return Layer;
    const auto* Shelf=Input->Locker();
    const auto* Self=Input->Target(true);
    const auto* Doll=Input->Target(false);
    if(!Shelf||!Self||!Doll||!Self->Exam.Ready()||!Doll->Exam.Ready()||!Shelf->Rules||
       !Shelf->Kit.Profiles.IsValidIndex(Shelf->Kit.Profile))return Layer;
    FClinicCanvas Frame{*this,*Input,Doll->Exam,Self->Exam,Shelf->Kit,*Shelf->Rules,Geo,Elements,Layer+1};
    Frame.Render();
    return Frame.Base;
}

void UClinicControl::SpawnBoard()
{
    auto* PC=Cast<ARidgeController>(GetOwner());
    if(!Board&&PC&&PC->IsLocalController()&&GetNetMode()!=NM_DedicatedServer)
    {
        Board=CreateWidget<UClinicBoard>(PC,UClinicBoard::StaticClass());
        if(Board)Board->Input=this;
    }
}

FVector2D UClinicBoard::Relative(FVector2D Point)const{return (Point-Corner)/Scale;}
FVector2D UClinicBoard::Absolute(FVector2D Point)const{return Point*Scale+Corner;}

void UClinicBoard::Capture(ARidgeHUD& HUD,ARidgeCharacter& Patient)
{
    if(!Patient.GetMesh()||!Patient.GetMesh()->GetSceneProxy())return;
    if(!HUD.HealthLens||!HUD.HealthSurface)
    {
        // This creates the original training capture only once. No cloned pawn.
        HUD.HealthModel(&Patient,-4096,-4096,1);
    }
    auto* Lens=HUD.HealthLens.Get();
    if(!Lens)return;
    if(!Scene)
    {
        Scene=NewObject<UTextureRenderTarget2D>(this,NAME_None,RF_Transient);
        Scene->ClearColor=FLinearColor::Black;
        Scene->InitCustomFormat(672,768,PF_B8G8R8A8,false);
        Scene->UpdateResourceImmediate(true);
    }
    Lens->TextureTarget=Scene;
    Lens->CaptureSource=ESceneCaptureSource::SCS_FinalColorLDR;
    Lens->PostProcessSettings.bOverride_ColorSaturation=true;
    Lens->PostProcessSettings.ColorSaturation=FVector4(1,1,1,0);
    Lens->PostProcessSettings.AutoExposureBias=-1.42f;
    Lens->ShowFlags.SetVolumetricFog(false);
    Lens->ShowFlags.SetCloud(false);
    Lens->ShowFlags.SetSkyLighting(false);
    Lens->ShowFlags.SetAmbientCubemap(false);
    Lens->ClearShowOnlyComponents();
    Lens->ShowOnlyComponent(Patient.GetMesh());
    if(const auto* Gear=Patient.Clinical->Rig.Get())
    {
        for(auto& Part:Gear->Worn)if(Part)Lens->ShowOnlyComponent(Part);
        for(auto* Layer:{Gear->Dust.Get(),Gear->Sparks.Get(),Gear->Rim.Get(),Gear->Fill.Get()})if(Layer)Lens->ShowOnlyComponent(Layer);
    }
    HUD.LastSubject=&Patient;
    const FRotator Face(Pitch,Patient.GetActorRotation().Yaw+Orbit,0.);
    CameraAxis=(-Face.Vector()).Rotation();
    const FVector Side=CameraAxis.Quaternion().GetAxisY(),Up=CameraAxis.Quaternion().GetAxisZ();
    FBox2D Bounds(ForceInit);
    auto* Skin=Patient.GetMesh();
    const FVector OriginPt=Skin->GetSocketLocation(TEXT("Chest"));
    for(const FName Bone:{FName(TEXT("Head")),FName(TEXT("Pelvis")),FName(TEXT("Chest")),FName(TEXT("Arm_L")),FName(TEXT("Arm_R")),
            FName(TEXT("Hand_L")),FName(TEXT("Hand_R")),FName(TEXT("Shin_L")),FName(TEXT("Shin_R")),FName(TEXT("Foot_L")),FName(TEXT("Foot_R"))})
    {
        const FVector V=Skin->GetSocketLocation(Bone)-OriginPt;
        const double Radius=Bone==TEXT("Head")?25.:Bone==TEXT("Chest")?19.:15.;
        const FVector2D Center(V|Side,V|Up);
        Bounds+=Center+FVector2D(Radius);Bounds+=Center-FVector2D(Radius);
    }
    const FVector2D Center=Bounds.GetCenter();
    const auto Size=Bounds.GetSize();
    const FVector Pivot=OriginPt+Side*Center.X+Up*Center.Y;
    ScreenSpan=FMath::Max(Size.X,Size.Y*7./8.)*1.04f/Zoom;
    LookFrom=Pivot+Face.Vector()*372.;
    if(!Backdrop&&Lens->GetOwner())
    {
        Backdrop=NewObject<UStaticMeshComponent>(Lens->GetOwner());
        Backdrop->SetMobility(EComponentMobility::Movable);
        Backdrop->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
        Backdrop->SetCastShadow(false);
        Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Backdrop->SetGenerateOverlapEvents(false);
        Backdrop->SetCanEverAffectNavigation(false);
        Backdrop->SetVisibleInSceneCaptureOnly(true);
        Backdrop->SetAffectDistanceFieldLighting(false);
        auto* Parent=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_ServiceIndicator.M_ServiceIndicator"));
        auto* Ink=UMaterialInstanceDynamic::Create(Parent,Backdrop);
        Ink->SetVectorParameterValue(TEXT("Condition"),FLinearColor(.018f,.018f,.018f,1));
        Backdrop->SetMaterial(0,Ink);
        Backdrop->RegisterComponent();
    }
    if(Backdrop)
    {
        const float Span=ScreenSpan*.013f;
        Backdrop->SetWorldTransform(FTransform(CameraAxis,Pivot+CameraAxis.Vector()*187.,FVector(.012,Span,Span)));
        Lens->ShowOnlyComponent(Backdrop);
    }
    Lens->OrthoWidth=ScreenSpan;
    Lens->SetWorldLocationAndRotation(LookFrom,CameraAxis);
    Lens->CaptureScene();
}

void UClinicBoard::Draw(ARidgeHUD& HUD,ARidgeController& PC)
{
    if(!Input||!Input->Here()||!PC.bBag)return;
    if(!HUD.DispatchFont)HUD.SetupArtwork();
    Typeface=HUD.DispatchFont;
    Screen=&HUD;
    Scale=HUD.Scale;
    Corner=FVector2D((HUD.Width-1366)*.5,(HUD.Height-768)*.5)*Scale;
    const FIntPoint Pixel(FMath::RoundToInt(1366*Scale),FMath::RoundToInt(768*Scale));
    const FVector2D Size(Pixel);
    if(!Painter)Painter=new FWidgetRenderer(false,true);
    if(!CanvasTarget||Pixel.X!=CanvasTarget->SizeX||Pixel.Y!=CanvasTarget->SizeY)
        CanvasTarget=FWidgetRenderer::CreateTargetFor(Size,TF_Bilinear,false);
    if(!CachedRoot)CachedRoot=TakeWidget();
    if(!CanvasTarget||!CachedRoot)return;
    Delta=GetWorld()->GetDeltaSeconds();
    if(bSpin&&Input->Page==EClinicPage::Armor)PartYaw=FMath::UnwindDegrees(PartYaw+Delta*28.f);
    const FVector2D At=Relative(HUD.CursorPos*HUD.Scale);
    if(At.X>=0||At.Y>=0)Move(At);
    if(Input->Page==EClinicPage::Range||Input->Page==EClinicPage::Care||Input->Page==EClinicPage::Recovery||Input->Page==EClinicPage::Lab)
        if(auto* Partner=PC.Runner()->Partner())Capture(HUD,*Partner);
    Painter->DrawWidget(CanvasTarget,CachedRoot.ToSharedRef(),Scale,Size,Delta);
    bReady=Controls.Num()!=0;
    HUD.Panel(0,0,HUD.Width,HUD.Height,FLinearColor(.003f,.003f,.003f,.92f));
    HUD.DrawTexture(CanvasTarget,Corner.X,Corner.Y,Size.X,Size.Y,0,0,1,1,FLinearColor::White,BLEND_Opaque);
    for(const auto& Hit:Controls)
    {
        if(Hit.Action!=EClinicAction::Page)continue;
        const FKey Key=Hit.A==int(EClinicPage::Closed)?EKeys::Tab:Hit.A==int(EClinicPage::Care)?EKeys::Right:
            Hit.A==int(EClinicPage::Self)?EKeys::Tilde:Hit.A==int(EClinicPage::Range)?EKeys::F7:FKey();
        if(Key.IsValid())HUD.Buttons.Add({Absolute(Hit.Bounds.Min)/HUD.Scale,Hit.Bounds.GetSize(),Key});
    }
}
