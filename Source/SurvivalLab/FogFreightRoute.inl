// Start at the shop once. From here onward only normal movement, turning,
// stamina and camera are used. Out and back take opposite sides of the cargo.
if(Through)
{
    struct FMark { double X,Y; const TCHAR* Picture; };
    const FMark Path[]={
        {9600,-290,nullptr},{9790,-82,TEXT("01-market")},{11370,-35,TEXT("02-east")},
        {13500,68,TEXT("03-tunnel")},{15430,40,TEXT("04-arrival")},{16210,-120,TEXT("05-clock")},
        {17090,-218,TEXT("06-cover")},{18120,-70,nullptr},{19180,145,TEXT("07-apron")},
        {20250,190,nullptr},{21230,179,TEXT("08-platform")},
        {20200,177,TEXT("09-west")},{18200,240,nullptr},{17480,416,TEXT("10-stack")},
        {16890,375,TEXT("11-back")},{16000,-100,nullptr},{14250,-170,TEXT("12-gate")},
        {12750,-50,TEXT("13-north")},{11050,-35,TEXT("14-stairs")},{9590,-110,nullptr},
        {9600,-1870,nullptr}
    };
    static int Mark=0,Frames=0,Contact=0;
    static bool Moving=false;
    static float Pause=0;
    static double Top=0.,Gap=0.;
    const FVector Datum(FromYard?-20500.:0.,0.,0.);
    if(Stage==1)
    {
        if(Elapsed<.6f)return;
        if(!Guard(V->Ledger.Expeditions==1&&!S.bPractice&&Bridge.FromTiger()==FromYard&&
            (FromYard?FVector::Dist2D(Feet,{730.,179.,0.})<35.:Feet.X<9700.&&Feet.Y< -1750.)&&
            FMath::Abs(Feet.Z)<4.&&Ch->View==ERidgeCamera::Eye,TEXT("real departure in first person")))return;
        if(Sprint!=bSprintLock)Press(EKeys::CapsLock);
        P.Last=Feet;Advance();return;
    }
    ++Frames;
    Top=FMath::Max(Top,Ch->GetVelocity().Size2D());
    Gap=FMath::Max(Gap,FVector::Dist(Feet,P.Last));
    P.Last=Feet;
    if(Elapsed>115.f||Gap>35.||Bridge.IsFailed()||FMath::Abs(Feet.Z)>5.||
        !Ch->GetCharacterMovement()->IsMovingOnGround()||Ch->View!=ERidgeCamera::Eye||
        Run->Player().Exit!=INDEX_NONE||Run->Player().Waiting>0.f||
        (FromYard?Feet.X<=-5601.&&!Bridge.IsOpen():Feet.X>=14901.&&(!Bridge.IsOpen()||!Run->InFreightYard())))
    {
        UE_LOG(LogTemp,Display,TEXT("ROAD_BREAK mark=%d at=%s gap=%.2f exit=%d wait=%.3f time=%.3f"),
            Mark,*Feet.ToString(),Gap,Run->Player().Exit,Run->Player().Waiting,Elapsed);
        Capture(TEXT("road-fault"));Guard(false,TEXT("continuous support, no exit counting or other camera"));return;
    }
    if(Mark==UE_ARRAY_COUNT(Path))
    {
        UE_LOG(LogTemp,Display,TEXT("ROAD_RETURN marks=%d frames=%d gap=%.2f top=%.2f tests=%d at=%s"),
            Mark,Frames,Gap,Top,Contact,*Feet.ToString());
        Require(Contact==10&&Bridge.Requests==1&&Frames>700&&Top>(Sprint?410.:200.)&&
            (Sprint||Top<390.)&&V->Ledger.Expeditions==1,TEXT("concourse, two flanks and return in one field session"));
        EndBench();return;
    }
    const int Waypoint=(Mark+(FromYard?11:0))%UE_ARRAY_COUNT(Path);
    const auto& Aim=Path[Waypoint];
    const FVector Direction=Datum+FVector(Aim.X,Aim.Y,Feet.Z)-Feet;
    if(Direction.Size2D()<31.&&!Pause)
    {
        if(Moving)Inject(EKeys::W,false);
        Moving=false;
        // Probe the actual registered shopfronts, both clocks and far-side cover.
        if(Waypoint==6)
        {
            FCollisionQueryParams Query(SCENE_QUERY_STAT(FogFace),false,Ch);
            const FVector Sections[][2]={
                {{8520,-1910,158},{8520,-2570,158}},{{9430,-1910,158},{9430,-2570,158}},
                {{10340,-1910,158},{10340,-2570,158}},{{11015,0,170},{11015,-550,170}},
                {{16590,-2480,161},{16590,-3180,161}},{{17508,-2480,161},{17508,-3180,161}},
                {{18426,-2480,161},{18426,-3180,161}},{{17780,-400,160},{17780,-1200,160}},
                {{16800,95,100},{17100,95,100}},{{20800,-140,97},{20610,-140,97}}
            };
            for(const auto& Ray:Sections)
            {
                FHitResult Hit;
                bool Ok=GetWorld()->LineTraceSingleByChannel(Hit,Datum+Ray[0],Datum+Ray[1],ECC_Visibility,Query);
                UE_LOG(LogTemp,Display,TEXT("ROAD_OCCLUDER id=%d hit=%d at=%s"),Contact,Ok,*Hit.ImpactPoint.ToString());
                if(!Guard(Ok&&Cast<ARidgeBarrier>(Hit.GetActor())&&Hit.Distance>20.&&Hit.Distance<500.,
                    TEXT("opaque measured street and cargo collision")))return;
                ++Contact;
            }
        }
        if(!Aim.Picture){++Mark;return;}
        Pause=Elapsed+.45f;
    }
    if(Pause)
    {
        const FMark& Next=Path[(Waypoint+1)%UE_ARRAY_COUNT(Path)];
        const double Yaw=(Datum+FVector(Next.X,Next.Y,Feet.Z)-Feet).Rotation().Yaw;
        SetControlRotation({Waypoint==5?8.:-5.,Yaw,0.});
        if(Elapsed>=Pause){Capture(Aim.Picture);Pause=0.f;++Mark;}
        return;
    }
    SetControlRotation(FRotator(-4.,Direction.Rotation().Yaw,0.));
    if(!Moving){Inject(EKeys::W,true);Moving=true;}
    return;
}
