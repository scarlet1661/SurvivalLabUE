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
