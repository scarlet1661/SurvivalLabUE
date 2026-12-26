#include "FogRun.h"
#include "FogCareer.h"
#include "RidgeCharacter.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Engine/World.h"

void AFogRun::PrepareNight(TFunctionRef<UStaticMeshComponent*(const TCHAR*)> Make)
{
    auto Lamp=[this](FVector At,FVector Aim,FLinearColor Colour,float Interior=0.f,bool bKey=false,float Exterior=0.f)
    {
        auto* Part=NewObject<USpotLightComponent>(this,NAME_None,RF_Transient);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetWorldLocationAndRotation(At,Aim.Rotation());
        // A small number of key fittings can cast full moving shadows.
        // Keep the rows of tube fills cheap and reserve the focused pools
        // for doorways, desk work and the crossing under the lamps.
        Part->SetCastShadows(bKey);
        if(bKey)
        {
            Part->SetShadowBias(.43f);
            Part->ShadowResolutionScale=.71f;
        }
        Part->SetSourceRadius(9.f);
        Part->SetOuterConeAngle(53.f);
        Part->SetInnerConeAngle(21.f);
        Part->SetAttenuationRadius(R().City()?1070.f:745.f);
        Part->SetIntensityUnits(ELightUnits::Candelas);
        Part->SetLightColor(Colour);
        Part->SetIntensity(0);
        Part->SetVisibility(false);
        Part->RegisterComponent();
        YardLamps.Add(Part);
        IndoorPower.Add(Interior);
        NightPower.Add(Exterior>0.f?Exterior:(R().City()?145.f:36.f));
    };
    if(R().City())
    {
        for(int Gate=Fog::West;Gate<=Fog::East;++Gate)
        {
            const bool School=R().MapId==Fog::Campus;
            const double Out=Gate==Fog::West?-1.:1.;
            // Re-aim the existing fitting to wash the steps and the side door,
            // retaining exactly one pool per gate on the night circuit.
            Lamp(Spot(Gate)+FVector(0,0,274),FVector(School?.77*Out:0.,0,-1),
                Gate==Fog::West?FLinearColor(.49f,1.f,.84f):FLinearColor(1.f,.68f,.36f),0.f,false,School?154.f:114.f);
        }
        if(R().MapId==Fog::Campus)
        {
            auto Road=[&](double X,double Y){Lamp({X,Y,534},{0,0,-1},{1.f,.8f,.62f});};
            for(int X:{-3240,-680,1710,4030,5870,8050,9390})Road(X,263);
            for(int X:{-4060,-1580,980,3260,5290,7320,9080})
            {
                Road(X,2252);
                if(X>3800||X< -2500)Road(X,-2312);
            }
            for(double X:{-2000.,-1330.,-510.,268.,955.,1380.})for(double Y:{-940.,-1810.})
                Lamp({X,Y,363},{0,0,-1},{.92f,1.f,.91f},49,Y==-940.&&(X==-1330.||X==955.));
            Lamp({6020,-1420,255},{1,0,-.22},{1.f,.82f,.57f},127);
            Lamp({6540,-1420,230},{1,0,-.8},{1.f,.88f,.76f},31);
            Lamp({-2740,-1245,363},{1,0,-.26},{.84f,1.f,.94f},85);
            Lamp({-1330,-1320,350},{0,.17,-1},{.9f,1.f,.96f},38);
            Lamp({5570,-1420,410},{1,0,-.35},{1.f,.87f,.64f},97);
        }
        if(R().MapId==Fog::Lab)
        {
            for(int X:{-4290,-3170,-1880,-550,790,1870,2940,3980,4990,6190,7450,8500,9280})
                for(int Y:{-1720,0,1720})
                {
                    Lamp({double(X),double(Y),363},{0,0,-1},X<320?FLinearColor(1,.91f,.79f):
                        X<5580?FLinearColor(.82f,.96f,1):FLinearColor(1,.84f,.72f),Y?96.f:78.f,!Y&&(X==-3170||X==790||X==6190));
                    YardLamps.Last()->SetOuterConeAngle(69);
                    YardLamps.Last()->SetInnerConeAngle(45);
                }
            for(const FVector& Bay:{FVector(1990,-1140,0),FVector(6770,-1180,0)})
            {
                Lamp(Bay+FVector(0,-98,267),{0,.44,-1},{.89f,.98f,1.f},28);
                YardLamps.Last()->SetAttenuationRadius(473);
                Lamp(Bay+FVector(0,120,301),{0,-1,-.55},{1,.92f,.78f},18);
                YardLamps.Last()->SetAttenuationRadius(417);
            }
            // Oblique light on the door leaves. Keep the reflected tube
            // from turning the teal nameplate white at reading distance.
            for(double Sign:{-1.,1.})
            {
                Lamp({320.+Sign*380.,0,332},{-Sign,0,-.48},{.82f,.97f,1},44);
                YardLamps.Last()->SetSpecularScale(.18f);
                YardLamps.Last()->SetAttenuationRadius(594.f);
            }
            // Raking light at either end of the transverse archive aisle.
            for(double Side:{-1.,1.})
            {
                Lamp({4990.,0,354.},{.77,Side,-.52},{.91f,.96f,1.f},41);
                YardLamps.Last()->SetInnerConeAngle(36.f);
                YardLamps.Last()->SetOuterConeAngle(63.f);
                YardLamps.Last()->SetSourceLength(97.f);
                YardLamps.Last()->SetSpecularScale(.45f);
            }
        }
        if(R().MapId==Fog::Hall)
        {
            auto In=[&](double X,double Y,double Z)
            {
                const bool Wing=Y!=0.;
                const auto Colour=Z<0?FLinearColor(.68f,.9f,1.f):Y>0.?FLinearColor(1.f,.79f,.53f):FLinearColor(1.f,.94f,.82f);
                Lamp({X,Y,Z},{0,Wing?.16*FMath::Sign(Y):0.,-1},Colour,
                    Z<0?52.f:Wing?62.f:58.f,Y==0.&&(X==132.||X==2280.||X==4380.));
                auto* Tube=YardLamps.Last().Get();
                Tube->SetSourceLength(84.f);
                Tube->SetOuterConeAngle(Wing?71.f:61.f);
                Tube->SetInnerConeAngle(Wing?39.f:27.f);
                Tube->SetAttenuationRadius(Z<0?478.f:Wing?764.f:681.f);
                Tube->SetSpecularScale(.33f);
            };
            In(-660,0,363);
            for(int X:{132,940,1670,2280})In(X,0,360);
            for(int X:{240,1150,2150,2990,3940,4820})for(int Side:{-1,1})In(X,1130*Side,358);
            for(int X:{3720,4380,4940})In(X,0,-42);
            // The high signs and the return stair are outside the downward beams.
            auto Guide=[&](FVector Source,FVector Target,float Cd,float Radius)
            {
                Lamp(Source,Target-Source,{.87f,.95f,1.f},Cd);
                YardLamps.Last()->SetAttenuationRadius(Radius);
                YardLamps.Last()->SetInnerConeAngle(35.f);
            };
            Guide({-660,0,360},{-381,0,301},24,465);
            Guide({2280,0,355},{2503,0,293},16,371);
            Guide({2970,0,244},{2990,0,-165},64,642);
            Guide({3720,0,-52},{3347,0,-57},30,540);
            Guide({2970,0,235},{3347,0,-57},22,616);
            for(double Side:{-1.,1.})
            {
                Guide({240.,1130.*Side,352.},{236.,1784.*Side,209.},54,983);
                Guide({1150.,1130.*Side,352.},{1270.,1784.*Side,189.},48,959);
            }
            Guide({4850,0,-59},{5110,0,-108},21,460);
            for(int Side:{-1,1})
            {
                Guide({334,0,369},{475.,542.*Side,304.},71,816);
                // Both entrances must be readable on the way back from B1.
                Lamp({1670,0,353},{300.,533.*Side,-252.},Side>0?FLinearColor(1.f,.74f,.44f):FLinearColor(.8f,.95f,1.f),148.f);
                YardLamps.Last()->SetOuterConeAngle(30.f);
                YardLamps.Last()->SetAttenuationRadius(921.f);
            }
            auto Street=[&](double X,double Y,int Side){Lamp({X,Y-108.*Side,534.},{0,-.34*Side,-1.},{1.f,.78f,.53f});};
            for(int Side:{-1,1})
            {
                for(int X:{-4170,-1250,1500,4320,7430,9070})Street(X,Side<0?-2795:2825,Side);
                for(int X:{-4070,-2190,-891,6190,8650})Street(X,630*Side,Side);
            }
        }
        if(R().MapId==Fog::Tiger)
        {
            // Correspond to the undersides of the road fixtures in District/tiger.py.
            auto Street=[&](double X,double Y,int Side)
            {
                Lamp({X,Y+108.*Side,534.},{0,.35*Side,-1.},{1.f,.78f,.53f},0.f,X==-4000.||X==5100.);
            };
            for(int X:{-3370,192,4670,8450}){Street(X,-2770,1);Street(X,2850,-1);}
            for(int X:{-4000,-1440,5100,7770}){Street(X,-525,1);Street(X+170,490,-1);}
        }
        return;
    }
    // The downward hood on each exit is 383 cm above the gate centre.
    for(int32 Gate=Fog::West;Gate<=Fog::Air;++Gate)
    {
        const FVector Back=Gate==Fog::West?FVector(1,0,0):Gate==Fog::North?FVector(0,1,0):
            Gate==Fog::Train?FVector(0,-1,0):FVector(-1,0,0);
        Lamp(Spot(Gate)+FVector(0,0,367)+Back*7.,Back*.42-FVector::UpVector,{.57f,.93f,1.f},0.f,false,96.f);
    }
    if(R().MapId==0)
    {
        // The two exit boards in transfer.py hang below the row of tubes.
        // Put the light on the underside of each actual fitting. The two
        // entrances cast moving shadows onto the loading boxes. The short
        // inner fills stay inside the open centre aisle and off the stalls.
        for(double X:{-1180.,1180.})
        {
            Lamp({X,0.,505.},{X>0. ? .16 : -.16,0.,-1.},{1.f,.76f,.48f},0.f,true,52.f);
            auto* Hood=YardLamps.Last().Get();
            Hood->SetSourceRadius(24.f);
            Hood->SetInnerConeAngle(19.f);
            Hood->SetOuterConeAngle(46.f);
            Hood->SetAttenuationRadius(805.f);
        }
        for(double X:{-611.,0.,611.})
        {
            Lamp({X,0.,614.},-FVector::UpVector,{.77f,.87f,1.f},0.f,false,47.f);
            auto* Tube=YardLamps.Last().Get();
            Tube->SetSourceRadius(19.f);
            Tube->SetOuterConeAngle(37.f);
            Tube->SetAttenuationRadius(807.f);
        }
        // North Ridge's east extension used to have luminous fixtures without
        // any spill. Follow the existing E1/E2 hoods and pole offsets in cm.
        for(double Side:{-1.,1.})
        {
            Lamp({5360.,920.*Side,275.},{-.24,0,-1},Side<0?FLinearColor(.69f,.91f,1.f):
                FLinearColor(1.f,.75f,.48f),0.f,true,48.f);
            YardLamps.Last()->SetAttenuationRadius(640);
            for(double X:{8110.,12070.})
            {
                Lamp({X,1152.*Side,534.},{0,-.32*Side,-1.},{1.f,.72f,.43f},0.f,X==8110.&&Side<0.,158.f);
                YardLamps.Last()->SetAttenuationRadius(1150);
            }
        }
        // Concealed bottom edge of the corrugated valances. The shutter and
        // exposed pavement can catch the beam, the floors above cannot.
        for(double X:{8520.,9430.,10340.})
        {
            Lamp({X-61.,-2181.,287.},{0,.16,-1.},{1.f,.78f,.56f},0.f,false,23.f);
            YardLamps.Last()->SetOuterConeAngle(61);
            YardLamps.Last()->SetAttenuationRadius(476);
        }
        return;
    }
    if(R().MapId!=1)return;
    // Positions correspond to the existing luminaires in Tools/basin.py.
    for(double Y:{-1330.,1340.})
        for(int Side:{-1,1})
        {
            // Use the near end of each long strip to rake the vertical faces.
            // Use fill on both diffuse strips. An individual hard shadow here
            // blackens the entire staff on the side behind the overhead lines.
            Lamp({3480.+194*Side,Y+133*Side,464},{.46*Side,-.38*Side,-1.},{1.f,.83f,.65f},0.f,false,97.f);
            auto* Tube=YardLamps.Last().Get();
            Tube->SetSourceLength(130.f);
            Tube->SetSpecularScale(.4f);
            Tube->SetOuterConeAngle(62.f);
            Tube->SetInnerConeAngle(36.f);
        }
    for(int X:{-1,1})for(int Y:{-1,1})
        // The two lights on the crossing side of the west control booths
        // retain moving shadows on the approach to the wet bridge deck.
        Lamp({820.*X,1010.*Y,408},{-.23*X,-.50*Y,-1.},{1.f,.68f,.37f},0.f,X<0);

    // The original shore faces the ship. The basin sees it from the west
    // across the eastern channel. Transform the entire site, including the
    // split tank and its plumes, as one assembly. Keep the entire spit
    // north of the south service bridge, with its feet at the new waterline.
    constexpr double Scale=1.32;
    const FTransform Spit(FRotator(0,90,0),FVector(9940.-28492.*Scale,-1750.,1150.*Scale-89.),FVector(Scale));
    auto Set=[&](const TCHAR* Key,FVector At=FVector::ZeroVector,double Yaw=0.,double Size=1.)
    {
        auto* Part=Make(Key);
        if(!ensure(Part))return Part;
        Part->SetCastShadow(false);
        Part->SetWorldTransform(FTransform(FRotator(0,Yaw,0),At,FVector(Size))*Spit);
        ShoreParts.Add(Part);
        return Part;
    };
    if(auto* Shore=Set(TEXT("CabinCoast06"));Shore&&FarLand)Shore->SetMaterialByName(TEXT("Peak"),FarLand);
    Set(TEXT("CabinTank06"),{-4300,-28396.91,-871.38},180.);
    Set(TEXT("CabinTank06"),{-1950,-28522.41,-1100},153.,400./520.);
    for(const TCHAR* Key:{TEXT("CabinFire06"),TEXT("CabinSmoke06")})
        if(auto* Part=Set(Key))
        {
            if(ShoreEffects.IsEmpty())Part->SetTranslucentSortPriority(1);
            auto* Effect=Part->CreateDynamicMaterialInstance(0);
            if(ensure(Effect))ShoreEffects.Add(Effect);
        }
}

void AFogRun::LightWatch(float Day)
{
    const float Night=1.f-FMath::SmoothStep(.07f,.94f,Day);
    for(int32 Idx=0;Idx<YardLamps.Num();++Idx)
    {
        auto* Lamp=YardLamps[Idx].Get();
        const float Power=IndoorPower[Idx]>0.f?IndoorPower[Idx]:Night*NightPower[Idx];
        if(!FMath::IsNearlyEqual(Lamp->Intensity,Power))Lamp->SetIntensity(Power);
        if(Lamp->IsVisible()!=(Power>.001f))Lamp->SetVisibility(Power>.001f);
    }
}

// Never reveal a rival or a teammate through cover. A free-look camera
// must not be able to identify someone the character cannot see.
bool AFogRun::CrewMarker(const FFogRunner& Observer,const FFogRunner& Subject,const FVector& Eye,FVector& Out)const
{
    if(!Observer.IsActive()||!Subject.IsActive()||!Observer.Together(Subject)||
       !Observer.Body.IsValid()||!Subject.Body.IsValid())return false;
    auto* Peer=Subject.Body.Get();
    const auto Head=Peer->FieldEye();
    const double Limit=1900.-850.*Fog::FogFront(R());
    if(FVector::DistSquared(Head,Eye)>Limit*Limit)return false;
    FHitResult Obstruction;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FogCrewLight),false,Observer.Body.Get());
    if(GetWorld()->LineTraceSingleByChannel(Obstruction,Eye,Head,ECC_Visibility,Query)&&
       Obstruction.GetActor()!=Peer)return false;
    Out=Head+FVector(0,0,30);
    return true;
}
