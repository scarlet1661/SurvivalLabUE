#pragma once
#include "FogRecord.h"

namespace FogWatch
{
    // Authoring coordinates in cm, X east, -Y north. Tools/watch_mesh.py also
    // reads these labels when building the six raised-letter station signs.
    struct FStop
    {
        const TCHAR* Title;
        const TCHAR* Id;
        FVector Drop,Board;
        int32 Yaw;
    };
    inline const FStop& Stop(int MapId,int Pad)
    {
        static const FStop Stops[]={
            {TEXT("中庭东侧"),TEXT("N1"),{800,1380,0},{611,977,258},-90},
            {TEXT("北调度"),TEXT("N2"),{3000,-1530,0},{2980,-1879,263},-90},
            {TEXT("中庭西侧"),TEXT("N3"),{-3000,1390,0},{-2980,1879,263},90},
            {TEXT("闸心"),TEXT("E1"),{-2410,810,0},{-2340,584,276},-90},
            {TEXT("北水塔东侧"),TEXT("E2"),{2480,-2349,0},{2181,-2650,267},180},
            {TEXT("北水塔西侧"),TEXT("E3"),{572,-1510,0},{881,-1120,260},0}
        };
        check(MapId>=0&&MapId<=1&&Pad>=0&&Pad<3);
        return Stops[MapId*3+Pad];
    }
    inline const FStop& Current(const FFogRound& S){return Stop(S.MapId,(S.SupplySite+S.SupplyWave)%3);}
    inline bool Early(const FFogRound& S){return S.Watch.bPreviewed&&S.SupplyWave==0&&!S.bAnnounced;}
    struct FDesk
    {
        int32 Node;
        const TCHAR* Name;
        const TCHAR* Label;
        const TCHAR* Action;
        const TCHAR* Recording;
        FVector Mount;
        int32 Yaw;
        FVector Front()const{return FVector(0,Yaw==90?-1:1,0);}
        FVector Point()const{return Mount+Front()*48.;}
        FVector Dial()const{return Mount+Front()*36.+FVector(0,0,Yaw==90?126:120);}
        FVector Approach()const{return Mount+Front()*110.;}
    };
    inline const FDesk& Desk(int MapId)
    {
        static const FDesk Desks[]={
            {52,TEXT("北调度录音机"),TEXT("北调度"),TEXT("抄录频段"),TEXT("十七码头呼叫北调度。有人接班吗？"),{-2344,-2755,0},-90},
            {53,TEXT("东泵房回执板"),TEXT("东泵房"),TEXT("拓印回执"),TEXT("您先吃饭，我来……"),{3932,-809,0},90}
        };
        return Desks[MapId==1?1:0];
    }
    inline const TCHAR* Note(int MapId){return MapId==1?TEXT("交班回执"):TEXT("十七码头频段");}
    inline bool CanMark(const FFogRound& S,const FFogLedger& L)
    {
        return S.Watch.bCalled&&!S.Watch.bCopied&&!L.HasNote(Site(S.MapId));
    }
    inline FString Forecast(const FFogRound& S)
    {
        return FString(TEXT("首批货    /    "))+Stop(S.MapId,S.SupplySite).Title;
    }
    constexpr float PreviewSeconds=3.4f,CallSeconds=5.6f;
    inline const TCHAR* const Playback[]={
        TEXT("十七码头。十七点四十。有人接班吗？"),
        TEXT("您先吃饭。我来报下一班。"),
        TEXT("等一下。她是今天才接的班。那昨天这张，谁签的？")
    };
    inline const TCHAR* const Speakers[]={TEXT("老调度员"),TEXT("陌生的女声"),TEXT("班长")};
}
