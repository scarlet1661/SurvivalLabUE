using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Runtime.InteropServices;
using System.Windows.Forms;
using Microsoft.Win32;

namespace Fogline {
    // The profile helper is small and independent of both game versions.
    // It remains with the archive, so rollback to a pre-helper build is safe.
    internal sealed class Care {
        internal const string FileName="Fogline-Profiles.exe";
        const string Products=@"Software\Microsoft\Windows\CurrentVersion\Uninstall\FoglinePlaytest";
        const string Owner=@"Software\Fogline\Playtest";
        readonly Client c;
        readonly string desktop;
        readonly RegistryKey user;
        internal string Tool { get {return Path.Combine(c.Root,FileName);} }
        internal string Archive { get {return Path.Combine(c.Root,"last-profile.txt");} }
        string Mark { get {return Path.Combine(c.Root,"desktop.sha256");} }
        internal Care(Client client,string desk,RegistryKey userRoot) {
            c=client; desktop=desk; user=userRoot;
        }
        internal static string Locate(RegistryKey userRoot) {
            if(userRoot!=null) foreach(string path in new[]{Owner,Products}) {
                using (var key=userRoot.OpenSubKey(path)) {
                    if (key==null) continue;
                    string s=key.GetValue("InstallLocation") as string;
                    if(!String.IsNullOrEmpty(s))return new Client(s).Root;
                }
            }
            return Client.DefaultRoot;
        }
        internal string Kept() {
            if(!File.Exists(Archive))return "";
            Client.Plain(Archive);
            string id=File.ReadAllText(Archive,Client.Utf8).Trim();
            if(Client.VersionOf(id)=="")throw Payload.Bad();
            Client.CheckParents(c.Profile(id));
            if(!Directory.Exists(c.Profile(id)))throw new IOException("找不到保留的个人档案。请选择原安装位置。");
            return id;
        }
        internal string SaveFolder() {
            string id=c.Active()[0];
            if(id=="")id=Kept();
            if(id=="")throw new IOException("请先安装游戏。");
            string path=c.Profile(id);
            Client.CheckParents(path);
            string saved=Path.Combine(path,"Saved","SaveGames");
            Client.CheckParents(saved);
            return Directory.Exists(saved)?saved:path;
        }
        internal static void Reveal(string path) {
            Client.CheckParents(path);
            if (!Directory.Exists(path))throw new DirectoryNotFoundException("找不到这个目录。");
            Process.Start(new ProcessStartInfo(path){UseShellExecute=true});
        }
        internal void Register(string id) {
            if(user==null)return;
            using(var before=user.OpenSubKey(Products)) {
                if(before!=null&&!String.Equals(before.GetValue("InstallLocation") as string,c.Root,StringComparison.OrdinalIgnoreCase))
                    throw new IOException("已登记了其他安装位置，没有替换它。");
            }
            using(var key=user.CreateSubKey(Owner)) {
                key.SetValue("InstallLocation",c.Root);
            }
            using(var key=user.CreateSubKey(Products)) {
                key.SetValue("InstallLocation",c.Root);
                key.SetValue("DisplayName",Client.Name);
                key.SetValue("DisplayVersion",Client.VersionOf(id));
                key.SetValue("DisplayIcon",Path.Combine(c.Root,Client.Launcher)+",0");
                key.SetValue("UninstallString","\""+Tool+"\" --uninstall");
                key.SetValue("NoModify",1,RegistryValueKind.DWord);
                key.SetValue("NoRepair",1,RegistryValueKind.DWord);
            }
        }
        internal string ShortPath { get { return Path.Combine(desktop,Client.Name+".lnk"); } }
        bool GameLink(dynamic link) {
            string t=link.TargetPath;
            if(String.IsNullOrEmpty(t))return false;
            return String.Equals(t,Path.Combine(c.Root,Client.Launcher),StringComparison.OrdinalIgnoreCase)||
                String.Equals(Path.GetFileName(t),"SurvivalLab.exe",StringComparison.OrdinalIgnoreCase)||
                String.Equals(Path.GetFileName(t),"SurvivalLab-Win64-Shipping.exe",StringComparison.OrdinalIgnoreCase);
        }
        internal bool ExistingChoice() {
            return !String.IsNullOrEmpty(desktop) && (File.Exists(ShortPath)||File.Exists(Path.Combine(desktop,"雾线撤离.lnk")));
        }
        internal bool CreateShortcut() {
            if (String.IsNullOrEmpty(desktop)) throw new IOException("桌面不可用。");
            Client.Plain(desktop);
            if(ExistingChoice())return false;
            string temp=Path.Combine(desktop,"Fogline-"+Guid.NewGuid().ToString("N")+".lnk");
            dynamic shell=null, link=null;
            try {
                shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell",true));
                // Read existing link targets without invoking them. Never replace a player's link.
                foreach(string p in Directory.EnumerateFiles(desktop,"*.lnk")) {
                    if((File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)continue;
                    link=shell.CreateShortcut(p);
                    if(GameLink(link))return false;
                    Marshal.FinalReleaseComObject(link);link=null;
                }
                string target=Path.Combine(c.Root,Client.Launcher);
                Client.Plain(target);
                link=shell.CreateShortcut(temp);
                link.TargetPath=target; link.WorkingDirectory=c.Root;
                link.Description=Client.Name; link.IconLocation=target+",0";link.Save();
                File.Move(temp,ShortPath);
                if(File.Exists(Mark))Client.Plain(Mark);
                File.WriteAllText(Mark,Payload.Hash(ShortPath),Client.Utf8);
                return true;
            } finally {
                if(link!=null) Marshal.FinalReleaseComObject(link);
                if(shell!=null) Marshal.FinalReleaseComObject(shell);
                if(File.Exists(temp)) File.Delete(temp);
            }
        }
        internal static Payload Prior(Client c,string id) {
            string dir=c.Package(id);
            Client.CheckParents(dir);
            string record=Path.Combine(dir,Payload.Record);
            Client.Plain(record);
            var p=new Payload(File.ReadAllText(record,Client.Utf8));
            if(p.Version!=Client.VersionOf(id))throw Payload.Bad();
            return p;
        }
        internal void RetireDamaged(string id) {
            string dir=c.Package(id);
            var prior=Prior(c,id);
            var verified=prior.Removable(dir);
            foreach(string p in verified)File.Delete(p);
            File.Delete(Path.Combine(dir,Payload.Record));
        }
        internal bool Remove(string[] expected,bool confirmed) {
            if(!confirmed)return false;
            using(c.Lease()) {
                var ids=c.Active();
                if(ids[0]=="" || !ids.SequenceEqual(expected))throw new IOException("安装版本已改变，请重新确认。");
                var files=new List<string>();var records=new List<string>();
                string launch=Path.Combine(c.Root,Client.Launcher);
                foreach(string id in ids.Where(s=>s!="")) {
                    string dir=c.Package(id);
                    var p=Prior(c,id);
                    files.AddRange(p.Removable(dir));
                    records.Add(Path.Combine(dir,Payload.Record));
                    if(id==ids[0] && p.OwnedLauncher(launch)) files.Add(launch);
                }
                string current=SaveFolder();
                if(!Directory.Exists(current))throw new IOException("个人档案位置异常，未卸载。");
                if(File.Exists(Mark)){
                    Client.Plain(Mark);
                    if(!String.IsNullOrEmpty(desktop)&&File.Exists(ShortPath)&&
                        File.ReadAllText(Mark,Client.Utf8)==Payload.Hash(ShortPath))files.Add(ShortPath);
                    files.Add(Mark);
                }
                // Preflight locks before removing any file. No recursive deletion, even on repair.
                foreach(var file in files.Concat(records).Concat(new[]{c.Pointer}))
                    using(File.Open(file,FileMode.Open,FileAccess.Read,FileShare.None)) {}
                if(File.Exists(Archive))Client.Plain(Archive);
                var temp=Archive+"."+Guid.NewGuid().ToString("N");
                try {
                    File.WriteAllText(temp,ids[0]+"\n",Client.Utf8);
                    if(File.Exists(Archive))File.Replace(temp,Archive,null);else File.Move(temp,Archive);
                } finally {if(File.Exists(temp))File.Delete(temp);}
                var dirs=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                foreach(string file in files.Concat(records)) {
                    string parent=Path.GetDirectoryName(file);
                    Client.CheckParents(parent);
                    Client.Plain(file); File.Delete(file);
                    if(file.StartsWith(Path.Combine(c.Root,"Versions")+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))
                        for(string d=parent;d!=c.Root;d=Path.GetDirectoryName(d))dirs.Add(d);
                }
                File.Delete(c.Pointer);
                if(user!=null) {
                    bool ours;
                    using(var key=user.OpenSubKey(Products))
                        ours=key!=null && String.Equals(key.GetValue("InstallLocation") as string,c.Root,StringComparison.OrdinalIgnoreCase);
                    if(ours)user.DeleteSubKey(Products,false);
                }
                foreach(var d in dirs.OrderByDescending(x=>x.Length)) {
                    Client.CheckParents(d);
                    if(Directory.Exists(d)&&!Directory.EnumerateFileSystemEntries(d).Any())Directory.Delete(d,false);
                }
                return true;
            }
        }
        internal const string Ask="将移除试玩版游戏和回退版本。\n保留个人档案、设置和存档工具。重装时会接回当前进度。\n\n";
        internal bool Confirm(IWin32Window parent,string[] expected) {
            return MessageBox.Show(parent,Ask+c.Root,"卸载 "+Client.Name+"  "+Client.VersionOf(expected[0]),
                MessageBoxButtons.OKCancel,MessageBoxIcon.Warning,MessageBoxDefaultButton.Button2)==DialogResult.OK;
        }
#if PROFILE_TOOL
        [STAThread]
        static void Main(string[] args) {
            try {
                var c=new Client(Path.GetDirectoryName(Application.ExecutablePath));
                var care=new Care(c,Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),Registry.CurrentUser);
                string[] ids=c.Active();
                if(args.Length==0) {Reveal(care.SaveFolder());return;}
                if(args.Length!=1||args[0]!="--uninstall"||ids[0]==""||
                   !String.Equals(Locate(Registry.CurrentUser),c.Root,StringComparison.OrdinalIgnoreCase))
                    throw new IOException("找不到对应的安装记录，请重新打开安装包。");
                if(care.Confirm(null,ids)&&care.Remove(ids,true))
                    MessageBox.Show("已卸载，个人档案保留在\n"+care.SaveFolder(),Client.Name);
            } catch (Exception ex){MessageBox.Show(ex.Message,Client.Name,MessageBoxButtons.OK,MessageBoxIcon.Warning);}
        }
#endif
    }
}
