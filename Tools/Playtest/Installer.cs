using System;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using Microsoft.Win32;

namespace Fogline {
    public sealed class Installer {
        readonly Client c;
        readonly string exe;
        internal readonly Care care;
        readonly RegistryKey user;
        readonly Payload payload;
        static readonly Action<int,string> Silent=delegate{};
        static readonly Func<bool> Never=delegate{return false;};
        public string Version { get { return payload.Version; } }
        public long Bytes { get { return payload.Size; } }
        public string Home { get { return c.Root; } }
        public string Warning { get; private set; }

        public Installer(string root, string desktopPath) : this(root,desktopPath,null) {}
        internal Installer(string root,string desktopPath,RegistryKey settings) {
            c=new Client(root);
            user=settings; care=new Care(c,desktopPath,user);
            exe=Assembly.GetExecutingAssembly().Location;
            payload=Payload.Embedded();
            Warning="";
        }
        public string[] Installed() { return c.Active().Select(Client.VersionOf).ToArray(); }

        static void CopyProfile(string source,string dest) {
            if (!Directory.Exists(source)) return;
            Client.Plain(source);
            Client.Ensure(dest);
            foreach(string path in Directory.EnumerateFileSystemEntries(source)) {
                Client.Plain(path);
                string next=Path.Combine(dest,Path.GetFileName(path));
                if (Directory.Exists(path)) CopyProfile(path,next);
                else {
                    File.Copy(path,next,false);
                    if (Payload.Hash(path)!=Payload.Hash(next)) throw new IOException("存档复制失败，旧版仍然可用。");
                }
            }
        }
        void Migrate(string active,string id) {
            string profile=c.Profile(id);
            Client.Ensure(profile);
            if (active=="") return;
            string prev=c.Profile(active);
            if (!Directory.Exists(prev)) throw new IOException("旧版个人目录不可用，已保留原有记录。");
            Client.Plain(prev);
            string saved=Path.Combine(prev,"Saved");
            if (!Directory.Exists(saved)) return;
            Client.Plain(saved);
            foreach (string folder in new[]{"SaveGames","Config"})
                CopyProfile(Path.Combine(saved,folder),Path.Combine(profile,"Saved",folder));
        }
        static void Swap(string dest, Action<string> write) {
            string temp=Path.Combine(Path.GetDirectoryName(dest),Guid.NewGuid().ToString("N")+".new");
            try {
                write(temp);
                if (File.Exists(dest)) { Client.Plain(dest); File.Replace(temp,dest,null); }
                else File.Move(temp,dest);
            } finally { if (File.Exists(temp)) File.Delete(temp); }
        }
        void Activate(string id,string previous) {
            string launch=Path.Combine(c.Package(id),Client.Launcher);
            string target=Path.Combine(c.Root,Client.Launcher);
            if (!File.Exists(target) || Payload.Hash(launch)!=Payload.Hash(target)) {
                Swap(target,delegate(string path) {
                    File.Copy(launch,path,false);
                    if (Payload.Hash(path)!=Payload.Hash(launch)) throw Payload.Bad();
                });
            }
            c.StartInfo(id);
            Swap(c.Pointer,delegate(string path) {
                using(var f=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None)) {
                    var bytes=Client.Utf8.GetBytes(id+"\n"+previous+"\n");
                    f.Write(bytes,0,bytes.Length);
                    f.Flush(true);
                }
            });
        }

        static void ClearUnused(string dir) {
            if (!Directory.Exists(dir)) return;
            Client.Plain(dir);
            foreach (string path in Directory.EnumerateFileSystemEntries(dir)) {
                Client.Plain(path);
                if (Directory.Exists(path)) ClearUnused(path); else File.Delete(path);
            }
            Directory.Delete(dir,false);
        }
        internal static Installer Current(string folder=null) {
            return new Installer(folder??Care.Locate(Registry.CurrentUser),
                Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),Registry.CurrentUser);
        }
        internal string[] Snapshot() { return c.Active(); }
        internal static string CleanDestination(string parent) {
            string home=Path.GetFullPath(parent).TrimEnd('\\');
            if(!String.Equals(Path.GetFileName(home),"FoglinePlaytest",StringComparison.OrdinalIgnoreCase))
                home=Path.Combine(home,"FoglinePlaytest");
            var pick=new Client(home);
            if (Directory.Exists(pick.Root)&&Directory.EnumerateFileSystemEntries(pick.Root).Any()&&
                pick.Active()[0]==""&&!File.Exists(Path.Combine(pick.Root,"last-profile.txt")))
                throw new IOException("此位置有其他文件，请选择空目录。");
            return pick.Root;
        }
        internal void CheckOwner() {
            if(user==null)return;
            string home=Care.Locate(user);
            if(String.Equals(home,c.Root,StringComparison.OrdinalIgnoreCase))return;
            var other=new Client(home);
            if(File.Exists(other.Pointer)||File.Exists(Path.Combine(home,"last-profile.txt")))
                throw new IOException("安装位置已变动，请重新打开安装包。");
        }
        internal bool CanPlay() {
            try {
                string id=c.Active()[0];
                if(id==""||!File.Exists(Path.Combine(c.Root,Client.Launcher)))return false;
                c.StartInfo(id);
                return Prior(id).OwnedLauncher(Path.Combine(c.Root,Client.Launcher));
            } catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
        }
        internal bool RestoreLink() {
            using(c.Lease()) {
                if(!CanPlay())throw new IOException("请先检查游戏文件。");
                return care.CreateShortcut();
            }
        }
        internal void OpenGame() {
            string id=c.Active()[0];
            if(id=="")throw new IOException("请先安装。");
            Care.Reveal(c.Package(id));
        }
        void Finish(string id,bool firstInstall) {
            if(firstInstall) Optional(delegate{care.CreateShortcut();},"可用安装包再次创建桌面入口。");
            Optional(delegate{
                Swap(care.Tool,delegate(string path) {
                    using(var source=Assembly.GetExecutingAssembly().GetManifestResourceStream("profiles.exe"))
                    using(var file=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None))source.CopyTo(file);
                });
                care.Register(id);
            },"系统卸载入口未更新。可从安装包卸载。");
        }
        void Optional(Action action,string text) {
            try { action(); }
            catch(Exception ex) { Warning+=text+" "+ex.Message+"\n"; }
        }
        Payload Prior(string id) {return Care.Prior(c,id);}
        // expected is what was visible at click time. A second installer cannot
        // change the meaning of an install or a restore request in another window.
        public string Apply(string[] expected, bool rollback, Action<int,string> report, Func<bool> cancelled) {
            Warning="";
            report=report??Silent;
            cancelled=cancelled??Never;
            using(c.Lease()) {
                CheckOwner();
                string[] active=c.Active();
                string current=active[0], previous=active[1];
                if(!Installed().SequenceEqual(expected)) throw new IOException("版本已变动，请重新打开安装包。");
                string kept=current==""?care.Kept():"";
                if(current=="" && (File.Exists(Path.Combine(c.Root,Client.Launcher)) || (kept==""&&File.Exists(care.Tool))))
                    throw new IOException("安装目录已有其他程序，未覆盖。请选择空目录。");
                if(kept!=""&&Client.Number(Client.VersionOf(kept))>Client.Number(Version))
                    throw new IOException("保留的档案来自更高版本，请使用新版安装包。");
                foreach(var n in new[]{"Versions","Profiles"}) Client.Ensure(Path.Combine(c.Root,n));
                if (rollback) {
                    if (previous=="") throw new IOException("没有可恢复的版本。");
                    if (!Prior(previous).Matches(c.Package(previous),report,cancelled)) throw Payload.Bad();
                    c.StartInfo(previous);
                    if (cancelled()) throw new OperationCanceledException();
                    Activate(previous,current);
                    Finish(previous,false);
                    return "恢复成功";
                }
                if (current!="" && Client.Number(expected[0])>Client.Number(Version))
                    throw new InvalidOperationException("本机已有更高版本，请下载最新安装包。");
                if (expected[0]==Version && Directory.Exists(c.Package(current))) {
                    Client.Plain(c.Package(current));
                    if (payload.Matches(c.Package(current),report,cancelled)) {
                        if (cancelled()) throw new OperationCanceledException();
                        payload.CheckRuntime(c.Package(current));
                        Activate(current,previous);
                        Finish(current,false);
                        return "文件完整";
                    }
                }
                if (new DriveInfo(Path.GetPathRoot(c.Root)).AvailableFreeSpace<Bytes+64L*1024*1024)
                    throw new IOException("剩余空间不足。清理磁盘后可重新运行安装包。");
                string id=Version+"-"+Guid.NewGuid().ToString("N").Substring(0,12);
                string dir=c.Package(id);
                if(Directory.Exists(dir)||Directory.Exists(c.Profile(id))) throw new IOException("安装目录冲突，请重试。");
                Client.Ensure(dir);
                bool committed=false;
                try {
                    payload.Unpack(exe,dir,report,cancelled);
                    report(91,"保留存档和个人设置");
                    Migrate(current==""?kept:current,id);
                    if(cancelled()) throw new OperationCanceledException();
                    report(95,"正在检查 Microsoft 运行库");
                    payload.CheckRuntime(dir);
                    if(cancelled()) throw new OperationCanceledException();
                    string fallback=expected[0]==Version ? previous : current;
                    report(99,"正在切换游戏版本");
                    Activate(id,fallback);
                    committed=true;
                    Finish(id,current=="");
                    if(current!=""&&expected[0]==Version)
                        Optional(delegate{care.RetireDamaged(current);},"原版本有改动，未完全清理。");
                    if (previous!="" && previous!=fallback)
                        Optional(delegate { Prior(previous).DiscardBuild(c.Package(previous)); },"更早的安装文件已保留。");
                    return current==""?"安装完成":(expected[0]==Version?"修复完成":"更新完成");
                } finally {
                    if (!committed) {
                        // These unique directories were created by this invocation.
                        ClearUnused(dir); ClearUnused(c.Profile(id));
                    }
                }
            }
        }
        public void Play() {
            if(!CanPlay())throw new IOException("游戏文件不完整，请先检查文件。");
            Process.Start(new ProcessStartInfo(Path.Combine(c.Root,Client.Launcher)) {
                UseShellExecute=false,WorkingDirectory=c.Root
            });
        }
    }
}
