# 06 舱下铺与晾衣角

运行游戏或拉取已有改动只需仓库中的 LFS 资产。下面供调整舱室模型的人复验，工作目录为工程根。先准备项目美术流程导出的 Import 目录，含陈列用枪械、装备与 Tools/watershed.py 的 SM_AlpineSky.fbx。离线检查会读这些原件。使用 Blender 5.2 和 Python 3。

```powershell
blender -b --factory-startup --python-exit-code 3 -P Tools/Cabin/cabin.py -- Saved/Cabin06
blender -b --factory-startup --python-exit-code 3 -P Tools/Cabin/check.py -- Saved/Cabin06
python Tools/Cabin/bake_layout.py Saved/Cabin06/layout.json --check
blender -b --factory-startup --python-exit-code 3 -P Tools/WatchCabin/build.py -- Saved/Cabin06/Interior
blender -b --factory-startup --python-exit-code 3 -P Tools/WatchCabin/check.py -- Saved/Cabin06/Interior
```

基础舱和室内摆物共用原点。保持这两层导出目录的父子关系。下铺接触面来自基础舱几何，上铺保留空床架。晾衣角由基础舱 DryCorner 阻挡，摆物本身关闭碰撞。舷窗检查把海岸和 Fogline 的天空换算到同一坐标系，单独检查下视漏空。修改船舱位置时也要更新这项测量。

如有意修改碰撞，先核对 layout.json 的变更，再去除 --check 更新 FogCabinLayout.h。按需用 Tools/import_field.py 导入受影响的 FBX，勿覆盖未修改的舱门和海面。最后运行项目的 Cabin、同档 CabinRead 和 Tools/validate_content.py，核对进入、关门、下铺、通道、存取与舷窗实拍。
