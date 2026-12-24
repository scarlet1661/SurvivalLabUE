# Sandbox 画质试验场（map_test · 8 GB 显存预设）

- 地图：`/Game/Sandbox/Maps/L_QualityTest`（只在 map_test 实验分支；不需要改 `/Game/Ridge`）。
- 生成脚本：`Tools/Sandbox/build_scene.py`，可重建 `/Game/Sandbox` 下的地图与材质。
- 入口：打开工程后编辑器默认进入这张图（`EditorStartupMap` 已改），按 Play 即可用现有 BP_GymMode 和 06 角色进入；`GameDefaultMap` 仍是 Fogline，成品默认流程不变。场景里默认是训练场跟随视角，按 C 切第一人称。
- 场景内容：26 × 30 m 的码头场院，低角度夕阳、SkyAtmosphere、Lumen GI、SSR、级联阴影、TSR；含仓库门洞与暖光室内、雨棚、集装箱、龙门架、岗亭、系缆桩、警示油漆线、水岸与远景驳船/吊机。当前全部是可碰撞的引擎基础几何 + 新材质，专门留给玩家自己换入 Fab 资产。
- 8 GB 显存取舍：不在场景里放 VolumetricCloud 和体积雾；天空为明亮渐变晴空，保留深度雾、Lumen GI、SSR 水面反射和 TSR 67% 上采样。只保留室内暖灯和雨棚工作灯两盏带阴影点光，太阳阴影距离 100 m、3 级联。

## 重新生成

先关闭编辑器；生成器会删除并重建地图与材质，手改过的 `/Game/Sandbox` 资产会被覆盖。

```powershell
$engine = 'C:\Users\wangm\Epic Games\UE_5.9'
$root = (Get-Location).Path
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\SurvivalLab.uproject" `
  -run=pythonscript -script="$root\Tools\Sandbox\build_scene.py" `
  -AllowCommandletRendering -unattended -NoSplash -NoSound -NoLiveCoding -NoLogWindow -nosourcecontrol -nop4 -NoSteam `
  -abslog="$root\Saved\Logs\SandboxBuild.log"
```

## 进入/回归自检

`-RidgeSandbox` 是 `ARidgeController` 里的隔离自检开关，只在非 Shipping 构建存在；它检查地图名、BP_GymMode、玩家落地、起始点、玩家相机色彩、实际 RHI 为 D3D12 以及 Lumen GI / SSR / 级联阴影 / TSR 开关，输出 4 张无 HUD 截图并退出。`SandboxCheck.cpp` 同时把 `SANDBOX_CVAR` 和 `SANDBOX_PERF`（实时平均帧时间，排除首帧预热）写进日志。

```powershell
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\SurvivalLab.uproject" `
  /Game/Sandbox/Maps/L_QualityTest -game -RidgeSandbox -RenderOffscreen -windowed -ResX=2560 -ResY=1600 -ForceRes `
  -d3d12 -RidgeProofGroup=PerfV2Hi -unattended -NoSplash -NoSound -NoLiveCoding `
  -NoLogWindow -NoScreenMessages -nosourcecontrol -nop4 -NoSteam -NoPause -NoVSync -NoLoadingScreen -NoMovies -Multiprocess `
  -abslog="$root\Saved\Logs\SandboxRun.log"
```

日志里应有 `SANDBOX_RENDER rhi=D3D12 gi=1 reflection=2 virtual_shadows=0 nanite=1 aa=4` 与 `RIDGE_END checks=8 failed=0`；截图在 `Saved/RidgeProof/<ProofGroup>/`。

本机 RTX 5070 Laptop 8 GB 实测（2560×1600 面板，离屏运行，预热后）：

| 版本 | 分辨率 | 峰值显存 | 平均帧率 |
| --- | --- | --- | --- |
| 优化前（Lumen 反射 + VSM + 100%） | 2048×1280 | 6080 MiB | 37.2 fps |
| 优化后 | 2048×1280 | 3268 MiB | 116.8 fps |
| 优化后 | 2560×1600 | 3559 MiB | 74.3 fps |

优化后刚打开地图的编辑器空闲显存约 3.7 GB（优化前约 5.3 GB）。首次进入仍会有约 1 秒着色器/PSO 预热卡顿，之后才是表内数字。PIE 叠加编辑器本身，需以实际试玩为准。

## 渲染相关改动

- `Config/DefaultEngine.ini`：DX12 + PCD3D_SM6（保留 D3D11 PCD3D_SM5 兼容）；Lumen GI 开启（`DownsampleFactor=32`、`SurfaceCache.AtlasSize=2048`、`CardTexelDensityScale=50`、`CardMaxResolution=256`）；反射改 SSR（`r.ReflectionMethod=2`、`r.Lumen.Reflections.Allow=0`、`r.SSR.Quality=2`）；关闭 VSM（`r.Shadow.Virtual.Enable=0`，使用级联阴影）；Nanite 与网格距离场保持开启；TSR、自动曝光；`r.ScreenPercentage=67`；贴图流池 `2048 MB`；`r.VolumetricCloud=0`、`r.VolumetricFog=0`；`sg.*` 为 2/1 的中高预设提示，并写入上述低层 cvar 防止 PIE 的保存设置把它悄悄拉回。
- `Source/SurvivalLab/RidgeCharacter.cpp`：全局玩家相机饱和度 .64 → .92，对比 1.037 → 1.05，Bloom .13 → .18，暗角 .22 → .16。
- `FogLoss.cpp` 与 `FogShowroom.cpp` 对齐新的底色；`FogKitCheck.cpp` 的两条相机底色断言改为 .92 / <.91。
- 未改动任何现有玩法逻辑、存档、输入、蓝图、旧地图或 `/Game/Ridge` 资产。

## 高配机器（12 GB+ 显存，如 5090 Laptop）

当前默认是 8 GB 友好预设。高配机可在编辑器控制台用 `r.ScreenPercentage 100` 提升清晰度；若想要回 Lumen 反射/VSM，可改回 `r.ReflectionMethod 1`、`r.Lumen.Reflections.Allow 1`、`r.Shadow.Virtual.Enable 1`、`r.Lumen.ScreenProbeGather.DownsampleFactor 16`、`r.LumenScene.SurfaceCache.AtlasSize 4096`、`r.Streaming.PoolSize 4096` 并重启。体积云和体积雾已从地图生成脚本中移除，需要时可在 `build_scene.py` 里恢复，但 8 GB 机器不建议。

## 测试场景 FPS 显示

- 在 `/Game/Sandbox/` 下的任何地图（包括 `L_QualityTest`）正常 Play/PIE 时，屏幕右上角原有 HUD 下方会显示一个 `xx FPS  yy.y ms` 面板：绿条 ≥60 FPS、黄条 30–59、红条 <30；只在 HUD 显示时出现，`/Game/Ridge` 旧地图不显示。数值为 0.1 权重的指数平滑帧时间（1 秒/500 ms 以上卡顿不纳入），刚进图着色器预热时可能短暂显示低帧数。
- 实现：`Source/SurvivalLab/SandboxFps.cpp` 覆盖 `ARidgeHUD::PostRender`（声明在 `RidgeController.h`），在原 HUD 之后绘制；不改原 `DrawHUD` 的任何分支。`SandboxCheck.cpp` 新增 `-RidgeHudView`，默认离屏自检仍隐藏 HUD；加该参数才保留 HUD 供截图。
- 验证：`BuildEditor.cmd --no-pause` 成功（RIDGE_BUILD_READY SurvivalLabEditor）。离屏 `-game /Game/Sandbox/Maps/L_QualityTest -RidgeSandbox -RidgeHudView -RidgeProofGroup=FpsOverlay2` 为 8/8，截图 `Saved/RidgeProof/FpsOverlay2/sandbox-02-yard.png` 可见右上角 `94 FPS 10.7 ms`；默认不带 `-RidgeHudView` 的 `FpsClean` 8/8 且截图无 HUD/面板（`Saved/Logs/FpsOverlay2.log`、`FpsClean.log`）。
- PIE 60 FPS 锁帧排查：`Config/DefaultEngine.ini` 原本是 `t.MaxFPS=100`、`bUseVSync=False`，`r.VSync=0`，显示器 165 Hz；但 UE 5.9 `UEditorEngine::GetMaxTickRate` 对带电池的笔记本在 `r.DontLimitOnBattery=0` 时固定返回 60（编辑器日志 `max tick rate 60`）。已在 `[SystemSettings]` 增加 `r.DontLimitOnBattery=1`，Restart 编辑器后 PIE 可跑到 `t.MaxFPS=100`；要测真实上限在 PIE 控制台执行 `t.MaxFPS 0`（或在当前会话直接先执行 `r.DontLimitOnBattery 1`）。
- 附带工具修正：`Tools/SyncCheck.ps1` 以前在本地修改了受 LFS 跟踪的资产（例如玩家改的 `L_QualityTest.umap`）时会在预构建检查里直接报 “Inspect LFS item” 阻断编译；现在已水合的本地修改文件会被跳过并在哈希检查处仅输出 `LFS changed` 警告，干净工作树或 `-RequireClean` 仍严格报错。

## Fab 资产导入（Warehouse / Derelict Corridor）

### Warehouse（已导入）

- 来源：`Downloads/warehouse_mid.zip`（Quixel/Fab Warehouse 的 FBX + 2K 贴图包）。导入时解压到 `Saved/FabImport/Warehouse/`；**校验完成后已删掉这份约 1.1 GB 的临时解压**（原 zip 仍在 Downloads，脚本在源目录缺失时会自动重新解压）。压缩包内是 85 个以 Quixel ID 命名的目录：57 个含 FBX 的模型、28 个只有贴图的表面/贴花集；**包内没有可读名称**，所以 UE 资产沿用原 ID。
- 输出（全部在 `/Game/Sandbox/Fab/Warehouse`，不碰 `/Game/Ridge`）：
  - `Meshes/SM_<id>`：57 个 StaticMesh，导入时已自动分配对应材质，比例 1:1（FBX 单位厘米，实测最大边 7.5–361.8 cm）；导入选项开了自动碰撞，但命令列 `EditorStaticMeshLibrary` 在 commandlet 返回 -1，**碰撞仍待在编辑器里抽查/打开 Complex as Simple**。
  - `Materials/MI_<id>`：85 个材质实例；父材质只有 `M_MegaFBX_Opaque` 与 `M_MegaFBX_Masked`（有 Opacity 贴图的 23 个集合用 Masked + 双面）。
  - `Textures/<id>/T_<id>_<Map>`：共 358 张实际用到的 PBR 贴图（BaseColor、Normal、Roughness、AO、OpacityMask、Metallic）；`Utility/` 是 5 张默认贴图。Specular/Gloss/Bump/Cavity/Displacement/Translucency/Diffuse 未导入以节省约一半显存；需要时脚本会从 `Downloads/warehouse_mid.zip` 重新解压取用。
  - `Saved/FabResearch/Warehouse_index.csv`：85 个集合的 ID、类型、资产路径、包围盒尺寸与贴图；`Warehouse_import_summary.json` 为导入汇总。可在 Content Browser 切到大缩略图辨认 ID。
- 导入脚本（可重跑；已存在的贴图/材质/模型会跳过，设 `RIDGE_FAB_FORCE=1` 才重建；`RIDGE_FAB_ONLY=<id>` 可只处理一个集合；`RIDGE_FAB_SRC` 可改源目录；源目录不存在时自动从 `Downloads/warehouse_mid.zip` 解压，`RIDGE_FAB_ZIP` 可指定 zip）：

```powershell
$engine = 'C:\Users\wangm\Epic Games\UE_5.9'
$root = (Get-Location).Path
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\SurvivalLab.uproject" `
  -run=pythonscript -script="$root\Tools\Sandbox\import_warehouse.py" `
  -unattended -NoSplash -NoSound -NoLiveCoding -NoLogWindow -nosourcecontrol -nop4 -NoSteam `
  -abslog="$root\Saved\Logs\WarehouseImport.log"
```

- 实测：首次 73.8 秒导入 354 张贴图 + 全部材质/模型，0 失败（`Saved/Logs/WarehouseImport.log`）；增量重跑 5.2 秒（`WarehouseImport2.log`）。`Saved/Logs/WarehouseCheck.log` 与 `WarehouseCheck3.log` 校验 507 个资产（57 StaticMesh、85 MIC、2 Material、363 Texture2D）全部可加载，所有 MIC 父材质和模型材质槽正确，358 个贴图参数覆盖全部非空且指向对应贴图。两个父材质在 `Saved/Logs/WarehouseCompile2.log` 编译无报错（曾因 Masks 采样器配 TC_GRAYSCALE 默认贴图报错，已改为 Linear Grayscale）。
- 体积：`Content/Sandbox/Fab/Warehouse` 507 个文件、约 680 MB；目前是未跟踪状态，提交时会走 Git LFS。若只是本地试验、怕 PR 过大，可先不要 commit 该目录（或让 `.git/info/exclude` 本地忽略它）。导入校验后已清掉 `Saved/FabImport`（约 1.13 GB）和旧的 `RidgeProof` 子目录。
- 编辑器中如果看不到新目录：关闭重开编辑器（或在 Content Browser 里等目录监听刷新）。导入时当前编辑器一直开着，命令行导入不会自动把新资产推送进它的内存注册表。

### Derelict Corridor Megascans Sample（已导入）

- Fab 上它是 `unreal-engine` 的整包 UE 5.5 示例工程（d825ff9c-77da-45a4-9619-c989e6dfdda6）。从启动器下载后，完整 Content（5846 个文件、约 4.69 GB）已复制进本项目，**保留原包路径**：
  - `Content/DerelictCorridor/`（898 文件，4.67 GB）：`Maps/DerelictCorridor.umap`、37 个 PackedLevels 子关卡、`Assets/Fab`、`Assets/Custom`、`Assets/Blueprints`、`Materials`、`Sequences`、`DataLayers`。
  - `Content/__ExternalActors__/`（4823 文件）与 `Content/__ExternalObjects__/`（125 文件）：World Partition 的外部 Actor/对象，**不能省**，否则示例地图会空掉。
  - 在 Content Browser 的 `/Game/DerelictCorridor` 下使用；示例地图是 `/Game/DerelictCorridor/Maps/DerelictCorridor`。配置未复制示例的 `Config/`，本项目仍用 8 GB 预设（SSR、级联阴影、TSR 67%、Lumen GI）。
- 验证：`Saved/Logs/DerelictCheck.log` 注册到 5846 个包（898 + 4823 + 125）；Blueprint 8/8、StaticMesh 8/8、MIC 8/8、Texture2D 8/8、Material 8/8、LevelSequence 6/6、World 3/3 抽样在 UE 5.9 加载通过。外部 Actor 包是 OFPA 格式，不能在 map 外直接 `load_asset`（抽样为 0 属正常）。继承自原包的两条旧路径引用 `/Game/DerelictHallway/Maps/PackedLevels/ASY_BrokenTiles_01`、`/Game/Cinematics/Camera_shake_1` 仍缺，不影响其余资产（见 `Saved/Logs/DerelictDeps.log`）。
- 磁盘：校验复制完整（文件数、字节数一致）后，已删除两份独立副本——`Documents/Unreal Projects/DerelictCorridorMegascans` 与启动器 FabLibrary 缓存（各 4.69 GB）；启动器以后可重新下载。需要独立示例工程时请重新 Create Project。
- 注意：示例原工程按 5.5 的 Ray Tracing/Lumen/VSM 配置制作，整体打开示例地图在 8 GB 显存的 5070 Laptop 上可能很吃紧；建议先只挑 `/Game/DerelictCorridor` 里的墙/地面材质、管道和道具放进 `L_QualityTest`。编辑器里如果看不到新目录，重启一次编辑器。

## 新大地图 L_DepotRange（map_test · 约 184×148 m）

- 地图：`/Game/Sandbox/Maps/L_DepotRange`（X -92..92 m、Y -72..72 m）。不改 `GameDefaultMap`，不会影响 Fogline 默认流程；编辑器 Content Browser 双击地图后按 Play，或在控制台执行 `open /Game/Sandbox/Maps/L_DepotRange`。沿用现有 BP_GymMode、06 角色和训练操作。
- 区域与动线：南侧码头岸线与集装箱堆场；仓库大厅（三个天窗、夹层与 24 级楼梯、办公室、控制室）；东侧雨棚通道与附属车间/储物间；仓库北侧隧道走廊（下坡）与地下泵房；室外台阶式沟槽；北侧抬高台地（水塔、瞭望棚、无线电桅杆、池塘与芦苇、树林、岩石）；附属车间后坡道接台地。室内外通过门洞、走廊、楼梯和坡道相连。
- 生成脚本：`Tools/Sandbox/build_range.py`。先关闭编辑器；重跑会删除并重建 `L_DepotRange` 与 `/Game/Sandbox/Range` 下的 23 个材质及 `SM_RangeTerrain`（共 24 个资产文件），手改地图后不要再运行，否则会被覆盖。

```powershell
$engine = 'C:\Users\wangm\Epic Games\UE_5.9'
$root = (Get-Location).Path
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\SurvivalLab.uproject" `
  -run=pythonscript -script="$root\Tools\Sandbox\build_range.py" `
  -unattended -NoSplash -nopause -AllowCommandletRendering `
  -abslog="$root\Saved\Logs\RangeBuild.log"
```

  成功日志为 `RANGE_MAP_OK /Game/Sandbox/Maps/L_DepotRange`，并打印 `terrain built cells=1640 skipped=16 verts=9840`。
- 地形由 GeometryScript 生成：400 cm 网格、4 个材质槽（Dirt/Gravel/Cliff/Grass），走廊和沟槽处留洞。正面绕序按 UE 左手系顺时针（`for p in (a, c, b)`）；地形网格本身不提供可靠角色碰撞，行走面由隐藏的 `collision_box` 平板/斜坡提供，请保留 Collision 分组（编辑器里不显示但游戏内可碰撞）。
- 素材：Warehouse 导入包只用 5 个不同模型、放置 15 个实例（/Game/Sandbox/Fab/Warehouse）；Derelict Corridor 只用 6 块墙板和少量 Megascans 道具（/Game/DerelictCorridor），其余为低模占位。想换 Fab 资产时直接替换对应区域的地图 Actor 或改脚本；重跑脚本会覆盖手改。
- 自检：`-RidgeRange` 调用 `Source/SurvivalLab/SandboxRange.cpp` 的 `ARidgeController::RangeBench()`（非 Shipping）。共 16 项：地图名/GameMode/起点接地、相机饱和度 .92、D3D12 + Lumen GI + SSR + 级联阴影 + TSR + Nanite、6 个机位接地并截图 `range-01-quay`..`range-06-walkway`、隧道坡道中点与沟槽楼梯中点接地。期望 `RANGE_RENDER rhi=D3D12 gi=1 reflection=2 virtual_shadows=0 nanite=1 aa=4` 与 `RIDGE_END checks=16 failed=0`。

```powershell
# 也可以用 Saved/PerfTools/RunRangePerf.ps1 -Width 2048 -Height 1280 -Group RangeFinal
& "$engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$root\SurvivalLab.uproject" `
  /Game/Sandbox/Maps/L_DepotRange -game -RidgeRange -RenderOffscreen -windowed `
  -ResX=2048 -ResY=1280 -ForceRes -d3d12 -RidgeProofGroup=RangeFinal `
  -unattended -NoSplash -NoSound -NoLiveCoding -NoLogWindow -NoScreenMessages `
  -nosourcecontrol -nop4 -NoSteam -NoPause -NoVSync -NoLoadingScreen -NoMovies -Multiprocess `
  -abslog="$root\Saved\Logs\RangeFinal.log"
```

- 本机 RTX 5070 Laptop 8 GB（离屏 `-game`，实时统计，预热后；`nvidia-smi` 含桌面占用，桌面基线约 2.7–3.1 GB）：

| 分辨率 | 峰值显存 | 平均显存 | 平均帧率（6 机位） | 最差帧 |
| --- | --- | --- | --- | --- |
| 2048×1280 | 5874 MiB | 4701 MiB | 62.5–136.2 fps | 12–50 ms |
| 2560×1600 | 6514 MiB | 4620 MiB | 48.9–93.1 fps | 12–64 ms |

  两张分辨率均 `RIDGE_END checks=16 failed=0`。室外 3 个机位受首次进入的着色器/PSO 预热影响，最差帧偏长；PumpRoom 最轻（136/93 fps）。证据：`Saved/RidgeTests/RangeFinal.log`、`RangeFinalHi.log`、`RangeFinalSummary.txt`、`RangeFinalHiSummary.txt`，截图 `Saved/RidgeProof/RangeFinal/`、`RangeFinalHi/`（已目视复看 6 个机位）。编辑器内 PIE 帧率与显存未自动代测，以玩家实际试玩为准。
- 回归：`-RidgeSandbox`（L_QualityTest）8/8、`Tools/Check.ps1 -Case Movement -NoFrames -Suffix GfxRangeA` 40/40、`Tools/Check.ps1 -Case Kit -Suffix GfxRangeA -ProofGroup GfxRangeA` 286/286（证据 `Saved/RidgeTests/SandboxFinal.log`、`MovementGfxRangeA.log`、`KitGfxRangeA.log`）。




### L_DepotRange · Derelict Corridor 室内第三轮

直接打开 `/Game/Sandbox/Maps/L_DepotRange`。大纲中按 DepotInterior 分区编辑。下面的初版和二轮记录仅供追溯，请勿对现图运行旧生成器。`depot_reference.py` 只适用于玩家 17:37 保存的底图，在加载和保存前检查文件摘要。传入 `-InteriorPreview` 可从该底图另存预览，使用同一套材质。后续手调应以最新地图为准。

| 区域 | 内墙基准 X、Y 下限（厘米） | 512 厘米网格 | 地面 Z |
| --- | --- | --- | --- |
| WestOffice | -4200，1976 | 2 × 2 | 30 |
| Control | -3156，1976 | 3 × 2 | 30 |
| Workshop 车间 | 5600，1044 | 5 × 2 | 30 |
| Workshop 储物间 | 5600，2088 | 5 × 1 | 30 |
| Pump | -3188，4432 | 3 × 3 平顶 | -300 |

办公室和控制室参考 02_Blue_Hallway，使用 MI_Walls_03、配套柱面、ASY_TileFloor_01 与 ASY_BrokenTiles_02，水面位于破砖下。车间、泵房与坡道参考 03_Green_Hallway，使用 MI_Walls_01 与 SM_Floor_01 的 Concrete_16_B、A、A 三个材质槽。管墙交接参考该区的 Pipes / Pipe to Wall Bits，使用扫描管口、管箍和竖向混凝土碎料。未延用二轮污渍投射和 M_Depot_Seepage 水片。

原结构负责碰撞，部分旧楼板已隐藏显示。保留这些楼板以维持角色接地。改尺寸时同步移动结构墙、预制面层、门框与吊顶收边。仓库主跨保留原桁架和采光顶。

UE 5.9 重新生成组合件后再保存，可能丢失实例组件的 Fab 材质覆盖。游戏日志如果出现 `missing usage flag Nanite` 或 `missing usage flag InstancedStaticMeshes`，在打开 L_DepotRange 的编辑器里执行 Python 脚本 `Tools/Sandbox/rebind_depot_materials.py`，检查结果后保存。它只给引用原示例 Fab 母材质、且有 IndoorNanite 同名副本的槽重新指定副本，可撤销，不替换几何或自动保存。仅在重建组合件或出现回退时使用。

### L_DepotRange · 12 月 23 日材质与室内（初版记录）

直接打开 `/Game/Sandbox/Maps/L_DepotRange`。以上性能数据来自装饰前的版本。不要重跑 `build_range.py`，它会重建关卡并覆盖手改的南墙。已存地图无需执行脚本。

- 新材质在 `/Game/Sandbox/Range/Finishes`。墙面、地坪和钢构按厘米做世界坐标投影。M_Depot_Wall 以地面 Z=30 为准，Lower 以 -300 为准，Slope 跟随 Y=3000 至 4400 的原坡道。移动坡道时同步修改脚本中的高度函数。
- 大纲中的 DepotFinish 分为 Tunnel、Pump、Hall、Offices、Annex。新增网格无碰撞。手调后若要保留某件装饰，再运行工具前请移除该对象的 DepotFinish_v1 标签并调整对应生成位置，避免重复。
- `finish_range.py` 用与上文相同的 UE Python commandlet 运行。先保存、备份并切出本图。脚本按原布局坐标重新布置带标签的装饰，并匹配原 M_Range 材质槽。默认复用已生成材质，传入 `-DepotRebuildMaterials` 会重写专用材质图。可加 `-DepotPreview` 另存到 Maps/Art/L_DepotRange（目标须不存在，材质仍共享）。

### L_DepotRange · 12 月 23 日室内预制件（二轮记录）

本轮直接使用玩家保存的西办公室样板和改过的门洞。编辑器大纲在 `DepotInterior` 下按 WestOffice、Control、Ramp、Pump、Workshop、Hall 分区。原墙、楼板继续负责碰撞与室外表面，室内预制件贴着原结构拼装。西办公室原吊顶、房门、配电柜和三根双色立管留在原处。坡道墙面使用独立的 M_Depot_RampPanel，预制水面用 M_Depot_Seepage 裁出浅水边缘。

独立游戏检查发现两份 Fab 虚拟纹理母材质缺少 Nanite 使用标记。Range/Finishes/IndoorNanite 保存本项目使用的母材质和实例链副本，保留原贴图。院内的 Yard electrical box 和 Tarp covered stock A、B 同样使用对应副本。修改或重新打包 ASY 组合后，在游戏日志搜索 `missing usage flag Nanite` 检查实例引用。仅看编辑器可能漏掉此问题。

已存地图直接打开即可。当前脚本 `Tools/Sandbox/depot_interiors.py` 只适用于这份布局。重做之前先备份并切走地图，沿用上文 Python commandlet 调用方式。脚本会替换带 DepotInterior_v2 标签的整批对象并校正六块旧附楼墙板。手调后不要直接重跑。临时预览可传 `-InteriorPreview`，另存到 Maps/InteriorPreview/L_DepotRange，目标必须不存在。请勿重跑早期的 build_range.py 或 finish_range.py，否则会影响玩家改动。
