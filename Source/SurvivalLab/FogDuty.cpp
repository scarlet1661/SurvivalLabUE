#include "FogDuty.h"
#include "FogOrigin.h"
#include "FogRecord.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"

const TCHAR* FogDuty::Greeting(uint8 Arrival)
{
    if(Arrival==FogOrigin::Leaver)return TEXT("孩子，把工牌翻过来吧。这里用不上它。");
    if(Arrival==FogOrigin::Office)return TEXT("先把杯子放稳。你要是累了，剩下的我念给你听。");
    return TEXT("调令我看过了。今天咱俩搭班，你来念，我替你记。");
}

FString FogDuty::FSlip::Caption()const
{
    static const TCHAR* Places[]={TEXT("十七码头"),TEXT("北调度"),TEXT("东泵房"),TEXT("救济站")};
    return FString::Printf(TEXT("%s     %03d 号     %02d:%02d"),Places[Post],Number,Minute/60,Minute%60);
}

bool FFogDuty::Empty()const
{
    return !Met()&&!Arrival&&!Way&&!Checked&&LastReturn==-1&&LostAt==-1&&!bWarrant;
}
bool FFogDuty::Valid(int32 Returns)const
{
    if(Empty())return true;
    if(!Met()||Arrival<1||Arrival>FogOrigin::Office||Way>FogDuty::Buried||Returns<0||Returns>10000000)return false;
    if(Checked<0||Checked>Returns+1||LastReturn>Returns||
        (Checked?LastReturn<Checked-1:LastReturn!=-1))return false;
    if(Way&&!Checked)return false;
    if(Way&&bWarrant)return false;
    return Way==FogDuty::Buried?LostAt>=1&&LostAt<=Checked:LostAt==-1;
}
FString FFogDuty::Digest()const
{
    return FString::Printf(TEXT("|duty/%s/%d/%d/%d/%d/%d/%d"),*Member.ToString(EGuidFormats::Digits),Arrival,
        Way,Checked,LastReturn,LostAt,int(bWarrant));
}
FogDuty::FSlip FFogDuty::Original()const
{
    const uint32 Seed=Member.D+uint32(Checked)*73u;
    return {int(Seed%4),int(Seed%891)+101,17*60+int(Seed%24)+20};
}
FogDuty::FSlip FFogDuty::Copy(int Row)const
{
    auto Slip=Original();
    const int Chosen=int((Member.A+uint32(Checked))%3);
    if(Row==Chosen)return Slip;
    if(Row==(Chosen+1)%3)Slip.Minute+=3;
    else if(Checked%2)Slip.Post=(Slip.Post+1)%4;
    else ++Slip.Number;
    return Slip;
}
bool FFogDuty::Decide(uint8 Choice)
{
    if(!CanChoose()||(Choice!=FogDuty::Declared&&Choice!=FogDuty::Buried))return false;
    Way=Choice;bWarrant=false;
    if(Way==FogDuty::Buried)LostAt=Checked;
    return true;
}

bool UFogVoyage::VisitLeader(const UFogOrigin* Member,int Revision,FogDuty::EAction Action,int Value)
{
    using namespace FogDuty;
    Load();
    if(!CanEditWatch()||bPractice||!Member||!Member->Signed())
    {Report=TEXT("请在正式行动结束后用本人呼号联络。");return false;}
    const auto& B=Ledger.Duty;
    if(Revision!=Ledger.Revision||(B.Met()&&(Member->Identity!=B.Member||Member->Path!=B.Arrival)))
    {Report=TEXT("值班记录已变，请重新核对。");return false;}
    auto Next=Ledger;
    auto& D=Next.Duty;
    FString Note;
    if(Action==Meet&&!B.Met())
    {
        D.Member=Member->Identity;D.Arrival=Member->Path;
        Note=TEXT("班长搬来一把椅子，在你面前摆开了三张船票。");
    }
    else if(Action==Compare&&B.CanCheck(Ledger.Returns))
    {
        if(Value<0||Value>2||!B.Copy(Value).Matches(B.Original()))
        {Report=TEXT("两联对不上。再看看站名、票号和报站时间。");return false;}
        D.LastReturn=Ledger.Returns;++D.Checked;
        if(D.Checked==1)
        {
            Next.Cabin.Fed=1;
            Note=TEXT("回执合上了。班长把他的饭盒推过来。下次出发补满食水。");
        }
        else if(!B.Cleared()&&D.Cleared())Note=D.ExtraKit()?TEXT("调查权限已开。正式出击多领一份急救包。"):
            TEXT("调查权限已恢复。除名决定和空运限制仍然有效。");
        else Note=TEXT("又找回了一份回执。下一趟回来，再一起核。");
    }
    else if(Action==FogDuty::Choose&&Value>=Declared&&Value<=Buried&&D.Decide(uint8(Value)))
    {
        Note=D.Way==Declared?TEXT("已交回凭据，班长的联络还在。"):TEXT("班长把你救了上来。调查队已除名，你仍能替失联班员核对回执。");
    }
    else if(Action==IssuePass)
    {
        if(!FFogTransfer::Issue(Next,Note)){Report=Note;return false;}
    }
    else {Report=TEXT("这项手续目前不能办理。");return false;}
    if(!Commit(MoveTemp(Next)))return false;
    Report=Note;
    return true;
}

bool ARidgeController::DutyKey(FKey K)
{
    using namespace FogDuty;
    auto* V=Voyage();
    const auto& L=V->Ledger;
    auto& P=DutyPage;
    auto Show=[&](uint8 Screen){P={Screen,-1,L.Revision};V->Report.Reset();};
    if(K==EKeys::Escape||K==EKeys::BackSpace||K==EKeys::G)
    {
        Show(P.Screen==CheckPlan?Plans:P.Screen==Duty?Closed:Duty);return true;
    }
    if(!PersonalStory||!PersonalStory->Signed()||V->bPractice||!V->CanEditWatch()||
        (L.Duty.Met()&&(L.Duty.Member!=PersonalStory->Identity||L.Duty.Arrival!=PersonalStory->Path)))return true;
    const auto& D=L.Duty;
    auto Visit=[&](EAction Action,int Row=-1)
    {
        if(V->VisitLeader(PersonalStory,P.Revision,Action,Row))
        {
            P={Duty,-1,L.Revision};
            if(Runner())Runner()->Cue(TEXT("paper"),.16f);
        }
    };
    if(P.Revision!=L.Revision)
    {
        Show(Duty);V->Report=TEXT("档案已更新，原选择已清除。");return true;
    }
    if(P.Screen==Duty)
    {
        if(K==EKeys::Enter)
        {
            if(!D.Met())Visit(Meet);
            else if(D.CanCheck(L.Returns))Show(Match);
        }
        if(K==EKeys::T&&D.Met())Show(Plans);
        if(K==EKeys::B&&D.Met()&&V->CanBorrow()&&!V->Selected.Borrowed()&&
            V->CanEditWatch()&&!V->bPractice&&V->Selected.Empty())
        {
            if(V->Borrow())P.Revision=V->Ledger.Revision;
        }
    }
    else if(P.Screen==Match)
    {
        if(K==EKeys::One||K==EKeys::Two||K==EKeys::Three)
        {
            V->Report.Reset();P.Row=K==EKeys::One?0:K==EKeys::Two?1:2;
        }
        if(K==EKeys::Enter&&P.Row>=0)Visit(Compare,P.Row);
    }
    else if(P.Screen==Plans&&D.Way&&K==EKeys::Enter&&!L.Transfer.Issued())Visit(IssuePass);
    else if(P.Screen==Plans&&D.CanChoose())
    {
        if(K==EKeys::One||K==EKeys::Two){Show(CheckPlan);P.Row=K==EKeys::One?Declared:Buried;}
    }
    else if(P.Screen==CheckPlan&&K==EKeys::Enter)Visit(Choose,P.Row);
    return true;
}
