# 港运与绝热材料

两份高精原件保存在工程旁的私有目录 `../FoglineArt/O11-Silica` 和 `../FoglineArt/O11-Tug`。里面有独立的原创参考图、审核记录、生成回执与 GLB。重建前核对哈希，已有成功任务不用再提交。

## 重建可编辑副本

在工程根目录执行。所有 Blender 脚本使用 Blender 5.2 后台运行，参数放在 `--` 之后。以标准 Python 调用贴图脚本。

1. 对每个原件运行 `Tools/WatchCraft/reduce.py -- ../FoglineArt/O11-<名称>/O11-<名称>.glb Saved/Harbour`，名称分别为 Silica 和 Tug。保留 4K 原图与原网格。运行 `Tools/WatchCraft/textures.py ../FoglineArt Saved/Harbour --harbour`，游戏副本用 1024 和 2048 的 Base、Normal、ORM。显式转换法线绿通道。
2. 运行 `Tools/dispatch_models.py -- Saved/Harbour` 和 `Tools/line_mesh.py -- Saved/Harbour`，输出可编辑的 Dispatch、Hauler 工程和 FBX。原三维物品表键 SM_DawnQuartz、物品 IC、原图鉴和游戏存档均保持不变。保温片柜台长轴为 X，标签朝过道，放在旧托架上。测量棱镜保留配对的螺座。绕线件铭牌与阻值、额定功率相符。
3. `Tools/WatchCraft/compare.py -- DawnQuartz Hauler Spreader Porcelain PrismCell` 在相同位置、角度和灯光下渲染材质和灰模，对照工程开发机 Import 里原先留存的 FBX。四个旋转件仍以各自的局部原点导出，用在正负 98、正负 155、高 3 厘米的位置。对照图里风扇按同样位置装配。
4. 在 UE 5.9 离屏执行 `Tools/Harbour/import_port.py` 按清单导入五个网格（含独立的 SM_Impeller）和两套材质，未修改的资产复用。用 `Tools/validate_content.py` 核验。继续执行 Gates、Display、Cabin、CabinRead 隔离回归。核对机身材质、四风扇、接送和第一波物资，检查绳索穿过导缆器到吊具上端套筒，四脚底接触箱盖。显示页和展示柜应使用同一实物，支持移出、原位返架和重开档。

玩家端只需已烘焙的 UE 资产。原模、临时 FBX 和预览图均不需要进入运行包。
