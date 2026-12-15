# Survival Lab · 雾线撤离

Unreal Engine 5.9.0，Win64。开发以此工程为准。网页工作台与《雾线撤离》旧版保留在原仓库，浏览器存档不受这里的开发影响。角色 Silver H 和声音来自原有可编辑源件，场景、动画控制和交互在 UE 内实现。

## 第一次运行

玩独立包时，完整解压后运行最外层的 SurvivalLab.exe。默认进入雾线撤离的行动基地，鼠标自由。标题下显示实际运行的引擎版本，本版应为 UE 5.9.0。按 D 切换北岭转运站与沉泵湾，Enter 出击，F6 进入基地内的训练场。进入场地后点击空地或按 L 控制视角，Esc 释放并打开设置，F1 查看操作。

参与开发时，在 GitHub Desktop 克隆本仓库的 main 分支，检查 [同步说明](Docs/Sync.md)。只校验同步的工程文件可双击 [CheckSync.cmd](CheckSync.cmd)，无需安装 UE。要构建编辑器模块，可以在根目录运行以下命令。首次构建需要 Visual Studio 2022 的 C++ 生成工具、Windows SDK 和 UE 5.9.0。打开工程无需 Blender。自定义引擎路径可以用参数 -Engine 指定到 Engine 文件夹。

```powershell
.\Tools\SyncCheck.ps1 -RequireClean
.\Tools\BuildEditor.ps1
.\Tools\OpenEditor.ps1
```

也可直接双击根目录 [BuildEditor.cmd](BuildEditor.cmd) 编译，成功后双击 [OpenEditor.cmd](OpenEditor.cmd)，脚本会检查 5.9 版本和模块再打开 [SurvivalLab.uproject](SurvivalLab.uproject)。默认地图为 /Game/Ridge/Maps/Fogline，基地常驻加载 Ridge06 子关卡，出击时按选择载入 NorthRidge 或 TidalBasin。需要独立版就运行 `.\Tools\Package.ps1`，产物在 Package59/Windows。所有 .uasset 和 .umap 都使用 Git LFS。不要把 Saved、Intermediate、Binaries 或安装包提交到仓库。

## 0.6.3 的行动员外观

06 的头盔、风帽、护目镜、外套、胸袋、带具、背包、手套、裤装、护膝和靴子由同一套可编辑源件生成。布料和硬件按不同的粗糙度、接触阴影和磨损处理。远景使用两级简化模型。06 站立时重心略偏向一侧，攀爬搭手时提早翻掌，原有移动速度、碰撞和输入不变。

首次进入行动基地时使用原版风格的 **06 行动员**。点击角色下方的「切换外观」按钮或按 **V**，可以在 06 和可选的 Silver H 之间切换。两者使用同一套动作、碰撞和背包规则。在训练场按 V 仍然查看角色，在仓库仍然交付订单。

外观只影响本机的单人角色，训练人偶保持白色，AI 和联机训练使用 06。切换会单独保存在 `SurvivalLab/Saved/Config/FoglineAppearance.ini`，进入行动区或重开游戏时自动读回。无需修改进度存档。

模型制作和验证见 [06 行动员](Tools/Trail/README.md)。已包含 UE 资产，拉取仓库后可直接编译。

## 0.6.0 的行动准备

- 在基地按 Q 查看三条委托线。上下选择委托或自由行动，Enter 确认。每条有四章，需要按条件撤离才能领报酬。完成一章就推进一章。无损练习可以试用组件，仓库存货和委托进度保持原样。
- 在基地按 Tab 管理仓库。Enter 出售一件，Y 进入清仓确认，V 交付本期订单。每次成功撤离刷新订单。U 扩容，I 解锁保险仓。
- 在基地或仓库按 R 进入工坊。X 消耗材料制作组件，Enter 装上或卸下。出发时结算携行费并消耗一件已装备的组件。暂存继续沿用原局。
- 升级前保留旧版的 `SurvivalLab/Saved/SaveGames`。新目录若还没有正式存档，可在游戏关闭时把旧版的 `Fogline_Station01_A.sav` 和 `Fogline_Station01_B.sav` 一同复制到新版同一相对路径，已有哪份就复制哪份。已有新进度时请勿覆盖。首次成功保存后开始使用新版格式，不把新档交回旧版。单份异常自动回到另一份有效记录，两份都异常时只能练习。

## 选择行动区

- **北岭转运站**适合第一次出击。首次成功撤离前，从北岭西门返回可免通行条件。之后西门依次检查两区收货、南线回执、中继和 8 kg 货限。东门常开。
- **沉泵湾**有两条轮流进水的水渠，每条有三座桥。开局西渠满水，第 28 秒开始换向，14 秒后东渠满水，84 秒一轮。高水位的渠面呈深青色，脚下会起涟漪，跑速最多降低 44%。过桥不会减速。按 M 可看水位、换向倒计时、桥面与建议路线。玩家和 AI 受相同的水位影响。西门从第一局起按当期条件检查。
- 两区共用仓库、委托和进度。行动最后 90 秒，西门放宽条件。按 F6 暂存回训练场后，再按 F6 打开基地并按 Enter 继续。继续前锁定本局行动区和难度，计时与水位暂停。

在基地用左右选难度，上下选携行方案，G 切换正式行动与无损练习。Tab 整理仓库、出售、扩容或解锁保险仓。首次可先练习，练习结果不会写进正式仓库。单人行动允许按 F6 暂存至训练场，离开游戏会丢失本次暂存。已出发的费用不会因暂存重复收取。训练包和行动包分开。

1. 靠近箱子按 F 搜索，再按 F 尽量装包。也可以按 G 逐件转移，Enter 取一件，Delete 放回一件。放回的物资也能被对手拿走。Tab 查看重量和空间，Enter 指定保险仓物品，Delete 丢弃，X 用线轴和电芯临时制作修复贴。按 M 看路线，1–7 切换追踪。第 6 项可追踪三批公共补给，落地后才能打开。离开撤离圈会重置等待时间。
2. 携带物资后可以选择东西出口。接通北线中继可开放北门。在南线先登记 A 再去 B，列车会到站。回声舱需在附近完成解码，取得回声匣后可在东南空运坪发出接驳请求。
3. 行动中按 J 或鼠标左键发出信号，K 或右键集中视角，R 补能，H 修复连接，T 补水，Y 扫描，N 切镜头，Alt+H 换手。P 暂停。清晨、警戒和风暴各有 4、6、8 位 AI 对手，其中一人有 3%、8%、15% 的整局概率由夜渡替代。各方争夺同一批物资。
4. 结算后按 Enter 回基地。撤离带回的物资存入仓库，失败只保留保险仓内指定的一件。正式局仓库使用本地双槽存档，测试使用独立槽位。

## 基地训练场 · Ridge 06

按 F6 或到出发台按 F 打开行动基地。切换基地面板期间保留本次训练进度。联网验证只覆盖训练场。

正前方是 02 号障碍。按住 W 接近，按空格翻越。低窄障碍能直接越过，宽台或高台会攀上去。错过地面起跳点时，可在空中朝向可达的边沿再按空格抓边。按 Caps Lock 或连按两次 W 助跑也可以攀爬。攀爬已经开始时按 Shift 不会打断动作。越过障碍后前往绿色 RELAY 终端按 F 取记录，调转视角翻回，在橙色 RETURN 门边按 F 交回。四条路线任选一条即可。训练计时、背包、姿势独立于他人。Home 或 F2–F5 会中断这一圈，不会保留可交付的记录。

左前方 SUPPLY 终端可领取装备。靠近右侧的白色医疗人偶，按 B 查看它的七个区域。用方向键选训练绷带、修复贴，分别按 Enter 使用。标记恢复后再按 F 可重开练习。人偶不共享玩家健康。

| 按键 | 功能 |
| --- | --- |
| WASD、Ctrl、Caps Lock 或连按两次 W | 移动、慢走、冲刺 |
| Shift、Z | 蹲和趴，冲刺中滑行或快速卧倒 |
| 空格 | 点按跳跃。对准障碍按住翻越，跳起再按住可空中抓边。翻越中松键或按 Shift 仍会完成动作 |
| Q / E、Alt + Q / E | 探身、缓慢探身 |
| Alt + A / D、趴下后 Q / E + 空格 | 跨步、侧闪 |
| C、J、V、按住中键 | 循环视角、变焦、查看角色、自由观察 |
| Tab、B、上下、左右、Enter、Delete | 背包、人偶状态、选行、切换状态、使用、移除 |
| 1、4、H、M | 拿出读数器、收起、换手、人偶镜像 |
| Home、F2–F5 | 入口复位、指定障碍前复位 |

## 结构与验证

- [蓝图与关卡](Content/Ridge) 保存角色、游戏模式、实测碰撞、站点和原生资产。移动参数在 BP_PlayerCharacter 的 Motion 类目，站点半径与障碍尺寸由场景实例配置。
- [运行时](Source/SurvivalLab) 包含输入控制、运动、全身程序化动画、HUD、玩家记录、背包、健康和网络同步。服务器决定交互、翻越和计分。AI 的移动使用同一个角色。
- `Tools/Check.ps1 -Case Climb -Geometry` 在编辑器回放斜向、贴墙、助跑和空中抓边，检查支撑、落点与变形后网格。`python Tools/ledge_review.py Saved/RidgeTests/ledge.csv --geometry` 核对接触时间和穿入深度。打包版用 `-Case Climb` 回放，逐顶点检查仅在编辑器启用。
- 用 `Tools/Check.ps1 -Case Basin -Suffix Pump01` 检验选图、泵站水位、建议路线、实际涉水、走桥、回训练场继续及东门撤离。在沉泵湾用 `Tools/Check.ps1 -Case BasinClimb -Geometry` 采样障碍，再用 `python Tools/ledge_review.py Saved/RidgeTests/banks.csv --geometry --basin` 检查 24 条动作。
- `Tools/Check.ps1 -Case Terrain -Geometry` 在北岭行动地图检查障碍和动画。接着用 `python Tools/ledge_review.py Saved/RidgeTests/terrain.csv --geometry --terrain` 复核，训练和行动均可用 `-FixedRate 30`、`60`、`120` 检查不同帧率。
- 用新后缀运行 `Tools/Check.ps1 -Case Career -Suffix Trial01`，再以同一后缀运行 CareerRead 检验跨进程存档与报酬。LedgerGuard 使用自己的两份测试记录模拟旧窗口、校验异常和未知版本。每次独立测试用新的后缀。测试不会读写正式仓库。
- [测试入口](Tools/Check.ps1) 可选 Movement、Input、Reel、Route、Profile、Audio、Pair、Rival。Movement 包含隔离布置，Route 从默认入口走完整往返，Profile 同路程开渲染且不录制，Audio 只测游戏的离线混音器，Rival 验证 AI 玩家在练习场的视野、交互、翻越与组合动作，Pair 仅使用本机回环上的编辑器服务端和两个客户端。测试日志在 Saved/RidgeTests，测试录入只进 UE。Pair 不能代替互联网联机测试。
- [制作约定](AGENTS.md) 记录接手边界、艺术目标和原有计划。Blender 和声音制作原件与独立资源归档分开保存。
- 用 `.\Tools\Check.ps1 -Case Fog -Suffix Run01` 走默认基地、训练、出击、暂存、继续、撤离和仓库。每次用新的后缀。接着以相同后缀运行 Recover 检查进程重开和交易。Gates 检查各出口，Contest 检查对手，Visitor 和 VisitorPlay 定种稀有对手，RouteRace 以旁观状态检查对手自主撤离，Signal 检查信号和物资掉落。Stride 加 -Stops 采集脚步与刹停，用 Python 运行 `Tools/stride_review.py Saved/RidgeTests/stride.csv --verify` 检查脚步。
