// YARD-43 measured world positions (cm). 100+ tags belong to the new furniture.
// The -1 seats use existing platform collision and cannot grant reach through other objects.
// North (map id 0)
const FRoomMesh YardNorthModels[]={
    {TEXT("SM_RepairBench"), FVector(4483,-1530,0), 180},  // N-SHED-1
};
const FRoomBox YardNorthSolids[]={
    {FVector(4483,-1530,85), FVector(38,90,5), 100},
    {FVector(4516,-1446,40), FVector(3.5,3.5,40), 100},
    {FVector(4516,-1614,40), FVector(3.5,3.5,40), 100},
    {FVector(4450,-1446,40), FVector(3.5,3.5,40), 100},
    {FVector(4450,-1614,40), FVector(3.5,3.5,40), 100},
    {FVector(4483,-1530,17.2), FVector(33,86.5,2.2), 100},
    {FVector(4515.3,-1530,21), FVector(0.7,83,3), 100},
    {FVector(4450.7,-1530,21), FVector(0.7,83,3), 100},
    {FVector(4481,-1588,72), FVector(34,22,8), 100},
    {FVector(4519.5,-1530,113), FVector(1.5,89,23), 100},
    {FVector(4516.75,-1533,110.75), FVector(1.25,63,4.75), 100},
    {FVector(4512.6,-1530,123.3), FVector(5.8,89,5), 100},
    {FVector(4507.4,-1530,130.25), FVector(0.6,89,1.95), 100},
    {FVector(4456.25,-1458,100.25), FVector(11.75,7.5,10.25), 100},
};
const FRoomSlot YardNorthSlots[]={
    {EPlace::Counter, 100, FVector(4477,-1494,90), FVector(0,180,0), FVector(4453,-1512,90), FVector(4501,-1476,122), FVector(4409,-1494,0)},  // N-SHED-1.top_1
    {EPlace::Counter, 100, FVector(4477,-1538,90), FVector(0,180,0), FVector(4453,-1556,90), FVector(4501,-1520,122), FVector(4409,-1538,0)},  // N-SHED-1.top_2
    {EPlace::Counter, 100, FVector(4477,-1582,90), FVector(0,180,0), FVector(4453,-1600,90), FVector(4501,-1564,122), FVector(4409,-1582,0)},  // N-SHED-1.top_3
    {EPlace::Lower, 100, FVector(4483,-1490,19.4), FVector(0,180,0), FVector(4459,-1518,19.4), FVector(4507,-1462,45.4), FVector(4409,-1490,0)},  // N-SHED-1.shelf_1
    {EPlace::Lower, 100, FVector(4483,-1570,19.4), FVector(0,180,0), FVector(4459,-1598,19.4), FVector(4507,-1542,45.4), FVector(4409,-1570,0)},  // N-SHED-1.shelf_2
    {EPlace::Rail, 100, FVector(4512.6,-1486,128.3), FVector(0,180,0), FVector(4508.4,-1508,128.3), FVector(4517.5,-1464,142.3), FVector(4409,-1486,0)},  // N-SHED-1.rail_1
    {EPlace::Rail, 100, FVector(4512.6,-1574,128.3), FVector(0,180,0), FVector(4508.4,-1596,128.3), FVector(4517.5,-1552,142.3), FVector(4409,-1574,0)},  // N-SHED-1.rail_2
    {EPlace::Seat, -1, FVector(-3244,-2614,53.5), FVector(0,90,0), FVector(-3282,-2638,53.5), FVector(-3206,-2590,83.5), FVector(-3244,-2547,0)},  // N-WAIT-1.seat_1
    {EPlace::Seat, -1, FVector(-3348,-2614,53.5), FVector(0,90,0), FVector(-3386,-2638,53.5), FVector(-3310,-2590,83.5), FVector(-3348,-2547,0)},  // N-WAIT-1.seat_2
    {EPlace::Seat, -1, FVector(-1752,-2614,53.5), FVector(0,90,0), FVector(-1790,-2638,53.5), FVector(-1714,-2590,83.5), FVector(-1752,-2547,0)},  // N-WAIT-2.seat_1
    {EPlace::Seat, -1, FVector(-1856,-2614,53.5), FVector(0,90,0), FVector(-1894,-2638,53.5), FVector(-1818,-2590,83.5), FVector(-1856,-2547,0)},  // N-WAIT-2.seat_2
    {EPlace::Seat, -1, FVector(-3348,-2046,53.5), FVector(0,-90,0), FVector(-3386,-2070,53.5), FVector(-3310,-2022,83.5), FVector(-3348,-2113,0)},  // N-WAIT-3.seat_1
    {EPlace::Seat, -1, FVector(-3244,-2046,53.5), FVector(0,-90,0), FVector(-3282,-2070,53.5), FVector(-3206,-2022,83.5), FVector(-3244,-2113,0)},  // N-WAIT-3.seat_2
    {EPlace::Seat, -1, FVector(-1856,-2046,53.5), FVector(0,-90,0), FVector(-1894,-2070,53.5), FVector(-1818,-2022,83.5), FVector(-1856,-2113,0)},  // N-WAIT-4.seat_1
    {EPlace::Seat, -1, FVector(-1752,-2046,53.5), FVector(0,-90,0), FVector(-1790,-2070,53.5), FVector(-1714,-2022,83.5), FVector(-1752,-2113,0)},  // N-WAIT-4.seat_2
};

// Basin (map id 1)
const FRoomMesh YardBasinModels[]={
    {TEXT("SM_RepairBench"), FVector(-4160,-1584,0), 90},  // B-SHED-1
    {TEXT("SM_WaitingBench"), FVector(-640,3880,0), -90},  // B-WAIT-1
    {TEXT("SM_WaitingBench"), FVector(-856,3880,0), -90},  // B-WAIT-2
};
const FRoomBox YardBasinSolids[]={
    {FVector(-4160,-1584,85), FVector(90,38,5), 100},
    {FVector(-4076,-1617,40), FVector(3.5,3.5,40), 100},
    {FVector(-4244,-1617,40), FVector(3.5,3.5,40), 100},
    {FVector(-4076,-1551,40), FVector(3.5,3.5,40), 100},
    {FVector(-4244,-1551,40), FVector(3.5,3.5,40), 100},
    {FVector(-4160,-1584,17.2), FVector(86.5,33,2.2), 100},
    {FVector(-4160,-1616.3,21), FVector(83,0.7,3), 100},
    {FVector(-4160,-1551.7,21), FVector(83,0.7,3), 100},
    {FVector(-4218,-1582,72), FVector(22,34,8), 100},
    {FVector(-4160,-1620.5,113), FVector(89,1.5,23), 100},
    {FVector(-4163,-1617.75,110.75), FVector(63,1.25,4.75), 100},
    {FVector(-4160,-1613.6,123.3), FVector(89,5.8,5), 100},
    {FVector(-4160,-1608.4,130.25), FVector(89,0.6,1.95), 100},
    {FVector(-4088,-1557.25,100.25), FVector(7.5,11.75,10.25), 100},
    {FVector(-640,3878.5,41.45), FVector(93,22.5,3.55), 101},
    {FVector(-640,3902,65.5), FVector(93,8,20.5), 101},
    {FVector(-728,3880,21), FVector(5,25,21), 101},
    {FVector(-640,3880,21), FVector(5,25,21), 101},
    {FVector(-552,3880,21), FVector(5,25,21), 101},
    {FVector(-728,3881.5,54.3), FVector(1.6,22.1,9.3), 101},
    {FVector(-552,3881.5,54.3), FVector(1.6,22.1,9.3), 101},
    {FVector(-670,3878.25,53.65), FVector(2,17.75,8.65), 101},
    {FVector(-610,3878.25,53.65), FVector(2,17.75,8.65), 101},
    {FVector(-640,3899,14), FVector(90,1.8,1.8), 101},
    {FVector(-856,3878.5,41.45), FVector(93,22.5,3.55), 102},
    {FVector(-856,3902,65.5), FVector(93,8,20.5), 102},
    {FVector(-944,3880,21), FVector(5,25,21), 102},
    {FVector(-856,3880,21), FVector(5,25,21), 102},
    {FVector(-768,3880,21), FVector(5,25,21), 102},
    {FVector(-944,3881.5,54.3), FVector(1.6,22.1,9.3), 102},
    {FVector(-768,3881.5,54.3), FVector(1.6,22.1,9.3), 102},
    {FVector(-886,3878.25,53.65), FVector(2,17.75,8.65), 102},
    {FVector(-826,3878.25,53.65), FVector(2,17.75,8.65), 102},
    {FVector(-856,3899,14), FVector(90,1.8,1.8), 102},
};
const FRoomSlot YardBasinSlots[]={
    {EPlace::Counter, 100, FVector(-4124,-1578,90), FVector(0,90,0), FVector(-4142,-1602,90), FVector(-4106,-1554,122), FVector(-4124,-1510,0)},  // B-SHED-1.top_1
    {EPlace::Counter, 100, FVector(-4168,-1578,90), FVector(0,90,0), FVector(-4186,-1602,90), FVector(-4150,-1554,122), FVector(-4168,-1510,0)},  // B-SHED-1.top_2
    {EPlace::Counter, 100, FVector(-4212,-1578,90), FVector(0,90,0), FVector(-4230,-1602,90), FVector(-4194,-1554,122), FVector(-4212,-1510,0)},  // B-SHED-1.top_3
    {EPlace::Lower, 100, FVector(-4120,-1584,19.4), FVector(0,90,0), FVector(-4148,-1608,19.4), FVector(-4092,-1560,45.4), FVector(-4120,-1510,0)},  // B-SHED-1.shelf_1
    {EPlace::Lower, 100, FVector(-4200,-1584,19.4), FVector(0,90,0), FVector(-4228,-1608,19.4), FVector(-4172,-1560,45.4), FVector(-4200,-1510,0)},  // B-SHED-1.shelf_2
    {EPlace::Rail, 100, FVector(-4116,-1613.6,128.3), FVector(0,90,0), FVector(-4138,-1618.5,128.3), FVector(-4094,-1609.4,142.3), FVector(-4116,-1510,0)},  // B-SHED-1.rail_1
    {EPlace::Rail, 100, FVector(-4204,-1613.6,128.3), FVector(0,90,0), FVector(-4226,-1618.5,128.3), FVector(-4182,-1609.4,142.3), FVector(-4204,-1510,0)},  // B-SHED-1.rail_2
    {EPlace::Seat, 101, FVector(-699,3876,45), FVector(0,-90,0), FVector(-719,3858,45), FVector(-679,3891,75), FVector(-699,3819,0)},  // B-WAIT-1.seat_1
    {EPlace::Seat, 101, FVector(-640,3876,45), FVector(0,-90,0), FVector(-660,3858,45), FVector(-620,3891,75), FVector(-640,3819,0)},  // B-WAIT-1.seat_2
    {EPlace::Seat, 101, FVector(-581,3876,45), FVector(0,-90,0), FVector(-601,3858,45), FVector(-561,3891,75), FVector(-581,3819,0)},  // B-WAIT-1.seat_3
    {EPlace::Under, 101, FVector(-684,3877,0), FVector(0,-90,0), FVector(-706,3860,0), FVector(-662,3894,30), FVector(-684,3819,0)},  // B-WAIT-1.under_1
    {EPlace::Under, 101, FVector(-596,3877,0), FVector(0,-90,0), FVector(-618,3860,0), FVector(-574,3894,30), FVector(-596,3819,0)},  // B-WAIT-1.under_2
    {EPlace::Seat, 102, FVector(-915,3876,45), FVector(0,-90,0), FVector(-935,3858,45), FVector(-895,3891,75), FVector(-915,3819,0)},  // B-WAIT-2.seat_1
    {EPlace::Seat, 102, FVector(-856,3876,45), FVector(0,-90,0), FVector(-876,3858,45), FVector(-836,3891,75), FVector(-856,3819,0)},  // B-WAIT-2.seat_2
    {EPlace::Seat, 102, FVector(-797,3876,45), FVector(0,-90,0), FVector(-817,3858,45), FVector(-777,3891,75), FVector(-797,3819,0)},  // B-WAIT-2.seat_3
    {EPlace::Under, 102, FVector(-900,3877,0), FVector(0,-90,0), FVector(-922,3860,0), FVector(-878,3894,30), FVector(-900,3819,0)},  // B-WAIT-2.under_1
    {EPlace::Under, 102, FVector(-812,3877,0), FVector(0,-90,0), FVector(-834,3860,0), FVector(-790,3894,30), FVector(-812,3819,0)},  // B-WAIT-2.under_2
};
