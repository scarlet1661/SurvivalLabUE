#pragma once
#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "ClinicControl.h"
#include "ClinicBoard.generated.h"

class ARidgeHUD;
class FWidgetRenderer;
class UTextureRenderTarget2D;
class USceneCaptureComponent2D;

enum class EClinicTap:uint8
{
    Order,Part,View,Orbit,Direct,Preview,Spin,Plate,Item,Grid,Supply,Use,Course,Log,
    Menu,Confirm,Detail,DetailAngle,Self,Wheel,Track,Reset,Cancel,TestStock
};
struct FClinicHot
{
    FBox2D Bounds=FBox2D(ForceInit);
    EClinicTap Tap=EClinicTap::Order;
    EClinicAction Action=EClinicAction::None;
    int A=0,B=0,C=0,D=0;
    FString Hint;
    bool bEnabled=true;
    bool Is(EClinicAction Op,int Id)const{return Action==Op&&A==Id;}
    FVector2D Center()const{return Bounds.GetCenter();}
};

UCLASS()
class UClinicBoard : public UUserWidget
{
    GENERATED_BODY()
public:
    UPROPERTY(Transient,BlueprintReadOnly,Category=Training) TObjectPtr<UClinicControl> Input;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> CanvasTarget;
    UPROPERTY(Transient) TObjectPtr<UTextureRenderTarget2D> Scene;
    UPROPERTY(Transient) TObjectPtr<class UStaticMeshComponent> Backdrop;
    UPROPERTY(Transient) TObjectPtr<class UFont> Typeface;
    TWeakObjectPtr<ARidgeHUD> Screen;
    FWidgetRenderer* Painter=nullptr;
    TSharedPtr<SWidget> CachedRoot;
    float Orbit=0.f,Pitch=0.f,Zoom=1.f,PartYaw=17.,PartPitch=12.f;
    int32 Supply=0,Region=5,Wound=-1,Armor=0,Item=0,Scroll=0,Tab=0,Confirm=-1,Tip=-1;
    bool bDirect=false,bSpin=false,bShell=false,bMenu=false,bSplit=false,bTurn=false,bDragging=false;
    bool bControl=false,bReady=false,bDown=false;
    float Origin=0,Scale=1,Delta=0;
    FVector2D Cursor{-100.,-100.},Pointer{-100.,-100.},DownAt{-100.,-100.},Corner,MenuPoint;
    FVector2D ViewSize{1366.,768.};
    FVector LookFrom=FVector::ZeroVector;
    FRotator CameraAxis=FRotator::ZeroRotator;
    float ScreenSpan=0;
    FClinicHot Start;
    mutable TArray<FClinicHot> Controls;
    mutable TArray<FString> Labels;
    mutable FString Help;
    virtual TSharedRef<SWidget> RebuildWidget()override;
    virtual void BeginDestroy()override;
    virtual int32 NativePaint(const FPaintArgs& Args,const FGeometry& Geo,const FSlateRect& Clip,
        FSlateWindowElementList& Elements,int32 Layer,const FWidgetStyle& Style,bool ParentEnabled)const override;
    void Draw(ARidgeHUD& HUD,ARidgeController& PC);
    void SwitchPage();
    void Release();
    void Capture(ARidgeHUD& HUD,ARidgeCharacter& Patient);
    void Move(FVector2D At);
    bool Handle(FKey Key,bool Down,ARidgeController& PC);
    void Activate(const FClinicHot& Hit);
    void Press(FVector2D At,bool Context);
    void Drop(FVector2D At);
    void Use(int Serial,int Part=-1);
    void ReadRay(FVector2D At);
    const FClinicHot* Find(FVector2D At)const;
    const FClinicHot* Find(EClinicAction Action,int A=0)const;
    FVector2D Relative(FVector2D Point)const;
    FVector2D Absolute(FVector2D Point)const;
    void ClearGesture();
};
