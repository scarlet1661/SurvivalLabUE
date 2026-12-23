// All dimensions are in cm. These are openings onto an existing lane, not
// replacements for the solid stacks which have a load above or behind them.
// The short open end faces local -X. Only 0 / 180 yaw is used by AABB navigation.
FTransform FreightFrame(int Map)
{
    return Map?FTransform(FRotator(0,180,0),FVector(-4500,-2580,0)):
               FTransform(FVector(2580,1540,0));
}
const FRoomMesh FreightModels[]={
    {TEXT("SM_FreightShell"),{0,0,0},0,true},
    {TEXT("SM_FreightLeft"),{-309,-117,0},0,true},
    {TEXT("SM_FreightRight"),{-309,117,0},0,true},
    {TEXT("SM_RepairBench"),{244,0,15},180}
};
TArray<FRoomBox,TInlineAllocator<40>> FreightSolids()
{
    TArray<FRoomBox,TInlineAllocator<40>> Bounds;
    // Keep the threshold below a normal walking step. Side and ceiling
    // traces block gunfire and looting but never close the mouth of the box.
    Bounds.Add({{0,0,7.5},{303,122,7.5},111});
    Bounds.Add({{0,0,253},{303,122,6},111});
    Bounds.Add({{298,0,131},{5,113,116},111});
    for(double Side:{-1.,1.})
    {
        Bounds.Add({{0,117*Side,131},{303,5,116},111});
        Bounds.Add({{-297,108*Side,131},{6,4,116},111});
        // Fixed-open leaves sit on the projected hinge line, clear of the jamb.
        Bounds.Add({{-309.5,174.3*Side,129.5},{4.4,59.3,122.5},111});
    }
    // The workbench is the identical independent mesh, including its lower
    // shelf, drawer and uprights. Move the measured bounds to the plywood.
    for(auto Box:YardNorthSolids)
    {
        Box.At+=FVector(244,0,15)-YardNorthModels[0].At;
        Box.Fixture=110;
        Bounds.Add(Box);
    }
    return Bounds;
}
FRoomSlot FreightTop(int Index)
{
    FRoomSlot Result=YardNorthSlots[Index];
    const FVector Offset=FVector(244,0,15)-YardNorthModels[0].At;
    Result.At+=Offset;Result.Min+=Offset;Result.Max+=Offset;Result.Stand+=Offset;
    Result.Fixture=110;
    return Result;
}
const FRoomSlot FreightSlots[]={FreightTop(0),FreightTop(1),FreightTop(2)};
