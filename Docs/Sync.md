# 多人共用同一个 UE 工程

UE 共用私有仓库 [scarlet1661/SurvivalLabUE](https://github.com/scarlet1661/SurvivalLabUE)，默认分支 `main`。网页仓库和本地游戏存档各自保留。GitHub Desktop 通过提交、推送和拉取交换工程文件。

## 第一次连接

1. 受邀者用被邀请的 GitHub 账号[接受邀请](https://github.com/scarlet1661/SurvivalLabUE/invitations)。如遇 404，先检查右上角账号及 GitHub 通知。已能访问仓库则跳过。
2. GitHub Desktop 登录同一账号，选 **File → Clone repository → URL**，填入 `https://github.com/scarlet1661/SurvivalLabUE.git`，选一个新的空文件夹。等 Git LFS 下载完成，确认当前分支为 `main`。本机已有该仓库的 Git 副本可用 **File → Add Local Repository** 添加。已有独立 UE 工程的，保留原件，另外克隆本仓库，逐项迁入变更。
3. 只同步文件无需安装 UE。双击根目录 `CheckSync.cmd` 可核对提交编号、分支和大文件完整性。两边先 Fetch 并 Pull，再比对窗口中的提交编号。先解决本地修改或缺失资产，才能认定内容相同。脚本只读本地副本。
4. 参加制作需 Windows 64 位、UE 5.9.0、Visual Studio 2022 的 C++ 游戏开发工具和 Windows SDK。双击 `BuildEditor.cmd`，成功后运行 `OpenEditor.cmd` 打开 `SurvivalLab.uproject`。自定义安装路径示例为 `BuildEditor.cmd "D:\UE_5.9\Engine"`。只玩独立包无需安装编辑器。外部 .blend 等原件另存私有归档，正常启动使用仓库中的 .uasset。

引擎须各自在 Epic 获取。两边使用相同的 5.9.0 补丁和发行渠道，避免新版本写回资产后旧编辑器无法打开。源码引擎使用 [Epic 5.9.0-release](https://github.com/UnrealEngine/UnrealEngine/tree/5.9.0-release)，也可以通过环境变量 `UE59_ROOT` 指定 5.9 根目录。工程脚本会检查实际版本和构建回执。仓库不带 Epic 的引擎源码、个人注册表、项目缓存或存档。

## 新成员第一次验收

在 main 上拉取完整的 Content。0.8.1 基线含 4 张地图、227 个原生资源和随包字体。新版可能增加文件，具体以当前提交的 Git LFS 清单和 CheckSync.cmd 结果为准。首次打开时部分旧资产会提示未记录引擎版本。先检查实际运行版本与资源加载情况，避免只为了消除提示批量重存其他人正在编辑的二进制资产。

需要独立试玩时，用 `Tools\Package.ps1` 在本机生成 Win64 包。打开最外层的 SurvivalLab.exe，按 G 选演练，按 M 查看路线并按 Enter 追踪，回到整备页再次按 Enter 出击。完整操作见 [玩法和按键](../README.md)。新机器的仓库、角色选择和进度相互独立。

准备同时开发时先从同一提交各建自己的分支。尤其是地图、蓝图和角色资源，同一文件同一时间只由一人编辑。提交后在私有仓库开合并请求，其他人在合入之后拉取 main。仓库可以直接用于编译游戏，未跟踪的 Import 原件只在重新制作对应资产时需要。

## 从旧工程升级

先在 GitHub Desktop 检查 Changes 并保存现有工作，再拉取新版。打开工程前先构建新模块。旧包可以独立保留，切勿把旧的 Binaries、Intermediate、Saved 或打包成品从一台电脑复制给另一台。使用源码版时，Windows 开始菜单中的编辑器、Epic Launcher 的引擎列表以及实际工程目标是三处不同入口。双击仓库中的 OpenEditor.cmd 会核对已安装引擎、工程关联、模块构建编号和文件版本。

0.8.1 的开发和打包使用 Epic Games Launcher 安装的 5.9.0（CL 61469031）。如未显式指定目录或设置 `UE59_ROOT`，脚本优先检测当前用户及全机安装的 Launcher 版本，再找注册过的 5.9。迁移后若仍有旧的 `UE59_ROOT`，请把它指向有效的 5.9 目录或取消该覆盖。脚本不会自动降级。

首次运行在基地按 E，点装备卡片或圆接点试穿，X 自动配装。新档从仓库领初始库存，旧档升级不重发。不要同步 Saved、打包缓存或用户配置。提交资产前检查 `git lfs status`，同一份二进制模型由一人编辑，确认他人未改后再提交。

源码版仍可显式指定。首次完整构建还需编译 ShaderCompileWorker，打包需有同版本的 UnrealPak、UnrealLightmass 和 BootstrapPackagedGame。无需同时安装两套引擎。

开发入口使用 Windows 自带的 PowerShell。在各级执行策略都未配置的机器上，只给本次子进程指定 `RemoteSigned`，可运行本地 Git 检出的脚本。账号和系统设置保持原样。若已配置策略，则全部遵从。下载的未签名脚本可能被系统拒绝，优先使用 GitHub Desktop 克隆的副本。请先确认仓库和脚本可信。

## 核对运行版本

- 在工程根目录运行 `.\OpenEditor.cmd --check-only`。预期显示 `Verified SurvivalLabEditor UE 5.9.0 Win64 Development` 和实际编辑器路径。游戏标题下的版本来自当前引擎，运行日志可搜索 `FOGLINE_ENGINE`。
- 这个发行标签的 [MetaData.cs](https://github.com/UnrealEngine/UnrealEngine/blob/3eff67728f3af055923319b71972e86b39cc77bd/Engine/Source/Programs/Shared/MetaData.cs#L20-L25) 仍给部分 .NET 工具写入 `5.8.0.0`。核对游戏版本时，请看上面的运行信息、`Engine/Build/Build.version`、原生程序版本和构建回执。保留 Epic 原始标记。
- 共用同一套引擎时，`Tools/Package.ps1` 会等待另一项打包任务释放 AutomationTool。先看到等待提示时，让已经在跑的任务正常结束。两项任务分别使用各自的输出目录。

## 每次交接

1. 开工前保存本地工作，退出编辑器，再 Fetch origin、Pull origin。核对分支和提交。按需重编 C++，然后打开项目。
2. 先约定谁改哪张地图、蓝图或骨骼。小改动轮流在 main 提交。需要同时制作时各用独立分支，保持每个二进制文件只有一个作者。合并并拉取同一个提交后两边才会对齐。变更进行中不要让云盘同步器覆盖项目或 .git。
3. 编辑器 Save All 后退出。检查 Changes 中只有需要交接的源码、项目配置、Content 和说明，Commit 后 Push origin。另一方重复拉取并检查。遇到同名二进制冲突，分别保留两边资产，由作者在编辑器内合并后重新提交。
4. 运行 Tools/SyncCheck.ps1 核对 git 提交、工作树、LFS 内容及编译工具。它只检查本地，不联网。若来源是解压包，按文件完整性检查，不能证明和远端是同一个提交。客户端实际运行、每位协作者都能构建和相同提交是三种独立证据。

[GitHub Desktop 同步说明](https://docs.github.com/en/desktop/keeping-your-local-repository-in-sync-with-github/syncing-your-branch) · [大文件支持](https://docs.github.com/en/desktop/configuring-and-customizing-github-desktop/about-git-large-file-storage-and-github-desktop)
