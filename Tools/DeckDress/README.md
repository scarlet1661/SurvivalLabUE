# 维修与校枪甲板

玩家端只需同步 Content 的 LFS 文件。以下命令供美术修改或离线复测用。在工程根运行 Blender 5.2，基础舱的 SM_CabinSea06 和布局由 Tools/Cabin/cabin.py 导出至 Saved/Cabin06。叠加层的接触阴影使用同批原始甲板，目录保持为兄弟目录。

```powershell
blender -b --factory-startup --python-exit-code 3 -P Tools/Cabin/service_deck.py -- Saved/Cabin06/Service
blender -b --factory-startup --python-exit-code 3 -P Tools/Cabin/zeroing.py -- Saved/Cabin06/Range
blender -b --factory-startup --python-exit-code 3 -P Tools/DeckDress/build.py -- Saved/Cabin06/Dress
blender -b --factory-startup --python-exit-code 3 -P Tools/DeckDress/check.py -- Saved/Cabin06/Dress
blender -b --factory-startup --python-exit-code 3 -P Tools/DeckDress/preview.py -- Saved/Cabin06/Dress Saved/Cabin06/Views deck_moor range_back --draft
```

两个场景各自共享原点和局部坐标。审查维修甲板时核对两处系缆柱、通向栏杆的短缆、三处阀柜顶部帆布及工作位净空。校枪甲板上核对友方位置、活动靶摆动范围，以及各射姿到靶面的通道。贴附层不参与射线阻挡，主要障碍体由 FogCabinDeck 和 FogSighting 创建。

修改后以 RIDGE_SCENE 指向 Dress/layout.json，通过 Tools/import_field.py 仅导入两个叠加模型。用 Cabin、同档 CabinRead 和 Tools/validate_content.py 检查游戏中可见的模型、实际碰撞、离舱回舱、射击和友军保护。离线光照仅作构图对比。
