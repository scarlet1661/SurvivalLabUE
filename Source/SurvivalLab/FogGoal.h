#pragma once
#include "FogRun.h"
#include "FogCareer.h"

// A tracking key chooses directions. It never signs a contract or takes a parcel.
namespace FogGoal
{
    inline bool Contract(const FFogRound& S)
    {
        return !S.City()&&S.Contract>=0&&S.Contract<Fog::Guilds;
    }
    inline bool Following(const FFogRound& S,int32 Mode)
    {
        if(S.bRouteMuted||S.MarkNode>=0||S.Focus!=Mode||S.City())return false;
        return Mode==6?Contract(S):Mode==7&&!S.Line.bGone;
    }
    inline FString Title(const FFogRound& S)
    {
        if(Following(S,7))return FString(TEXT("复线 · "))+Fog::LineJob(S.Line.Leg).Title;
        if(Following(S,6))return FString(TEXT("委托 · "))+Fog::ContractInfo(S.Contract,S.Chapter).Name;
        return {};
    }
    inline FString Next(const AFogRun& Run)
    {
        const auto& S=Run.R();
        if(Following(S,7))return Run.ParcelBrief();
        if(Following(S,6))return Run.OrderBrief();
        return {};
    }
    inline const TCHAR* Relay(const FFogRound& S)
    {
        if(S.Line.bGone)return TEXT("本局已结束");
        if(S.bPractice)return TEXT("演练不计进度");
        if(!S.Line.bScheduled)return TEXT("本区加单 · 只结酬金");
        if(S.Line.bVerified)return TEXT("核验完成 · 带箱撤离");
        return TEXT("取橙箱 · 到站核验 · 撤离");
    }
}
