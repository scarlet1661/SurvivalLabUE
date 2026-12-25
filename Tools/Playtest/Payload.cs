using System;
using System.Collections.Generic;
using System.Diagnostics;
using System.IO;
using System.IO.Compression;
using System.Linq;
using System.Reflection;
using System.Security.Cryptography;
using System.Text.RegularExpressions;

namespace Fogline {
    internal sealed class Payload {
        internal const string Runtime = "Engine/Extras/Redist/en-us/vc_redist.x64.exe";
        internal const string Record = "package.txt";
        internal readonly string Version;
        internal readonly long Size;
        readonly string description;
        readonly Dictionary<string,string> hashes = new Dictionary<string,string>(StringComparer.OrdinalIgnoreCase);
        readonly Dictionary<string,long> sizes = new Dictionary<string,long>(StringComparer.OrdinalIgnoreCase);

        internal static Payload Embedded() {
            using (var stream=Assembly.GetExecutingAssembly().GetManifestResourceStream("package.txt"))
            using (var reader=new StreamReader(stream,Client.Utf8)) return new Payload(reader.ReadToEnd());
        }
        internal Payload(string text) {
            description = text;
            var lines=text.Split(new[]{'\n'}, StringSplitOptions.RemoveEmptyEntries);
            if (lines.Length<5 || lines.Length>256) throw Bad();
            Version=Client.Number(lines[0]).ToString();
            foreach(string line in lines.Skip(1)) {
                string[] parts=line.Split('|');
                long size;
                if (parts.Length!=3 || !Regex.IsMatch(parts[0],@"\A(?:[A-Za-z0-9_-]+/)*[A-Za-z0-9_-]+(?:\.[A-Za-z0-9_-]+)+\z") ||
                    parts[0].Equals(Record,StringComparison.OrdinalIgnoreCase) ||
                    !Int64.TryParse(parts[1],out size) || size<0 || size>Int32.MaxValue ||
                    !Regex.IsMatch(parts[2],@"\A[a-f0-9]{64}\z") || hashes.ContainsKey(parts[0])) throw Bad();
                hashes.Add(parts[0],parts[2]); sizes.Add(parts[0],size);
                Size+=size;
            }
            foreach (var file in new[]{Client.Boot,Client.Game,Client.Launcher,"Fogline.version",Runtime})
                if (!hashes.ContainsKey(file)) throw Bad();
        }
        internal static InvalidDataException Bad() {
            return new InvalidDataException("文件校验未通过，请从原版本的 Releases 页面重新下载完整安装包。");
        }
        internal static string Hex(byte[] bytes) {
            return BitConverter.ToString(bytes).Replace("-","").ToLowerInvariant();
        }
        internal static string Hash(string path) {
            Client.Plain(path);
            using (var input=File.OpenRead(path))
            using (var sha=SHA256.Create()) return Hex(sha.ComputeHash(input));
        }
        internal bool Matches(string dir, Action<int,string> report, Func<bool> cancelled) {
            if (!File.Exists(Path.Combine(dir,Record)) ||
                File.ReadAllText(Path.Combine(dir,Record),Client.Utf8)!=description) return false;
            long done=0;
            foreach(var pair in hashes) {
                if (cancelled()) throw new OperationCanceledException();
                string p=Path.Combine(dir,pair.Key);
                Client.CheckParents(Path.GetDirectoryName(p));
                if (!File.Exists(p) || new FileInfo(p).Length!=sizes[pair.Key] || Hash(p)!=pair.Value) return false;
                done+=sizes[pair.Key]; report((int)(done*90/Size),"正在核对已安装文件");
            }
            return true;
        }
        internal void Unpack(string exe, string dir, Action<int,string> report, Func<bool> cancelled) {
            using (FileStream input=File.OpenRead(exe))
            using (var archive=new ZipArchive(input,ZipArchiveMode.Read)) {
                var seen=new HashSet<string>(StringComparer.OrdinalIgnoreCase);
                if (archive.Entries.Count!=hashes.Count) throw Bad();
                long done=0, last=-1;
                var buffer=new byte[512*1024];
                foreach (ZipArchiveEntry item in archive.Entries) {
                    // Only manifest paths compiled into this binary can ever be written.
                    string name=item.FullName;
                    if (!hashes.ContainsKey(name) || !seen.Add(name) || item.Length!=sizes[name]) throw Bad();
                    string path=Path.Combine(dir,name);
                    Client.Ensure(Path.GetDirectoryName(path));
                    long copied=0;
                    using (var src=item.Open())
                    using (var dst=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None))
                    using (var sha=SHA256.Create()) {
                        int n;
                        while ((n=src.Read(buffer,0,buffer.Length))>0) {
                            if (cancelled()) throw new OperationCanceledException();
                            copied+=n;
                            if (copied>item.Length) throw Bad();
                            dst.Write(buffer,0,n);
                            sha.TransformBlock(buffer,0,n,null,0);
                            done+=n;
                            long progress=done*90/Size;
                            if (last!=progress) report((int)(last=progress),"正在安装并校验游戏文件");
                        }
                        sha.TransformFinalBlock(buffer,0,0);
                        if (copied!=item.Length || Hex(sha.Hash)!=hashes[name]) throw Bad();
                        dst.Flush(true);
                    }
                }
            }
            if (File.ReadAllText(Path.Combine(dir,"Fogline.version"),Client.Utf8).Trim()!=Version) throw Bad();
            File.WriteAllText(Path.Combine(dir,Record),description,Client.Utf8);
        }
        internal static bool NeedsRuntime() {
            foreach(var dll in new[]{"msvcp140.dll","vcruntime140.dll","vcruntime140_1.dll"}) {
                string path=Path.Combine(Environment.SystemDirectory,dll);
                if (!File.Exists(path)) return true;
                var info=FileVersionInfo.GetVersionInfo(path);
                if (info.FileMajorPart<14 || (info.FileMajorPart==14 && info.FileMinorPart<44)) return true;
            }
            return false;
        }
        internal void CheckRuntime(string dir) {
            if (!NeedsRuntime()) return;
            string redist=Path.Combine(dir,Runtime);
            if (Hash(redist)!=hashes[Runtime]) throw Bad();
            var info=new ProcessStartInfo(redist,"/install /norestart") {UseShellExecute=true,WorkingDirectory=dir};
            using (var p=Process.Start(info)) {
                if(p==null) throw new IOException("无法打开 Microsoft 运行库安装程序。");
                p.WaitForExit();
                if (p.ExitCode==3010) throw new IOException("运行库需要重启。请重启 Windows 后重新打开安装包。");
                if (p.ExitCode!=0 && p.ExitCode!=1638) throw new IOException("运行库安装未完成，请重试。");
            }
            if (NeedsRuntime()) throw new IOException("仍缺少 Microsoft Visual C++ x64 运行库，请安装后重试。");
        }
        internal bool OwnedLauncher(string path) {
            return File.Exists(path) && Payload.Hash(path)==hashes[Client.Launcher];
        }
        // All checks precede the first removal. Never traverse a redirected parent.
        internal List<string> Removable(string dir) {
            var result=new List<string>();
            Client.CheckParents(dir);
            foreach(var pair in hashes) {
                string p=Path.Combine(dir,pair.Key);
                Client.CheckParents(Path.GetDirectoryName(p));
                if (File.Exists(p) && new FileInfo(p).Length==sizes[pair.Key] && Hash(p)==pair.Value)
                    result.Add(p);
            }
            return result;
        }
        internal void DiscardBuild(string dir) {
            // Only remove files that still match one of this installer's records.
            // Profiles live elsewhere. User additions and unknown files survive.
            Client.Plain(dir);
            if (!Matches(dir,delegate{},delegate{return false;})) return;
            var parents=new HashSet<string>();
            foreach(var name in hashes.Keys) {
                string path=Path.Combine(dir,name);
                for(string d=Path.GetDirectoryName(path);d!=dir;d=Path.GetDirectoryName(d)) {
                    Client.Plain(d); parents.Add(d);
                }
            }
            foreach(var name in hashes.Keys) File.Delete(Path.Combine(dir,name));
            File.Delete(Path.Combine(dir,Record));
            foreach(var d in parents.OrderByDescending(x=>x.Length).Concat(new[]{dir}))
                if(!Directory.EnumerateFileSystemEntries(d).Any()) Directory.Delete(d);
        }
    }
}
