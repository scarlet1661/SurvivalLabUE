#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FogOrigin.generated.h"

class ARidgeController;
class ARidgeHUD;

// The three paths are personal, never a faction or starting kit.
namespace FogOrigin
{
    enum EPath : uint8 { Unknown, Technician, Leaver, Office };
    enum class EBeat : uint8 { Off, Enroll, Approve, Notice, Shift, LastCall, Home, Late, Outcome };
    inline constexpr const TCHAR* ReadError=TEXT("个人档案读取失败，原档已保留。请重启游戏。");
    inline constexpr int32 AliasLimit=12;
    inline constexpr float Decision=20,Watch=40;
    inline constexpr const TCHAR* Ports[]={TEXT(""),TEXT("榆灯港"),TEXT("远岬港"),TEXT("白沙港")};
    inline constexpr const TCHAR* Names[]={TEXT(""),TEXT("特遣"),TEXT("离岗员工"),TEXT("公司")};
    struct FTarget {FVector2D Min,Max; FKey Action;};
}

// This profile is never replicated and contains no trading or inventory state.
UCLASS()
class UFogOrigin : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 Format=1;
    UPROPERTY() uint8 Path=0;
    UPROPERTY() uint8 Port=0;

    UPROPERTY() FGuid Identity;
    UPROPERTY() FString Alias;
    UPROPERTY() bool bJoinedLate=false;
    bool bOptional=false,bOldCapture=false;
    bool Enrolling()const{return Beat==FogOrigin::EBeat::Enroll||Beat==FogOrigin::EBeat::Approve;}
    bool Bound()const;
    bool Signed()const{return Bound()&&Path>0&&ValidRoute();}
    bool Fixed()const{return Path==FogOrigin::Office&&ValidRoute();}
    FString Signal()const;
    static FString Badge(const ARidgeController& PC,const TCHAR* Fallback);
    static bool CanInvite(const ARidgeController& PC);
    static void Invite(ARidgeController& PC);
    void Leave(ARidgeController& PC);
    void EnrollKey(ARidgeController& PC,FKey Button);
    void DrawEnrollment(ARidgeHUD& H,ARidgeController& PC);
    FogOrigin::EBeat Beat=FogOrigin::EBeat::Off;
    float Age=0,Scene=0;
    int32 Sheet=0;
    uint8 Proposed=0,Selected=0;
    bool bReading=false,bSettings=false,bAcknowledged=false;
    FString Trouble;
    TArray<FogOrigin::FTarget> Targets;
    static void Restore(ARidgeController& PC);
    static void AfterNews(ARidgeController& PC);
    bool Active()const{return Beat!=FogOrigin::EBeat::Off;}
    bool ValidRoute()const;
    float Remaining()const;
    void Tick(ARidgeController& PC,float Dt);
    void Key(ARidgeController& PC,FKey Button);
    bool Click(ARidgeController& PC,FVector2D Pixel);
    void Draw(ARidgeHUD& H,ARidgeController& PC);
    void Move(FogOrigin::EBeat Next);
    void Reveal(uint8 Route);
    bool Store(ARidgeController& PC,bool Start);
    void Test(ARidgeController& PC);
};
