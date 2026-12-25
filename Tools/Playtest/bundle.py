"""Assemble a local, offline Windows player candidate. Never publish or modify a release."""
import argparse
import hashlib
import json
import mmap
import os
from pathlib import Path
import re
import shutil
import sqlite3
import subprocess
import sys
import tempfile
import zipfile

HERE = Path(__file__).resolve().parent
ASSET = "Fogline-Setup.exe"
RUN = "SurvivalLab/Binaries/Win64/SurvivalLab-Win64-Shipping.exe"
VC = "Engine/Extras/Redist/en-us/vc_redist.x64.exe"
FONTS = {"SurvivalLab/Content/FogFonts/"+f for f in (
    "Barlow-OFL.txt", "Noto-OFL.txt", "Rajdhani-OFL.txt", "BarlowCondensed-Bold.ttf",
    "DispatchMedium.ttf", "DispatchHeavy.ttf", "Rajdhani-SemiBold.ttf")}
INCLUDE = {RUN, VC, "NOTICES.txt", "SurvivalLab.exe",
    "Engine/Binaries/ThirdParty/DbgHelp/dbghelp.dll",
    "Engine/Binaries/ThirdParty/MsQuic/v220/win64/msquic.dll",
    "Engine/Binaries/ThirdParty/NVIDIA/NVaftermath/Win64/GFSDK_Aftermath_Lib.x64.dll",
    "Engine/Binaries/ThirdParty/Ogg/Win64/VS2015/libogg_64.dll",
    "Engine/Binaries/ThirdParty/Vorbis/Win64/VS2015/libvorbis_64.dll",
    "Engine/Binaries/ThirdParty/Vorbis/Win64/VS2015/libvorbisfile_64.dll",
    "Engine/Binaries/ThirdParty/Windows/XAudio2_9/x64/xaudio2_9redist.dll",
    "Engine/Config/StagedBuild_SurvivalLab.ini", "Engine/Content/Renderer/TessellationTable.bin",
    "Engine/Content/Slate/Cursor/invisible.cur",
    "Engine/Plugins/NNE/NNERuntimeORT/Binaries/ThirdParty/Onnxruntime/Win64/onnxruntime.dll",
    "SurvivalLab/Binaries/Win64/tbb12.dll", "SurvivalLab/Binaries/Win64/tbbmalloc.dll",
    "SurvivalLab/Binaries/Win64/D3D12/x64/D3D12Core.dll",
    "SurvivalLab/Binaries/Win64/DML/x64/DirectML.dll",
    "SurvivalLab/Content/Paks/global.ucas", "SurvivalLab/Content/Paks/global.utoc",
    "SurvivalLab/Content/Paks/SurvivalLab-Windows.pak",
    "SurvivalLab/Content/Paks/SurvivalLab-Windows.ucas",
    "SurvivalLab/Content/Paks/SurvivalLab-Windows.utoc"} | FONTS
EXCLUDE = {"Manifest_UFSFiles_Win64.txt", "Manifest_NonUFSFiles_Win64.txt",
           "Engine/Extras/Redist/en-us/vc_redist.arm64.exe",
           "SurvivalLab/Binaries/Win64/D3D12/x64/d3d12SDKLayers.dll"}


def require(condition, message):
    if not condition:
        raise ValueError(message)


def digest(file):
    with file.open("rb") as stream:
        return hashlib.file_digest(stream, "sha256").hexdigest()


def public_channel(source):
    rules=(source/"Source/SurvivalLab/SurvivalLab.Build.cs").read_text("utf-8-sig")
    if "FOGLINE_RELEASE_CHANNEL" not in rules:
        return ""  # A revision predating the optional in-game updater.
    values=re.findall(r'^\s*string channel = "([^"]*)";\s*$',rules,re.M)
    require(len(values)==1,"Review release origin in the verified checkout")
    channel=values[0]
    if channel:
        require(re.fullmatch(r"scarlet1661/[A-Za-z0-9_-][A-Za-z0-9._-]{0,79}",channel)
                and ".." not in channel and not channel.endswith(".")
                and "survivallabue" not in channel.casefold(),"Invalid public release origin")
    return channel


def verify_private_paths(path, channel=""):
    # Inspect both narrow and Windows wide strings without decoding executable data.
    markers = {os.environ["USERPROFILE"], os.environ["USERPROFILE"].replace("\\", "/"),
               "SurvivalLabUE", "scarlet1661", "Documents/Codex", "github_pat_", "-----BEGIN PRIVATE KEY-----"}
    found=False
    with path.open("rb") as f, mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ) as buf:
        for marker in markers:
            for codec in ("utf8", "utf-16-le"):
                offset=buf.find(marker.encode(codec))
                if marker=="scarlet1661" and channel and path.name==Path(RUN).name:
                    # Only the exact, null-terminated public repo pinned by this build may be present.
                    approved=(channel+"\0").encode(codec)
                    while offset>=0 and buf[offset:offset+len(approved)]==approved:
                        found=True
                        offset=buf.find(marker.encode(codec),offset+len(approved))
                require(offset==-1, f"Review private metadata in {path.name}")
    require(not channel or found, "Shipping update channel differs from source")


def release_details(desk, sha):
    # The public text is derived only from delivered, version-bound announcement rows.
    sys.path.insert(0, str(desk / "desk"))
    import ledger
    import release_numbers as numbers
    db = sqlite3.connect((desk / "data/desk.sqlite3").as_uri() + "?mode=ro", uri=True)
    try:
        db.row_factory = sqlite3.Row
        row = db.execute("SELECT sha,tag,notes,entries FROM releases WHERE sha=?", (sha,)).fetchone()
        require(row is not None, "No local receipt for this revision")
        version = numbers.receipt_version(row)
        require(version and max(map(int, version.split("."))) <= 65534, "Invalid Windows version")
        label = numbers.label(version, numbers.receipt_subtitle(row))
        notes = ledger.player_announcement(row)
        require(notes.startswith("《雾线撤离》更新公告\n版本 " + label + "\n"), "Announcement mismatch")
        require(not re.search(r"(?i)SurvivalLabUE|scarlet1661|[a-f0-9]{32,}|[<>]|\]\(|github_pat_", notes),
                "Check private references in the player notes")
        return version, label, notes.split("\n", 2)[2].strip()
    finally:
        db.close()


def checked_files(stage, source, sha):
    receipt = json.loads((stage / "verified.json").read_text("utf8"))
    require(receipt["commit"] == sha and receipt["configuration"] == "Shipping" and
            receipt["engine"].startswith("5.9."), "Wrong stage")
    def git(*args):
        return subprocess.check_output(["git", "-C", str(source), *args]).decode("utf8").strip()
    require(git("remote", "get-url", "origin") == "https://github.com/scarlet1661/SurvivalLabUE.git" and
            git("rev-parse", "HEAD") == sha and not git("status", "--porcelain", "--untracked-files=all"),
            "Use the clean verified checkout")
    root = stage / "Stage/Windows"
    files = {}
    require(root.is_dir() and not root.is_junction() and not root.is_symlink(), "Missing stage")
    for path in root.rglob("*"):
        require(not path.is_junction() and not path.is_symlink(), "Unexpected link")
        if path.is_file():
            name = path.relative_to(root).as_posix()
            if name not in EXCLUDE:
                files[name] = path
    require(set(files) == INCLUDE, f"Review changed package files: {set(files) ^ INCLUDE}")
    require(digest(files[RUN]) == receipt["binary"].lower() ==
            digest(source / "Binaries/Win64" / Path(RUN).name), "Wrong Shipping executable")
    for key in FONTS:
        require(digest(files[key]) == digest(source / "Content/FogFonts" / Path(key).name), "Font mismatch")
    ufs = {line.split("\t")[0] for line in
           (root / "Manifest_UFSFiles_Win64.txt").read_text("utf-8-sig").splitlines()}
    for name in ufs:
        require(name.startswith(("Engine/", "SurvivalLab/")) and ".." not in name.split("/") and
                not re.search(r"(?i)(^|/)(\.git|Saved|Source|Intermediate|Tools|Docs)/|\.(py|cs|cpp|h|pdb|log|key|pem|sav|sqlite3|pfx|md)$", name),
                "Unexpected cooked content: " + name)
    require(set(receipt["maps"]) == {p.replace("SurvivalLab/Content/", "/Game/")[:-5] for p in ufs
                                    if p.startswith("SurvivalLab/") and p.endswith(".umap")}, "Map mismatch")
    require(files["Engine/Config/StagedBuild_SurvivalLab.ini"].read_text("utf-8-sig").strip() == "",
            "Review changed loose config")
    # Use the OS trust check on the dependency that can request elevation.
    subprocess.run([str(Path(os.environ["SystemRoot"]) / "System32/WindowsPowerShell/v1.0/powershell.exe"),
        "-NoProfile", "-NonInteractive", "-Command",
        "$ErrorActionPreference='Stop'; $env:PSModulePath=$PSHOME+'/Modules'; "
        "$s=Get-AuthenticodeSignature -LiteralPath $env:FOG_VC; if($s.Status -ne 'Valid' -or "
        "$s.SignerCertificate.Subject -notlike 'CN=Microsoft Corporation,*'){exit 1}"],
        env={**os.environ, "FOG_VC":str(files[VC])}, creationflags=subprocess.CREATE_NO_WINDOW, check=True)
    channel=public_channel(source)
    for key,file in files.items():
        if file.stat().st_size:
            verify_private_paths(file,channel if key==RUN else "")
    return files


def compile_cs(dest, sources, more=(), kind="winexe"):
    compiler = Path(os.environ["SystemRoot"]) / "Microsoft.NET/Framework64/v4.0.30319/csc.exe"
    subprocess.run([str(compiler), "/nologo", "/codepage:65001", "/platform:x64", "/optimize+", "/debug-",
                    "/warnaserror+", "/target:"+kind, "/out:"+str(dest),
                    "/r:System.Windows.Forms.dll", "/r:System.Drawing.dll",
                    "/r:System.IO.Compression.dll", "/r:Microsoft.CSharp.dll",
                    *more, *map(str, sources)], cwd=HERE, check=True)


def create_bundle(files, icon, version, folder):
    require(re.fullmatch(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}", version) and
            max(map(int, version.split("."))) <= 65534, "Invalid version")
    root = Path(folder)
    dest = root / ASSET
    require(not dest.exists(), "Existing candidate is immutable")
    with tempfile.TemporaryDirectory(dir=root) as work:
        tmp = Path(work)
        info = tmp / "Info.cs"
        info.write_text('using System.Reflection;\n[assembly:AssemblyProduct("雾线撤离")]\n'
                        f'[assembly:AssemblyVersion("{version}.0")]\n[assembly:AssemblyFileVersion("{version}.0")]\n'
                        f'[assembly:AssemblyInformationalVersion("{version}")]\n', "utf8")
        opts = ["/win32icon:"+str(icon), "/win32manifest:client.manifest"]
        compile_cs(tmp / "Fogline.exe", ["Client.cs",info], [*opts,"/define:LAUNCHER"])
        (tmp / "Fogline.version").write_text(version+"\n","ascii", newline="\n")
        items = {**files, "Fogline.exe":tmp/"Fogline.exe", "Fogline.version":tmp/"Fogline.version"}
        index = tmp/"package.txt"
        index.write_text(version+"\n"+"".join(f"{name}|{p.stat().st_size}|{digest(p)}\n"
                         for name,p in sorted(items.items())), "utf8", newline="\n")
        candidate = tmp/ASSET
        care = tmp / "Fogline-Profiles.exe"
        compile_cs(care, ["Client.cs","Payload.cs","Care.cs",info], [*opts,"/define:PROFILE_TOOL"])
        verify_private_paths(care)
        compile_cs(candidate, ["Client.cs","Payload.cs","Care.cs","Installer.cs","Window.cs",info],
                   [*opts, "/resource:"+str(index)+",package.txt", "/resource:"+str(care)+",profiles.exe"])
        verify_private_paths(candidate)
        with zipfile.ZipFile(candidate, "a", compression=zipfile.ZIP_DEFLATED, compresslevel=6, allowZip64=False) as archive:
            for name, file in sorted(items.items()):
                store = file.suffix in {".pak", ".ucas", ".utoc"}
                entry = zipfile.ZipInfo(name)
                entry.compress_type = zipfile.ZIP_STORED if store else zipfile.ZIP_DEFLATED
                with file.open("rb") as src, archive.open(entry, "w") as dst:
                    shutil.copyfileobj(src, dst, length=1024*1024)
        require(candidate.stat().st_size < 2**31, "Exceeds GitHub per-asset limit")
        with zipfile.ZipFile(candidate) as archive:
            require(sorted(archive.namelist()) == sorted(items), "Output inventory mismatch")
            for name, path in items.items():
                with archive.open(name) as member:
                    require(hashlib.file_digest(member,"sha256").hexdigest()==digest(path), f"Archive mismatch: {name}")
        candidate.rename(dest)
    return dest


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for arg in ("desk","stage","source","out"):
        parser.add_argument("--"+arg, type=lambda s:Path(s).resolve(), required=True)
    parser.add_argument("--commit",required=True)
    args=parser.parse_args()
    require(re.fullmatch("[0-9a-f]{40}",args.commit),"Expected an exact commit")
    version,label,notes=release_details(args.desk,args.commit)
    files=checked_files(args.stage, args.source, args.commit)
    args.out.mkdir(exist_ok=True,parents=True)
    dest=args.out/version
    require(not dest.exists(), "Keep prior candidates. Use a new output directory.")
    with tempfile.TemporaryDirectory(dir=args.out) as temp:
        folder=Path(temp)/version
        folder.mkdir()
        exe=create_bundle(files,args.source/"Build/Windows/Application.ico",version,folder)
        size=exe.stat().st_size
        sha=digest(exe)
        md=(f"# 雾线撤离 · {label}\n\n"
            f"**Windows 10 / 11 · 64 位**　{size/1048576:.1f} MiB（{size:,} 字节）\n\n"
            f"展开下方 **Assets**，下载 **{ASSET}**。无需安装 Unreal 编辑器、Git 或 GitHub Desktop。\n\n"
            "- **第一次玩**　双击安装包，选择「开始安装」，完成后点「启动游戏」。首次安装且桌面没有游戏入口才会添加快捷方式。\n"
            "- **已经装过试玩版**　先退出游戏，打开同一个安装包，点「立即更新」。无需先卸载或逐版安装。更新不会重新创建桌面图标。\n"
            "- **修复或回退**　再次打开安装包可检查文件，或恢复上一版本及当时的进度。两版存档独立保留。\n\n"
            "- **查找与卸载**　重开安装包可直接打开游戏目录或个人存档。Windows 设置 → 应用 → 已安装的应用 → 雾线撤离 · 试玩版。卸载时保留档案与存档工具。\n\n"
            "请保留存档。如果 Windows 提示安装 Microsoft Visual C++ 运行库，请确认发布者是 Microsoft Corporation。\n\n"
            f"SHA-256　`{sha}`\n\n## 本版更新\n\n{notes}\n")
        (folder/"Release.md").write_text(md,"utf8")
        folder.rename(dest)
        print(json.dumps(dict(tag="v"+version,asset=ASSET,files=len(files)+2,bytes=size,sha256=sha),ensure_ascii=False))


if __name__=="__main__":
    main()
