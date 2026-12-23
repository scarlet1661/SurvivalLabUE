# 本机精修与复验

从工程根目录运行。脚本只处理已批准、已取得的原件和工作副本，不会提交云端任务。原始 GLB、回执和设计图在工程同级的私有 `FoglineArt/<编号>`，不进运行包。复用前先检查同一目录里的既有输出，不覆盖其他人的编辑。普通 Python 使用 3.13、NumPy 和 Pillow。需要 Blender 的脚本用 5.2 后台模式，参数跟在 `--` 后。

1. `python -I -B -X utf8 Tools/Finish/inventory.py` 按回执核原件和对应输入，写 `Saved/Finish/sources.json`。已归档否决件只查档。先按 WatchCraft、Freight、Harbour、EastStreet、Coast 各自说明准备贴图和工作网格。原件不限面数，reduce 只做副本。
2. 道具生成沿用 `Tools/watch_mesh.py`、`basin.py`（附加 `--pumps-only`）、`transfer.py`（附加 `--east-street`）、`dispatch_models.py` 和 `line_mesh.py`。输出目录用 `Saved/Finish/Craft`，先放入 EastStreet 的 Clock 和 Row、Harbour 的 Silica 和 Tug 对应 NPZ，WatchCraft 六组由 assembly.py 读取。核实实尺、贴图和材质后，仅把验过的 FBX 放回各模块导入目录。分件运动对比要求源件和导入使用同一副本。
3. 货柜用 `Tools/Freight/fit.py -- Saved/Finish/O08` 拆门、封边、校正轴座。输入为 Freight 同源的 Yard.npz。用 `Tools/Finish/freight.py` 测 97 帧开合和门缝。在回放前核对三份 FBX 同步到 Saved/Freight。用 `Tools/Finish/stature.py` 加 1.80 米人物标尺。游戏当前没有开关门操作。
4. 对 P08、O03、O08、O11 和 O12，分别用 `Tools/Finish/compare.py -- 编号 ...` 渲染原模、`Tools/Finish/exports.py -- 编号 ...` 从导出件按同机位重建。例 `O08-Yard P08-Recorder O11-Tug`。分件未做真实行程和复位检查不得验收。H17 两个候选和 G02-LineLink 使用 `candidates.py` 读取旧隔离副本，不会写游戏资源。
5. 背包用 `Tools/WatchCraft/reduce.py -- ../FoglineArt/Patrol-Pack-01/Patrol-Pack-01.glb Saved/Finish/Pack06`。Python 执行 `Tools/WatchCraft/textures.py ../FoglineArt Saved/Finish/Pack06 --pack06`。Blender 执行 `compare.py -- Patrol-Pack-01` 和 `pack.py`。后者对包体和三处可动件做弹性受力与复位测试，`measure` 参数仅跑校验。
6. `python -I -B -X utf8 Tools/Finish/verify.py` 校对原件、同图幅记录、裁切、部件统计、法线、UV 和行程证据。新资产增加实际用途和自己的检查，不把仅有原件的条目视为合格。图像保存在 `../FoglineArt/Tripo-Review-f4e1011/Finish`，实机图片和编译日志分开留证。此脚本不能替代近景、正常游玩距离、动作穿插、光照和材质的人眼复核。
