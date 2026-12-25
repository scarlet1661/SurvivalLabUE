# Windows 低画质的样件筛选与实测

日期为 2026-12-25。上架、免费入库、取得文件、导入、成品通过和投入地图分开记录。评级先看分值和评价人数，下载量没有公开数据时保留未知。实拍有错误就淘汰，不能用高分豁免。所有原件和中间资产留在本机。

## 选材记录

| 来源 | 可查口碑或热度 | 文件和结论 |
| --- | --- | --- |
| [Industry Props Pack 6](https://www.fab.com/listings/b5603e44-e1b0-4346-9c3d-04887aa9f87d) | Fab 4.8 / 5，219 条评分，下载量未显示 | 免费入库，标明支持 UE 5.9，首选工业物件。待取得 UE 工程文件和实拍。 |
| [Factory Environment Collection](https://www.fab.com/listings/2ee66462-8c2b-4303-892c-83f7fc0d9b3e) | Fab 4.8 / 5，143 条评分，下载量未显示 | 免费入库，商品页仅标到 UE 5.6，须在隔离副本中检查兼容性。 |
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

## 回退

常规打包不传 -LocalFabTrial，使用新的输出目录。基线必须没有任何外部样段网格。该试验开关只允许写入 Saved/FabTrial/Sample。不改变项目画质、存档或桌面。可重建的样件在忽略目录 Content/FoglineLocalFab/Relay，临时输入在 Saved/FabTrial/Relay。原件另存，绝不与工程一起分发。
