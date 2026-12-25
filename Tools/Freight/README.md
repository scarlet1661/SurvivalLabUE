# O08　可进入的货柜

北岭、沉泵湾各放一只，入口朝向本地 −X。在地图中按 `FogFreight.inl` 的位置生成。不要把原有承重箱堆替换成空箱。`FogFreightDoors.cpp` 挂接左右门、导座和四根锁杆，共用一套材质。单机按交互键切换单扇门的全开与半开，朝着门扇且在 180 厘米内才提示。人挡在扇区内时停止，重按可反向。共享回合维持全开。桌子、各个拾取物和候车椅独立。

## 本机复建

从游戏根目录执行，原模和导出中间件留在本地，玩家仅需要 Content 下的资产。复用 T0003 已生成的 `../FoglineArt/O08-Yard/O08-Yard.glb`、`reference.png` 与 `receipt.json`。原模为 4,997,120 三角面。不要覆盖原件。

1. Blender 5.2 后台运行 `Tools/WatchCraft/reduce.py -- ../FoglineArt/O08-Yard/O08-Yard.glb Saved/Freight`。参数为脚本名及双横线后的实参。
2. Python 运行 `Tools/WatchCraft/textures.py ../FoglineArt Saved/Freight --freight`，保留 4096 方图和独立法线、ORM 通道。
3. Blender 后台运行 `Tools/Freight/fit.py -- Saved/Freight`。仅对上述哈希匹配的副本按实测断面校正透视。按连通性识别内外两层，校正内后壁位置，去掉封在夹层里的多余碎片，再以两扇门各自的轴心导出。合页的轴销随框固定，轴套随门转动。左右门轴中心为 (−309, ±117) 厘米，密封条随门旋转。再运行 `Tools/Finish/freight.py` 检查 9 个剖面、导座间隙、两门全程和复位。全闭只用于离线扫掠。结果在 `Saved/Freight/sweep.json` 和 `Saved/RidgeProof/FreightParts`。
4. UE 5.9 用 Python 命令行运行 `Tools/Freight/import_yard.py`，在新进程运行 `Tools/validate_content.py` 核对九个资产、材料引用与尺寸。模型不自带封口的凸包，墙顶、门、桌与地面分别以实测盒体参与碰撞。
5. 用 `Tools/Check.ps1 -Case Repair` 及其 `-KitBasin` 版本，以不同的 `-Suffix`、`-ProofGroup` 和 `-YardSeed` 检查行走、遮挡、逐件拾取和 F6 重入。候车椅的高价值物另验站位和价值。
