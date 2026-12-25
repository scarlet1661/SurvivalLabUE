# Windows 低画质的样件筛选与实测

日期为 2026-12-25。上架、免费入库、取得文件、导入、成品通过和投入地图分开记录。评级先看分值和评价人数，下载量没有公开数据时保留未知。实拍有错误就淘汰，不能用高分豁免。所有原件和中间资产留在本机。

## 选材记录

| 来源 | 可查口碑或热度 | 文件和结论 |
| --- | --- | --- |
| [Industry Props Pack 6](https://www.fab.com/listings/b5603e44-e1b0-4346-9c3d-04887aa9f87d) | Fab 4.8 / 5，219 条评分，下载量未显示 | 已取得 UE 5.9 原包，94 文件，192,958,008 字节。10 件网格已在 UE 5.9 读取并测量。 |
| [Factory Environment Collection](https://www.fab.com/listings/2ee66462-8c2b-4303-892c-83f7fc0d9b3e) | Fab 4.8 / 5，143 条评分，下载量未显示 | 已取得 UE 5.6 原包，2,125 文件，9,349,903,643 字节。34 件网格已在 UE 5.9 读取并测量，不能据此推断整包兼容。 |
| [B07 v1](https://www.fab.com/listings/c6bb7920-0b3f-4138-8adc-421125c94f3b) | Fab 尚未评分，下载量未显示 | 淘汰。厂房锈斑失真，柜门后只有封板。不进地图、不再烘焙。 |
| [Power Box 01](https://polyhaven.com/a/power_box_01) | 42,423 次下载，未提供星级 | Rico Cilliers 建模与贴图，Yann Kervran 绑定。配电箱原轴及拨杆，可见内部开关和安全标贴。 |
| [Concrete Wall 003](https://polyhaven.com/a/concrete_wall_003) | 110,633 次下载，未提供星级 | Dimitrios Savva 摄影，Rico Cilliers 处理。墙体 3 米平铺。 |
| [Hangar Concrete Floor](https://polyhaven.com/a/hangar_concrete_floor) | 47,849 次下载，未提供星级 | Dimitrios Savva 制作。地面 2 米平铺。 |

Fab 条目按商品页的 [Standard License](https://www.fab.com/eula) 管理。已入库的 UE 原包须通过 [Epic 的官方入口](https://dev.epicgames.com/documentation/fab/purchasing-and-downloading-assets-in-fab) 获取。禁止把这些原件纳入公开源码。Poly Haven 三件的下载统计由[官方 API](https://polyhaven.com/our-api) 的 info 实测，网格和材质采用 [CC0](https://polyhaven.com/license)。没有把不同网站的数据拼成一个评分。

## 复现

本工具只做离屏隔离测试，不加载展示地图。常规客户端不需要账号或样件。用 Unreal Engine 5.9、Blender 5.2、Python 3.13 和 Pillow。在本机素材目录的三个同名子目录放入对应的 2K Diffuse JPG、DirectX Normal PNG 和 ARM JPG。配电箱还需要原版 2K FBX。文件名与核对值见 prepare.py。源文件如有更新，先核对来源及变化。

在工程根目录运行，变量指向本机工具和素材目录。新检出先构建编辑器目标，选择没有使用过的测试标签。Base、Base-Cooked、Sample、Sample-Cooked 必须使用全新目录。若上次试验有残留，请先核对并移走旧的隔离输出。比较脚本检查样件全量文件名，额外烘焙的废弃模型视为失败。

```powershell
& $blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/FabTrial/prepare.py -- $library
& "$engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$PWD/SurvivalLab.uproject" "-ExecutePythonScript=$PWD/Tools/FabTrial/import_sample.py" -unattended -RenderOffscreen -NoSound -NoLiveCoding -NoSaveConfig -NoSplash -NoP4 -d3d11
& ./Tools/Package.ps1 -Engine $engine -Destination "$PWD/Saved/FabTrial/Base" -FileCache
& ./Tools/FabTrial/Run.ps1 -Base -Label C01
& ./Tools/Package.ps1 -Engine $engine -Destination "$PWD/Saved/FabTrial/Sample" -FileCache -LocalFabTrial
& ./Tools/FabTrial/Run.ps1 -Label S01
& ./Tools/FabTrial/Run.ps1 -Label H01 -High
& $python -I -B -X utf8 Tools/FabTrial/compare.py C01 S01 H01
```

材质编译使用真实渲染器，勿选 NullRHI。检查 Relay_IMPORT_OK、RIDGE_PACKAGE_OK、RIDGE_END 的 failed=0 和每一步的退出码。三套图由五件共享。DirectX 法线不翻绿，AO、粗糙度和金属度分别从线性掩码红绿蓝通道读取，颜色用 sRGB。参考 [UE 静态网格导入约定](https://dev.epicgames.com/documentation/en-us/unreal-engine/fbx-static-mesh-pipeline-in-unreal-engine)，每个活动件单独导出局部原点和一组简化 UCX。检查成品内实际加载、射线阻挡、开关与复位画面。比较游戏程序哈希和 Paks 目录总字节。显存按九张贴图的已驻留与全链字节统计，不代表整机显存。

## 北岭装卸样段

`RidgeYardWalk` 是本地离屏练习对照。默认关闭。它只在编辑器构建、单人练习、北岭及独立的 `Test_Fog_Yard*` 档下工作。对照和改造都将同一个实物补给箱从东通道移入南棚，暂停对手决策，仅在出发点摆位一次，后续由角色移动组件行走。保持模型比例、视角和曝光，进门、按 F 搜箱、选件并按 Enter、按 G 返回、走侧门离开，最后到东门按 F 候乘。使用原有存货、碰撞、候乘计时与撤离结算。

用各自已获许可的原包，放在未跟踪的 `Saved/FabTrial/FabInbox/FreePacks` 下。厂房的网格、材质、纹理从 `FactoryCollection/Content` 读取，道具从 `IndustryProps6/Content/IndustryPropsPack6` 读取。仅临时挂载所需目录，不加载演示关卡，不复制进 Content。商品原件不得随代码提交。参考[货区人行分流示例](https://www.hse.gov.uk/workplacetransport/loading.htm)核对行程，装卸面留在库棚侧，旅客从两条货道之间的尽头候乘。

东门对照继续使用原站台外壳、两扇门的枢轴和候乘计时。样段移除原门后遮板，沿轨道方向安放长椅，给站立处补扶手、吊带和回港标识，参照[东京都列车内景示意](https://www.bousai.metro.tokyo.lg.jp/_res/projects/default_project/_page_/001/008/046/01_n.pdf#page=18)。改造仅用于观察门后纵深，玩家在候乘圈完成撤离，仍不能自由登车。先从已有站台源件输出本地变体，只导入自有车厢和门扇到被忽略的 FoglineLocalFab/Yard 下，其余地图和站台不替换。

```powershell
& $blender -b --factory-startup --disable-autoexec --python-exit-code 1 -P Tools/waystation.py -- "$PWD/Saved/FabTrial/Yard" --yard-trial
& "$engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$PWD/SurvivalLab.uproject" "-ExecutePythonScript=$PWD/Tools/FabTrial/import_yard.py" -unattended -RenderOffscreen -NoSound -NoSplash -NoP4 -NoLiveCoding -NoSaveConfig -d3d11
```

在已经构建的工程根目录使用 UnrealEditor-Cmd.exe，加上项目绝对路径及以下参数，每轮改用唯一的 Yard 开头标签。第一轮用 `-RidgeYardMeasure` 核对网格尺寸、材质槽和简化碰撞。原景对照不加测量参数，改造组另加 `-RidgeYardFab`。两组各自预热后再加 `-RidgeYardTiming` 关闭存图，比较从出发到结算的实际帧间隔。仿真步长固定为 1/30 秒，实测耗时取平台计时器，不能直接外推成 Shipping 版本帧率。

```text
-game -RidgeFog -RidgeKit -RidgeYardWalk -RidgeLightHour=10 -RidgeSlot=YardA -RidgeProofGroup=YardA
-UseFixedTimeStep -FPS=30 -ResX=1280 -ResY=720 -windowed -ForceRes -d3d11 -RenderOffscreen
-unattended -NoSound -NoSplash -NoP4 -NoLogWindow -NoLiveCoding -NoVSync -NoMovies -NoSaveConfig
```

检查 `RIDGE_END` 为零失败，`YARD_SHOT` 的机位一致，`YARD_DONE` 的路程、最长单步和物资种类匹配。比较 `Saved/RidgeProof` 下同名原图。两组均须保留侧门和货道的通行、隔墙遮挡与可搜物品，撤离要完整候车并实际到达结算。角色是否容易读懂路线和门的位置仍需真人看图或试玩。

## 回退

常规打包不传 -LocalFabTrial，使用新的输出目录。基线必须没有任何外部样段网格。该试验开关只允许写入 Saved/FabTrial/Sample。不改变项目画质、存档或桌面。可重建的样件在忽略目录 Content/FoglineLocalFab/Relay，临时输入在 Saved/FabTrial/Relay。原件另存，绝不与工程一起分发。
