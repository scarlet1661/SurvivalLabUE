#include "FogMarkers.h"
#include "FogAmounts.h"
#include "FogOrigin.h"
#include "RidgeCharacter.h"
#include "FogCareer.h"
#include "FogRun.h"
#include "RidgeSession.h"

void ARidgeHUD::Outfit(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();
    auto* Run=PC->Fog();
    auto* Player=Run?&Run->Player():nullptr;
    const auto* Bag=Run?PC->Runner()->Pack():nullptr;
    const auto& S=Run?Player->Worn:V->Selected;
    const bool Stock=PC->Page==EFogPage::Warehouse;
    const int ShelfId=Stock&&V->Ledger.Shelves.IsValidIndex(PC->Choice)?V->Ledger.Shelves[PC->Choice].Kind:INDEX_NONE;
    const int I=Stock?(FogStore::IsWearable(ShelfId)?FogStore::SlotOf(ShelfId):0):PC->Choice==FogStore::SideSlot?FogStore::SideSlot:FMath::Clamp(PC->Choice,0,FogStore::Slots-1);
    const int Edit=I==FogStore::Primary&&PC->bEditOther?FogStore::OtherPrimary:I;
    const int Rank=S.Rank[Edit];
    if(PC->bInspectFit&&!PC->HasFitDetail())PC->bInspectFit=false;
    const float X=Width*.5f-648,Y=(Height-768)*.5f;
    const float CX=X+(Run?648:545),R=Run?CX+395:X+936,L=Run?252:224;
    const auto Slate=Shade,Mint=SeaGlass,Honey=Brass;
    // One continuous paper layer replaces the screen-wide field of tiny
    // rectangles. The torso stays against a brighter field than the shelves.
    Panel(0,0,Width,Height,FogBlack);
    const float TableRight=R-14;
    const float TableLeft=X+L+13;
    const float TableW=TableRight-TableLeft;
    Wash(TableLeft,69,TableW,Height-69,SeaInk,Carbon,true);
    ChartPrint(TableLeft,69,TableW,Height-69,.61f,.5f,.17f);
    Wash(TableLeft,69,TableW,Height-69,Opacity(SeaInk,.58f),Opacity(Carbon,.78f),true);
    Wash(TableLeft,69,TableW*.47f,Height-69,Opacity(Carbon,.79f),Ghost);
    Wash(TableRight-TableW*.45f,69,TableW*.45f,Height-69,Ghost,Opacity(Carbon,.88f));
    Wash(0,69,TableLeft,Height-69,Shade,Carbon);
    Wash(TableRight,69,Width-TableRight,Height-69,Carbon,Shade);
    Panel(TableLeft,74,1,Height-74,Opacity(Rule,.77f));
    Panel(TableRight,74,1,Height-74,Opacity(Rule,.77f));
    Wash(0,Y+645,Width,Height-Y-645,Ghost,FogBlack,true);
    if(!Run)NavBar(PC,X,0,1296);
    else
    {
        Wash(0,0,Width,69,SeaInk,Carbon);
        ChartPrint(0,0,Width,68,.42f,.32f);
        Panel(0,68,Width,1,Rule);
        Glyph(Icon::Layers,X,19,30,Warm);
        Type(TEXT("随身装备"),X+44,34,152,24,Ivory,Heavy);
        Type(TEXT("行动中"),CX-95,34,190,16,Ash,Body,.5f);
        Type(UFogOrigin::Badge(*PC,PC->Runner()->IsSilver()?TEXT("SILVER H"):TEXT("06    /    行动员")),R,34,L,18,Paper,Heavy,1);
    }
    if(PC->bFitDrag&&CursorPos.X>=0&&CursorPos.Y>=0)PC->MoveFitDrag(CursorPos);

    // The body is rendered directly from the worn skeletal meshes.
    const float D=630,CY=Y+375;
    FVector2D Pin[FogStore::WearSlots]{};
    if(!PC->bInspectFit)
    {
        for(int J=0;J<21;++J)
        {
            const float K=J/21.f;
            const float W=162*FMath::Sqrt(1.f-K*K);
            Panel(CX-W*.5f,Y+661-J*.56f,W,1.12f,Opacity(Dark,.46f*(1-K)));
            Panel(CX-W*.5f,Y+661+J*.56f,W,1.12f,Opacity(Dark,.46f*(1-K)));
        }
    }
    OutfitSubject(PC,CX,CY,D,Pin);
    Pin[FogStore::SideSlot]=S.Rank[FogStore::SideSlot]?SidePin:FVector2D::ZeroVector;
    const bool Rear=FMath::Abs(FRotator::NormalizeAxis(PC->FitYaw+19.f))>90;
    if(PC->bInspectFit)
    {
        // Feather the crop into the work surface rather than cutting the shoulders off.
        const FLinearColor Base(.005f,.011f,.014f);
        Wash(CX-D*.36f-1,CY+D*.5f-49,D*.72f+2,50,Ghost,Base,true);
        Wash(CX-D*.36f-1,CY-D*.5f-1,D*.72f+2,39,SeaInk,Ghost,true);
    }
    Buttons.Add({{CX-227.,Y+75.},{454,596},EKeys::F12});
    struct Site{int Slot;float X,Y;Icon Mark;};
    Site Slots[]={
        {4,-184,151,Icon::Shield},{5,187,160,Icon::Radio},
        {6,-284,273,Icon::Person},{1,303,280,Icon::Bag},
        {2,-293,395,Icon::Layers},{0,293,435,Icon::Target},
        {3,-268,517,Icon::Grid},{7,246,609,Icon::BoxLock},
        {FogStore::SideSlot,-209,642,Icon::Target}
    };
    if(!Run)for(auto& Site:Slots)
        if(Site.X<0)Site.X=FMath::Max(-237.f,Site.X);
    TArray<int,TInlineAllocator<UE_ARRAY_COUNT(Slots)>> Shown;
    if(!PC->bInspectFit)
    {
        for(const auto& At:Slots)if(At.Slot!=FogStore::SideSlot||Pin[At.Slot]!=FVector2D::ZeroVector)Shown.Add(At.Slot);
        FogMarks::Separate(Pin,Shown,{CX-150,Y+98},{CX+161,Y+651});
    }
    int Hovered=INDEX_NONE;
    if(!PC->bFitDrag)
    {
        for(const auto& At:Slots)
        {
            if(At.Slot==FogStore::Primary)continue;
            if(Over(CX+At.X-57,Y+At.Y-70,114,122)||
                ((!PC->bInspectFit||At.Slot==I)&&Pin[At.Slot]!=FVector2D::ZeroVector&&
                 Over(Pin[At.Slot].X-11,Pin[At.Slot].Y-11,22,22)))Hovered=At.Slot;
        }
        for(int Card=0;Card<2;++Card)
            if(Over(CX+188,Y+349+Card*96,186,90))Hovered=S.PrimaryAt(Card);
        if(!PC->bInspectFit&&Over(Pin[0].X-11,Pin[0].Y-11,22,22))Hovered=FogStore::Primary;
    }
    const int Strong=Stock&&!FogStore::IsWearable(ShelfId)?INDEX_NONE:Edit;
    FogMarks::FLeaders Links;
    // Node centres and the individual equipment cards are both interactive.
    for(const auto& At:Slots)
    {
        int J=At.Slot,Q=S.Rank[J];
        const bool Pick=J==I&&Strong>=0,ShowLine=!PC->bInspectFit||Pick;
        const float A=CX+At.X-53,B=Y+At.Y-47;
        const bool Hover=Hovered==J;
        const FLinearColor Tone=Pick?Honey:Hover?Ivory:Q>0?Mint:Q<0?Warm:Ash;
        FVector2D Knot(At.X<0?A+106:A,B+49);
        if(J==FogStore::Primary)Knot=FVector2D(CX+188,Y+394+96*int(S.bSecondActive));
        if(ShowLine&&FitSurface&&Pin[J]!=FVector2D::ZeroVector)
        {
            const FVector2D P=Pin[J];
            const bool Far=Rear?(J==FogStore::Rig||J==FogStore::Mask||J==FogStore::Primary||J==FogStore::Vest):(J==FogStore::Pack||J==FogStore::Safe);
            const bool Active=Strong==J;
            const FVector2D Bend(Knot.X+(At.X<0?16:-16),Knot.Y);
            Links.Add({P,Bend,Knot},Active?Honey:Q?Steel:Ash,Active,Far);
            Buttons.Add({{P.X-11,P.Y-11},{22,22},EKeys::F9,J,false,true});
        }
        if(J==FogStore::Primary)
        {
            for(int Card=0;Card<2;++Card)
            {
                const int Mount=S.PrimaryAt(Card);
                const float PY=Y+349+Card*96;
                if(Mount==FogStore::OtherPrimary&&S.Rank[Mount]&&!PC->bInspectFit)
                    Links.Add({OtherPin,{CX+170,PY+45},{CX+188,PY+45}},Strong==Mount?Honey:Steel,Strong==Mount,!Rear);
                PrimaryCard(S,Player,Card,CX+188,PY,186,90,Mount==Strong||Mount==Hovered,false,true);
            }
            continue;
        }
        const float Attention=Highlight(A,B,Hover);
        const auto Frame=Pick?Honey:FMath::Lerp(Q?Opacity(Mint,.55f):Rule,SeaGlass,Attention);
        Glyph(At.Mark,A+1,B-22,17,Q||Pick?Tone:Ash);
        Type(J==FogStore::Safe?TEXT("安全箱"):FogStore::Name(J),A+23,B-13,95,15,J==FogStore::Safe?Moss:Q||Pick?Ivory:Paper,Heavy);
        Wash(A,B,106,98,Pick?SelectedInk:FMath::Lerp(Q?SteelPlate:Shade,TabFill,Attention),Carbon,true);
        Panel(A,B,106,Pick||Q?2:1,Frame);
        Panel(A,B+97,106,1,Frame);
        if(Pick||Hover||Q)
        {
            Panel(A,B,1,98,Frame);Panel(A+105,B,1,98,Frame);
        }
        if(Q)
        {
            Model(FogStore::OutfitModel(J,Q,S.RifleStyle(),S.ViewStyle()),A+13,B-1,80,J==FogStore::Primary?S.Attached(J):INDEX_NONE);
            Panel(A+1,B+74,104,23,Veil);
            Type(FogStore::Variant(J,Q),A+4,B+85,98,15,Ivory,Body,.5f);
            if(Q>0)for(int Tick=0;Tick<Q;++Tick)Panel(A+97-4*Tick,B+7,2.2f,9,Tone);
        }
        else
        {
            Glyph(At.Mark,A+31,B+14,44,Opacity(Tone,Pick||Hover?.43f:.23f));
            Panel(A+79,B+43,12,1.5f,Tone);Panel(A+84.25f,B+37.75f,1.5f,12,Tone);
            Type(PC->BestOutfit(J)?TEXT("可穿戴"):J==FogStore::Safe?TEXT("未装备"):TEXT("空位"),A+5,B+81,96,14,Pick?Warm:Ash,Body,.5f);
        }
        if(Pick)
        {
            Panel(A,B,15,2,Honey);Panel(A,B,2,14,Honey);
            Panel(A+91,B+96,15,2,Honey);Panel(A+104,B+84,2,14,Honey);
        }
        Buttons.Add({{A-4.,B-23.},{114,122},EKeys::F9,J});
    }
    FogInk::FFieldInk InkBatch(*this,*Canvas);
    Links.Draw(InkBatch);
    InkBatch.Render();
    // Left: real capacity. No reserve is implied by owning the chest rig.
    const bool Staging=!Run&&S.Rank[FogStore::Pack]>0&&!S.Borrowed();
    auto Stat=[&](int N,Icon Sign,const TCHAR* Name,const FString& Value)
    {
        const float B=Y+167+N*37;
        if((N&1)==0)Panel(X-4,B-17,L+6,34,Opacity(SteelPlate,.49f));
        Glyph(Sign,X+1,B-9,18,SeaGlass);
        Type(Name,X+27,B,109,15,Paper);
        Type(Value,X+L-91,B,91,16,Ivory,Heavy,1);
    };
    int Rounds=Run?Player->Charge+FogStore::Rounds(Player->OtherMagazine):S.Borrowed()?6:S.LoadedRounds();
    Rounds+=FogStore::Rounds(S.Details[FogStore::SideSlot].Seated);
    bool Magazine=Run?(Player->bMagazine||Player->OtherMagazine>=0):S.Borrowed()||S.HasMountedMagazine();
    for(int K:S.Pouches){Magazine|=FogStore::IsMag(K);Rounds+=FogStore::Rounds(K);}
    const int Pockets=FogStore::RigCells(S.Rank[3]);
    const int Room=Run?(Player->bHasPack?Bag->Capacity:0):S.Rank[1]?FogStore::PackSize(S.Rank[1])+V->Ledger.Tier*3+
        V->Ledger.BonusSpace()+(V->Module==Fog::Carrier?5:0):0;
    float Offset=0;
    if(Staging)
    {
        StageGrid(PC,X,Y,L);
        const int Cells=StagedBag.Capacity;
        Offset=FMath::Max(0.f,((Cells+4)/5)*StagedSide-165.f+(Cells<=30?25.f:0.f));
    }
    else
    {
        Type(TEXT("行动配装"),X,Y+112,180,31,Ivory,Heavy);
        const int Worn=int(FMath::CountBits64(uint64(S.Wardrobe())))+int(S.Rank[FogStore::OtherPrimary]!=0)+int(S.Rank[FogStore::SideSlot]!=0);
        Type(FString::Printf(TEXT("%d / %d"),Worn,FogStore::WearSlots),X+L-78,Y+114,78,20,Ivory,Dial,1);
        Meter(X,Y+138,L,4,float(Worn)/FogStore::WearSlots,SeaGlass,FogStore::WearSlots);
        Stat(0,Icon::Weight,TEXT("穿戴重量"),FString::Printf(TEXT("%.1f kg"),Run?Player->WornMass():S.Load()));
        Stat(1,Icon::Shield,TEXT("防弹衣耐久"),FString::Printf(TEXT("%d / %d"),S.Shell(FogStore::Vest),S.Rank[FogStore::Vest]*25));
        Stat(2,Icon::Bag,TEXT("背包容量"),FString::Printf(TEXT("%d 格"),Room));
        Stat(3,Icon::BoxLock,TEXT("安全箱"),FString::Printf(TEXT("%d 格"),FogStore::SafeCells(S.Rank[FogStore::Safe])));
        if(!Run&&!S.Rank[1])Type(TEXT("穿上背包后可拖入物品"),X,Y+315,L,15,Warm);
        else Stat(4,Icon::Bolt,TEXT("总弹量"),FString::Printf(TEXT("%d 发"),Rounds));
    }
    Panel(X,Y+345+Offset,L,1,Rule);
    Type(S.Rank[3]?TEXT("胸挂快取"):TEXT("衣服口袋"),X,Y+371+Offset,134,18,Ivory,Heavy);
    Type(FString::Printf(TEXT("%d / %d 格"),S.Used(),Pockets),X+L-90,Y+371+Offset,90,16,Ash,Body,1);
    const float TopY=Y+393+Offset;
    if(!Run&&S.Borrowed())Type(TEXT("借用 6 发    /    撤离后归还"),X+7,TopY+27,241,15,Warm);
    else DrawPockets(PC,S,X,TopY,Run?L:240.f,Run?55.f:2*ShelfCell);
    if(Run)
    {
        if(S.Pouches.IsValidIndex(PC->ReservePick))
        {
            Box(X,Y+454,123,34,TEXT("V  入包"),EKeys::V,Player->bHasPack);
            Box(X+129,Y+454,123,34,TEXT("Del  放下"),EKeys::Delete);
        }
        else Panel(X,Y+475,L,1,Rule);
        Type(TEXT("背包内的装备"),X,Y+501,L,18,Paper,Heavy);
        int Index=0;
        for(int Slot=0;Slot<FogStore::WearSlots;++Slot)
        {
            if(Slot==FogStore::OtherPrimary)continue;
            const int T=PC->BestOutfit(Slot);
            if(!T)continue;
            const float A=X+(Index%4)*64,B=Y+516+(Index/4)*61;
            const bool Focus=Slot==I;
            Panel(A,B,60,59,Focus?SelectedInk:Over(A,B,60,76)?TabFill:Slate);
            Panel(A,B,60,2,Focus?Honey:Mint);
            Model(FogStore::OutfitModel(Slot,T),A+9,B+1,42);
            Type(FogStore::Name(Slot),A+2,B+49,56,14,Focus?Warm:Paper,Body,.5f);
            Buttons.Add({{A,B},{60,59},EKeys::F9,Slot});++Index;
        }
        if(!Index)Type(Player->bHasPack?TEXT("未携带备用装备"):TEXT("未装备背包"),X,Y+546,L,16,Ash);
        if(Player->bHasPack)
        {
            Type(TEXT("背包负重"),X,Y+709,92,16,Ash);
            Type(FogAmount::Load(Bag->Kg(),Bag->MaxKg),X+95,Y+709,157,17,Paper,Body,1);
            Meter(X,Y+732,L,3,Bag->Kg()/FMath::Max(1.f,Bag->MaxKg),Mint);
        }
    }
    else if(!V->DeskPack.Goal&&Staging)
    {
        const float A=TopY+80;
        const bool Pick=S.Packed.IsValidIndex(PC->BagPick);
        Box(X,A,109,31,TEXT("G  弹匣"),EKeys::G);
        Box(X+115,A,109,31,TEXT("T  弹药"),EKeys::T);
        Box(X,A+36,109,31,Pick?TEXT("Del  卸回"):TEXT("Del  取下"),EKeys::Delete);
        Box(X+115,A+36,109,31,TEXT("O  补满"),EKeys::O);
        if(Offset<120)
        {
            const bool Warn=S.Rank[0]&&(!Magazine||!Rounds);
            Type(Warn?TEXT("缺弹匣或弹药"):TEXT("穿戴与背包"),X,A+89,126,15,Warn?Warm:Ash);
            Type(FString::Printf(TEXT("%.1f kg"),S.Load()),X+126,A+89,98,16,Paper,Body,1);
        }
        Box(X,Y+704,109,35,TEXT("X  一键配装"),EKeys::X);
        Box(X+115,Y+704,109,35,TEXT("N  全卸"),EKeys::N);
    }
    else if(!V->DeskPack.Goal)
    {
        Box(X,Y+478,109,35,TEXT("G  弹匣"),EKeys::G);
        Box(X+115,Y+478,109,35,TEXT("T  弹药"),EKeys::T);
        Box(X,Y+519,109,35,TEXT("Del  取下"),EKeys::Delete);
        Box(X+115,Y+519,109,35,TEXT("O  补满"),EKeys::O);
        const bool Warn=S.Rank[0]&&(!Magazine||!Rounds);
        Type(Warn?TEXT("缺弹匣或弹药"):S.Rank[0]?TEXT("右键卸回储物柜"):TEXT("可空手进场"),X,Y+574,L,15,Warn?Warm:Ash);
        Box(X,Y+598,L,40,TEXT("X  一键配装"),EKeys::X,true);
        Box(X,Y+645,L,40,TEXT("N  清空穿戴"),EKeys::N);
        Box(X,Y+695,L,44,V->CanBorrow()?TEXT("F  领取救济装"):TEXT("F  救济装  /  未达条件"),EKeys::F,V->CanBorrow());
    }
    if(!Run)Stockroom(PC);
    else
    {
        Type(I==FogStore::Primary?FString::Printf(TEXT("主武器  0%d"),Edit==S.PrimaryAt(0)?1:2):FString(FogStore::Name(I)),R,Y+112,159,26,Ivory,Heavy);
        Box(R+162,Y+94,90,36,PC->KeyName(EKeys::Escape)+TEXT("  返回"),EKeys::Escape);
        Panel(R,Y+140,L,1,Rule);
        const bool Rifles=I==FogStore::Primary;
        const float Step=Rifles?39.f:63.f,H=Step-5.f;
        int Preview=PC->CompareTier?PC->CompareTier:Rank?Rank:FMath::Max(1,PC->BestOutfit(I));
        for(int J=1;J<=FogStore::Levels(I);++J)
            if(!PC->bFitDrag&&Over(R,Y+359+(J-1)*Step,L,H))Preview=J;
        const bool Worn=Preview==Rank;
        const bool Owned=Preview>0&&PC->OutfitCount(FogStore::Kind(I,Preview))>0;
        auto Piece=[&](int Tier)->FFogSpec
        {
            if(Tier==Rank)return S.Details[Edit];
            const int K=FogStore::Kind(I,Tier);
            const auto* Found=Player->Layout.FindByPredicate([K](const auto& Item){return Item.Kind==K;});
            return Found?Found->State:FFogSpec{};
        };
        auto Mass=[&](int Tier){return Tier?FogStore::Mass(FogStore::Kind(I,FMath::Max(1,Tier)))+Piece(Tier).MassDelta():0.f;};
        auto Detail=[&](int Tier)
        {
            const int K=FogStore::Kind(I,FMath::Max(1,Tier));
            if(Tier>0&&(FogStore::Endurance(K)||I==FogStore::Primary))return FogStore::Status(K,Piece(Tier));
            return FogStore::Effect(I,Tier);
        };
        const auto PreviewPiece=Piece(Preview);
        const float Weight=Mass(Preview);
        const int Diff=FogAmount::Step(Weight,true)-FogAmount::Step(Mass(Rank),true);
        const bool Compare=Rank&&!Worn;
        Type(Worn?(Rank<0?TEXT("借用"):TEXT("已穿戴")):Owned?(Run?TEXT("在包"):TEXT("柜内")):Run?TEXT("未携带"):TEXT("未持有"),
            R,Y+164,52,15,Worn?Mint:Owned?Paper:Ash,Heavy);
        Type(FogStore::Grade(Preview),R+196,Y+164,56,15,Ash,Body,1);
        if(I==FogStore::Primary)TileModel(FogStore::OutfitModel(I,Preview,PreviewPiece.Mod,PreviewPiece.Sight),R+7,Y+177,238,102,false,false,PreviewPiece.Seated);
        else Model(FogStore::OutfitModel(I,Preview,PreviewPiece.Mod,PreviewPiece.Sight),R+61,Y+149,130);
        Type(FogStore::Variant(I,Preview),R,Y+291,L-91,21,Warm,Heavy);
        Type(FString::Printf(TEXT("%.2f kg"),Weight),R+167,Y+291,85,16,Paper,Body,1);
        Type(Detail(Preview),R,Y+315,L,16,Paper);
        if(Compare)
        {
            Type(I==FogStore::Vest?FogStore::Inserts(PreviewPiece):TEXT("现穿  ")+Detail(Rank),R,Y+339,L-75,14,Ash);
            Type(Diff?FogAmount::Change(Diff,true)+TEXT(" kg"):FString(TEXT("不变")),R+L-74,Y+339,74,14,Diff>0?Warm:Diff?Mint:Ash,Body,1);
        }
        else if(I==FogStore::Primary)Type(TEXT("Y   选择另一主武器槽"),R,Y+339,L,14,Ash);
        else if(I==FogStore::Vest&&Preview>0)Type(FogStore::Inserts(PreviewPiece),R,Y+339,L,14,PreviewPiece.Loaded()?Mint:Ash);
        else Type(Worn?TEXT("移到其他档位可比较"):Owned?TEXT("点档位穿戴"):Run?TEXT("可在行动区寻找"):Preview==1||PC->Choice==FogStore::Primary?TEXT("市场可购入"):TEXT("升级可获得"),
            R,Y+339,L,14,Ash);
        const FKey Keys[]={EKeys::One,EKeys::Two,EKeys::Three,EKeys::Four,EKeys::Five};
        for(int J=1;J<=FogStore::Levels(I);++J)
        {
            const int K=FogStore::Kind(I,J),N=PC->OutfitCount(K);
            const float B=Y+359+(J-1)*Step;
            const bool Active=Rank==J,Hover=Over(R,B,L,H);
            const bool Comparing=!Worn&&J==Preview;
            Panel(R,B,L,H,Active?SelectedInk:Hover||Comparing?TabFill:Slate);
            Panel(R,B,2,H,Active?Honey:Comparing?Paper:N?Mint:Rule);
            KeyTag(R+8,B+H*.5f,20,LexToString(J),Active);
            Model(FogStore::OutfitModel(I,J,Piece(J).Mod,Piece(J).Sight),R+30,B+(H-54)*.5f,54,Piece(J).Seated);
            Type(FogStore::Label(K),R+89,B+17,120,16,Active?Warm:N?Ivory:Ash,Heavy);
            if(Rifles)Type(FogStore::ShortGauge(K),R+166,B+17,41,13,N||Active?Paper:Ash);
            else Type(Detail(J),R+89,B+40,156,14,N||Active?Paper:Ash);
            if(Active)Glyph(Icon::Check,R+226,B+9,16,Warm);
            else Type(FString::Printf(TEXT("×%d"),N),R+205,B+17,38,14,N?Paper:Ash,Body,1);
            Buttons.Add({{R,B},{L,H},Keys[J-1]});
        }
        const bool Locked=Rank&&(I==FogStore::Pack||I==FogStore::Safe||Rank<0);
        Box(R,Y+557,L,44,PC->CompareTier?TEXT("Enter  结束比较"):Locked?
            (I==FogStore::Safe?TEXT("行动中锁定"):TEXT("可用同类替换")):Rank?TEXT("Enter  卸入背包"):
            PC->BestOutfit(I)?TEXT("Enter  穿戴"):TEXT("无备用装备"),EKeys::Enter,PC->CompareTier||(!Locked&&(Rank||PC->BestOutfit(I))));
        Type(TEXT("可从背包更换装备"),R,Y+636,L,16,Paper);
        Type(I==FogStore::Safe?TEXT("佩戴后本局锁定"):TEXT("换下的自有装备放回背包"),R,Y+662,L,15,Ash);
        ActionButton(R,Y+695,L,44,TEXT("E   返回背包"),EKeys::E);
    }
    if(!Run&&V->DeskPack.Goal)
    {
        // Both diagrams read copies in firing order. The preview never edits the chamber.
        Panel(0,0,Width,69,Opacity(Carbon,.58f));
        Wash(TableLeft,Y+618,TableW,129,Ghost,Carbon,true);
        const float W=(TableW-104)*.5f;
        auto Track=[&](const FFogTile& T,float A,const TCHAR* LabelText,FLinearColor Ink)
        {
            const int N=FogStore::Rounds(T.Kind);
            Panel(A,Y+646,W,98,Opacity(Carbon,.94f));
            Panel(A,Y+646,W,2,Ink);
            Type(FString::Printf(TEXT("%s   %d 发"),LabelText,N),A+12,Y+665,118,16,Ink,Heavy);
            if(N)Type(FString(TEXT("下一发  "))+FogStore::Series(FogStore::Family(T.Kind)).Name,A+125,Y+665,W-137,15,Paper,Body,1);
            AmmoTrack(T.Kind,T.State,A+10,Y+681,W-20,58);
        };
        Track(V->DeskTarget,TableLeft+20,TEXT("当前"),Paper);
        Track(V->DeskPack.Mag,TableRight-W-20,TEXT("确认后"),Mint);
        Type(TEXT("→"),(TableRight+TableLeft)*.5f-27,Y+696,54,24,Mint,Heavy,.5f);
        return;
    }
    const auto& Report=Run?PC->Message:V->Report;
    const bool Turning=PC->bFitDrag&&PC->bFitMoved;
    if(Turning)
    {
        const float Angle=FRotator::NormalizeAxis(PC->FitYaw);
        const float Mid=Y+680;
        for(int Tick=-18;Tick<=18;++Tick)
        {
            const float U=CX+Tick*8;
            const float H=Tick%9?3:8;
            Panel(U,Mid-H*.5f,1,H,Tick%9?Rule:Ash);
        }
        const float Here=CX+Angle*.8f;
        Panel(Here-1,Mid-6,2,12,Honey);
    }
    else if(!Report.IsEmpty()&&(!Run||PC->MessageEnd>GetWorld()->GetRealTimeSeconds()))
        Type(Report,CX-147,Y+681,415,15,Warm,Body,.5f);
    else Type(TEXT("滚轮缩放    /    虚线指向另一面"),CX-220,Y+681,440,14,Ash,Body,.5f);

    // Left-button glyph stays visible even while a report occupies the line above it.
    const float MX=CX-181,MY=Y+707;
    const auto Tint=PC->bFitDrag?Honey:Paper;
    Plate(MX,MY,17,24,Tint,6);
    Plate(MX+1.5f,MY+1.5f,14,21,Carbon,5);
    Panel(MX+1.75f,MY+3.5f,6,7,Tint);
    Panel(MX+3.5f,MY+1.6f,4.25f,3,Tint);
    Panel(MX+8,MY+1,1,10,Tint);
    Panel(MX+1,MY+10,15,1,Tint);
    if(Turning)
        Type(FString::Printf(TEXT("旋转   %.0f°"),FRotator::ClampAxis(PC->FitYaw)),MX+26,MY+12,129,17,Tint,Heavy);
    else Type(TEXT("左键拖动旋转"),MX+26,MY+12,128,17,Tint);
    Box(CX-31,Y+699,103,39,PC->bInspectFit?TEXT("C  全身"):TEXT("C  细节"),EKeys::C);
    Box(CX+80,Y+699,103,39,TEXT("回正"),EKeys::Home);
    if(Run)Box(CX+194,Y+699,177,39,TEXT("L   防具与改装"),EKeys::L);
    else
    {
        if(!Stock&&I==FogStore::Primary)Box(CX-292,Y+699,101,39,TEXT("K  改枪"),EKeys::K);
        else Box(CX-292,Y+699,101,39,TEXT("L  改装"),EKeys::L);
        ActionButton(CX+194,Y+699,177,39,Stock?PC->KeyName(EKeys::Escape)+TEXT("   完成配装"):FString(TEXT("E   完成配装")),Stock?EKeys::Escape:EKeys::E);
    }
}

void ARidgeHUD::Armory(ARidgeController* PC)
{
    using namespace FogStyle;
    const auto* V=PC->Voyage();const auto& L=V->Ledger;
    const float X=Width*.5f-648,Y=(Height-768)*.5f;
    Panel(0,0,Width,Height,Opacity(FogBlack,.91f));
    Wash(0,0,Width,Height,Opacity(SteelPlate,.27f),Ghost,true);
    NavBar(PC,X,0,1296);
    Type(TEXT("穿戴升级"),X,Y+114,187,33,Ivory,Heavy);
    Box(X+272,Y+91,233,43,TEXT("L   防具、改装与弹药"),EKeys::L);
    Box(X+692,Y+91,151,43,PC->WorkTrail.IsEmpty()?TEXT("N   制造"):TEXT("N   原配方"),EKeys::N);
    if(PC->Choice!=FogStore::Primary)
    {
        const bool Pin=V->Ledger.Recipe==FogStore::Kind(PC->Choice,PC->UpgradeTo);
        Box(X+523,Y+91,157,43,Pin?TEXT("Z  取消备料"):TEXT("Z  固定备料"),EKeys::Z,Pin);
    }
    Box(X+856,Y+91,139,43,TEXT("E    配装"),EKeys::E);
    Box(X+1006,Y+91,140,43,TEXT("R   组件"),EKeys::R);
    Box(X+1157,Y+91,139,43,PC->KeyName(EKeys::Escape)+TEXT("  返回"),EKeys::Escape);
    const float A=X+744,H=Y+161;
    constexpr int Rows=4,First=FogStore::Pack;
    constexpr float Pitch=142.5f;
    const int I=FMath::Clamp(PC->Choice,First,FogStore::Slots-1);
    for(int J=First;J<2*Rows;++J)
    {
        const int Pos=J-First;
        const float X0=X+Pos/Rows*363,T=H+Pos%Rows*Pitch;
        const int Q=V->BestRank(J),K=FogStore::Kind(J,FMath::Max(1,Q));
        Panel(X0,T,355,Pitch-8,Shade);
        SelectRow(X0,T,355,Pitch-8,J,I);
        Model(FogStore::Model(K),X0+5,T+(Pitch-106)*.5f,98);
        Type(FogStore::Name(J),X0+112,T+.29f*Pitch,142,21,J==I?Warm:Ivory,Heavy);
        Type(FogStore::GearLabel(J,Q),X0+233,T+.29f*Pitch,103,16,Q?Moss:Ash,Body,1);
        Type(FogStore::Effect(J,FMath::Max(1,Q)),X0+112,T+.66f*Pitch,221,17,Paper);
    }
    {
        const float B=X+363,U=H+3*Pitch;
        LedgerLeaf(B,U,355,Pitch-8,ChannelBlue,SeaGlass,.08f);
        Type(TEXT("舰上枪匠"),B+18,U+26,241,18,Ivory,Heavy);
        Type(TEXT("更换部件与瞄具"),B+18,U+53,319,16,Paper);
        Box(B+15,U+77,325,42,TEXT("Y   枪械改装"),EKeys::Y);
    }
    LedgerLeaf(A,H,552,562,Shade,SeaGlass,.044f);
    ChartPrint(A+3,H+72,549,228,.76f,.51f,.89f);
    Wash(A+3,H+72,549,228,Opacity(SeaInk,.43f),Opacity(Shade,.69f),true);
    const int Target=PC->UpgradeTo;
    const int K=FogStore::Kind(I,Target),Owned=L.Count(K);
    Type(FogStore::Label(K),A+24,H+39,347,27,Ivory,Heavy);
    Type(FString::Printf(TEXT("库存  %d"),Owned),A+383,H+39,141,16,Ash,Body,1);
    Panel(A+23,H+71,506,1,Rule);
    Model(FogStore::Model(K),A+165,H+77,220);
    const auto D=FogStore::Shape(K);
    Type(FString::Printf(TEXT("%d × %d 格"),D.X,D.Y),A+23,H+277,100,16,Ash);
    Type(FString::Printf(TEXT("自重 %.2f kg"),FogStore::Mass(K)),A+380,H+277,147,17,Ash,Body,1);
    Type(FogStore::Effect(I,Target),A+26,H+321,500,20,Paper,Heavy,.5f);
    Box(A+20,H+350,249,38,TEXT("2   标准  →  强化"),EKeys::Two,Target==2);
    Box(A+280,H+350,250,38,TEXT("3   强化  →  精制"),EKeys::Three,Target==3);
    const auto& P=FogStore::Pattern(I,Target);
    const int Price=P.Cost;bool Ready=L.Credits>=Price;
    const int Needs[]={FogStore::Kind(I,Target-1),P.A,P.B};
    for(int J=0;J<3;++J)
    {
        int Qty=J==1?P.Need:1;int Stock=L.Count(Needs[J]);Ready&=Stock>=Qty;
        float Q=A+21+J*172;
        Panel(Q,H+399,166,64,SteelPlate);
        Model(FogStore::Model(Needs[J]),Q+2,H+406,50);
        Type(FogStore::Label(Needs[J]),Q+56,H+417,103,15,Paper);
        Type(FString::Printf(TEXT("%d / %d"),Stock,Qty),Q+56,H+442,94,16,Stock>=Qty?Moss:Warm,Heavy);
    }
    ActionButton(A+23,H+480,506,59,FString(TEXT("Enter   升级    "))+Credit(Price),EKeys::Enter);
    Type(!V->Report.IsEmpty()?V->Report:!Ready?TEXT("材料或余额不足"):TEXT("上下键选择    /    鼠标移到模型上旋转查看"),
        X,Y+748,1296,16,V->Report.IsEmpty()&&Ready?Ash:Warm);
}
