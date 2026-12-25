// This harness is compiled ONLY on the developer's machine. It loads the built
// executable as a library. No production command-line switch changes the install root.
using System;
using System.Drawing;
using Microsoft.Win32;
using System.Runtime.InteropServices;
using System.Diagnostics;
using System.IO;
using System.Linq;
using System.Reflection;
using System.Windows.Forms;

public static class Verify {
    static int passed;
    static string root, desktop;
    static void Check(bool ok,string text) {
        if(!ok) throw new Exception("FAIL "+text);
        Console.WriteLine("OK "+(++passed)+" "+text);
    }
    static dynamic Load(string file) {
        var a=Assembly.LoadFile(Path.GetFullPath(file));
        if((bool)a.GetType("Fogline.Payload").GetMethod("NeedsRuntime",BindingFlags.NonPublic|BindingFlags.Static).Invoke(null,null))
            throw new Exception("Tests must never install system dependencies.");
        return Activator.CreateInstance(a.GetType("Fogline.Installer"),new object[]{root,desktop});
    }
    static void Draw(dynamic job,string path) {
        Type t=job.GetType();
        using(var form=(Form)t.Assembly.CreateInstance("Fogline.SetupWindow",false,
              BindingFlags.Instance|BindingFlags.NonPublic,null,new object[]{job},null,null)) {
            using(var panel=new Panel{BackColor=form.BackColor,Size=form.ClientSize}) {
                panel.Controls.AddRange(form.Controls.Cast<Control>().ToArray());
                panel.CreateControl(); panel.PerformLayout();
                var buttons=panel.Controls.OfType<Button>().Where(button=>button.Visible).ToArray();
                string view=Path.GetFileNameWithoutExtension(path);
                Check(buttons.Any(x=>x.Enabled&&x.Text==(view=="repair"||view=="fallback"?"启动游戏":
                    view=="upgrade"?"立即更新":"开始安装")),"primary action "+view);
                Check(buttons.All(x=>panel.ClientRectangle.Contains(x.Bounds)&&
                      !buttons.Any(y=>y!=x&&x.Bounds.IntersectsWith(y.Bounds))),"visible controls fit "+view);
                if (view=="repair")Check(!buttons.Any(x=>x.Text=="创建桌面快捷方式"&&x.Enabled)&&panel.Controls.OfType<Label>().Any(x=>x.Text=="桌面已有入口"&&x.Visible&&x.ForeColor.G>175),"known desktop icon cannot be duplicated");
                using(var image=new Bitmap(panel.Width,panel.Height)) {
                    panel.DrawToBitmap(image,new Rectangle(Point.Empty,image.Size));
                    image.Save(path,System.Drawing.Imaging.ImageFormat.Png);
                }
            }
        }
    }
    static string[] Active() {return File.ReadAllLines(Path.Combine(root,"active.txt"));}
    static string Data(string id,string path) { return Path.Combine(root,"Profiles",id,"Saved",path); }
    static string Game(string id,string path) { return Path.Combine(root,"Versions",id,path); }
    static string Apply(dynamic job, bool rollback=false) {
        return (string)job.Apply(job.Installed(),rollback,null,null);
    }
    static void Fail(Action op, string what) {
        var ids=Active();
        Exception err=null;
        try {op();} catch(Exception e){err=e;}
        if(err!=null)Console.WriteLine(err.GetType().Name+" "+err.Message.Substring(0,Math.Min(err.Message.Length,70)));
        Check(err!=null && (err is InvalidOperationException || err is OperationCanceledException ||
            err is IOException || err is InvalidDataException) && Active().SequenceEqual(ids),what);
    }
    [System.Runtime.InteropServices.DllImport("kernel32.dll",CharSet=System.Runtime.InteropServices.CharSet.Unicode,SetLastError=true)]
    static extern bool QueryFullProcessImageName(IntPtr h,uint flags,System.Text.StringBuilder file,ref int size);
    static bool SameImage(Process p,string path) {
        int length=1024;
        var value=new System.Text.StringBuilder(length);
        return QueryFullProcessImageName(p.Handle,0,value,ref length) && String.Equals(value.ToString(),path,StringComparison.OrdinalIgnoreCase);
    }
    static Process FindChild(string game) {
        foreach(var p in Process.GetProcessesByName("SurvivalLab-Win64-Shipping")) {
            try { if(SameImage(p,game)) return p; }
            catch(System.ComponentModel.Win32Exception) {continue;}
            catch(InvalidOperationException) {continue;}
        }
        return null;
    }
    // Exercise only this isolated Shipping copy. No switch to the private
    // desktop, no global input and no changes to the logged-in player's saves.
    sealed class TestScreen : IDisposable {
        [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential,CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
        struct Start {
            public int size; public string reserved,desk,title;
            public int x,y,w,h,xChars,yChars,fill,flags;
            public short show,cb; public IntPtr data,input,output,error;
        }
        [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
        struct Identity { public IntPtr process,thread;public int pid,tid; }
        delegate bool Scan(IntPtr win,IntPtr data);
        [System.Runtime.InteropServices.DllImport("user32",CharSet=System.Runtime.InteropServices.CharSet.Unicode,SetLastError=true)]
        static extern IntPtr CreateDesktop(string name,IntPtr dev,IntPtr mode,uint flags,uint access,IntPtr acl);
        [System.Runtime.InteropServices.DllImport("user32")] static extern bool CloseDesktop(IntPtr h);
        [System.Runtime.InteropServices.DllImport("user32")] static extern bool EnumDesktopWindows(IntPtr d,Scan cb,IntPtr data);
        [System.Runtime.InteropServices.DllImport("user32")] static extern uint GetWindowThreadProcessId(IntPtr w,out int pid);
        [System.Runtime.InteropServices.DllImport("user32",CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
        static extern int GetClassName(IntPtr w,System.Text.StringBuilder buf,int size);
        [System.Runtime.InteropServices.DllImport("user32",CharSet=System.Runtime.InteropServices.CharSet.Unicode)]
        static extern bool PostMessage(IntPtr w,uint msg,int key,int data);
        [System.Runtime.InteropServices.DllImport("user32")] static extern int MapVirtualKey(int code,int kind);
        [System.Runtime.InteropServices.DllImport("kernel32",CharSet=System.Runtime.InteropServices.CharSet.Unicode,SetLastError=true)]
        static extern bool CreateProcess(string exe,System.Text.StringBuilder cmd,IntPtr sa,IntPtr ta,bool inherit,uint flags,IntPtr env,string dir,ref Start si,out Identity pi);
        [System.Runtime.InteropServices.DllImport("kernel32")]static extern bool CloseHandle(IntPtr h);
        string name="FogQA_"+Guid.NewGuid().ToString("N");
        IntPtr handle;
        public Process Launch(ProcessStartInfo info,bool register) {
            if(!register) return Process.Start(info);
            if(!info.FileName.StartsWith(root+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase)) throw new Exception("launcher outside fixture");
            handle=CreateDesktop(name,IntPtr.Zero,IntPtr.Zero,0,0x01ff,IntPtr.Zero);
            if(handle==IntPtr.Zero)throw new System.ComponentModel.Win32Exception();
            Start si=new Start{size=System.Runtime.InteropServices.Marshal.SizeOf(typeof(Start)),desk=name};
            Identity pi;
            var cmd=new System.Text.StringBuilder("\""+info.FileName+"\" "+info.Arguments);
            if(!CreateProcess(info.FileName,cmd,IntPtr.Zero,IntPtr.Zero,false,0x08000000,IntPtr.Zero,info.WorkingDirectory,ref si,out pi))
                throw new System.ComponentModel.Win32Exception();
            try{return Process.GetProcessById(pi.pid);}
            finally{CloseHandle(pi.thread);CloseHandle(pi.process);}
        }
        public void Register(Process child,string game) {
            IntPtr view=IntPtr.Zero;
            EnumDesktopWindows(handle,delegate(IntPtr w,IntPtr ignored){
                int pid;
                GetWindowThreadProcessId(w,out pid);
                if(pid!=child.Id)return true;
                var cls=new System.Text.StringBuilder(160); GetClassName(w,cls,cls.Capacity);
                Console.WriteLine("Test window class "+cls);
                if(cls.ToString()=="UnrealWindow")view=w;
                return true;
            },IntPtr.Zero);
            Check(view!=IntPtr.Zero && SameImage(child,game),"isolated Unreal window owned by fresh installed profile");
            foreach(int vk in new int[]{70,79,71,13,13}) {
                int pid;
                GetWindowThreadProcessId(view,out pid);
                if(pid!=child.Id || child.HasExited || !SameImage(child,game)) throw new Exception("test window changed");
                int bits=1|(MapVirtualKey(vk,0)<<16);
                if(!PostMessage(view,0x100,vk,bits)||!PostMessage(view,0x101,vk,bits|unchecked((int)0xc0000000)))
                    throw new Exception("isolated input rejected");
                System.Threading.Thread.Sleep(vk==13?880:160);
            }
        }
        public void Dispose() {if(handle!=IntPtr.Zero) CloseDesktop(handle);}
    }
    static void Smoke(object job,string id) {
        // Ask the installed launcher for its real entrypoint, then isolate graphics
        // and sound. Shutdown is restricted to this unique test path and its process.
        var launcher=Assembly.LoadFile(Path.Combine(root,"Fogline.exe"));
        var type=launcher.GetType("Fogline.Client");
        const BindingFlags flags=BindingFlags.Instance|BindingFlags.NonPublic;
        var client=Activator.CreateInstance(type,flags,null,new object[]{root},null);
        var info=(ProcessStartInfo)type.GetMethod("StartInfo",flags).Invoke(client,new object[]{id});
        string game=Game(id,@"SurvivalLab\Binaries\Win64\SurvivalLab-Win64-Shipping.exe");
        Check(info.FileName==Game(id,"SurvivalLab.exe") &&
            info.Arguments=="-UserDir=\""+Path.Combine(root,"Profiles",id)+"\" -d3d11","installed launch target and profile");
        bool register=new Version(((dynamic)job).Version)>=new Version(0,11,0) && !Directory.Exists(Data(id,"SaveGames"));
        if(!register)info.Arguments+=" -RenderOffscreen";
        info.Arguments+=" -NoSplash -NoSound -NoMovies -NoSteam -Unattended -NoLogWindow -windowed -ResX=1280 -ResY=720 -NoPause";
        info.WindowStyle=ProcessWindowStyle.Hidden;
        info.CreateNoWindow=true;
        Process child=null;
        using (var screen=new TestScreen())
        using (var boot=screen.Launch(info,register)) {
            try {
                for(int i=0;i<100 && child==null;i++) {
                    System.Threading.Thread.Sleep(150);
                    child=FindChild(game);
                    if(boot.HasExited && child==null)break;
                }
                Check(child!=null && !child.HasExited,"isolated Shipping client launched from installed bootstrap");
                long start=child.TotalProcessorTime.Ticks;
                System.Threading.Thread.Sleep(11000);
                child.Refresh();
                if (child.HasExited) Console.WriteLine("CLIENT EXIT="+child.ExitCode);
                else Console.WriteLine("SAMPLE MiB="+child.WorkingSet64/1048576+" cpuDeltaMs="+(child.TotalProcessorTime.Ticks-start)/10000);
                Check(!child.HasExited && child.TotalProcessorTime.Ticks>start &&
                    child.WorkingSet64>80*1024*1024,"Shipping client still alive and ticking at 11 seconds");
                Console.WriteLine("CLIENT MiB="+child.WorkingSet64/1048576+" cpuMs="+child.TotalProcessorTime.TotalMilliseconds);
                Check(!boot.HasExited,"launcher lock covers lifetime of child");
                string saved=Data(id,"");
                // An empty 0.11 profile must finish the 41 s bulletin before the first save.
                // Keep the independent 11 s liveness assertion above, then require the real write.
                string games=Path.Combine(saved,"SaveGames");
                if(register) {
                    screen.Register(child,game);
                    Check(Directory.Exists(games)&&Directory.EnumerateFiles(games,"*_Badge.sav").Any(f=>new FileInfo(f).Length>0),
                        "real callsign saved before news");
                    var wait=Stopwatch.StartNew();
                    while(wait.Elapsed.TotalSeconds<65 && !child.HasExited && !boot.HasExited &&
                        (!Directory.Exists(games)||!Directory.EnumerateFiles(games,"*_Reel.sav").Any(f=>new FileInfo(f).Length>0)))
                        System.Threading.Thread.Sleep(250);
                    Console.WriteLine("BULLETIN extraWaitMs="+wait.ElapsedMilliseconds);
                    Check(!child.HasExited&&!boot.HasExited&&Directory.Exists(games)&&
                        Directory.EnumerateFiles(games,"*_Reel.sav").Any(f=>new FileInfo(f).Length>0),
                        "opening bulletin completed in installed Shipping build");
                }
                Console.WriteLine(Directory.Exists(saved)?"SAVED "+String.Join(",",Directory.EnumerateDirectories(saved).Select(d=>Path.GetFileName(d))):"NO PROFILE WRITES");
                Check(Directory.Exists(Path.Combine(saved,"SaveGames")) && Directory.GetFiles(Path.Combine(saved,"SaveGames"),"*.sav").Length>0,"Shipping created isolated first profile");
                Check(!Directory.Exists(Path.Combine(saved,"Crashes")),"no crash folder in isolated profile");
            } finally {
                if(child==null) child=FindChild(game);
                if(child!=null) {
                    if(!child.HasExited && SameImage(child,game)) child.Kill();
                    child.WaitForExit(5000);child.Dispose();
                }
                if(!boot.WaitForExit(5000) && SameImage(boot,info.FileName)) {
                    boot.Kill();boot.WaitForExit(5000);
                }
            }
        }
    }
    const BindingFlags Priv=BindingFlags.Instance|BindingFlags.NonPublic;
    const string Apps=@"Software\Microsoft\Windows\CurrentVersion\Uninstall\FoglinePlaytest";
    static object CareOf(object job){return job.GetType().GetField("care",Priv).GetValue(job);}
    static object Call(object obj,string name,params object[] args) {
        try{return obj.GetType().GetMethod(name,Priv).Invoke(obj,args);}
        catch(TargetInvocationException e){throw e.InnerException;}
    }
    static dynamic WithSettings(string asset,RegistryKey test) {
        return Activator.CreateInstance(Assembly.LoadFile(asset).GetType("Fogline.Installer"),Priv,null,
            new object[]{root,desktop,test},null);
    }
    static void App(RegistryKey test,string version) {
        using(var k=test.OpenSubKey(Apps)){
            Check(k!=null&&(string)k.GetValue("DisplayName")=="雾线撤离 · 试玩版" &&
                (string)k.GetValue("InstallLocation")==root && (string)k.GetValue("DisplayVersion")==version &&
                (string)k.GetValue("UninstallString")=="\""+Path.Combine(root,"Fogline-Profiles.exe")+"\" --uninstall" &&
                File.Exists(Path.Combine(root,"Fogline-Profiles.exe")),"per-user app entry matches active version and quoted uninstaller");
        }
    }
    static void CareTests(string folder,string[] args) {
        string key=@"Software\FoglineQA-"+Guid.NewGuid().ToString("N");
        if(Registry.CurrentUser.OpenSubKey(key)!=null)throw new InvalidOperationException();
        try {
            using(var test=Registry.CurrentUser.CreateSubKey(key)) {
                desktop=Path.Combine(folder,"Desktop3");
                Directory.CreateDirectory(desktop);
                string name=Path.Combine(desktop,"雾线撤离 · 试玩版.lnk");
                root=Path.Combine(folder,"中文 空格","FoglinePlaytest");
                dynamic first=WithSettings(args[2],test),upgrade=WithSettings(args[3],test);
                Check(Apply(first)=="安装完成"&&File.Exists(name)&&first.Warning=="","fresh installation creates one shortcut");
                Link();App(test,first.Version);
                var old=Active()[0];
                var save="SaveGames/存档.sav";var conf="Config/Windows/GameUserSettings.ini";
                foreach(var s in new[]{conf,save}) {
                    Directory.CreateDirectory(Path.GetDirectoryName(Data(old,s)));
                    File.WriteAllText(Data(old,s),"profile-v1");
                }
                File.Delete(name);
                Check(Apply(upgrade)=="更新完成"&&!File.Exists(name),"update respects a deleted shortcut");
                string[] newer=Active();
                App(test,upgrade.Version);
                object care=CareOf(upgrade);
                var locate=care.GetType().GetMethod("Locate",BindingFlags.NonPublic|BindingFlags.Static);
                Check((string)locate.Invoke(null,new[]{test})==root,"reopen discovers custom install location");
                Check((string)Call(care,"SaveFolder")==Path.GetDirectoryName(Data(newer[0],save)),"active personal save folder located");
                Check(Apply(upgrade)=="文件完整"&&!File.Exists(name),"same version does not recreate the link");
                Check(Apply(upgrade,true)=="恢复成功"&&!File.Exists(name),"rollback does not recreate the link");
                App(test,first.Version);
                Check((string)Call(care,"SaveFolder")==Path.GetDirectoryName(Data(old,save)),"rollback points to prior profile");
                Check(Apply(upgrade,true)=="恢复成功"&&!File.Exists(name),"return to newer profile without new link");
                Check((bool)Call(upgrade,"RestoreLink")&&!(bool)Call(upgrade,"RestoreLink"),"manual restore is idempotent");
                string renamed=Path.Combine(desktop,"我的 试玩.lnk");
                File.Move(name,renamed);
                Check(!(bool)Call(upgrade,"RestoreLink")&&!File.Exists(name),"renamed link recognized by target");
                File.Move(renamed,name);
                File.WriteAllText(Data(newer[0],save),"latest");
                string extra=Game(newer[0],"user.txt");
                File.WriteAllText(extra,"private");
                string changed=Game(newer[0],"SurvivalLab.exe");
                File.WriteAllText(changed,"custom");
                Check(!(bool)Call(care,"Remove",newer,false)&&File.Exists(name)&&Active()[0]==newer[0],"decline leaves app and link active");
                Fail(()=>Call(care,"Remove",new[]{old,""},true),"stale uninstall cannot remove a replacement");
                using(File.Open(Game(old,"Fogline.version"),FileMode.Open,FileAccess.Read,FileShare.None))
                    Fail(()=>Call(care,"Remove",newer,true),"locked rollback binary stops removal before first deletion");
                Check(File.Exists(Game(newer[0],"Fogline.version"))&&File.Exists(name),"lock protected the active game");
                Check((bool)Call(care,"Remove",newer,true),"confirmed uninstall");
                Check(test.OpenSubKey(Apps)==null&&!File.Exists(name)&&!File.Exists(Path.Combine(root,"Fogline.exe"))&&
                    !File.Exists(Path.Combine(root,"active.txt"))&&!File.Exists(Game(old,"SurvivalLab.exe"))&&
                    !File.Exists(Game(newer[0],"Fogline.version")),"removes only owned shortcut, active app and fallback");
                Check(File.ReadAllText(extra)=="private"&&File.ReadAllText(changed)=="custom"&&
                    File.ReadAllText(Data(newer[0],save))=="latest"&&File.ReadAllText(Data(old,conf))=="profile-v1","unknown file, modified file, settings and both saves survive");
                Draw(upgrade,Path.Combine(args[5],"kept.png"));
                Check((string)locate.Invoke(null,new[]{test})==root,"preserved data still points to custom location");
                File.WriteAllText(name,"unrelated");
                upgrade=WithSettings(args[3],test);
                Check(Apply(upgrade)=="安装完成"&&File.ReadAllText(name)=="unrelated"&&File.ReadAllText(Data(Active()[0],save))=="latest"&&
                    File.ReadAllText(Data(Active()[0],conf))=="profile-v1","reinstall imports progress, never overwrites same-name link");
                Check((bool)Call(CareOf(upgrade),"Remove",Active(),true)&&File.ReadAllText(name)=="unrelated","does not delete foreign link");
                File.Delete(name);
                string dev=Path.Combine(desktop,"雾线撤离.lnk");
                File.WriteAllText(dev,"developer");
                Check(Apply(upgrade)=="安装完成"&&File.ReadAllText(dev)=="developer"&&!File.Exists(name),"existing developer entry prevents duplicate");
                App(test,upgrade.Version);
            }
        } finally {
            // Only the unique test key created by this harness is ever removed.
            Registry.CurrentUser.DeleteSubKeyTree(key,false);
        }
        Check(Registry.CurrentUser.OpenSubKey(key)==null,"isolated registry cleaned");
    }
    static void Link() {
        string link=Directory.GetFiles(desktop,"*.lnk").Single();
        dynamic shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell",true)), file=shell.CreateShortcut(link);
        Check(File.Exists(Path.Combine(root,"Fogline.exe")) &&
            String.Equals(file.TargetPath,Path.Combine(root,"Fogline.exe"),StringComparison.OrdinalIgnoreCase) &&
            file.Arguments=="","one isolated, stable shortcut");
        Marshal.FinalReleaseComObject(file);Marshal.FinalReleaseComObject(shell);
    }
    [STAThread]
    static int Main(string[] args) {
        try {
            Application.EnableVisualStyles();
            Application.SetCompatibleTextRenderingDefault(false);
            Console.OutputEncoding=System.Text.Encoding.UTF8;
            string test=Path.GetFullPath(args[0]);
            root=Path.Combine(test,"全新 电脑");
            desktop=Path.Combine(test,"Desktop");
            Directory.CreateDirectory(desktop);
            dynamic next=Load(args[1]);
            string v=next.Version;
            string drawings=args[5];
            Draw(next,Path.Combine(drawings,"first.png"));
            Check(Apply(next)=="安装完成" && next.Installed()[0]==v,"actual full bundle clean install");
            Link();
            File.WriteAllText(Path.Combine(test,"launch-id.txt"),Active()[0]);
            string first=Active()[0];
            if(args.Length>6 && args[6]=="smoke") Smoke(next,first);
            Check(Apply(next)=="文件完整" && Active()[0]==first,"same package verifies in place");
            Draw(next,Path.Combine(drawings,"repair.png"));
            root=Path.Combine(test,"旧用户 01");
            desktop=Path.Combine(test,"Desktop2");
            Directory.CreateDirectory(desktop);
            dynamic old=Load(args[2]),middle=Load(args[3]),bad=Load(args[4]);
            next=Load(args[1]);
            Check(Apply(old)=="安装完成","isolated old-version fixture");
            var oldId=Active()[0];
            var save="SaveGames/仓库.sav";
            var config="Config/Windows/GameUserSettings.ini";
            var look="Config/FoglineAppearance.ini";
            foreach(var name in new[]{save,config,look,"Logs/skip.log"}) {
                Directory.CreateDirectory(Path.GetDirectoryName(Data(oldId,name)));
                File.WriteAllText(Data(oldId,name),"original-"+name);
            }
            Draw(next,Path.Combine(drawings,"upgrade.png"));
            using(File.Open(Path.Combine(root,"session.lock"),FileMode.Open,FileAccess.ReadWrite,FileShare.None))
                Fail(()=>Apply(next),"running game prevents replacement");
            int stage=0;
            Action<int,string> measure=delegate(int n,string s){stage=n;};
            Func<bool> cancel=delegate{return stage>5;};
            Fail(()=>next.Apply(next.Installed(),false,measure,cancel),"interrupted real extraction leaves previous active");
            Check(Directory.GetDirectories(Path.Combine(root,"Versions")).Length==1,"no partial version left");
            Fail(()=>Apply(bad),"valid zip with mismatched embedded digest rejected");
            Check(File.ReadAllText(Data(oldId,save))=="original-"+save && File.Exists(Game(oldId,"SurvivalLab.exe")),
                "old save and executable survive failed update");
            string[] stale=next.Installed();
            Check(Apply(next)=="更新完成" && Active()[1]==oldId && next.Installed()[0]==v,"jump from older fixture to actual full bundle");
            string upgraded=Active()[0];
            Link();
            Check(new[]{save,config,look}.All(n=>File.ReadAllText(Data(upgraded,n))=="original-"+n) &&
                !File.Exists(Data(upgraded,"Logs/skip.log")),"save, appearance and settings copied without log files");
            Fail(()=>Apply(old),"no accidental downgrade");
            Fail(()=>next.Apply(stale,false,null,null),"stale UI state rejected");
            File.WriteAllText(Data(upgraded,save),"new-progress");
            Check(File.ReadAllText(Data(oldId,save))=="original-"+save,"profiles are independent");
            Draw(next,Path.Combine(drawings,"fallback.png"));
            Check(Apply(next,true)=="恢复成功" && Active()[0]==oldId && Active()[1]==upgraded,
                "one-step rollback restores old save");
            Check(Apply(next,true)=="恢复成功" && Active()[0]==upgraded &&
                File.ReadAllText(Data(upgraded,save))=="new-progress","return to newer progress");
            var removed=Game(upgraded,"Fogline.version");
            File.Delete(removed);
            Check(Apply(next)=="修复完成" && File.Exists(Game(Active()[0],"Fogline.version")) &&
                File.ReadAllText(Data(Active()[0],save))=="new-progress" && Active()[1]==oldId,"same version repairs without resetting profile");
            Check(Apply(next,true)=="恢复成功","repaired installation still has rollback");
            Check(Apply(middle)=="更新完成" && middle.Installed()[0]==middle.Version,
                "after rollback another valid update can activate");
            Link();
            Check(!File.Exists(Path.Combine(test,"active.txt")), "all pointers confined");
            CareTests(test,args);
            Console.WriteLine("VERIFIED "+passed);
            return 0;
        } catch(Exception e){Console.Error.WriteLine(e.ToString());return 1;}
    }
}
