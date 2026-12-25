using System;
using System.Diagnostics;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Windows.Forms;

namespace Fogline {
    // Both binaries use this small on-disk contract. Each activation switches the
    // game and its private copy of the profile in a single atomic replace.
    internal sealed class Client {
        internal const string Launcher = "Fogline.exe";
        internal const string Boot = "SurvivalLab.exe";
        internal const string Game = "SurvivalLab/Binaries/Win64/SurvivalLab-Win64-Shipping.exe";
        internal const string Name = "雾线撤离 · 试玩版";
        internal readonly string Root;
        internal static readonly string DefaultRoot = Path.Combine(
            Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"Programs","FoglinePlaytest");
        internal static readonly UTF8Encoding Utf8 = new UTF8Encoding(false, true);
        internal Client(string root) {
            Root = Path.GetFullPath(root).TrimEnd(Path.DirectorySeparatorChar);
            if (!Regex.IsMatch(Root,@"\A[A-Za-z]:\\") || Root.Contains("%") ||
                Root.IndexOfAny(new[]{'\r','\n','"'})>=0)
                throw new IOException("请选择此电脑上的普通文件夹。");
            CheckParents(Root);
            if (Root.Length > 135) throw new IOException("用户目录过长，当前安装无法安全写入。");
        }
        internal static void Plain(string p) {
            if ((File.GetAttributes(p) & FileAttributes.ReparsePoint) != 0)
                throw new IOException("安装目录含有重定向链接，请检查后重试。");
        }
        internal static void CheckParents(string path) {
            for (var d=new DirectoryInfo(path);d!=null;d=d.Parent) {
                if (d.Exists) Plain(d.FullName);
                else if (File.Exists(d.FullName)) throw new IOException("文件与游戏目录同名。");
            }
        }
        internal static void Ensure(string path) {
            CheckParents(path);
            Directory.CreateDirectory(path);
            Plain(path);
        }
        internal FileStream Lease() {
            Ensure(Root);
            string file = Path.Combine(Root, "session.lock");
            if (File.Exists(file)) Plain(file);
            try { return new FileStream(file, FileMode.OpenOrCreate, FileAccess.ReadWrite, FileShare.None); }
            catch (IOException) { throw new IOException("游戏或另一个安装包正在运行，请退出后重试。"); }
        }
        internal static Version Number(string n) {
            Version v;
            if (n == null || !Regex.IsMatch(n,@"\A(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){2}\z") ||
                !Version.TryParse(n,out v) || Math.Max(v.Major,Math.Max(v.Minor,v.Build)) > 65534)
                throw new InvalidDataException("游戏版本号无效。");
            return v;
        }
        internal static string VersionOf(string id) {
            if (String.IsNullOrEmpty(id)) return "";
            if (!Regex.IsMatch(id,@"\A[0-9.]+-[a-f0-9]{12}\z"))
                throw new InvalidDataException("安装记录异常。保留了原有游戏和存档。");
            return Number(id.Split('-')[0]).ToString();
        }
        internal string Pointer { get { return Path.Combine(Root, "active.txt"); } }
        internal string[] Active() {
            if (!File.Exists(Pointer)) return new [] {"",""};
            Plain(Root); Plain(Pointer);
            string[] ids=File.ReadAllLines(Pointer,Utf8);
            if (ids.Length != 2 || VersionOf(ids[0]) == "" || ids[0] == ids[1])
                throw new InvalidDataException("无法读取当前版本，原有游戏已保留。");
            VersionOf(ids[1]);
            return ids;
        }
        internal string Package(string id) { return Path.Combine(Root, "Versions", id); }
        internal string Profile(string id) { return Path.Combine(Root, "Profiles", id); }
        internal ProcessStartInfo StartInfo(string id) {
            string dir=Package(id), profile=Profile(id);
            Plain(Root); Plain(Path.Combine(Root,"Versions")); Plain(dir);
            Plain(Path.Combine(Root,"Profiles")); Plain(profile);
            if (File.ReadAllText(Path.Combine(dir,"Fogline.version"),Utf8).Trim() != VersionOf(id) ||
                !File.Exists(Path.Combine(dir,Game)))
                throw new InvalidDataException("游戏文件不完整，请用同一安装包修复。");
            CheckParents(Path.GetDirectoryName(Path.Combine(dir,Game)));
            Plain(Path.Combine(dir,Game));
            string boot=Path.Combine(dir,Boot);
            Plain(boot);
            return new ProcessStartInfo(boot,"-UserDir=\""+profile+"\" -d3d11") {
                WorkingDirectory=dir,UseShellExecute=false
            };
        }
#if LAUNCHER
        [STAThread]
        static void Main() {
            try {
                Client client=new Client(Path.GetDirectoryName(Application.ExecutablePath));
                using (client.Lease()) {
                    string id=client.Active()[0];
                    if (id=="") throw new IOException("还未安装完成，请重新打开安装包。");
                    using (Process p=Process.Start(client.StartInfo(id))) {
                        if (p==null) throw new IOException("游戏未能启动。");
                        p.WaitForExit();
                        if (p.ExitCode!=0) throw new IOException("游戏意外退出。可重新运行安装包，修复文件或恢复旧版。");
                    }
                }
            } catch (Exception ex) {
                MessageBox.Show(ex.Message,Name,MessageBoxButtons.OK,MessageBoxIcon.Warning);
            }
        }
#endif
    }
}
