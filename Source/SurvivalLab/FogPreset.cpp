#include "FogPreset.h"
#include "RidgeController.h"
#include "FogStyle.h"
#include "FogRecord.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/FileManager.h"

namespace
{
    FString OutfitFile(const ARidgeController& PC,int Index)
    {
        const auto Base=PC.AppearanceFile();
        return Base.IsEmpty()?FString():FPaths::ChangeExtension(Base,FString::Printf(TEXT("set%d.txt"),Index+1));
    }
    int WornKind(const FFogEquipment& Fit,int I)
    {
        return Fit.Rank[I]>0?FogStore::Kind(I,Fit.Rank[I]):0;
    }
    bool SameKit(const FFogEquipment& A,const FFogEquipment& B)
    {
        for(int I=0;I<FogStore::WearSlots;++I)
            if(A.Rank[I]!=B.Rank[I]||!(A.Details[I]==B.Details[I]))return false;
        return A.MainShell==B.MainShell&&A.MainLayers==B.MainLayers&&A.ReserveShell==B.ReserveShell&&
            A.ReserveLayers==B.ReserveLayers&&A.bSecondActive==B.bSecondActive&&A.Packed==B.Packed&&
            A.Pouches==B.Pouches&&A.PocketCells==B.PocketCells&&A.PocketLayers==B.PocketLayers;
    }
}

int FFogPresetPane::FCard::Count()const
{
    int N=0;
    for(const int Item:Items)N+=Item>0;
    return N;
}

bool FFogPresetPane::FCard::Read(const FString& File)
{
    using namespace FogStore;
    *this=FCard{};
    if(File.IsEmpty())return false;
    if(!IFileManager::Get().FileExists(*File))return true;
    FString Data;
    if(IFileManager::Get().FileSize(*File)>512||!FFileHelper::LoadFileToString(Data,*File))return false;
    TArray<FString> Fields;
    Data.TrimStartAndEnd().ParseIntoArray(Fields,TEXT(","),false);
    if(Fields.Num()!=WearSlots+1||Fields[0]!=TEXT("FogSet1"))return false;
    FCard Temp;
    for(int I=0;I<WearSlots;++I)
    {
        const FString& S=Fields[I+1];
        if(S.Len()>5)return false;
        const int K=FCString::Atoi(*S);
        if(S!=FString::FromInt(K)||(K&&(!IsWearable(K)||SlotOf(K)!=FamilySlot(I))))return false;
        Temp.Items[I]=K;
    }
    if(!Temp.Count()||(!Temp.Items[Primary]&&Temp.Items[OtherPrimary]))return false;
    *this=Temp;
    return true;
}

bool FFogPresetPane::FCard::Save(const FString& File)const
{
    if(File.IsEmpty()||!Count())return false;
    FString Data=TEXT("FogSet1");
    for(const int K:Items)Data+=FString::Printf(TEXT(",%d"),K);
    auto& Files=IFileManager::Get();
    if(!Files.MakeDirectory(*FPaths::GetPath(File),true))return false;
    const FString Tmp=File+TEXT(".tmp");
    FCard Check;
    if(FFileHelper::SaveStringToFile(Data,*Tmp,FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM)&&
        Check.Read(Tmp)&&Files.Move(*File,*Tmp,true,false,false,true))return true;
    Files.Delete(*Tmp);
    return false;
}

void FFogPresetPane::Preview(const UFogVoyage& V)
{
    using namespace FogStore;
    Replacing=false;
    Change=Missing=Keep=0;
    for(bool& Value:Short)Value=false;
    Problem.Reset();
    Status.Reset();
    Source=Target=V.Selected;
    Stamp=V.Ledger.Key();
    const FCard& Plan=Cards[Pick];
    if(V.Suspended()||V.bWriteBlocked||Source.Borrowed())
    {
        Problem=Source.Borrowed()?TEXT("归还救济装后再配装"):TEXT("当前无法更换装备");
        return;
    }
    if(!Plan.Count())
    {
        Problem=Damaged[Pick]?TEXT("方案文件异常，重新保存可替换"):TEXT("空方案，可把身上穿戴存到这里");
        return;
    }
    auto Stock=V.Ledger;
    Stock.Unwear();
    for(const auto& T:Source.Packed)
        if(!Stock.Withdraw(T.Kind,T.State)){Problem=TEXT("背包物品有变化，请返回重选");return;}

    // Reserve retained items before selecting any replacements. Two rifle
    // slots may need the very same model, even when both copies look alike.
    for(int I=0;I<WearSlots;++I)
    {
        const int Worn=WornKind(Source,I);
        if(Plan.Items[I]&&Plan.Items[I]!=Worn)continue;
        if(Worn&&!Stock.Withdraw(Worn,Source.Details[I])){Problem=TEXT("当前装备有变化，请返回重选");return;}
        if(Worn)++Keep;
    }
    for(int I=0;I<WearSlots;++I)
    {
        const int K=Plan.Items[I];
        if(!K||WornKind(Source,I)==K)continue;
        FFogSpec Best;
        bool Found=Stock.HasStored(K,Best);
        for(const auto* Shelf:{&Stock.Shelves,&Stock.WaitingDetails})
            for(const auto& T:*Shelf)if(T.Kind==K&&(!Found||T.State.Wear<Best.Wear||
                (T.State.Wear==Best.Wear&&Best.Plain()&&!T.State.Plain())))
            {Best=T.State;Found=true;}
        if(!Found||!Stock.Withdraw(K,Best)){++Missing;Short[I]=true;continue;}
        ++Change;
        Target.Rank[I]=GradeOf(K);
        Target.Details[I]=Best;
        if(I==Primary){Target.MainShell=FFogEquipment::AutoLoad;Target.MainLayers=0;}
        if(I==OtherPrimary){Target.ReserveShell=FFogEquipment::AutoLoad;Target.ReserveLayers=0;}
        if(I==Rig)Target.PocketCells.Reset();
    }
    if(Missing)Problem=FString::Printf(TEXT("还缺 %d 件，整套暂不更换"),Missing);
    else if(!Change)Problem=TEXT("当前穿戴已符合方案");
    else if(!Target.CanWearRig(Target.Rank[Rig]))Problem=TEXT("目标胸挂装不下快取物品，请先腾出空间");
    else
    {
        FFogLedger Trial;
        const bool Fits=V.PlanFit(Target,Trial,Problem);
        if(!V.Ledger.Returns)Trial=V.Ledger;
        if((!Fits||(!V.Ledger.Returns&&!Trial.Dress(Target)))&&Problem.IsEmpty())
            Problem=TEXT("物品已占用，请重新配装");
    }
}

void FFogPresetPane::Enter(ARidgeController& PC)
{
    for(int I=0;I<3;++I)Damaged[I]=!Cards[I].Read(OutfitFile(PC,I));
    HasUndo=false;
    Open=true;
    Preview(*PC.Voyage());
}

bool FFogPresetPane::Handle(ARidgeController& PC,FKey K)
{
    auto& V=*PC.Voyage();
    if(K==EKeys::G)
    {
        if(Open){Open=false;Replacing=false;}
        else Enter(PC);
        return true;
    }
    if(!Open)return false;
    if(K==EKeys::Escape&&Replacing){Replacing=false;Status.Reset();return true;}
    if(K==EKeys::Escape||K==EKeys::R||K==EKeys::Tab||K==EKeys::E||K==EKeys::B||K==EKeys::P)return false;
    if(V.Suspended()||V.bWriteBlocked||V.Selected.Borrowed())
    {HasUndo=false;Preview(V);return true;}
    if(Stamp!=V.Ledger.Key()||!SameKit(Source,V.Selected))
    {
        HasUndo=false;
        Preview(V);
        if(CanApply())Status=TEXT("库存或穿戴有变化，请重新确认");
        return true;
    }
    if(K==EKeys::One||K==EKeys::Two||K==EKeys::Three||K==EKeys::Left||K==EKeys::Right)
    {
        Pick=K==EKeys::One?0:K==EKeys::Two?1:K==EKeys::Three?2:(Pick+(K==EKeys::Right?1:2))%3;
        Preview(V);
    }
    else if(K==EKeys::V)
    {
        FCard Desired;
        for(int I=0;I<FogStore::WearSlots;++I)Desired.Items[I]=WornKind(Source,I);
        if(!Desired.Count()){Status=TEXT("先在配装页穿戴装备");return true;}
        if(Desired.Items[FogStore::OtherPrimary]&&!Desired.Items[FogStore::Primary])
        {Status=TEXT("请先选择手持武器");return true;}
        if(!Replacing&&(Cards[Pick].Count()||Damaged[Pick]))
        {Replacing=true;Status=TEXT("再按 V 覆盖  ·  Esc 取消");return true;}
        Replacing=false;
        if(!Desired.Save(OutfitFile(PC,Pick))){Status=TEXT("方案保存失败，原方案未变");return true;}
        Cards[Pick]=Desired;
        Damaged[Pick]=false;
        Preview(V);
        Status=FString::Printf(TEXT("已保存方案 %02d  ·  %d 件"),Pick+1,Desired.Count());
    }
    else if(!Replacing&&(K==EKeys::Enter||(K==EKeys::BackSpace&&HasUndo)))
    {
        const bool Restore=K==EKeys::BackSpace;
        if(!Restore&&!CanApply())return true;
        const auto Before=Source;
        if(!V.SetFit(Restore?Undo:Target)){Status=V.Report.IsEmpty()?TEXT("未能更换，原配装已保留"):V.Report;return true;}
        HasUndo=!Restore;
        if(HasUndo)Undo=Before;
        V.Report.Reset();
        Preview(V);
        Status=Restore?TEXT("已恢复原配装"):TEXT("已应用  ·  Esc 返回出发");
    }
    return true;
}

void FFogPresetPane::Draw(ARidgeHUD& H,float X,float Y)const
{
    using namespace FogStore;
    using namespace FogStyle;
    const auto& Plan=Cards[Pick];
    const float T=Y+165,B=X+296;
    H.Type(TEXT("配装方案"),X+9,Y+118,193,34,Ivory,Heavy);
    H.Type(TEXT("按款式换装  ·  配件随实物，未指定的栏位不动"),X+214,Y+120,580,18,Paper);
    H.Box(X+882,Y+96,228,42,TEXT("G  携行组件"),EKeys::G);
    H.Box(X+1120,Y+96,176,42,Replacing?TEXT("Esc  取消"):TEXT("Esc  返回"),EKeys::Escape);
    const FKey CardKeys[]={EKeys::One,EKeys::Two,EKeys::Three};
    for(int I=0;I<3;++I)
    {
        const auto& Card=Cards[I];
        const float A=T+I*107;
        const bool On=I==Pick;
        const int Count=Card.Count();
        const auto Tone=On?Brass:H.Over(X,A,278,98)?SeaGlass:Ash;
        H.Wash(X,A,278,98,On?SelectedInk:SeaInk,Shade);
        H.Panel(X,A,3,98,Tone);
        H.KeyTag(X+17,A+30,27,FString::FromInt(I+1),On);
        H.Type(FString::Printf(TEXT("方案 %02d"),I+1),X+58,A+31,115,21,On?Brass:Ivory,Heavy);
        H.Type(Count?FString::Printf(TEXT("%d 件"),Count):Damaged[I]?TEXT("读取失败"):TEXT(""),X+174,A+31,84,16,Damaged[I]?Warm:Paper,Heavy,1);
        const int First=Card.Items[Primary]?Card.Items[Primary]:Card.Items[Vest]?Card.Items[Vest]:Card.Items[Pack];
        H.Type(First?Label(First):Count?TEXT("个人穿戴"):TEXT("未保存"),X+19,A+69,230,17,Count?Paper:Ash);
        H.Buttons.Add({{X,A},{278,98},CardKeys[I]});
    }
    H.Plate(X,T+330,278,174,Shade);
    H.Type(TEXT("换装规则"),X+19,T+360,235,17,SeaGlass,Heavy);
    H.Type(TEXT("同款留用  ·  缺件不换"),X+19,T+399,241,17,Paper);
    H.Type(TEXT("从柜中优先选耐久高的"),X+19,T+436,241,17,Paper);
    H.Type(TEXT("快取和包内物资保留"),X+19,T+473,241,17,Paper);
    H.Panel(B,T,1000,504,Shade);
    H.Panel(B,T,1000,51,SelectedInk);
    H.Type(TEXT("栏位"),B+20,T+25,125,17,Ash,Heavy);
    H.Type(TEXT("当前穿戴"),B+157,T+25,170,17,Paper,Heavy);
    H.Type(TEXT("应用后"),B+453,T+25,166,17,Ivory,Heavy);
    H.Type(TEXT("原件去向"),B+759,T+25,126,17,Paper,Heavy);
    H.Type(TEXT("状态"),B+910,T+25,75,17,Paper,Heavy);
    constexpr int Order[]={Primary,OtherPrimary,SideSlot,Helmet,Mask,Headset,Vest,Rig,Pack,Safe};
    static_assert(UE_ARRAY_COUNT(Order)==WearSlots);
    auto Piece=[](const FFogEquipment& Fit,int Slot)
    {
        const int K=WornKind(Fit,Slot);
        if(!K)return FString(Fit.Rank[Slot]<0?TEXT("救济装"):TEXT("—"));
        const int Max=Endurance(K);
        FString What=Max>0?FString::Printf(TEXT("%s   %d/%d"),*Label(K),Max-Fit.Details[Slot].Wear,Max):Label(K);
        const auto& Spec=Fit.Details[Slot];
        if(Slot==Vest&&Spec.Loaded())
            What+=Spec.Front.Rank&&Spec.Back.Rank?TEXT(" · 双板"):Spec.Front.Rank?TEXT(" · 前板"):TEXT(" · 后板");
        return What;
    };
    for(int Row=0;Row<WearSlots;++Row)
    {
        const int I=Order[Row];
        const float A=T+52+Row*45,M=A+22;
        const bool Miss=Short[I],SwapPiece=Target.Rank[I]!=Source.Rank[I];
        const int Old=WornKind(Source,I),Wanted=Plan.Items[I];
        const auto Tone=Miss?Warm:SwapPiece?Moss:Ash;
        if(Miss||SwapPiece)H.Panel(B,A,1000,44,Opacity(Tone,.095f));
        H.Panel(B+13,A+44,973,1,Rule);
        if(Miss||SwapPiece)H.Panel(B,A+4,3,36,Tone);
        H.Type(I==OtherPrimary?TEXT("备用主武器"):I==Primary?TEXT("手持主武器"):Name(I),B+20,M,128,17,Paper,Heavy);
        H.Type(Piece(Source,I),B+157,M,237,17,Old?Paper:Ash);
        if(Miss||SwapPiece)H.Type(TEXT("→"),B+398,M,35,20,Tone,Heavy);
        if(Wanted)
        {
            const auto& Spec=Target.Details[I];
            const int ModelId=Miss?Model(Wanted):OutfitModel(FamilySlot(I),GradeOf(Wanted),Spec.Mod,Spec.Sight);
            H.Model(ModelId,B+443,A+2,40,Miss||FamilySlot(I)!=Primary?INDEX_NONE:Target.Attached(I));
        }
        H.Type(Miss?Label(Wanted):SwapPiece?Piece(Target,I):Old?TEXT("沿用"):TEXT("—"),
            B+490,M,252,17,Miss?Warm:SwapPiece?Ivory:Ash,Heavy);
        const int Other=I==Primary?OtherPrimary:Primary;
        const bool Moved=SwapPiece&&Old&&FamilySlot(I)==Primary&&WornKind(Target,Other)==Old&&
            WornKind(Source,Other)!=Old&&Target.Details[Other]==Source.Details[I];
        const bool ReturnMag=FamilySlot(I)==Primary&&Source.Attached(I)>=0;
        const TCHAR* Return=Moved?(ReturnMag&&Source.Details[I].Seated<0?TEXT("移槽 · 弹匣另存"):TEXT("移至另一槽")):
            ReturnMag?TEXT("枪和弹匣回柜"):TEXT("回储物柜");
        H.Type(Old?(SwapPiece?Return:TEXT("留在原位")):TEXT("—"),B+759,M,145,16,Old?Paper:Ash);
        H.Type(Miss?TEXT("缺少"):SwapPiece?TEXT("能换"):Old?TEXT("保留"):TEXT("—"),B+910,M,75,18,Tone,Heavy);
    }
    H.Box(X,T+526,278,52,Replacing?TEXT("V  确认覆盖"):TEXT("V  保存当前穿戴"),EKeys::V,Replacing);
    if(Plan.Count()&&(Keep||Change||Missing))
        H.Type(FString::Printf(TEXT("能换 %d     缺少 %d     保留 %d"),Change,Missing,Keep),B+8,T+538,454,17,Missing?Warm:SeaGlass,Heavy);
    H.Type(!Status.IsEmpty()?Status:!Problem.IsEmpty()?Problem:TEXT("替换前请核对去向"),B+8,T+567,458,18,
        Replacing||Missing||(!Problem.IsEmpty()&&Change)?Warm:Ivory,Heavy);
    if(!Replacing&&HasUndo)H.Box(B+492,T+526,212,52,TEXT("退格  换回原装"),EKeys::BackSpace);
    if(!Replacing&&CanApply())H.ActionButton(B+719,T+526,281,52,TEXT("Enter  应用方案"),EKeys::Enter);
    else if(!Replacing)H.Box(B+719,T+526,281,52,Missing?TEXT("Tab  查看储物柜"):TEXT("E  调整配装"),Missing?EKeys::Tab:EKeys::E);
}
