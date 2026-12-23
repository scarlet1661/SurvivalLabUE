# 泊灯号的远岸

## 场景与拆件

航线上的虚构护航舰长 96 米，水线原点在船体纵向中部。船、舷窗和甲板共用同一片海域，海面和玩家不随船体旋转。舰桥窗、后舱窗沿用原来不透明的立柱和玻璃分布，作为同一个照明分区，与两根桅杆顶端的灯分开控制。它们共享船体顶点和日间 PBR，不叠第二层船壳。救生艇、烟囱和桅杆在本场景固定，不提供登舰、升降或驾驶操作。

岸线沿用第三座岛的表面。完整储罐直径 10.4 米和 8 米，分别以罐底为原点放在破罐两侧。顶盖和外梯是罐体上的固定结构，保留独立选区。海滩、栈桥、棚屋与破罐为一段静态岸线。十处燃烧点和三股烟独立使用不透墙的半透明材质。火光按起火点在岸边和海面衰减。两处观察点离远景均有数百米，远景不参与人物碰撞或导航。退出船舱时还原练习场原有的天空、雾和灯光。

## 本地重建

在工程根目录使用 Blender 5.2、带 NumPy 和 Pillow 的 Python 及 UE 5.9。原件在同级私有 FoglineArt 的 O12-Escort 和 O12-Tank 文件夹，保留原始 GLB、参考图和回执。只读照片和高精度网格不写入游戏仓库。命令中的 blender 和 python 指对应本机程序。

```powershell
blender --background --factory-startup --python-exit-code 3 --python Tools/WatchCraft/reduce.py -- ../FoglineArt/O12-Escort/O12-Escort.glb Saved/Coast
blender --background --factory-startup --python-exit-code 3 --python Tools/WatchCraft/reduce.py -- ../FoglineArt/O12-Tank/O12-Tank.glb Saved/Coast
python Tools/WatchCraft/textures.py ../FoglineArt Saved/Coast --coast
blender --background --factory-startup --python-exit-code 3 --python Tools/Cabin/anchorage.py -- Saved/Coast
blender --background --factory-startup --python-exit-code 3 --python Tools/Cabin/coast.py -- Saved/Coast
blender --background --factory-startup --python-exit-code 3 --python Tools/Cabin/verify_coast.py -- Saved/Coast
```

`Saved/Coast/Anchorage.blend` 配合旁边六张贴图可复核作者源，`coast.json` 记录基座坐标和火源。`verify_coast.py` 另读取 P08 同源的 `Saved/WatchCraft/SM_Cabin06.fbx` 和 `SM_CabinSea06.fbx`，测切线、吃水、接触和窗口视线。

用 UE Python 命令行运行 `Tools/Cabin/import_coast.py`，再用独立编辑器执行 `Tools/validate_content.py`。最后用 `Tools/Check.ps1` 的 Cabin、CabinRead 两个用例共用全新测试后缀。复核 cabin-sea、deck-sea 及各自的 -night 实拍，确认相同世界里船体和热源可见，近景栏杆、管线和舱壁正常挡住远景。预览时间覆盖只在非发行测试中启用。
