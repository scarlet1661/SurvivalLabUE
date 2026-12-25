using System;
using System.Drawing;
using System.IO;
using System.Threading;
using System.Windows.Forms;

namespace Fogline {
    sealed class SetupWindow : Form {
        static readonly Color Ground=Color.FromArgb(20,29,29),TextColor=Color.FromArgb(243,241,232),
            Muted=Color.FromArgb(179,195,190),Gold=Color.FromArgb(230,203,148),Jade=Color.FromArgb(150,211,187),
            LineInk=Color.FromArgb(59,76,73),Sheet=Color.FromArgb(31,44,43);
        Installer job;
        readonly Label title,version,detail,status,location,caption,hasLink;
        readonly Button action,restore,close,game,saves,shortcut,uninstall,check,choose,play;
        readonly Panel bar;
        readonly ToolTip tip=new ToolTip();
        volatile bool stop;
        bool busy,ready,compact;
        int target;
        string[] snapshot,identity;
        Label Line(string text,int x,int y,int w,int h,float size,Color ink,bool strong=false) {
            var lab=new Label {Text=text,Left=x,Top=y,Width=w,Height=h,ForeColor=ink,
                Font=new Font("Microsoft YaHei UI",size,strong?FontStyle.Bold:FontStyle.Regular,GraphicsUnit.Pixel),
                UseMnemonic=false,TextAlign=ContentAlignment.MiddleLeft};
            Controls.Add(lab);return lab;
        }
        Button Link(string text,int x,int y,int w,bool primary=false) {
            var b=new Button{Left=x,Top=y,Height=40,Width=w,Text=text,FlatStyle=FlatStyle.Flat,
                BackColor=primary?Gold:Sheet,ForeColor=primary?Ground:TextColor,Cursor=Cursors.Hand,
                Font=new Font("Microsoft YaHei UI",14,FontStyle.Bold,GraphicsUnit.Pixel)};
            b.FlatAppearance.BorderSize=primary?0:1;
            b.FlatAppearance.BorderColor=LineInk;
            b.FlatAppearance.MouseOverBackColor=primary?Color.FromArgb(247,221,167):Color.FromArgb(51,70,65);
            Controls.Add(b);return b;
        }
        internal SetupWindow(Installer installer) {
            job=installer;
            Text=Client.Name;
            BackColor=Ground;
            Icon=Icon.ExtractAssociatedIcon(typeof(SetupWindow).Assembly.Location);
            StartPosition=FormStartPosition.CenterScreen;
            MaximizeBox=false; FormBorderStyle=FormBorderStyle.FixedSingle;
            AutoScaleDimensions=new SizeF(96,96); AutoScaleMode=AutoScaleMode.Dpi;
            ClientSize=new Size(600,456);
            Controls.Add(new PictureBox{Image=Icon.ToBitmap(),Left=30,Top=20,Height=34,Width=34,SizeMode=PictureBoxSizeMode.Zoom});
            Line("雾线撤离",74,17,180,39,20,TextColor,true);
            var tag=Line("试玩版    /    WINDOWS   64",318,18,252,38,13,Jade,true);
            tag.TextAlign=ContentAlignment.MiddleRight;
            Controls.Add(new Panel{Top=72,Left=30,Width=540,Height=1,BackColor=LineInk});
            title=Line("",28,85,330,42,26,TextColor,true);
            version=Line("",350,87,220,40,16,Gold,true);version.TextAlign=ContentAlignment.MiddleRight;
            detail=Line("",30,130,540,43,14,Muted);
            caption=Line("安装位置",30,181,80,26,14,Jade,true);
            location=Line("",114,181,456,26,14,TextColor);
            location.AutoEllipsis=true;
            game=Link("游戏文件夹",30,218,154);
            saves=Link("个人存档",194,218,154);
            shortcut=Link("创建桌面快捷方式",358,218,212);
            hasLink=Line("桌面已有入口",358,218,212,40,14,Jade,true);
            hasLink.TextAlign=ContentAlignment.MiddleCenter;
            choose=Link("选择安装位置",30,218,154);
            check=Link("检查文件",30,269,154);
            restore=Link("",194,269,154);
            uninstall=Link("卸载游戏",358,269,212);uninstall.ForeColor=Color.FromArgb(247,178,154);
            var track=new Panel{Top=330,Left=30,Width=540,Height=3,BackColor=LineInk};
            bar=new Panel{BackColor=Jade,Width=0,Dock=DockStyle.Left};
            track.Controls.Add(bar); Controls.Add(track);
            status=Line("",30,340,540,34,13,Muted);status.AutoEllipsis=true;
            play=Link("启动当前版",30,386,164);
            close=Link("取消",277,386,103);
            action=Link("",390,386,180,true);
            close.Click+=delegate{if(busy) CancelWork();else Close();};
            action.Click+=delegate{if(ready)Launch();else Begin(false);};
            play.Click+=delegate{Launch();};
            restore.Click+=delegate{Begin(true);};
            check.Click+=delegate{Begin(false);};
            game.Click+=delegate{Try(job.OpenGame);};
            saves.Click+=delegate{Try(delegate{Care.Reveal(job.care.SaveFolder());});};
            shortcut.Click+=delegate{Try(delegate{status.Text=job.RestoreLink()?"已在桌面添加游戏入口。":"桌面已有游戏入口，保持原样。";shortcut.Visible=false;hasLink.Visible=true;});};
            choose.Click+=delegate{Try(Pick);};
            uninstall.Click+=delegate{Try(Remove);};
            FormClosing+=delegate(object sender,FormClosingEventArgs e){if(busy){e.Cancel=true;CancelWork();}};
            AcceptButton=action; CancelButton=close;
            var timer=new System.Windows.Forms.Timer{Interval=16};
            timer.Tick+=delegate {
                int full=bar.Parent.ClientSize.Width*target/100;
                if(bar.Width!=full) bar.Width=bar.Width>full?full:Math.Min(full,bar.Width+Math.Max(2,(full-bar.Width)/6));
            };
            FormClosed+=delegate{timer.Dispose();tip.Dispose();};
            timer.Start();
            RefreshOffer();
        }
        void Try(Action command){try{command();}catch(Exception e){ReportError(e);}}
        void Launch(){Try(delegate{job.Play();Close();});}
        void Pick(){
            using(var dialog=new FolderBrowserDialog{Description="选择安装到哪个文件夹。游戏将使用其中的 FoglinePlaytest 子目录。"}){
                if(dialog.ShowDialog(this)!=DialogResult.OK)return;
                var chosen=Installer.Current(Installer.CleanDestination(dialog.SelectedPath));
                chosen.CheckOwner();
                job=chosen;RefreshOffer();
            }
        }
        void LayoutFor(bool minimal,bool kept) {
            // Both variants share row 1. Collapse the unused maintenance row for fresh users.
            if(compact!=minimal) {
                compact=minimal;
                int offset=(minimal?-1:1)*(check.Top-game.Top);
                foreach(Control item in new Control[]{bar.Parent,status,play,close,action})item.Top+=offset;
                ClientSize=new Size(ClientSize.Width,ClientSize.Height+offset);
            }
            saves.Left=kept?game.Left:(game.Left+shortcut.Left)/2;
        }
        void RefreshOffer(string result=null) {
            identity=job.Snapshot();
            snapshot=Array.ConvertAll(identity,Client.VersionOf);
            string cur=snapshot[0];
            bool fresh=cur=="",same=cur==job.Version,old=!fresh && Client.Number(cur)>Client.Number(job.Version);
            bool installed=!fresh,works=installed&&job.CanPlay();
            bool kept=fresh&&job.care.Kept()!="";
            LayoutFor(fresh,kept);
            title.Text=result??(fresh?(kept?"重新安装":"安装游戏"):old?"本机版本较新":same?(works?"游戏已就绪":"需要修复"):"有新版本");
            version.Text=fresh?"版本  "+job.Version:old||same?"已安装  "+cur:cur+"    →    "+job.Version;
            detail.Text=old?"已保留新版。修复时请用对应版本的安装包。":
                fresh?(kept?"检测到保留的个人档案。安装后可继续上次进度。":"已包含完整游戏。安装时若桌面没有游戏入口，会自动创建快捷方式。"):
                same?(works?"直接启动即可。个人存档单独保存，卸载后仍会保留。":"游戏文件缺失或损坏，检查文件可修复并保留进度。"):
                "将带入当前存档和设置。更新后可恢复上一版和当时的进度。";
            caption.Text="安装位置";
            location.Text=job.Home;
            if(TextRenderer.MeasureText(location.Text,location.Font).Width>location.Width){
                string tail=Path.GetFileName(job.Home);
                location.Text=Path.GetPathRoot(job.Home)+"…\\"+tail;
            }
            tip.SetToolTip(location,job.Home);
            ready=(old||same)&&works;
            action.Text=fresh?"开始安装":ready?"启动游戏":same?"检查并修复":old?"需要新版安装包":"立即更新";
            action.Enabled=!old||works;
            play.Visible=works&&!same&&!old;
            choose.Visible=fresh&&!kept;
            game.Visible=installed;shortcut.Enabled=works;
            shortcut.Text="创建桌面快捷方式";
            bool existing=installed&&job.care.ExistingChoice();
            hasLink.Visible=existing;
            shortcut.Visible=installed&&!existing;
            saves.Visible=installed||kept;
            check.Visible=same&&works;
            restore.Left=same&&works?saves.Left:game.Left;
            uninstall.Visible=installed;
            restore.Visible=snapshot[1]!="";
            restore.Text="恢复至 "+snapshot[1];
            status.Text=ready?"也可从 Windows 设置的「已安装的应用」中卸载。":
                Payload.NeedsRuntime()?"安装时需确认 Microsoft 运行库安装。":
                String.Format("需要约 {0:N0} MB    ·    仅当前 Windows 用户",Math.Ceiling(job.Bytes/1048576.0));
            close.Text=installed?"关闭":"取消";
            foreach(var b in new[]{game,choose,play,saves,check,uninstall,restore,close})b.Enabled=true;
        }
        void Remove() {
            if(!job.care.Confirm(this,identity))return;
            Lock("正在卸载");
            close.Enabled=false;
            Work(delegate{job.care.Remove(identity,true);return "游戏已卸载";},true);
        }
        void Lock(string label) {
            busy=true;stop=false;
            foreach(var b in new[]{game,choose,play,saves,check,uninstall,restore,shortcut,action})b.Enabled=false;
            detail.Text="个人档案会单独保留。";
            status.Text="正在核对文件…";
            title.Text=label;close.Text="取消";target=0;
        }
        void CancelWork() {
            if(!close.Enabled)return;
            stop=true; close.Enabled=false;status.Text="正在安全停止…";
        }
        void ReportError(Exception ex) {
            MessageBox.Show(this,ex.Message,Text,MessageBoxButtons.OK,MessageBoxIcon.Warning);
        }
        void Begin(bool rollback) {
            if(rollback && MessageBox.Show(this,"将恢复 "+snapshot[1]+" 和该版本的存档。当前进度会单独保留，两个版本的进度不会合并。","恢复旧版",MessageBoxButtons.OKCancel,MessageBoxIcon.Question,MessageBoxDefaultButton.Button2)!=DialogResult.OK) return;
            Lock(rollback?"正在恢复":"正在处理");
            Work(delegate{
                return job.Apply(snapshot,rollback,delegate(int n,string message) {
                    BeginInvoke(new Action(delegate {
                        target=n;
                        if(n==99)close.Enabled=false;
                        if(!stop)status.Text=message+"    "+n+"%";
                    }));
                },delegate{return stop;});
            },false);
        }
        void Work(Func<string> run,bool removal) {
            var worker=new Thread(new ThreadStart(delegate {
                string result=null; Exception error=null;
                try {result=run();}catch(Exception e){error=e;}
                BeginInvoke(new Action(delegate {
                    busy=false;close.Enabled=true;
                    try {RefreshOffer(result);}catch(Exception e){ReportError(e);Close();return;}
                    if(error!=null){
                        target=0;
                        if(error is OperationCanceledException)status.Text="已取消，当前版本保持不变。";
                        else ReportError(error);
                        return;
                    }
                    target=100;close.Text="完成";
                    if(removal)status.Text="已保留个人档案和存档工具。";
                    else if(job.Warning!="")MessageBox.Show(this,job.Warning+"\n"+job.Home,Text);
                }));
            }));
            worker.SetApartmentState(ApartmentState.STA);
            worker.Start();
        }
        [STAThread]
        static void Main() {
            Application.EnableVisualStyles(); Application.SetCompatibleTextRenderingDefault(false);
            try {Application.Run(new SetupWindow(Installer.Current()));}
            catch(Exception e){MessageBox.Show(e.Message,Client.Name,MessageBoxButtons.OK,MessageBoxIcon.Warning);}
        }
    }
}
