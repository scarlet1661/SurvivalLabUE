"""Local release regression. The actual package and small historical fixtures run in a fresh temp tree."""
from pathlib import Path
import argparse
import sys
import os
import subprocess
import tempfile
import time
import contextlib
import shutil
import zipfile
sys.path.insert(0,str(Path(__file__).resolve().parent))
import bundle as b


def fixture(dir_, version, damaged=False):
    dir_.mkdir()
    sample=dir_/"sample"
    sample.write_bytes(b"fixture-only-"+version.encode("ascii"))
    files={name: sample for name in (b.RUN,b.VC,"SurvivalLab.exe")}
    asset=b.create_bundle(files,b.HERE.parents[1]/"Build/Windows/Application.ico",version,dir_)
    if damaged:
        with zipfile.ZipFile(asset) as z:
            start=min(x.header_offset for x in z.infolist())
            entries={name:z.read(name) for name in z.namelist()}
        entries[b.RUN]=b"!"*len(entries[b.RUN])
        with asset.open("r+b") as f:
            f.truncate(start)
        with zipfile.ZipFile(asset,"a") as z:
            for name, buf in entries.items():
                z.writestr(name,buf)
    return asset


def check_channel(root):
    rules=root/"Source/SurvivalLab/SurvivalLab.Build.cs"
    rules.parent.mkdir(parents=True)
    game=root/Path(b.RUN).name
    other=root/"misc.bin"

    def rejects(fn,*args):
        try:
            fn(*args)
        except ValueError:
            return
        raise AssertionError("Unexpected release metadata allowed")

    def pin(repo):
        rules.write_text(f'string channel = "{repo}";\n// FOGLINE_RELEASE_CHANNEL\n', "utf8")

    pin("")
    b.require(b.public_channel(root)=="","Inactive channel")
    for bad in ("scarlet1661/SurvivalLabUE","scarlet1661/../Demo","other/Demo","scarlet1661/Example/"):
        pin(bad)
        rejects(b.public_channel,root)
    pin("scarlet1661/ExamplePlaytest")
    slug=b.public_channel(root)
    for codec in ("utf8","utf-16-le"):
        good=(slug+"\0").encode(codec)
        game.write_bytes(good)
        b.verify_private_paths(game,slug)
        rejects(b.verify_private_paths,game)
        other.write_bytes(good)
        rejects(b.verify_private_paths,other,slug)
        for value in (slug+"-other","scarlet1661","SurvivalLabUE","github_pat_","Documents/Codex"):
            game.write_bytes(good+(value+"\0").encode(codec))
            rejects(b.verify_private_paths,game,slug)
        game.write_bytes(b"no pin")
        rejects(b.verify_private_paths,game,slug)
    print("CHANNEL_OK strict pin and private metadata checks")


@contextlib.contextmanager
def qa_tree(proof):
    root=Path(tempfile.mkdtemp(prefix="isolate-",dir=proof))
    try:
        yield root
    finally:
        # The shell sometimes holds a new .lnk open just after the test process exits.
        for backoff in (0, .12, .3, .6, 1, 2):
            time.sleep(backoff)
            b.require(root.absolute()==root.resolve() and root.parent==proof and root.name.startswith("isolate-"),"unsafe test root")
            try:
                shutil.rmtree(root)
                break
            except PermissionError as exc:
                if exc.winerror!=32 or backoff==2:
                    raise


def verify(exe, proof, smoke):
    b.require(exe.name==b.ASSET and exe.is_file(), "Expected installed release candidate")
    text=(exe.parent/"Release.md").read_text("utf8")
    b.require(b.digest(exe) in text and f"{exe.stat().st_size:,}" in text, "Announcement mismatch")
    proof.mkdir(exist_ok=True,parents=True)
    with qa_tree(proof) as folder:
        root=Path(folder)
        check_channel(root)
        test=root/"test.exe"
        b.compile_cs(test,["Verify.cs"],["/win32icon:"+str(b.HERE.parents[1]/"Build/Windows/Application.ico")],"exe")
        old=fixture(root/"old","0.9.1")
        middle=fixture(root/"middle","0.10.0")
        bad=fixture(root/"broken","0.10.1",True)
        cmd=[test,root,exe,old,middle,bad,proof]
        if smoke:
            cmd.append("smoke")
        result=subprocess.run(cmd,stdout=subprocess.PIPE,stderr=subprocess.STDOUT,
                              creationflags=subprocess.CREATE_NO_WINDOW)
        log=result.stdout.decode("utf8",errors="replace").replace("\r\n","\n")
        print(log)
        (proof/"checks.txt").write_text(log,"utf8")
        if result.returncode:
            raise SystemExit(result.returncode)


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe",type=Path)
    parser.add_argument("proof",type=Path)
    parser.add_argument("--smoke",action="store_true")
    args=parser.parse_args()
    verify(args.exe.resolve(),args.proof.resolve(),args.smoke)
