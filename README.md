# Survival Lab · 雾线撤离

Unreal Engine 5.8.4，Win64。开发以此工程为准。网页工作台与《雾线撤离》旧版保留在原仓库，浏览器存档不受这里的开发影响。角色 Silver H 和声音来自原有可编辑源件，场景、动画控制和交互在 UE 内实现。

## 第一次运行

玩独立包时，完整解压后运行最外层的 SurvivalLab.exe。窗口开启时鼠标自由。点击场地或按 L 进入视角控制，Esc 释放并打开设置，F1 查看操作。游戏内帮助和背包支持键盘与鼠标。

参与开发时，在 GitHub Desktop 克隆本仓库的 main 分支，检查 [同步说明](Docs/Sync.md)。只校验同步的工程文件可双击 [CheckSync.cmd](CheckSync.cmd)，无需安装 UE。要构建编辑器模块，可以在根目录运行以下命令。首次构建需要 Visual Studio 2022 的 C++ 生成工具、Windows SDK 和 UE 5.8.4。打开工程无需 Blender。自定义引擎路径可以用参数 -Engine 指定到 Engine 文件夹。

```powershell
.\Tools\SyncCheck.ps1 -RequireClean
.\Tools\BuildEditor.ps1
```

也可直接双击根目录 [BuildEditor.cmd](BuildEditor.cmd) 编译，成功后用 UE 打开 [SurvivalLab.uproject](SurvivalLab.uproject)。默认地图为 /Game/Ridge/Maps/Ridge06。需要独立版就运行 `.\Tools\Package.ps1`，产物在 Package/Windows。所有 .uasset 和 .umap 都使用 Git LFS。不要把 Saved、Intermediate、Binaries 或安装包提交到仓库。

## 训练场 · Ridge 06

正前方是 02 号障碍。按住 W 和空格翻过去，前往绿色 RELAY 终端按 F 取记录，调转视角翻回，在橙色 RETURN 门边按 F 交回。四条路线任选一条即可。训练计时、背包、姿势独立于他人。Home 或 F2–F5 会中断这一圈，不会保留可交付的记录。

左前方 SUPPLY 终端可领取装备。靠近右侧的白色医疗人偶，按 B 查看它的七个区域。用方向键选训练绷带、修复贴，分别按 Enter 使用。标记恢复后再按 F 可重开练习。人偶不共享玩家健康。

| 按键 | 功能 |
| --- | --- |
| WASD、Ctrl、Caps Lock 或连按两次 W | 移动、慢走、冲刺 |
| Shift、Z | 蹲和趴，冲刺中滑行或快速卧倒 |
| 空格 | 轻按松开跳跃，靠近障碍按住攀爬 |
| Q / E、Alt + Q / E | 探身、缓慢探身 |
| Alt + A / D、趴下后 Q / E + 空格 | 跨步、侧闪 |
| C、J、V、按住中键 | 循环视角、变焦、查看角色、自由观察 |
| Tab、B、上下、左右、Enter、Delete | 背包、人偶状态、选行、切换状态、使用、移除 |
| 1、4、H、M | 拿出读数器、收起、换手、人偶镜像 |
| Home、F2–F5 | 入口复位、指定障碍前复位 |

## 结构与验证

- [蓝图与关卡](Content/Ridge) 保存角色、游戏模式、实测碰撞、站点和原生资产。移动参数在 BP_PlayerCharacter 的 Motion 类目，站点半径与障碍尺寸由场景实例配置。
- [运行时](Source/SurvivalLab) 包含输入控制、运动、全身程序化动画、HUD、玩家记录、背包、健康和网络同步。服务器决定交互、翻越和计分。AI 的移动使用同一个角色。
- [测试入口](Tools/Check.ps1) 可选 Movement、Input、Reel、Route、Profile、Audio、Pair、Rival。Movement 包含隔离布置，Route 从默认入口走完整往返，Profile 同路程开渲染且不录制，Audio 只测游戏的离线混音器，Rival 验证 AI 玩家在练习场的视野、交互、翻越与组合动作，Pair 仅使用本机回环上的编辑器服务端和两个客户端。测试日志在 Saved/RidgeTests，测试录入只进 UE。Pair 不能代替互联网联机测试。
- [制作约定](AGENTS.md) 记录接手边界、艺术目标和原有计划。Blender 和声音制作原件与独立资源归档分开保存。
