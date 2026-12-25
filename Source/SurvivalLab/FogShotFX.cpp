#include "FogShotFX.h"
#include "FogDoorway.h"
#include "Components/BoxComponent.h"
#include "FogRun.h"
#include "FogPoint.h"
#include "FogBasin.h"
#include "RidgeController.h"
#include "RidgeCharacter.h"
#include "Chaos/TriangleMeshImplicitObject.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "EngineUtils.h"
#include "PhysicsEngine/BodySetup.h"
#include "ProceduralMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FogStrike
{
    enum EFace { Stone,Steel,Timber,Soil,Water,Fabric };
    EFace Kind(FName Slot)
    {
        if(Slot==TEXT("Wood"))return Timber;
        if(Slot==TEXT("Enamel")||Slot==TEXT("Glow")||Slot==TEXT("Glass"))return Steel;
        if(Slot==TEXT("Dirt")||Slot==TEXT("Leaf")||Slot==TEXT("Rush")||Slot==TEXT("Needles"))return Soil;
        if(Slot==TEXT("Water"))return Water;
        if(Slot==TEXT("Rubber"))return Fabric;
        return Stone;
    }

    struct FFace
    {
        UStaticMeshComponent* Part=nullptr;
        FVector Point,Normal;
        FName Slot;
        double Distance=DBL_MAX;
    };

    // Solid boxes decide gameplay. Interrogate the existing cooked triangles
    // only around the contact, without enabling collision on the scenery.
    bool FaceAt(UStaticMeshComponent* Part,FVector Point,FVector In,double Range,FFace& Found)
    {
        if(!Part||!Part->IsRegistered()||!Part->IsVisible()||!Part->GetStaticMesh()||
           !Part->Bounds.GetBox().ExpandBy(Range).IsInsideOrOn(Point))return false;
        UStaticMesh* Shape=Part->GetStaticMesh();
        const UBodySetup* Body=Shape->GetBodySetup();
        if(!Body)return false;
        const auto& World=Part->GetComponentTransform();
        const FVector Start=World.InverseTransformPosition(Point-In*Range);
        const FVector Delta=World.InverseTransformPosition(Point+In*Range)-Start;
        const FVector Ray=Delta.GetSafeNormal();
        bool Nearer=false;
        for(const auto& Mesh:Body->TriMeshGeometries)
        {
            if(!Mesh)continue;
            Chaos::FReal T=0.;
            Chaos::FVec3 P,N;
            int32 Face=INDEX_NONE;
            if(!Mesh->Raycast(Start,Ray,Delta.Size(),0.,T,P,N,Face)||Face<0)continue;
            const FVector At=World.TransformPosition(P);
            const double Distance=FVector::Distance(At,Point);
            if(Distance>=Found.Distance)continue;
            const int32 Index=Mesh->GetMaterialIndex(Face);
            const auto& Slots=Shape->GetStaticMaterials();
            if(!Slots.IsValidIndex(Index))continue;
            const FVector Normal=World.TransformVectorNoScale(FVector(N)/World.GetScale3D()).GetSafeNormal();
            if(Normal.IsNearlyZero())continue;
            Found={Part,At,(Normal|In)>0.?-Normal:Normal,Slots[Index].MaterialSlotName,Distance};
            Nearer=true;
        }
        return Nearer;
    }

    // A graze on a thin beam may shed paint, but must not leave a hanging disk.
    bool Supported(const FFace& Surface,const FQuat& Rotation,double X,double Y)
    {
        for(const auto& Radial:{Rotation.GetAxisX()*X,Rotation.GetAxisY()*Y})
            for(const double Sign:{-1.,1.})
            {
                FFace Edge;
                if(!FaceAt(Surface.Part,Surface.Point+Radial*Sign,-Surface.Normal,1.0,Edge)||
                    Edge.Distance>.53||(Surface.Normal|Edge.Normal)<.93)return false;
            }
        return true;
    }

    template<class T> T* Visual(AFogRun* Owner)
    {
        T* Part=NewObject<T>(Owner,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCanEverAffectNavigation(false);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCastShadow(false);
        Part->SetHiddenInSceneCapture(true);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        return Part;
    }
}

#if !UE_BUILD_SHIPPING
bool CheckLeveeSightline(UWorld* InWorld,FVector Mid,FVector Forward,double Range)
{
    bool Clear=true;
    auto Inspect=[&](UStaticMeshComponent* Part)
    {
        if(!Part||!Part->IsRegistered()||!Part->GetStaticMesh()||!Part->IsVisible())return;
        auto* Body=Part->GetStaticMesh()->GetBodySetup();
        if(!Body)return;
        if(Body->TriMeshGeometries.IsEmpty())Body->CreatePhysicsMeshes();
        FogStrike::FFace Surface;
        if(FogStrike::FaceAt(Part,Mid,Forward,Range,Surface)||FogStrike::FaceAt(Part,Mid,-Forward,Range,Surface))
        {
            UE_LOG(LogTemp,Display,TEXT("LEVEE_OBSTACLE mesh=%s at=%s"),*Part->GetStaticMesh()->GetPathName(),*Surface.Point.ToString());
            Clear=false;
        }
    };
    for(TActorIterator<AStaticMeshActor> It(InWorld);It;++It)
        if(!It->IsHidden())Inspect(It->GetStaticMeshComponent());
    // Decals and the tank farm are run components, not level actors.
    for(TActorIterator<AFogRun> It(InWorld);It;++It)
    {
        Inspect(It->Weathering);
        for(auto& Part:It->ShoreParts)Inspect(Part);
    }
    return Clear;
}
#endif

void AFogRun::PrepareShotFX()
{
    if(ShotFX||GetNetMode()==NM_DedicatedServer)return;
    ShotFX=NewObject<UFogShotFX>(this);
    ShotFX->Prepare(*this);
}

void UFogShotFX::RegisterSurface(UStaticMeshComponent* Part)
{
    if(!Part||!Part->IsRegistered()||!Part->GetStaticMesh())return;
    auto* Body=Part->GetStaticMesh()->GetBodySetup();
    if(!Body)return;
    if(Body->TriMeshGeometries.IsEmpty())Body->CreatePhysicsMeshes();
    if(!Body->TriMeshGeometries.IsEmpty())Surfaces.AddUnique(Part);
}

void UFogShotFX::Prepare(AFogRun& Host)
{
    Run=&Host;
    const auto Mesh=[&](FString Name)
    {
        const auto Path=FString::Printf(TEXT("/Game/Ridge/Field/SM_%s.SM_%s"),*Name,*Name);
        auto* Asset=LoadObject<UStaticMesh>(nullptr,*Path);
        Shapes.Add(Asset);
        return ensureMsgf(Asset,TEXT("Missing impact shape: %s"),*Name);
    };
    for(auto* Surface:{TEXT("Concrete"),TEXT("Metal"),TEXT("Wood")})
        for(auto* Suffix:{TEXT("01"),TEXT("02"),TEXT("03"),TEXT("Graze")})
            if(!Mesh(FString(TEXT("Hit"))+Surface+Suffix))return;
    for(auto* Surface:{TEXT("Concrete"),TEXT("Metal"),TEXT("Wood")})
        for(int32 N=1;N<=(FCString::Strcmp(Surface,TEXT("Metal"))==0?2:3);++N)
            if(!Mesh(FString::Printf(TEXT("Chip%s%02d"),Surface,N)))return;
    auto* Dust=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_FieldMist.M_FieldMist"));
    auto* Gleam=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/Ridge/Materials/M_FieldGlint.M_FieldGlint"));
    if(!ensure(Dust&&Gleam))return;
    Smoke=FogStrike::Visual<UProceduralMeshComponent>(Run);Smoke->SetMaterial(0,Dust);
    auto* Light=UMaterialInstanceDynamic::Create(Gleam,this);
    Light->SetScalarParameterValue(TEXT("Gain"),19.f);
    Glints=FogStrike::Visual<UProceduralMeshComponent>(Run);Glints->SetMaterial(0,Light);


    if(Host.Sighting())
    {
        TInlineComponentArray<UStaticMeshComponent*> Deck(&Host);
        for(auto* Piece:Deck)RegisterSurface(Piece);
    }
    else
    {
        for(TActorIterator<AStaticMeshActor> It(Host.GetWorld());It;++It)
        {
            auto* Part=It->GetStaticMeshComponent();
            if(!Part||!Part->GetStaticMesh())continue;
            const auto Name=Part->GetStaticMesh()->GetName();
            if(It->ActorHasTag(TEXT("EastStreet"))||It->ActorHasTag(TEXT("LeveeSpan"))||
               Name==TEXT("SM_TransferGround")||Name==TEXT("SM_ExchangeHalls")||
               Name.StartsWith(TEXT("SM_North"))||(Name.StartsWith(TEXT("SM_Basin"))&&
               Name!=TEXT("SM_BasinSheet")))RegisterSurface(Part);
        }
        for(const auto& Item:Host.Points)
        {
            if(!Item.Value)continue;
            if(Item.Value->IsHidden())continue;
            RegisterSurface(Item.Value->Frame);
            RegisterSurface(Item.Value->Lid);
        }
    }
    bReady=true;
}

UStaticMeshComponent* UFogShotFX::Part(TArray<TObjectPtr<UStaticMeshComponent>>& Pool,int Index)
{
    if(Index==Pool.Num())Pool.Add(FogStrike::Visual<UStaticMeshComponent>(Run));
    return Pool[Index];
}

void UFogShotFX::Puff(FVector At,FVector Speed,FColor Tint,float Radius,float Life)
{
    if(Puffs.Num()>=MaxPuffs)Puffs.RemoveAtSwap(0);
    Puffs.Add({At,Speed,Tint,Radius,Life,0.f,float(Grain.FRandRange(-PI,PI))});
}

void UFogShotFX::Spark(FVector At,FVector Speed)
{
    if(Sparks.Num()<MaxSparks)Sparks.Add({At,Speed,float(Grain.FRandRange(.042f,.103f)),0.f});
}

void UFogShotFX::Contact(const FHitResult& Hit,FVector Direction)
{
    using namespace FogStrike;
    if(!bReady||Hit.bStartPenetrating||Direction.IsNearlyZero()||Cast<APawn>(Hit.GetActor()))return;
    const auto* Player=Run->Local?Run->Local->Runner():nullptr;
    if(!Player)return;
    const double Distance=FVector::DistSquared(Player->GetActorLocation(),Hit.ImpactPoint);
    if(Distance>8500.*8500.)return;
    FFace Surface;
    const auto* Collider=Hit.GetComponent();
    const bool Door=Collider&&Collider->ComponentHasTag(FogDoorway::Panel);
    if(Door)
    {
        // Query only the leaf that stopped the pulse. The jamb, floor, and
        // wall behind it must not receive a mark meant for the moving skin.
        auto Inspect=[&](UStaticMeshComponent* Piece)
        {
            if(!IsValid(Piece)||!Piece->IsVisible()||!Piece->GetStaticMesh()||
                !Piece->Bounds.GetBox().ExpandBy(18.).IsInsideOrOn(Hit.ImpactPoint))return;
            auto* Body=Piece->GetStaticMesh()->GetBodySetup();
            if(Body&&Body->TriMeshGeometries.IsEmpty())Body->CreatePhysicsMeshes();
            if(!FogStrike::FaceAt(Piece,Hit.ImpactPoint,Direction,18.,Surface))
                FogStrike::FaceAt(Piece,Hit.ImpactPoint,-Hit.ImpactNormal,8.,Surface);
        };
        if(Collider==Run->SouthCurtain.Curtain.Get())
        {
            Inspect(Run->SouthCurtain.Edge.Get());
            for(const auto& Plate:Run->SouthCurtain.Slats)Inspect(Plate.Get());
        }
        else if(auto* Skin=Cast<UStaticMeshComponent>(Collider->GetAttachParent()))
            Inspect(Skin);
        else for(const auto& Child:Collider->GetAttachChildren())
            Inspect(Cast<UStaticMeshComponent>(Child));
    }
    else
    {
        for(const auto& Object:Surfaces)
            FaceAt(Object.Get(),Hit.ImpactPoint,Direction,24.,Surface);
        if(!Surface.Part)
            for(const auto& Object:Surfaces)
                FaceAt(Object.Get(),Hit.ImpactPoint,-Hit.ImpactNormal,12.,Surface);
    }
    if(!Surface.Part)
    {
        // A joint can physically stop the bullet while providing no single
        // triangle to support a mark. Only short-lived feedback is safe here.
        if(Door)for(int I=0;I<3;++I)Spark(Hit.ImpactPoint+Hit.ImpactNormal*.6,
            Grain.VRandCone(Hit.ImpactNormal,.82f)*Grain.FRandRange(305.f,710.f));
        return;
    }
    auto Type=Kind(Surface.Slot);
    if(Door&&Type==Stone)Type=Steel; // Painted and bare sheets share floor material slots.
    FVector At=Surface.Point;
    FVector Normal=Surface.Normal;
    float SurfaceZ=0;
    if(Run->WaterCover(At,SurfaceZ)){At.Z=SurfaceZ;Type=Water;Normal=FVector::UpVector;}
    // Both aprons carry very thin dirt stains over the pavement. Leave the
    // scar on top of the stain only when the same receiver backs it with stone.
    if(Type==Soil&&Surface.Slot==TEXT("Dirt")&&Normal.Z>.97)
    {
        FFace Backing;
        if(FaceAt(Surface.Part,At-Normal*.26,-Normal,.24,Backing)&&
           (Backing.Normal|Normal)>.98&&(Backing.Slot==TEXT("Asphalt")||Backing.Slot==TEXT("Concrete")))
            Type=Stone;
    }
    const bool Hard=Type<=Timber;
    const double Incidence=FMath::Abs(Normal|Direction);
    const bool Shallow=Incidence<.42;
    const auto Out=(Normal*1.28+Direction.MirrorByVector(Normal)).GetSafeNormal();
    if(Hard)
    {
        const int Index=int(Type)*4+(Shallow?3:Grain.RandRange(0,2));
        const FVector Along=Shallow?Direction:Type==Timber?Surface.Part->GetForwardVector():Grain.VRand();
        FQuat Rot=FRotationMatrix::MakeFromZX(Normal,Along).ToQuat();
        if(Type==Timber&&!Shallow)Rot=FQuat(Normal,Grain.FRandRange(-.11f,.11f))*Rot;
        const auto Box=Shapes[Index]->GetBoundingBox();
        const auto Size=Box.GetExtent()+Box.GetCenter().GetAbs();
        const double Scale=Grain.FRandRange(.88f,1.12f);
        auto FitMark=[&](const FQuat& Facing,FVector Stretch)
        {
            if(!Supported(Surface,Facing,Size.X*Stretch.X,Size.Y*Stretch.Y))return false;
            UStaticMeshComponent* Mark=Part(Scars,NextScar);
            NextScar=(NextScar+1)%MaxScars;
            Mark->SetVisibility(false);
            Mark->SetStaticMesh(Shapes[Index]);
            Mark->AttachToComponent(Surface.Part,FAttachmentTransformRules::KeepWorldTransform);
            Mark->SetWorldTransform(FTransform(Facing,At+Normal*.025,Stretch));
            Mark->SetVisibility(true);
            return true;
        };
        const bool Fitted=(Type==Stone&&FitMark(Rot,FVector(1.22*Scale,1.32*Scale,Scale)))||
            FitMark(Rot,FVector(Scale))||FitMark(Rot,FVector(.57*Scale));
        if(!Fitted&&Type==Stone)
        {
            // A raised road stripe or a joint can clip just the outer flake.
            // Retain the graze's direction without crossing the step.
            if(!FitMark(Rot,FVector(.8*Scale,.36*Scale,.55*Scale)))
                FitMark(Rot,FVector(.29*Scale));
        }
        if(!Fitted&&Type==Steel)
        {
            // Raised seams on a case are much narrower than a full splash
            // of chipped paint. Fit a short nick along the actual rib first.
            const auto Up=Surface.Part->GetUpVector();
            const auto Seam=FMath::Abs(Up|Normal)<.95?Up:Surface.Part->GetForwardVector();
            for(const auto& Axis:{Seam,Normal^Seam})
            {
                const auto AlongEdge=FRotationMatrix::MakeFromZX(Normal,Axis).ToQuat();
                if(FitMark(AlongEdge,FVector(1.45/Size.X,.48/Size.Y,.38))||
                   FitMark(AlongEdge,FVector(.94/Size.X,.32/Size.Y,.25)))break;
            }
        }
    }
    // Only near impacts get individual pieces. Airborne matter is short-lived
    // and never participates in a sweep, a search or a visibility test.
    if(Hard&&Distance<=2800.*2800.)
    {
        const int Count=Type==Steel?2:Type==Timber?3:5;
        for(int I=0;I<Count&&Chips.Num()<MaxChips;++I)
        {
            const int Base=Type==Steel?15:Type==Timber?17:12;
            const float Speed=Grain.FRandRange(205.f,510.f)*(Type==Timber?.78f:1.f);
            FChip& Piece=Chips.AddDefaulted_GetRef();
            Piece.At=At+Normal*1.6;
            Piece.Speed=Grain.VRandCone(Out,.74f)*Speed;
            Piece.Age=0;Piece.Life=Grain.FRandRange(.21f,.4f);
            Piece.Axis=Grain.VRand();Piece.Spin=FQuat(Piece.Axis,Grain.FRandRange(-PI,PI));
            Piece.Rate=Grain.FRandRange(7.f,18.f);Piece.Scale=Grain.FRandRange(.81f,1.27f);
            auto* VisualPiece=Part(Pieces,Chips.Num()-1);
            VisualPiece->SetStaticMesh(Shapes[Base+Grain.RandRange(0,Type==Steel?1:2)]);
            VisualPiece->SetWorldTransform(FTransform(Piece.Spin,Piece.At,FVector(Piece.Scale)));
            VisualPiece->SetVisibility(true);
        }
    }
    if(Type==Steel)for(int I=0;I<4;++I)
        Spark(At+Normal*.6,Grain.VRandCone(Out,.96f)*Grain.FRandRange(530.f,1120.f));
    const FColor Tints[]={FColor(41,35,27,210),FColor(38,34,28,134),FColor(108,70,34,150),
        FColor(76,53,33,166),FColor(126,152,155,172),FColor(46,40,30,76)};
    const float Size=Type==Steel?10.f:Type==Water?23.f:Type==Fabric?9.f:23.f;
    for(int I=0;I<(Type==Steel?2:4);++I)
    {
        const FVector Drift=Grain.VRandCone(Out,.89f);
        const FVector Away=(Drift|Normal)<0.?Drift.MirrorByVector(Normal):Drift;
        Puff(At+Normal*2.6,Away*Grain.FRandRange(78.f,225.f),
             Tints[Type],Size*Grain.FRandRange(.75f,1.22f),Grain.FRandRange(.28f,.57f));
    }
    if(Type==Stone)
        Puff(At+Normal*3.,Out*268.,FColor(190,168,130,127),17.f,.38f);
}

bool UFogShotFX::CanSeeStrike(const FHitResult& Hit)const
{
    const auto* Player=Run->Local?Run->Local->Runner():nullptr;
    const auto* Target=Cast<ARidgeCharacter>(Hit.GetActor());
    if(!Player||!Target||Player==Target)return false;
    const FVector Eye=Player->FieldEye();
    if(!Run->Local->ActionSight(Target,Eye))return false;
    FCollisionQueryParams Cover(SCENE_QUERY_STAT(FogStrikeView),false,Player);
    Cover.AddIgnoredActor(Target);
    return !Run->GetWorld()->LineTraceTestByChannel(Eye,Hit.ImpactPoint,ECC_Visibility,Cover);
}

void UFogShotFX::Clothing(FVector Point,FVector Direction,bool Protected,bool Through)
{
    if(!bReady)return;
    // No screen-space confirmation or opponent data. Bare cloth barely
    // sheds lint. A plate sheds pale fragments; through hits carry dust away.
    const FVector Opposite=-Direction;
    const FColor Fibres=Protected?FColor(125,111,82,155):FColor(52,48,38,99);
    for(int I=0;I<(Protected?3:2);++I)
        Puff(Point+Opposite*2.,Grain.VRandCone(Opposite,1.f)*Grain.FRandRange(65.f,135.f),
            Fibres,Protected?11.f:7.f,.28f);
    if(Protected&&!Through)
        for(int I=0;I<2;++I)Spark(Point,Grain.VRandCone(Opposite,1.f)*Grain.FRandRange(285.f,559.f));
    if(Through)Puff(Point,Direction*255.,FColor(69,59,46,110),10.f,.20f);
}

void UFogShotFX::Advance(float Dt)
{
    if(!bReady)return;
    for(int I=Chips.Num()-1;I>=0;--I)
    {
        auto& C=Chips[I];
        C.Age+=Dt;
        C.Speed.Z-=980.*Dt;
        const FVector Next=C.At+C.Speed*Dt;
        if(C.Age>=C.Life||Run->GetWorld()->LineTraceTestByChannel(C.At,Next,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FogSplinter),false)))
        {
            Pieces[I]->SetVisibility(false);
            Pieces.Swap(I,Chips.Num()-1);
            Chips.RemoveAtSwap(I,1,EAllowShrinking::No);
            continue;
        }
        C.At=Next;C.Spin=(FQuat(C.Axis,C.Rate*Dt)*C.Spin).GetNormalized();
        const float Scale=C.Scale*(1.f-FMath::SmoothStep(.66f,1.f,C.Age/C.Life));
        Pieces[I]->SetWorldTransform(FTransform(C.Spin,C.At,FVector(Scale)));
    }
    for(int I=Puffs.Num()-1;I>=0;--I)
    {
        auto& P=Puffs[I];
        if((P.Age+=Dt)>=P.Life){Puffs.RemoveAtSwap(I,1,EAllowShrinking::No);continue;}
        P.At+=P.Speed*Dt;P.Speed*=FMath::Exp(-6.f*Dt);P.Speed.Z+=45.*Dt;
    }
    for(int I=Sparks.Num()-1;I>=0;--I)
    {
        auto& P=Sparks[I];
        if((P.Age+=Dt)>=P.Life){Sparks.RemoveAtSwap(I,1,EAllowShrinking::No);continue;}
        P.At+=P.Speed*Dt;P.Speed.Z-=980.*Dt;
    }
    for(UStaticMeshComponent* Mark:Scars)
        if(Mark->IsVisible()&&(!IsValid(Mark->GetAttachParent())||!Mark->GetAttachParent()->IsVisible()))
            Mark->SetVisibility(false);
}

void UFogShotFX::Draw(const TArray<FFogTrace>& Trails,FVector Eye)
{
    if(!bReady)return;
    if(Puffs.IsEmpty()&&Sparks.IsEmpty()&&Trails.IsEmpty())
    {
        if(Smoke->IsVisible())Smoke->SetVisibility(false);
        if(Glints->IsVisible())Glints->SetVisibility(false);
        return;
    }
    TArray<FVector> Points;
    TArray<FVector2D> UV;
    TArray<FColor> Colours;
    auto Quad=[&](FVector A,FVector B,FVector C,FVector D,FColor Start,FColor End)
    {
        Points.Append({A,B,C,D});
        Colours.Append({Start,Start,End,End});
        UV.Append({{0.,0.},{1.,0.},{1.,1.},{0.,1.}});
    };
    auto Submit=[&](UProceduralMeshComponent* Sheet)
    {
        if(Points.IsEmpty()){Sheet->SetVisibility(false);return;}
        auto* Old=Sheet->GetProcMeshSection(0);
        if(Old&&Old->ProcVertexBuffer.Num()==Points.Num())
            Sheet->UpdateMeshSection(0,Points,{},UV,Colours,{});
        else
        {
            TArray<int32> Indices;
            Indices.Reserve(Points.Num()/4*6);
            for(int I=0;I<Points.Num();I+=4)Indices.Append({I,I+1,I+2,I,I+2,I+3});
            Sheet->CreateMeshSection(0,Points,Indices,{},UV,Colours,{},false);
        }
        Sheet->SetVisibility(true);
        Points.Reset();Colours.Reset();UV.Reset();
    };
    for(const auto& Dust:Puffs)
    {
        const FVector View=Dust.At-Eye;
        if(View.SizeSquared()<900.)continue;
        FVector A,B;
        View.GetSafeNormal().FindBestAxisVectors(A,B);
        const float T=Dust.Age/Dust.Life;
        const float Width=Dust.Width*(.37f+T);
        const float Angle=Dust.Angle+.56f*T;
        const FVector X=(A*FMath::Cos(Angle)+B*FMath::Sin(Angle))*Width;
        const FVector Y=(B*FMath::Cos(Angle)-A*FMath::Sin(Angle))*Width;
        const FVector C=Dust.At;
        FColor Shade=Dust.Tint;Shade.A=uint8(Shade.A*(1.f-T)*(1.f-T*.48f));
        Quad(C-X-Y,C+X-Y,C+X+Y,C-X+Y,Shade,Shade);
    }
    Submit(Smoke);
    // Geometry is depth-tested, never painted onto the HUD. Same tint for
    // every shooter and outcome. Only a short portion of a swept step glints.
    const auto Ribbon=[&](FVector Start,FVector End,double Width,FColor Colour)
    {
        const FVector Cross=((End-Start)^(End-Eye)).GetSafeNormal()*Width;
        if(Cross.IsNearlyZero())return;
        FColor Clear=Colour;Clear.A=0;
        const FVector Peak=FMath::Lerp(Start,End,.78);
        Quad(Start-Cross*.03,Start+Cross*.03,Peak+Cross,Peak-Cross,Clear,Colour);
        Quad(Peak-Cross,Peak+Cross,End+Cross*.03,End-Cross*.03,Colour,Clear);
    };
    for(const auto& Spark:Sparks)
    {
        const float Life=1.f-Spark.Age/Spark.Life;
        Ribbon(Spark.At-Spark.Speed*.002,Spark.At+Spark.Speed*.013,.65*FMath::Sqrt(Life),FColor(255,164,56,uint8(240.f*Life)));
    }
    for(const auto& T:Trails)
    {
        const FVector Delta=T.To-T.From;
        const double Span=Delta.Size();
        if(Span<60.)continue;
        const FVector Direction=Delta/Span;
        const double Length=FMath::Min(320.,.52*Span);
        const float Weight=FMath::Clamp(T.Fade/TraceLife,0.f,1.f);
        // Contract towards the contact. Retracting the tip towards the shooter
        // makes a fading streak look like a projectile moving backwards.
        const FVector Tip=T.To-Direction*(Length*.1*Weight);
        const FVector Tail=Tip-Direction*(Length*(.48+.52*Weight));
        const double Range=FVector::Distance(Tip,Eye);
        if(Range<75.||Range>9600.)continue;
        const double Width=FMath::Clamp(.00235*Range,.36,2.5);
        const float Flash=Weight*(.55f+.45f*Weight);
        Ribbon(Tail,Tip,Width,FColor(248,133,47,uint8(208.f*Flash)));
        Ribbon(FMath::Lerp(Tail,Tip,.35),Tip,Width*.48,FColor(255,223,162,uint8(190.f*Flash)));
    }
    Submit(Glints);
}
