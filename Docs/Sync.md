# 多人共用同一个 UE 工程

UE 共用私有仓库 [scarlet1661/SurvivalLabUE](https://github.com/scarlet1661/SurvivalLabUE)，默认分支 `main`。网页仓库和本地游戏存档各自保留。GitHub Desktop 通过提交、推送和拉取交换工程文件。

## 本机桌面试玩版

双击桌面「雾线撤离」即可启动 Win64 客户端。悬停可看版本号。若更新时有游戏正在运行，正常退出那局，下次启动就是新版本。用户文档下的 `Codex/SurvivalLabDesktop/Profile` 存放个人存档和设置，和各版客户端分开。

发布者每次受托向私有 main 推送时（含「快速 push」），先确认仓库仍为私有，验收待交付版本，在该提交的干净工程根目录用 PowerShell 7 执行以下命令。

```powershell
$commit = git rev-parse HEAD
./Tools/PublishMain.ps1 -Commit $commit -Push
```

看到 `RIDGE_REMOTE_READY` 即可通知协作者拉取。出现 `RIDGE_DESKTOP_READY` 才代表同一版的本机入口已就绪。工程会先在单独目录打包，通过临时快捷方式验证舰舱、读档出击和拔刀，检查程序与资源后切换正式入口。上一版程序保留，旧快捷方式备份在新版目录的 `previous-*.lnk`。

若推送已成功、桌面更新中断，修复问题后执行 `./Tools/PublishMain.ps1 -Commit $commit` 补验该版本。已有有效版本会复用。可用 `-Checkout` 指定同一提交的干净副本。发现远端已变、文件损坏或入口被手动修改时保留现场，查明差异后再处理。普通拉取和其他人的推送不会改这台电脑的桌面。

## 第一次连接

1. 受邀者用被邀请的 GitHub 账号[接受邀请](https://github.com/scarlet1661/SurvivalLabUE/invitations)。如遇 404，先检查右上角账号及 GitHub 通知。已能访问仓库则跳过。
2. GitHub Desktop 登录同一账号，选 **File → Clone repository → URL**，填入 `https://github.com/scarlet1661/SurvivalLabUE.git`，选一个新的空文件夹。等 Git LFS 下载完成，确认当前分支为 `main`。本机已有该仓库的 Git 副本可用 **File → Add Local Repository** 添加。已有独立 UE 工程的，保留原件，另外克隆本仓库，逐项迁入变更。
3. 只同步文件无需安装 UE。双击根目录 `CheckSync.cmd` 可核对提交编号、分支和大文件完整性。两边先 Fetch 并 Pull，再比对窗口中的提交编号。先解决本地修改或缺失资产，才能认定内容相同。脚本只读本地副本。
4. 参加制作需 Windows 64 位、UE 5.9.0、Visual Studio 2022 的 C++ 游戏开发工具和 Windows SDK。默认双击 `SurvivalLab.uproject`。需指定引擎目录时可用 `OpenEditor.cmd "D:\UE_5.9\Engine"`。只玩独立包无需安装编辑器。外部 .blend 等原件另存私有归档，正常启动使用仓库中的 .uasset。

引擎须各自在 Epic 获取。两边使用相同的 5.9.0 补丁和发行渠道，避免新版本写回资产后旧编辑器无法打开。源码引擎使用 [Epic 5.9.0-release](https://github.com/UnrealEngine/UnrealEngine/tree/5.9.0-release)，也可以通过环境变量 `UE59_ROOT` 指定 5.9 根目录。工程脚本会检查实际版本和构建回执。仓库不带 Epic 的引擎源码、个人注册表、项目缓存或存档。

## 每次拉取后

1. 保存工作，关闭这个项目的 UE 窗口，在 GitHub Desktop 中 Fetch、Pull。确认是要运行的分支。
2. 在 Desktop 选 **Repository → Show in Explorer**，双击该目录里的 **SurvivalLab.uproject**。工程默认开启 UE 的启动编译。每次编辑器构建都会先检查 Git 冲突和资源，即使本次代码没有变化。随后只编译有变化的部分。
3. 遇到未修改的 UE 大文件占位指针，先从本地 Git LFS 缓存恢复。缓存中没有时，只从本项目的 `origin` 获取当前提交缺少的这些资源，并核对 SHA-256。不会撤销本地删除、覆盖手改的指针、切分支、拉取源码或合并本地工作。

**遇到问题时**　打开同目录下的 `Saved/Logs/EditorAssets.log`，先看首行的 UTC 时间和提交号。末行 `RIDGE_LOCAL_CHECK_OK` 表示本轮资源检查通过，C++ 编译结果另看 UE 的构建日志。下载失败时先检查 GitHub 登录和仓库权限。手改过的占位文件或冲突需先保留工作并由编辑者处理，再重新打开。

如果日志时间没有更新，检查 UE 编辑器偏好设置中的 **Force Compilation at Startup**。个人设置可覆盖项目默认值。此时也可以双击 **OpenEditor.cmd** 强制走同一个构建入口并查看详细输出。已打开的编辑器窗口、其他工程副本和已打包的游戏各自独立。

## 新成员第一次验收

在 main 上拉取完整的 Content。0.9.0 基线含 4 张地图、236 个原生资源和随包字体。新版可能增加文件，具体以当前提交的 Git LFS 清单和 CheckSync.cmd 结果为准。首次打开时部分旧资产会提示未记录引擎版本。先检查实际运行版本与资源加载情况，避免只为了消除提示批量重存其他人正在编辑的二进制资产。

需要独立试玩时，用 `Tools\Package.ps1` 在本机生成 Win64 包。打开最外层的 SurvivalLab.exe，按 G 选演练，按 M 查看路线并按 Enter 追踪，回到整备页再次按 Enter 出击。完整操作见 [玩法和按键](../README.md)。新机器的仓库、角色选择和进度相互独立。

快速确认已加载 0.10 模块时，进入任一行动区，趴下后按 **Tab**。画面左边的角色也应趴下，可以拖动旋转。右边显示穿戴容器和对应的格子。按 **B** 单独显示健康，再按 **B** 返回时角色仍然趴着。用旧版独立游戏打开项目目录里的资源无法更新已经打包的界面。

准备同时开发时先从同一提交各建自己的分支。尤其是地图、蓝图和角色资源，同一文件同一时间只由一人编辑。提交后在私有仓库开合并请求，其他人在合入之后拉取 main。仓库可以直接用于编译游戏，未跟踪的 Import 原件只在重新制作对应资产时需要。

## 从旧工程升级

先在 GitHub Desktop 检查 Changes 并保存现有工作，再拉取新版。用同一目录的 `OpenEditor.cmd` 自动更新模块。旧包可以独立保留，切勿把旧的 Binaries、Intermediate、Saved 或打包成品从一台电脑复制给另一台。使用源码版时，Windows 开始菜单中的编辑器、Epic Launcher 的引擎列表以及实际工程目标是三处不同入口。双击仓库中的 OpenEditor.cmd 会核对已安装引擎、工程关联、模块构建编号和文件版本。

0.9.0 的开发和打包使用 Epic Games Launcher 安装的 5.9.0（CL 61469031）。如未显式指定目录或设置 `UE59_ROOT`，脚本优先检测当前用户及全机安装的 Launcher 版本，再找注册过的 5.9。迁移后若仍有旧的 `UE59_ROOT`，请把它指向有效的 5.9 目录或取消该覆盖。脚本不会自动降级。

首次运行在基地按 E，点装备卡片或圆接点试穿，X 自动配装。新档从仓库领初始库存，旧档升级不重发。不要同步 Saved、打包缓存或用户配置。提交资产前检查 `git lfs status`，同一份二进制模型由一人编辑，确认他人未改后再提交。

源码版仍可显式指定。首次完整构建还需编译 ShaderCompileWorker，打包需有同版本的 UnrealPak、UnrealLightmass 和 BootstrapPackagedGame。无需同时安装两套引擎。

开发入口使用 Windows 自带的 PowerShell。在各级执行策略都未配置的机器上，只给本次子进程指定 `RemoteSigned`，可运行本地 Git 检出的脚本。账号和系统设置保持原样。若已配置策略，则全部遵从。下载的未签名脚本可能被系统拒绝，优先使用 GitHub Desktop 克隆的副本。请先确认仓库和脚本可信。

## 核对运行版本

- `.\OpenEditor.cmd --prepare-only` 和 [BuildEditor.cmd](../BuildEditor.cmd) 都执行启动前的检查与编译，不打开编辑器。看到 `RIDGE_BUILD_READY SurvivalLabEditor` 表示该副本的编辑器模块准备完成。只对比提交与资源时用 `CheckSync.cmd`。
- `Tools/Check.ps1` 在使用编辑器测试前自动更新模块。传入 `-Game` 时只测试指定的成品。`Tools/Package.ps1` 在烘焙前检查编辑器和游戏两个目标，旧参数 `-Compiled` 也保留增量检查。
- 在工程根目录运行 `.\OpenEditor.cmd --check-only` 仅核对兼容性，不编译。预期显示 `Verified SurvivalLabEditor UE 5.9.0 Win64 Development` 和实际编辑器路径。游戏标题下的版本来自当前引擎，运行日志可搜索 `FOGLINE_ENGINE`。
- 这个发行标签的 [MetaData.cs](https://github.com/UnrealEngine/UnrealEngine/blob/3eff67728f3af055923319b71972e86b39cc77bd/Engine/Source/Programs/Shared/MetaData.cs#L20-L25) 仍给部分 .NET 工具写入 `5.8.0.0`。核对游戏版本时，请看上面的运行信息、`Engine/Build/Build.version`、原生程序版本和构建回执。保留 Epic 原始标记。
- 共用同一套引擎时，`Tools/Package.ps1` 会等待另一项打包任务释放 AutomationTool。先看到等待提示时，让已经在跑的任务正常结束。两项任务分别使用各自的输出目录。

## 每次交接

1. 开工前保存本地工作，退出编辑器，再 Fetch origin、Pull origin。核对分支和提交。双击 `SurvivalLab.uproject` 启动。
2. 先约定谁改哪张地图、蓝图或骨骼。小改动轮流在 main 提交。需要同时制作时各用独立分支，保持每个二进制文件只有一个作者。合并并拉取同一个提交后两边才会对齐。变更进行中不要让云盘同步器覆盖项目或 .git。
3. 编辑器 Save All 后退出。检查 Changes 中只有需要交接的源码、项目配置、Content 和说明，Commit 后 Push origin。另一方重复拉取并检查。遇到同名二进制冲突，分别保留两边资产，由作者在编辑器内合并后重新提交。
4. 运行 Tools/SyncCheck.ps1 核对 git 提交、工作树、LFS 内容及编译工具。它只检查本地，不联网。若来源是解压包，按文件完整性检查，不能证明和远端是同一个提交。客户端实际运行、每位协作者都能构建和相同提交是三种独立证据。

[GitHub Desktop 同步说明](https://docs.github.com/en/desktop/keeping-your-local-repository-in-sync-with-github/syncing-your-branch) · [大文件支持](https://docs.github.com/en/desktop/configuring-and-customizing-github-desktop/about-git-large-file-storage-and-github-desktop)
