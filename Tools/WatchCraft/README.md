# 《十七点四十》值班角、北调度与东泵房

玩家运行只依赖 Content/Ridge 下的网格、材质、声音和贴图。以下是本地美术源重建步骤。保存已有高精原件，不重复申请生成。

- 六组原件在工程旁的私有目录 `../FoglineArt/P08-<名称>`。Radio、Clip、Recorder、Flip、Pump、Board 各有原创参考、审核记录、Tripo GLB、哈希回执、三角面和贴图清单。
- 用 Windows 版 Blender 5.2 后台运行 Python 脚本，参数放在 `--` 后。逐个以 `Tools/WatchCraft/reduce.py -- ../FoglineArt/P08-<名称>/P08-<名称>.glb Saved/WatchCraft` 核 SHA-256 并生成工作副本。简化只作用于游戏副本，保留法线与 UV 接缝。独立 Python 运行 `Tools/WatchCraft/textures.py ../FoglineArt Saved/WatchCraft`，导出 Base、Normal 和 ORM。
- `assembly.py` 定位、比例和轴心用厘米。录音机独立旋钮以轴肩拆分，固定部分保留轴座，旋钮沿本地 X 转动。台历翻板绕横轴，压痕跟随纸页移动。坐标和动程见 `FogStation.cpp`，船舱实物和近景共用 Set 与 Illum。
- Blender 依次运行 `Tools/watch_mesh.py -- Saved/WatchCraft`、`Tools/basin.py -- Saved/WatchCraft --pumps-only`、`Tools/Cabin/cabin.py -- Saved/WatchCraft` 和 `Tools/Cabin/check.py -- Saved/WatchCraft`。保留旧底座与管线的碰撞边界，泵壳不再使用旧风化几何。
- 运行 `Tools/Weathering/build.py -- Saved/WatchCraft/Wear` 后用 `Tools/Weathering/check.py -- Saved/WatchCraft/Wear` 复读。也可只构建 basin 并与原北岭风化 FBX 同目录核验。将通过检查的 SM_WearBasin.fbx 放到 Saved/WatchCraft。
- UE 5.9 离屏执行 `Tools/WatchCraft/import_props.py`。默认更新六套材质及关联模型，环境变量 RIDGE_WATCH_MESHES 可指定空格分隔的网格名，只更新这些网格。用 `Tools/validate_content.py` 核对地图、材质与贴图引用。工作站原料和导出缓存都不进游戏仓库。
- 对照用 `Tools/WatchCraft/compare.py -- Cabin Recorder Counter Pumps`。旧泵取自 Import，旧值班系列取自 Saved/WatchCraft/Before 的 0b8fa1c 版导出。每页依次为旧材质、新材质、旧灰模、新灰模。UE 实际光照和手部以 Cabin、Call、Answer、CallWalk、CallEast 的离屏画面为准。
