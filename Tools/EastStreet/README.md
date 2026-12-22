# 北岭东侧街区

东门的 02 仍在原址。沿绿牌 E1 进入旧商铺和钟楼前庭，黄牌 E2 通南侧货场和调度室，两边可互通。高架步道横跨南北向车道。铁轨、列车和另外四个出口不迁移。

## 重建

- 使用工程旁 `../FoglineArt/O03-Row` 和 `../FoglineArt/O03-Clock` 的原件与 `receipt.json`。原件按审核后的原创参考图在 Tripo 生成，不重复申请。原尺寸 GLB 分别有 4,916,478 和 4,998,082 个三角面，均含三张 4K 贴图。游戏副本与原件分离。
- 以工程为工作目录，用 Blender 5.2 后台执行 `Tools/WatchCraft/reduce.py -- ../FoglineArt/O03-Row/O03-Row.glb Saved/EastStreet`，然后把两个 Row 换成 Clock 重建钟楼副本。用 Python 执行 `Tools/WatchCraft/textures.py ../FoglineArt Saved/EastStreet --street`，法线换到 UE 方向。重建时沿用相同坐标、UV 和底面，街屋雨棚的碰撞从地面分开。
- Blender 执行 `Tools/transfer.py -- Saved/EastStreet --east-street`。追加 `--measure-only` 仅测量入口。街区使用原有道路材质、护栏、调度室、货柜和街灯。室内碰撞读 `FogRoomLayout.inl` 的棚体，三个实物台面读 `FogStreetTables.inl`。如重建旧地图基底，随后也要跑此步骤和下一步，才能恢复东区。
- 东门打通后，在 Blender 后台按顺序重建三层。执行 `Tools/Weathering/build.py -- Saved/EastStreet north` 清理双门处旧护栏的磨损面，`Tools/EastStreet/background.py -- Saved/EastStreet` 把东侧树线和山坡移到街区外，`Tools/dispatch_survey.py -- Saved/EastStreet --north-only` 以街区和老站实景合成北岭 2739 × 1251 行动地图。沉泵湾仍用原森林和 1713 × 1251 地图。
- 在干净本机检出用 UE 5.9 离屏执行 `-ExecutePythonScript` 加 `Tools/EastStreet/import_street.py`。只替换原东侧单根护栏和带 EastStreet 标识的场景节点。默认同步重新导入地面、街面、商铺、钟楼和对应 PBR。设置 RIDGE_WATCH_MESHES 可指定已建材质的网格名，RIDGE_PLACE_STREET=1 同时更新碰撞。只更新网格时必须保持原有实体尺寸。
- 在单独的导入进程设置 `FOGLINE_SURVEY=Saved/EastStreet` 和 `FOGLINE_REIMPORT=T_RidgePlan`，执行 `Tools/import_dispatch.py` 更新北岭图并核验三个界面纹理。只在该进程设置这两个值。
- 用 `Tools/validate_content.py` 重载检查。随后 `Tools/Check.ps1 -Case Repair` 验证实际步行、街巷、搜取、回程指引与重入，另加 `-KitBasin` 复核沉泵湾未受影响。测试使用隔离档。
