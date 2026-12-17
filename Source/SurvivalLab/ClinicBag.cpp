#include "ClinicBag.h"

FIntPoint FClinicStack::Span(const FClinicTuning& Rules)const
{
    if(!Rules.Remedies.IsValidIndex(Kind))return {0,0};
    const auto& Row=Rules.Remedies[Kind];
    return bTurn?FIntPoint(Row.CellsY,Row.CellsX):FIntPoint(Row.CellsX,Row.CellsY);
}

void FClinicBag::Reset(const FClinicTuning& Rules)
{
    const int NewStart=NextSerial;
    *this=FClinicBag();
    NextSerial=NewStart;
    OnShelf.Init(1,Rules.Remedies.Num());
    Profiles=Rules.Profiles;
    for(const auto& Profile:Profiles)Loaded.Add(Profile.Capacity);
}

FIntPoint FClinicBag::Size(int CaseId)const
{
    if(CaseId==0)return {4,1};
    if(CaseId==1&&Pack>0)return {6,4+Pack};
    if(CaseId==2&&Rig>0)return {4,1+Rig};
    if(CaseId==3&&CaseGrade>0)return {2,2};
    return {0,0};
}

int FClinicBag::At(const FClinicTuning& Rules,int CaseId,int Cell,int Ignore)const
{
    const auto S=Size(CaseId);
    if(Cell<0||Cell>=S.X*S.Y)return INDEX_NONE;
    for(const FClinicStack& Stack:Items)
    {
        if(Stack.CaseId!=CaseId||Stack.Serial==Ignore)continue;
        const auto D=Stack.Span(Rules);
        const int X=Cell%S.X-Stack.Cell%S.X,Y=Cell/S.X-Stack.Cell/S.X;
        if(X>=0&&X<D.X&&Y>=0&&Y<D.Y)return Stack.Serial;
    }
    return 0;
}

bool FClinicBag::Fits(const FClinicTuning& Rules,const FClinicStack& Stack,int Ignore)const
{
    const auto S=Size(Stack.CaseId),D=Stack.Span(Rules);
    if(Stack.Cell<0||Stack.Cell>=S.X*S.Y||D.X<=0||D.Y<=0||
        Stack.Cell%S.X+D.X>S.X||Stack.Cell/S.X+D.Y>S.Y)return false;
    for(int Y=0;Y<D.Y;++Y)for(int X=0;X<D.X;++X)
        if(At(Rules,Stack.CaseId,Stack.Cell+Y*S.X+X,Ignore)!=0)return false;
    return true;
}

bool FClinicBag::Resize(const FClinicTuning& Rules,int CaseId,int Grade)
{
    if(CaseId<1||CaseId>3||Grade<0||Grade>(CaseId==3?1:3))return false;
    int& Level=CaseId==1?Pack:CaseId==2?Rig:CaseGrade;
    const int Old=Level;
    Level=Grade;
    for(const auto& Stack:Items)
        if(Stack.CaseId==CaseId&&!Fits(Rules,Stack,Stack.Serial)){Level=Old;return false;}
    return true;
}

int FClinicBag::Grams(const FClinicTuning& Rules)const
{
    int Sum=0;
    for(const auto& Stack:Items)Sum+=Rules.Remedies[Stack.Kind].Grams*Stack.Count;
    return Sum;
}

const FClinicStack* FClinicBag::Find(int Serial)const
{
    return Items.FindByPredicate([Serial](const FClinicStack& Stack){return Stack.Serial==Serial;});
}
FClinicStack* FClinicBag::Find(int Serial)
{
    return Items.FindByPredicate([Serial](const FClinicStack& Stack){return Stack.Serial==Serial;});
}

int FClinicBag::AutoCell(const FClinicTuning& Rules,const FClinicStack& Stack,int CaseId,int Ignore)const
{
    const auto S=Size(CaseId);
    auto Trial=Stack;
    Trial.CaseId=CaseId;
    for(int Cell=0;Cell<S.X*S.Y;++Cell)
    {
        Trial.Cell=Cell;
        if(Fits(Rules,Trial,Ignore))return Cell;
    }
    return INDEX_NONE;
}

bool FClinicBag::Collect(const FClinicTuning& Rules,int Kind,bool Extra)
{
    if(!OnShelf.IsValidIndex(Kind)||(!Extra&&!OnShelf[Kind]))return false;
    for(auto& Stack:Items)
    {
        if(Stack.bReserved||Stack.Count>=4||Stack.Kind!=Kind)continue;
        ++Stack.Count;if(!Extra)--OnShelf[Kind];return true;
    }
    FClinicStack Stack;
    Stack.Kind=Kind;Stack.Count=1;
    for(int CaseId:{1,2,0,3})for(bool Turn:{false,true})
    {
        Stack.CaseId=CaseId;Stack.bTurn=Turn;
        Stack.Cell=AutoCell(Rules,Stack,CaseId);
        if(Stack.Cell<0)continue;
        Stack.Serial=NextSerial++;
        Items.Add(Stack);
        if(!Extra)--OnShelf[Kind];
        return true;
    }
    return false;
}

bool FClinicBag::Place(const FClinicTuning& Rules,int Serial,int CaseId,int Cell,bool Turn,bool Split)
{
    FClinicStack* Src=Find(Serial);
    if(!Src||Src->bReserved||(Split&&Src->Count<2))return false;
    const int Other=At(Rules,CaseId,Cell,Split?0:Serial);
    if(Other<0||Other==Serial)return false;
    const int N=Split?Src->Count/2:Src->Count;
    if(Other>0)
    {
        FClinicStack* Dst=Find(Other);
        if(!Dst||Dst->Kind!=Src->Kind||Dst->bReserved||Dst->Count>=4)return false;
        const int Added=FMath::Min(N,4-Dst->Count);
        Dst->Count+=Added;Src->Count-=Added;
        if(!Src->Count)Items.RemoveAll([Serial](const FClinicStack& It){return It.Serial==Serial;});
        return true;
    }
    auto Trial=*Src;
    Trial.CaseId=CaseId;Trial.Cell=Cell;Trial.bTurn=Turn;
    if(!Fits(Rules,Trial,Split?0:Serial))return false;
    if(!Split)*Src=Trial;
    else
    {
        Src->Count-=N;
        Trial.Serial=NextSerial++;Trial.Count=N;
        Items.Add(Trial);
    }
    return true;
}

bool FClinicBag::Transfer(const FClinicTuning& Rules,int Serial,bool Split)
{
    const auto* Src=Find(Serial);
    if(!Src||Src->bReserved||(Split&&Src->Count<2))return false;
    if(!Split)
        for(const auto& Dst:Items)
            if(!Dst.bReserved&&Dst.CaseId!=Src->CaseId&&Dst.Kind==Src->Kind&&Dst.Count<4)
                return Place(Rules,Serial,Dst.CaseId,Dst.Cell,Src->bTurn);
    auto Trial=*Src;
    for(int CaseId:{Split?Src->CaseId:-1,1,2,0,3})
    {
        if(CaseId<0||(!Split&&CaseId==Src->CaseId))continue;
        for(bool Turn:{Src->bTurn,!Src->bTurn})
        {
            Trial.bTurn=Turn;
            const int Cell=AutoCell(Rules,Trial,CaseId);
            if(Cell>=0)return Place(Rules,Serial,CaseId,Cell,Turn,Split);
        }
    }
    return false;
}

bool FClinicBag::Release(int Serial,bool Consume)
{
    auto* It=Find(Serial);
    if(!It||!It->bReserved)return false;
    It->bReserved=false;
    if(Consume&&--It->Count==0)return Discard(Serial);
    return true;
}

bool FClinicBag::Discard(int Serial)
{
    return Items.RemoveAll([Serial](const FClinicStack& S){return !S.bReserved&&S.Serial==Serial;})==1;
}

bool FClinicBag::EquipPlate(int Grade)
{
    if(Grade<0||Grade>2||Grade==Plate)return false;
    Plate=Grade;
    Front=Rear=Grade==2?120:Grade==1?80:0;
    return true;
}

int FClinicBag::Absorb(int Damage,bool Back)
{
    if(Plate<=0||Damage<=0)return 0;
    int& Remaining=Back?Rear:Front;
    const int Saved=FMath::Min(Remaining,FMath::CeilToInt((Plate==2?.7:.45)*Damage));
    Remaining-=Saved;
    return Saved;
}
