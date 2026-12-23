// A separate perimeter armoury on each map. Only 0/180 yaw: collision and
// the route grid share axis-aligned bounds. All measurements are in cm.
FTransform LockupFrame(int Map)
{
    return Map?FTransform(FVector(3180,3200,0)):
               FTransform(FRotator(0,180,0),FVector(-2085,-3340,0));
}
const FVector CabinetOffset(-70,79,0);
const FRoomMesh LockupModels[]={
    Models[0],Models[1], // same shed and bare steel table, no tools over the loose gun
    {TEXT("SM_ArmsLockers06"),CabinetOffset,0},
    {TEXT("SM_ArmsSign06"),{-205,-306.8,309},-90},
    {TEXT("SM_ArmsSign06"),{401.8,135,309},0}
};

TArray<FRoomBox> LockupSolids()
{
    TArray<FRoomBox> Bounds;
    Bounds.Reserve(UE_ARRAY_COUNT(Solids)+12);
    for(auto Box:Solids)
    {
        if(Box.Fixture!=0&&Box.Fixture!=1)continue;
        Box.Fixture+=120;
        Bounds.Add(Box);
    }
    // Individual side walls, undertray, backing and shutter. A full-height
    // rectangular blocker would mask the visible rifles from the aisle.
    for(double X:{137.,237.})
    {
        auto Block=[&](const FVector& At,const FVector& Half)
        {
            Bounds.Add({CabinetOffset+FVector(X,0,0)+At,Half,122});
        };
        Block({0,178.5,40.55},{49,21.5,40.55});
        Block({0,178.5,197.9},{49,21.5,17.1});
        Block({0,199,131},{49,1,50});
        Block({0,188,151},{46,2.1,2.5});
        for(double Side:{-47.5,47.5})Block({Side,178.5,131},{1.5,21.5,50});
    }
    Bounds.Add({CabinetOffset+FVector(137,143.5,55),{46,13.5,12},122});
    Bounds.Add({CabinetOffset+FVector(137,131,70),{46,1,3},122});
    return Bounds;
}

void LightLockers(AFogRun& Run,const FTransform& Frame)
{
    // The existing strips inside 06 A/B retain their direction and colour.
    for(const auto& Lamp:Cabin06::Lights)
    {
        if(Lamp.Kind!=Cabin06::ELight::Rect||Lamp.At.Y!=169||Lamp.At.Z!=179)continue;
        auto* Light=NewObject<URectLightComponent>(&Run,NAME_None,RF_Transient);
        Light->SetWorldLocationAndRotation(Frame.TransformPosition(CabinetOffset+Lamp.At),
            Frame.TransformVector(Lamp.Direction).Rotation());
        Light->SetSourceWidth(Lamp.Size.X);
        Light->SetSourceHeight(Lamp.Size.Y);
        Light->SetAttenuationRadius(Lamp.Radius);
        Light->SetIntensityUnits(ELightUnits::Lumens);
        Light->SetIntensity(Lamp.Lumens*.005f);
        Light->SetLightColor(Lamp.Color);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    }
}

FRoomSlot CabinetSite(const Cabin06::FSite& Anchor,bool Short)
{
    // Field drawer travels 9 cm farther and the foam sits 7 cm higher.
    const FVector A=CabinetOffset+Anchor.At+(Short?FVector(0,-9,7):FVector::ZeroVector);
    const auto& R=Anchor.Rotation;
    const FVector Centre(A.X,A.Y,Short?67.:81.1);
    const FVector Span=Short?FVector(11.5,8.4,0):FVector(19,20,0);
    return {Short?EPlace::Drawer:EPlace::Cabinet,122,A,{R.Pitch,R.Yaw,R.Roll},
        Centre-Span,Centre+Span+FVector(0,0,Short?6.:99.7),{A.X,A.Y-(Short?61.:89.),0}};
}
FRoomSlot TableRifle(double Yaw)
{
    // Keep the gun clear of the left vice and the backboard. The high
    // points of the exposed metal scratches reach 0.7 mm above the top.
    const FVector A(-218.5,236,90.07);
    return {EPlace::TableGun,121,A,{0,Yaw,90},A-FVector(70,28,0),A+FVector(70,28,20),{A.X,165,0}};
}
const FRoomSlot ArmsSlots[]={
    CabinetSite(Cabin06::WeaponLong[1],false),CabinetSite(Cabin06::WeaponLong[2],false),
    CabinetSite(Cabin06::WeaponLong[3],false),CabinetSite(Cabin06::WeaponLong[6],false),
    CabinetSite(Cabin06::WeaponLong[7],false),CabinetSite(Cabin06::WeaponLong[8],false),
    CabinetSite(Cabin06::WeaponShort[0],true),CabinetSite(Cabin06::WeaponShort[1],true),
    CabinetSite(Cabin06::WeaponShort[2],true),TableRifle(0),TableRifle(180)
};
