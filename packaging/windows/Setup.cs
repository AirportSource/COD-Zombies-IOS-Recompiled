using System;
using System.IO;
using System.IO.Compression;
using System.Drawing;
using System.Security.Cryptography;
using System.Text;
using System.Threading;
using System.Diagnostics;
using System.Windows.Forms;
using System.Reflection;
using System.Collections.Generic;
using System.Runtime.InteropServices;
[assembly: AssemblyTitle("COD Zombies Recompiled")]
[assembly: AssemblyVersion("0.3.24.0")]
[assembly: AssemblyProduct("COD Zombies Recompiled")]
partial class Setup : Form {
    static readonly string Root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"COD-Zombies-Recompiled");
    static readonly string Target=Path.Combine(Root,"ios150-x64-1");
    static readonly string Log=Path.Combine(Root,"setup.log");
    static readonly string[] Required={@REQUIRED@};
    static readonly string[] Expected={@EXPECTED@};
    static string Hash(string path) {
        using(var sha=SHA256.Create())using(var file=File.OpenRead(path))
            return BitConverter.ToString(sha.ComputeHash(file)).Replace("-","").ToLowerInvariant();
    }
    // Recover a verified installation without touching earlier player binaries.
    const string NewPlayer="@PLAYER@";
    const string SessionDigest="@SESSION_SHA256@";
    static readonly string[] MapNames={@MAP_NAMES@};
    static readonly string[] MapHashes={@MAP_HASHES@};
    const string ArsenalFolder="@ARSENAL_FOLDER@";
    static int ReadNumber(BinaryReader input){
        return System.Net.IPAddress.NetworkToHostOrder(input.ReadInt32());
    }
    // Apply only after the existing IPA import and generated session verify.
    // Original maps remain untouched, including when a write is interrupted.
    static bool MapsReady(string data,bool install){
        string cache=Path.Combine(data,ArsenalFolder);
        if(install)Directory.CreateDirectory(cache);
        if(!Directory.Exists(cache)||(File.GetAttributes(cache)&FileAttributes.ReparsePoint)!=0)return false;
        byte[] buffer=new byte[65536];
        for(int i=0;i<MapNames.Length;i++){
            string name=MapNames[i],dest=Path.Combine(cache,name);
            if(Regular(dest)&&Hash(dest)==MapHashes[i])continue;
            if(!install||(File.Exists(dest)&&!Regular(dest)))return false;
            string temp=dest+"."+Guid.NewGuid().ToString("N")+".tmp";
            try{
                using(var map=File.OpenRead(Path.Combine(data,name)))
                using(var patch=new BinaryReader(Resource("patch."+name)))
                using(var output=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None)){
                    if(ReadNumber(patch)!=0x435a5031)return false;
                    int left=ReadNumber(patch);
                    if(left<=0||left>24*1024*1024)return false;
                    while(left>0){
                        int op=ReadNumber(patch);
                        if(op==0||op>left||op< -left)return false;
                        int count=Math.Abs(op);
                        if(op>0)map.Position=ReadNumber(patch);
                        Stream input=op>0?(Stream)map:patch.BaseStream;
                        left-=count;
                        while(count>0){
                            int n=input.Read(buffer,0,Math.Min(count,buffer.Length));
                            if(n<=0)return false;
                            output.Write(buffer,0,n);
                            count-=n;
                        }
                    }
                    if(patch.BaseStream.ReadByte()!=-1)return false;
                }
                if(Hash(temp)!=MapHashes[i])return false;
                if(File.Exists(dest))File.Replace(temp,dest,null);else File.Move(temp,dest);
            }finally{if(File.Exists(temp))File.Delete(temp);}
        }
        return true;
    }
    static bool Regular(string path){
        return File.Exists(path)&&(File.GetAttributes(path)&FileAttributes.ReparsePoint)==0;
    }
    static bool Complete(string folder, bool upgrade=false) {
        try {
            if(!Directory.Exists(folder)||(File.GetAttributes(folder)&FileAttributes.ReparsePoint)!=0)return false;
            string data=Path.Combine(folder,"data");
            if(!Directory.Exists(data)||(File.GetAttributes(data)&FileAttributes.ReparsePoint)!=0)return false;
            string session=Path.Combine(folder,"session.dll");
            if(!Regular(session)||Hash(session)!=SessionDigest)return false;
            for(int i=0;i<Required.Length;i++){
                if(Required[i]==NewPlayer)continue;
                string file=Path.Combine(folder,Required[i]);
                if(!Regular(file)||Hash(file)!=Expected[i])return false;
            }
            if(!MapsReady(data,upgrade))return false;
            int index=Array.IndexOf(Required,NewPlayer);
            if(index<0)return false;
            string dest=Path.Combine(folder,NewPlayer);
            if(File.Exists(dest))return Regular(dest)&&Hash(dest)==Expected[index];
            if(!upgrade||folder!=Target)return false;
            string temp=dest+"."+Guid.NewGuid().ToString("N")+".tmp";
            try {
                CopyResource("player",temp);
                if(!Regular(temp)||Hash(temp)!=Expected[index])return false;
                File.Move(temp,dest);
                return true;
            }finally{if(File.Exists(temp))File.Delete(temp);}
        }catch(IOException){return false;}catch(UnauthorizedAccessException){return false;}
    }
    static Stream Resource(string name) {return typeof(Setup).Assembly.GetManifestResourceStream(name);}
    static void CopyResource(string name,string path) {
        using(var src=Resource(name))using(var dst=new FileStream(path,FileMode.CreateNew,FileAccess.Write,FileShare.None))src.CopyTo(dst);
    }
    static void LogLine(string s) {try{File.AppendAllText(Log,s+Environment.NewLine);}catch{}}
    static void PrepareIcon(string ipa,string folder) {
        try {
            using(var file=File.OpenRead(ipa))
            using(var zip=new ZipArchive(file,ZipArchiveMode.Read)) {
                if(zip.Entries.Count>4096)return;
                var entry=zip.GetEntry("iTunesArtwork");
                if(entry==null||entry.Length!=77881)return;
                byte[] jpg=new byte[77881];
                using(var data=entry.Open()){
                    int at=0;
                    while(at<jpg.Length){int got=data.Read(jpg,at,jpg.Length-at);if(got<=0)return;at+=got;}
                    if(data.ReadByte()!=-1)return;
                }
                using(var sha=SHA256.Create())
                    if(BitConverter.ToString(sha.ComputeHash(jpg)).Replace("-","").ToLowerInvariant()!="b1019d8efe92ca806a81222438c62a0b74870388abb0cd8752a7f51cb0d28b71")return;
                using(var input=new MemoryStream(jpg))
                using(var artwork=Image.FromStream(input))
                using(var bitmap=new Bitmap(256,256))
                using(var png=new MemoryStream()) {
                    using(var g=Graphics.FromImage(bitmap)){
                        g.InterpolationMode=System.Drawing.Drawing2D.InterpolationMode.HighQualityBicubic;
                        g.DrawImage(artwork,0,0,256,256);
                    }
                    bitmap.Save(png,System.Drawing.Imaging.ImageFormat.Png);
                    using(var writer=new BinaryWriter(File.Create(Path.Combine(folder,"game.ico")))) {
                        writer.Write(new byte[]{0,0,1,0,1,0,0,0,0,0,1,0,32,0});
                        writer.Write((int)png.Length);writer.Write(22);writer.Write(png.ToArray());
                    }
                }
            }
        } catch(Exception){LogLine("Optional IPA icon unavailable.");}
    }
    static void Shortcut(string dest,bool create) {
        const string description="COD Zombies Recompiled";
        // Shortcuts made by earlier setups carry the former description.
        const string legacy="Call of"+" Duty: Zombies Recompiled";
        if(string.IsNullOrEmpty(dest))return;
        string path=Path.Combine(dest,"COD Zombies Recompiled.lnk");
        bool exists=File.Exists(path);
        if(exists?!Regular(path):!create)return;
        var script=Type.GetTypeFromProgID("WScript.Shell");
        dynamic shell=Activator.CreateInstance(script);
        dynamic link=shell.CreateShortcut(path);
        string source=Application.ExecutablePath;
        if(exists){
            // Repair only the link created by setup, and never pin an older version.
            string prior=link.TargetPath;
            if((link.Description!=description&&link.Description!=legacy)||link.Arguments!=""||String.IsNullOrEmpty(prior)||
               !Path.IsPathRooted(prior)||new Uri(prior).IsUnc||
               String.Equals(prior,source,StringComparison.OrdinalIgnoreCase))return;
            if(File.Exists(prior)){
                if(!Regular(prior)||FileVersionInfo.GetVersionInfo(prior).ProductName!="COD Zombies Recompiled"||
                    AssemblyName.GetAssemblyName(prior).Version>=Installed)return;
            }else if(!String.Equals(Path.GetFileName(prior),AssetName,StringComparison.OrdinalIgnoreCase))return;
        }
        // Keep manually downloaded launchers usable after Downloads is cleaned.
        // A verified update already has its own persistent, versioned location.
        string target=source;
        if(!String.Equals(Path.GetDirectoryName(source),Cache,StringComparison.OrdinalIgnoreCase)){
            string folder=Directory.CreateDirectory(Path.Combine(Root,"launcher")).FullName;
            if((File.GetAttributes(folder)&FileAttributes.ReparsePoint)!=0)return;
            target=Path.Combine(folder,AssetName);
            if(!String.Equals(target,source,StringComparison.OrdinalIgnoreCase)){
                if(File.Exists(target)&&(!Regular(target)||AssemblyName.GetAssemblyName(target).Version>Installed))return;
                string temp=Path.Combine(folder,Guid.NewGuid().ToString("N")+".exe");
                try{
                    File.Copy(source,temp);
                    if(Hash(temp)!=Hash(source))throw new InvalidDataException();
                    if(File.Exists(target))File.Replace(temp,target,null);else File.Move(temp,target);
                }finally{if(File.Exists(temp))File.Delete(temp);}
            }
        }
        link.TargetPath=target;
        link.WorkingDirectory=Path.GetDirectoryName(target);
        var icon=Path.Combine(Target,"game.ico");
        if(File.Exists(icon))link.IconLocation=icon+",0";
        link.Description=description;
        link.Save();
    }
    static bool ActivatePlayer(){
        if(!Complete(Target,true))return false;
        try{Shortcut(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),false);}
        catch(Exception ex){LogLine("Shortcut update failed: "+ex.HResult.ToString("X8"));}
        return true;
    }
    static void Clean(string dir) {
        string p=Path.GetFullPath(dir);
        if(!p.StartsWith(Path.GetFullPath(Root)+Path.DirectorySeparatorChar,StringComparison.OrdinalIgnoreCase))return;
        if(!Directory.Exists(p)||(File.GetAttributes(p)&FileAttributes.ReparsePoint)!=0)return;
        try{Directory.Delete(p,true);}catch(IOException){}catch(UnauthorizedAccessException){}
    }
    public static void Install(string ipa,Action<int,string> progress) {
        if(!File.Exists(ipa)||new FileInfo(ipa).Length>128L*1024*1024)throw new InvalidDataException("Choose a supported iOS 1.5.0 IPA (up to 128 MB).");
        string scratch=Path.Combine(Root,"setup-"+Guid.NewGuid().ToString("N"));
        Directory.CreateDirectory(scratch);
        try {
            File.WriteAllText(Log,"COD Zombies Recompiled / Local setup"+Environment.NewLine);
            progress(2,"Preparing the offline tools");
            string tools=Path.Combine(scratch,"tools");
            Directory.CreateDirectory(tools);
            using(var src=Resource("tools"))using(var archive=new ZipArchive(src,ZipArchiveMode.Read)) {
                foreach(var entry in archive.Entries) {
                    var path=Path.GetFullPath(Path.Combine(tools,entry.FullName));
                    if(!path.StartsWith(tools+"\\",StringComparison.OrdinalIgnoreCase))throw new InvalidDataException("Invalid tool path.");
                    Directory.CreateDirectory(Path.GetDirectoryName(path));
                    using(var input=entry.Open())using(var output=File.Create(path))input.CopyTo(output);
                }
            }
            CopyResource("player",Path.Combine(scratch,NewPlayer));
            var start=new ProcessStartInfo(Path.Combine(tools,"python.exe"),"-I -B -X utf8 import_game.py \""+Path.GetFullPath(ipa)+"\"");
            start.WorkingDirectory=tools;start.CreateNoWindow=true;start.UseShellExecute=false;
            start.RedirectStandardOutput=true;start.RedirectStandardError=true;
            start.EnvironmentVariables["PATH"]=tools+";"+Environment.SystemDirectory;
            foreach(string k in new[]{"INCLUDE","LIB","CL","_CL_","CFLAGS","CPLUS_INCLUDE_PATH","CPATH","LINK","PYTHONPATH","PYTHONHOME"})start.EnvironmentVariables.Remove(k);
            using(var child=Process.Start(start)){
                var messages=new StringBuilder();
                child.ErrorDataReceived+=(s,e)=>{if(e.Data!=null&&messages.Length<65536)messages.AppendLine(e.Data);};
                child.BeginErrorReadLine();
                string line;int last=-1;
                while((line=child.StandardOutput.ReadLine())!=null) {
                    if(line.StartsWith("STEP ")){
                        string[] fields=line.Split(new[]{' '},3);
                        int current=int.Parse(fields[1]);
                        if(current!=last)progress(current,fields[2]);
                        last=current;
                    }else LogLine(line);
                }
                child.WaitForExit();LogLine(messages.ToString());
                if(child.ExitCode==12)throw new InvalidDataException("Unsupported or damaged IPA. Select your iOS 1.5.0 copy.");
                if(child.ExitCode!=0)throw new IOException("Compilation failed. See the setup log in %LOCALAPPDATA%\\COD-Zombies-Recompiled.");
            }
            Clean(tools);Clean(Path.Combine(scratch,"compile"));
            PrepareIcon(ipa,scratch);
            string dll=Path.Combine(scratch,"session.dll");
            if(!Regular(dll)||Hash(dll)!=SessionDigest)throw new InvalidDataException("The generated session failed verification. Installation was stopped.");
            File.WriteAllText(Path.Combine(scratch,"complete.sha256"),SessionDigest);
            if(!Complete(scratch,true))throw new IOException("The local installation failed its integrity check.");
            string old=Path.Combine(Root,"previous-"+Guid.NewGuid().ToString("N"));
            if(Directory.Exists(Target))Directory.Move(Target,old);
            try{Directory.Move(scratch,Target);}catch{
                if(Directory.Exists(old)&&!Directory.Exists(Target))Directory.Move(old,Target);
                throw;
            }
            // Preserve a previous installation on an explicit reimport.
            progress(100,"Ready to play");LogLine("Complete");
        }finally{Clean(scratch);}
    }
    static int Play(bool wait) {
        if(!Complete(Target))throw new InvalidDataException("Integrity check failed. Reimport your original IPA.");
        var info=new ProcessStartInfo(Path.Combine(Target,NewPlayer));
        info.WorkingDirectory=Target;info.UseShellExecute=false;
        info.EnvironmentVariables["CODZ_LAUNCHER_EXE"]=Application.ExecutablePath;
        if(!wait)BackgroundCheck();
        using(var player=Process.Start(info)){
            if(!wait)return 0;player.WaitForExit();return player.ExitCode;
        }
    }
    Color red=Color.FromArgb(175,28,23),muted=Color.FromArgb(206,202,192);
    Label status,percent;
    Panel track,bar;
    Button choose;
    CheckBox shortcut;
    bool busy;
    [DllImport("gdi32.dll")]static extern IntPtr AddFontMemResourceEx(IntPtr data,uint size,IntPtr reserved,ref uint count);
    [DllImport("dwmapi.dll")]static extern int DwmSetWindowAttribute(IntPtr h,int id,ref int value,int size);
    static readonly System.Drawing.Text.PrivateFontCollection faces=new System.Drawing.Text.PrivateFontCollection();
    static void AddFace(string name){
        using(var file=Resource(name)){
            byte[] data=new byte[file.Length];new BinaryReader(file).Read(data,0,data.Length);
            IntPtr block=Marshal.AllocCoTaskMem(data.Length);
            Marshal.Copy(data,0,block,data.Length);
            faces.AddMemoryFont(block,data.Length);
            var pin=GCHandle.Alloc(data,GCHandleType.Pinned);
            try{uint count=0;AddFontMemResourceEx(pin.AddrOfPinnedObject(),(uint)data.Length,IntPtr.Zero,ref count);}
            finally{pin.Free();}
        }
    }
    static Font Face(float px,bool title=false){
        foreach(FontFamily family in faces.Families)
            if(family.Name.StartsWith(title?"Rubik":"Barlow"))return new Font(family,px,FontStyle.Regular,GraphicsUnit.Pixel);
        return new Font("Segoe UI",px,FontStyle.Regular,GraphicsUnit.Pixel);
    }
    Label Line(string value,int x,int y,int width,int h,float font,Color color,bool title){
        Label item=new Label();item.AutoSize=false;item.Text=value;item.ForeColor=color;item.Location=new Point(x,y);item.Size=new Size(width,h);
        item.BackColor=Color.Transparent;item.UseCompatibleTextRendering=true;
        item.Font=Face(font,title);item.TextAlign=ContentAlignment.MiddleLeft;Controls.Add(item);return item;
    }
    protected override void OnPaintBackground(PaintEventArgs e){
        base.OnPaintBackground(e);
        int width=ClientSize.Width,height=ClientSize.Height;
        var g=e.Graphics;
        g.ScaleTransform(width/940f,height/520f);
        using(var fade=new System.Drawing.Drawing2D.LinearGradientBrush(new Rectangle(359,0,182,520),Color.Transparent,Color.FromArgb(190,8,9,10),0f)){
            g.FillRectangle(fade,360,0,180,520);
        }
        using(var shade=new SolidBrush(Color.FromArgb(190,8,9,10)))g.FillRectangle(shade,540,0,400,520);
        using(var brush=new SolidBrush(Color.FromArgb(192,37,29))){
            for(int i=0;i<4;i++){int x=480+i*7,y=57+(i%3)*2;
                g.FillPolygon(brush,new[]{new Point(x,y+30),new Point(x+1,y+4),new Point(x+5,y),new Point(x+3,y+28)});}
            g.FillPolygon(brush,new[]{new Point(475,82),new Point(511,62),new Point(513,66),new Point(475,85)});
        }
        g.ResetTransform();
    }
    Setup(){
        Text="COD Zombies Recompiled   /   Game setup";BackColor=Color.FromArgb(15,16,17);DoubleBuffered=true;
        AutoScaleDimensions=new SizeF(96,96);AutoScaleMode=AutoScaleMode.Dpi;
        ClientSize=new Size(940,520);MaximizeBox=false;FormBorderStyle=FormBorderStyle.FixedSingle;
        StartPosition=FormStartPosition.CenterScreen;
        Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath);
        AddFace("titlefont");AddFace("bodyfont");
        using(var file=Resource("airfield"))using(var image=Image.FromStream(file))BackgroundImage=new Bitmap(image);
        BackgroundImageLayout=ImageLayout.Stretch;
        Shown+=(s,e)=>{int dark=1;DwmSetWindowAttribute(Handle,20,ref dark,4);};
        var paper=Color.FromArgb(245,240,226);
        Line("GAME SETUP",526,46,375,60,37,paper,true);
        Line("WINDOWS x64     /     iOS 1.5.0",480,113,420,28,18,Color.FromArgb(251,106,82),false);
        Line("Select your own Zombies IPA. Your files stay on this PC. First-time compilation can take several minutes.",480,146,416,84,20,muted,false);
        status=Line("Original game files required",480,235,352,32,20,paper,false);
        percent=Line("",832,235,62,32,20,paper,false);percent.TextAlign=ContentAlignment.MiddleRight;
        track=new Panel();track.Bounds=new Rectangle(482,273,410,4);track.BackColor=Color.FromArgb(62,60,56);Controls.Add(track);
        bar=new Panel();bar.BackColor=red;bar.Size=new Size(0,4);track.Controls.Add(bar);
        choose=new Button();choose.Text="SELECT IPA FILE";choose.Bounds=new Rectangle(482,299,410,53);
        choose.BackColor=red;choose.ForeColor=paper;choose.FlatStyle=FlatStyle.Flat;choose.FlatAppearance.BorderSize=0;
        choose.FlatAppearance.MouseOverBackColor=Color.FromArgb(205,37,28);
        choose.UseCompatibleTextRendering=true;choose.Font=Face(23);choose.Cursor=Cursors.Hand;choose.Click+=SelectFile;Controls.Add(choose);AcceptButton=choose;
        shortcut=new CheckBox{UseCompatibleTextRendering=true,Text="Create a desktop shortcut with the icon from my IPA",Checked=false,BackColor=Color.Transparent,ForeColor=paper,Font=Face(17),Bounds=new Rectangle(483,363,414,36)};
        Controls.Add(shortcut);
        Line("Independent project. Use only a copy you have the right to use.",480,409,423,34,16,muted,false);
        var link=new LinkLabel();link.UseCompatibleTextRendering=true;link.LinkColor=muted;link.ActiveLinkColor=red;link.Font=Face(16);link.BackColor=Color.Transparent;
        link.Text="Third-party notices and covered sources";link.Bounds=new Rectangle(480,452,413,31);
        link.LinkClicked+=(s,e)=>{using(var save=new SaveFileDialog{FileName="COD-Zombies-Recompiled-notices.zip",Filter="ZIP archive|*.zip"})if(save.ShowDialog()==DialogResult.OK)CopyResource("notices",save.FileName);};
        Controls.Add(link);
        var services=new FlowLayoutPanel{Bounds=new Rectangle(28,440,440,64),BackColor=Color.Transparent};
        ServiceButton(services,"Community Hub",(s,e)=>Board(this));
        ServiceButton(services,"Updates",(s,e)=>UpdateDialog(this));
        Controls.Add(services);
        FormClosing+=(s,e)=>{if(busy&&e.CloseReason==CloseReason.UserClosing)e.Cancel=true;};
    }
    void SelectFile(object sender,EventArgs e){
        using(var picker=new OpenFileDialog{Title="Select your iOS 1.5.0 IPA",Filter="iOS application|*.ipa|All files|*.*",CheckFileExists=true}){
            if(picker.ShowDialog()!=DialogResult.OK)return;
            string file=picker.FileName;bool pin=shortcut.Checked;shortcut.Enabled=false;busy=true;choose.Enabled=false;choose.Text="Setting up on this PC...";
            var task=new Thread(()=> {
                try{
                    Install(file,(n,msg)=>BeginInvoke(new Action(()=>{
                        status.Text=msg;percent.Text=n+"%";bar.Width=n*track.Width/100;
                    })));
                    Thread.Sleep(520);
                    if(pin)Invoke(new Action(()=>{
                        try{Shortcut(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),true);}
                        catch(Exception){MessageBox.Show(this,"Could not create the shortcut. You can still open the EXE to play.",Text);}
                    }));
                    Play(false);
                    BeginInvoke(new Action(()=>{busy=false;Close();}));
                } catch(Exception ex){
                    LogLine(ex.ToString());BeginInvoke(new Action(()=>{
                        busy=false;shortcut.Enabled=true;choose.Enabled=true;choose.Text="SELECT IPA FILE";status.Text="Setup could not finish";percent.Text="";bar.Width=0;
                        MessageBox.Show(this,ex.Message,"COD Zombies Recompiled",MessageBoxButtons.OK,MessageBoxIcon.Warning);
                    }));
                }
            });
            task.IsBackground=true;task.Start();
        }
    }
    [DllImport("user32.dll")]static extern bool SetProcessDPIAware();
    [STAThread] static int Main(string[] args){
        SetProcessDPIAware();Application.EnableVisualStyles();Application.SetCompatibleTextRenderingDefault(false);
        bool cli=args.Length>0&&args[0]!="--setup";
        try{
            Directory.CreateDirectory(Root);
            System.Net.ServicePointManager.SecurityProtocol=System.Net.SecurityProtocolType.Tls12;
            if(args.Length==1&&args[0]=="--multiplayer-version")return MultiplayerVersionStatus();
            if(args.Length==2&&args[0]=="--hub-register"){
                RegisterPublicProfile(args[1]);
                return 0;
            }
            if(args.Length==2&&(args[0]=="--hub"||args[0]=="--hub-welcome")){
                AccountBase(args[1]);HubName=args[1];
                if(args[0]=="--hub-welcome")AccountDialog(null,true);else Board(null);
                return UpdateStarted?UpdateStartedExit:0;
            }
            if(args.Length==1&&args[0]=="--hub"){Board(null);return UpdateStarted?UpdateStartedExit:0;}
            if(args.Length==1&&args[0]=="--updates"){UpdateDialog(null);return UpdateStarted?UpdateStartedExit:0;}
            if(args.Length==0&&OfferUpdate(false))return 0;
            using(var gate=new Mutex(false,@"Local\COD-Zombies-Recompiled.v1.setup")){
                try{if(!gate.WaitOne(0)){if(!cli)MessageBox.Show("Setup is already running.","COD Zombies Recompiled");return 8;}}catch(AbandonedMutexException){}
                if(args.Length==2&&args[0]=="--prepare"){Install(args[1],(n,msg)=>LogLine(n+" "+msg));return 0;}
                if(args.Length==2&&args[0]=="--notices"){if(File.Exists(args[1]))return 4;CopyResource("notices",args[1]);return 0;}
                if(args.Length==1&&args[0]=="--update")return ActivatePlayer()?0:3;
                if(args.Length==1&&args[0]=="--check")return Complete(Target)?0:3;
                if(args.Length==1&&args[0]=="--run-test")return Complete(Target)?Play(true):3;
                if(args.Length==0&&ActivatePlayer())return Play(false);
                if(cli)return 5;
                Application.Run(new Setup());return 0;
            }
        }catch(Exception ex){if(!cli)MessageBox.Show(ex.Message,"COD Zombies Recompiled");else LogLine(ex.Message);return 1;}
    }
}
