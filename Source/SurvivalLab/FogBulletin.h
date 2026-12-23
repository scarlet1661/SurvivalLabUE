#pragma once
#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "FogBulletin.generated.h"

// Local viewing preference, intentionally separate from career and place in cabin.
UCLASS()
class UFogFirstReel : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() bool Watched=false;
};

namespace FogBulletin
{
    struct FLine { float In,Out; const TCHAR* Speaker; const TCHAR* Text; };
    inline constexpr FLine Script[]={
        {0.6f,5.25f,TEXT("Yaoyao"),TEXT("这里是榆灯港。第一艘返航的船，进港了！")},
        {5.4f,9.5f,TEXT("Yaoyao"),TEXT("领航员正把第一盏灯交到船长手里。")},
        {10.0f,12.1f,TEXT("Yaoyao"),TEXT("下一首歌，送给")},
        {13.3f,16.9f,TEXT("Kangkang"),TEXT("直播中断后，总台停止了调度。")},
        {17.4f,22.1f,TEXT("Kangkang"),TEXT("同一艘船，一本登记进港，一本却说还在海上。")},
        {23.1f,27.4f,TEXT("Huihui"),TEXT("汛声社快讯。守灯请求各港停电。")},
        {28.0f,32.8f,TEXT("Huihui"),TEXT("全湾停电，引航失联。各码头自行排班。")},
        {33.6f,37.6f,TEXT("Kangkang"),TEXT("后来，消息只能靠船，一趟趟地带。")}
    };
    inline constexpr float Length=41.f;
    inline constexpr auto Path=TEXT("/Game/Ridge/Watch/S_bulletin.S_bulletin");
}
