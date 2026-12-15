# 06 行动员

角色源自旧版训练场关闭 Anime style，并领取头盔、胸挂和背包后的玩家外形。新版用独立的布料、硬壳、扣件和护目镜材质重建。装备造型不改变携带容量、角色体力、碰撞体或受伤规则。白色医疗人偶仍然单独使用 SK_PracticeDummy。

## 网页快速试装

造型迭代只改这套源件。胸袋和侧带分开蒙皮。头罩、肘部、踝靴、背包按各自的裁片、包边和骨骼生成。改变版型时先用局部草稿检查站立、冲刺、蹲伏和攀爬，再给全身烘焙接触阴影与织物，最后回到 UE 内检查实际照明、材质、碰撞和帧耗。网页仅供离线查看，不影响原网站、玩家本地档和角色选择。

编译编辑器后，用下列命令取一次骨骼样本。只在动作或骨架改变后重采。请在工程根目录执行。必须使用本版的编辑器模块，使跨越墙沿和落地都进入样本。该测试在独立训练地图运行，不采集玩家输入，也不需要启动日常游戏。

```powershell
./Tools/Trail/Fit.ps1 -Capture
./Tools/Trail/Fit.ps1 -Only head,jacket
./Tools/Trail/Fit.ps1 -Finish
```

- 第一次用 `-Capture` 导出动作。之后运行 `./Tools/Trail/Fit.ps1` 即可复用，刷新 `Saved/Fitting/Review.html`。局部草稿用 `-Only` 指定 head、jacket、harness、legs、pack 中的一组或多组。加 `-Finish` 一并检查材质。预览命令只改 Saved 下的制作文件。
- 用 Edge 或 Chrome 打开 Review.html。左键转动、右键平移、滚轮缩放。可以转灯、切灰模、查看头肩、拖动进度或循环播放动作。网页按网格局部空间回放，保留骨骼变形，不模拟角色在关卡的位移、碰撞和摄像机。浏览器光照与 UE 的场景曝光有差异。
- [Three.js](vendor/LICENSE) 随工具保留原始 MIT 许可。预览页内嵌脚本、模型、贴图和动作，不使用网络服务。
- 主 UV 按 40 厘米平铺，第二套 UV 在 UE 内记录边缘磨损与局部积灰。T_FieldCloth 的 RGB 通道依次记录布色变化、擦痕和尘土，T_FieldThread_N 为线性切线法线，导入时翻转绿通道。近景沿用完整网格，中远景由 UE 生成两档简化网格。

## 修改默认外观

正常运行只需从 Git LFS 取回 Content。更改造型才需要 Blender 5.2。以下命令在工程根目录运行，输出到独立制作目录。

```powershell
$bl = 'C:\Program Files\Blender Foundation\Blender 5.2\blender.exe'
$out = Join-Path $PWD 'Saved\TrailWork'
& $bl -b --factory-startup --disable-autoexec -noaudio -t 6 --python-exit-code 7 -P Tools/Trail/build.py -- $out
if ($LASTEXITCODE) { throw '生成失败' }
& $bl -b --factory-startup --disable-autoexec -noaudio -t 6 --python-exit-code 7 "$out/Trail06.blend" -P Tools/Trail/review.py -- front rear face angle
```

[rest.json](rest.json) 记录共用的 29 骨参考姿势，以厘米为单位，X 向前。骨轴存在各自的父骨空间中。生成器保留有名称的衣片、背带和附件，保存 .blend 后才合并 FBX。源文件和游戏文件都保留颜色、UV 和蒙皮。离线灯光用于检查结构，最终判断用 UE 的画面。

检查通过后，把同一批 SK_Trail06.fbx、T_FieldCloth.png 和 T_FieldThread_N.png 放到工程的 Import 目录。关闭编辑器，先编译当前版本的编辑器模块，再按以下步骤导入。此步骤会更新 06 的模型、四个材质和两张贴图。仅在玩家蓝图的外观指向不一致时更新 BP_PlayerCharacter。请先在 GitHub Desktop 里确认同名文件没有其他作者未提交的修改。

```powershell
. ./Tools/Engine59.ps1
$editor = Join-Path (Resolve-FogEngine) 'Binaries/Win64/UnrealEditor-Cmd.exe'
$project = Join-Path $PWD 'SurvivalLab.uproject'
$prior = $env:RIDGE_REIMPORT
try {
    $env:RIDGE_REIMPORT = '1'
    & $editor $project -run=pythonscript "-script=$PWD/Tools/Trail/import_trail.py" -culture=en -unattended -NoSplash -nop4 -NoSound -d3d11 -AllowCommandletRendering -RenderOffscreen -NoWindow -NoLiveCoding
    if ($LASTEXITCODE) { throw '请检查 Trail 导入日志' }
} finally {
    $env:RIDGE_REIMPORT = $prior
}
& $editor $project -RenderOffscreen -NoWindow -NoLoadStartupPackages "-ExecutePythonScript=$PWD/Tools/validate_content.py" -culture=en -unattended -NoSplash -nop4 -NoSound -d3d11 -NoLiveCoding
```

读回检查使用完整编辑器的静态网格子系统。应看到 TRAIL_READ、SILVER_READ 和 CONTENT_OK。命令行的语言仅对该次编辑器进程生效。

## 验证游戏

```powershell
$id = 'Look' + (Get-Date -Format yyyyMMddHHmmss)
./Tools/Check.ps1 -Case Fog -Appearance -Suffix $id
./Tools/Check.ps1 -Case Recover -Appearance -Suffix $id
./Tools/Check.ps1 -Case Climb -Geometry -NoFrames -Suffix $id
python Tools/ledge_review.py Saved/RidgeTests/ledge.csv --geometry
```

首个进程按 V 切到 Silver H，通过训练场进入行动区，检查对手保持 06。第二个进程读回外观并切回 06，同时检查仓库和交易。测试外观存放在 Saved/RidgeTests 下。独立包验证时把前两条命令指向打包目录内的 `-Game .../Windows/SurvivalLab/Binaries/Win64/SurvivalLab.exe`。前两条命令共用后缀，每次新测试用新后缀。

可选的 [Silver H](../SilverH/) 保留已完成的建模脚本。其网格与表情源随私有原件归档保存。两个 OpenVibeModel 脚本来自版本 `34bc2ab3be7e7f84da106910039bc4902e3e409c`，许可见 [MIT](../SilverH/third_party/LICENSE)。不需要重新制作 Silver H 就能修改或发布普通行动员。
