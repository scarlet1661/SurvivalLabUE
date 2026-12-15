# 两台电脑共用一个 UE 工程

建议为 Survival Lab 使用双方都有读写权的私有 GitHub 仓库。原网页仓库和其分支照旧。双方各自登录自己的 GitHub 账号。

## 第一次连接

- 两人先决定同一个远端。已有 UE 仓库时先查看它的分支、提交和已有工程，保留双方工作。两份独立建立的工程需要逐项对接，不能直接覆盖。只有一份工程时，持有该工程的一方将其作为起点，另一方从远端克隆。不要两个人各建一份空项目。
- 这份工程已经是 Git 仓库。在 GitHub Desktop 使用 File → Add Local Repository，选择包含 SurvivalLab.uproject 的根目录。新创建远端时确认 Keep this code private 已选，核对账号、权限与目标后再发布。远端已有历史时先单独克隆检查。
- 在第二台电脑使用 File → Clone repository。确认当前分支一致。GitHub Desktop 随附 Git LFS，仓库内 .gitattributes 已跟踪 .uasset 和 .umap。首次打开前检查资产大小。能用终端 Git 时，在根目录运行 Tools/SyncCheck.ps1，若只拿到了指针，在有权限的仓库内运行 git lfs pull 并重新检查。
- 工程使用 UE 5.8.4、Windows 64 位、自带引擎插件和 C++ 模块。首次编译需要 Visual Studio 2022 C++ Build Tools 及 Windows SDK，参考 Tools/BuildEditor.ps1。试玩者可直接运行独立包，无需安装编辑器。外部 .blend 等制作原件另存私有归档，正常启动使用仓库中的 .uasset。

## 每次交接

1. 开工前保存本地工作，退出编辑器，再 Fetch origin、Pull origin。核对分支和提交。按需重编 C++，然后打开项目。
2. 先约定谁改哪张地图、蓝图或骨骼。每人用独立分支，保持每个二进制文件只有一个作者。合并并拉取同一个提交后两边才会对齐。变更进行中不要让云盘同步器覆盖项目或 .git。
3. 编辑器 Save All 后退出。检查 Changes 中只有需要交接的源码、项目配置、Content 和说明，Commit 后 Push origin。另一方重复拉取并检查。遇到同名二进制冲突，分别保留两边资产，由作者在编辑器内合并后重新提交。
4. 运行 Tools/SyncCheck.ps1 核对 git 提交、工作树、LFS 内容及编译工具。它只检查本地，不联网。若来源是解压包，按文件完整性检查，不能证明和远端是同一个提交。客户端实际运行、两人都能构建和相同提交是三种独立证据。

[GitHub Desktop 同步说明](https://docs.github.com/en/desktop/keeping-your-local-repository-in-sync-with-github/syncing-your-branch) · [大文件支持](https://docs.github.com/en/desktop/configuring-and-customizing-github-desktop/about-git-large-file-storage-and-github-desktop)
