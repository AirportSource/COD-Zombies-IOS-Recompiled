using System;
using System.IO;
using System.Net;
using System.Text;
using System.Drawing;
using System.Reflection;
using System.Diagnostics;
using System.Windows.Forms;
using System.Threading.Tasks;
using System.Text.RegularExpressions;
using System.Web.Script.Serialization;
using Microsoft.Web.WebView2.Core;
using Microsoft.Web.WebView2.WinForms;

partial class Setup {
    const string HubSite="https://codzrecompiled.win";
    static string HubName="";
    // Exit code that tells the game's launcher an update has started, so the
    // old launcher closes instead of staying open beside the new version.
    const int UpdateStartedExit=10;
    static bool UpdateStarted;
    static string AccountBase(string name){
        if(!Regex.IsMatch(name,@"\A[A-Za-z0-9_-]{2,30}\z"))throw new InvalidDataException();
        return Path.Combine(Root,"community-"+BitConverter.ToString(Encoding.ASCII.GetBytes(name)).Replace("-",""));
    }
    static string AccountKey(string name){
        var a=ProtectPath(AccountBase(name)+".dat",null).Split('\n');
        return a.Length==3&&a[0]==HubSite&&a[2]==name&&Regex.IsMatch(a[1],@"\A[\w-]{43}\z")?a[1]:null;
    }
    static void SaveAccount(string name,string key,bool share,bool solo=false,bool achievements=false){
        if(!Regex.IsMatch(key,@"\A[A-Za-z0-9_-]{43}\z"))throw new InvalidDataException();
        string path=AccountBase(name);
        if(share)Atomic(path+".guests",new byte[]{1});else File.Delete(path+".guests");
        if(solo)Atomic(path+".solo",new byte[]{1});else File.Delete(path+".solo");
        if(achievements)Atomic(path+".achievements",new byte[]{1});else File.Delete(path+".achievements");
        ProtectPath(path+".dat",HubSite+"\n"+key+"\n"+name);
        File.Delete(path+".skip");
    }
    static bool MigrateAccount(string name){
        // A legacy token can only represent the exact Hub profile returned by /me.
        string path=Path.Combine(Root,"community.dat");
        if(!Regular(path)||Regular(AccountBase(name)+".dat"))return false;
        var a=ProtectPath(path,null).Split('\n');
        if(a.Length!=2||a[0]!=HubSite||!Regex.IsMatch(a[1],@"\A[A-Za-z0-9_-]{43}\z"))return false;
        dynamic who=HubRequest("me",new {},a[1]);
        if((string)who["name"]!=name)return false;
        string opt=Path.Combine(Root,"community-guests.opt");
        SaveAccount(name,a[1],Regular(opt));
        File.Delete(path);File.Delete(opt);
        return true;
    }
    static readonly Color Ink=Color.FromArgb(17,19,21), Tile=Color.FromArgb(45,47,50);
    static Button ServiceButton(Control parent,string label,EventHandler click){
        var b=new Button{Text=label,FlatStyle=FlatStyle.Flat,AutoSize=true,BackColor=Tile,ForeColor=Color.WhiteSmoke,
            Padding=new Padding(8,3,8,3),Cursor=Cursors.Hand};
        b.FlatAppearance.BorderSize=0;b.Click+=click;parent.Controls.Add(b);return b;
    }
    static Form ServiceForm(string title,int width,int height){
        return new Form{Text="Zombies Recompiled   /   "+title,ClientSize=new Size(width,height),
            StartPosition=FormStartPosition.CenterScreen,Icon=Icon.ExtractAssociatedIcon(Application.ExecutablePath),
            Font=new Font("Segoe UI",10),BackColor=Ink,ForeColor=Color.WhiteSmoke};
    }
    static FlowLayoutPanel Options(Form f,string text){
        var box=new FlowLayoutPanel{Dock=DockStyle.Fill,Padding=new Padding(18),AutoScroll=true,FlowDirection=FlowDirection.TopDown,WrapContents=false};
        f.Controls.Add(box);box.Controls.Add(new Label{Text=text,AutoSize=true,MaximumSize=new Size(500,0),Margin=new Padding(3,3,3,12)});
        return box;
    }
    static TextBox Secret(Control box){
        var t=new TextBox{Width=462,UseSystemPasswordChar=true,MaxLength=280,BackColor=Tile,ForeColor=Color.White};
        box.Controls.Add(t);return t;
    }
    static dynamic HubRequest(string path,object input,string token){
        var request=(HttpWebRequest)WebRequest.Create(HubSite+"/api/"+path);
        request.AllowAutoRedirect=false;request.Method="POST";request.ContentType="application/json";
        request.Timeout=7000;request.ReadWriteTimeout=7000;
        if(token!=null)request.Headers["Authorization"]="Bearer "+token;
        var serializer=new JavaScriptSerializer{MaxJsonLength=8192};
        byte[] raw=Encoding.UTF8.GetBytes(serializer.Serialize(input));
        using(var stream=request.GetRequestStream())stream.Write(raw,0,raw.Length);
        using(var response=(HttpWebResponse)request.GetResponse()){
            if((int)response.StatusCode!=200)throw new IOException();
            using(var reader=new StreamReader(response.GetResponseStream())){
                char[] data=new char[8193];int count=reader.ReadBlock(data,0,data.Length);
                if(count>=data.Length)throw new IOException();
                return serializer.DeserializeObject(new string(data,0,count));
            }
        }
    }
    // Accounts are signed in and created in the launcher's Account tab, which
    // asks the data-sharing question once and creates the Hub account first.
    // Older callers of --hub-register only migrate a legacy link.
    static void RegisterPublicProfile(string name){
        try{MigrateAccount(name);}catch(Exception){}
    }
    static void AccountDialog(Form owner,bool automatic){
        string name=HubName;
        if(automatic){
            if(name!="")try{MigrateAccount(name);}catch(Exception){}
            return;
        }
        string key=null;
        try{if(name!="")key=AccountKey(name);}catch(Exception){}
        bool sharing=key!=null&&Regular(AccountBase(name)+".guests");
        string text=name==""?"Sign in or create an account in the launcher's Account tab.":
            key==null?name+" is not linked to the Community Hub on this PC.\n\nSign in with your name and password in the launcher's Account tab to link it.":
            "Signed in as "+name+".\n\nPublic sharing: "+(sharing?"On (leaderboards, scores, matches, achievements)":"Off")+
            "\nChosen when the account was created. It cannot be changed.\n\nSign in, sign out and create accounts in the launcher's Account tab.";
        using(var f=ServiceForm("Account"+(name==""?"":"   /   "+name),520,key!=null?300:220)){
            f.FormBorderStyle=FormBorderStyle.FixedDialog;f.MaximizeBox=false;
            var box=Options(f,text);
            var status=new Label{AutoSize=true,MaximumSize=new Size(470,0),Margin=new Padding(4,10,4,8)};
            if(key!=null){
                var action=new FlowLayoutPanel{AutoSize=true,MaximumSize=new Size(480,0)};
                box.Controls.Add(action);
                ServiceButton(action,"Sign out other devices",async(s,e)=>{
                    if(MessageBox.Show(f,"Sign out other installations for "+name+"? This PC stays signed in.","Account",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
                    action.Enabled=false;status.Text="Signing out other devices...";
                    try{
                        dynamic data=await Task.Run(()=>HubRequest("unlink-others",new {confirm=true},key));
                        if(!f.IsDisposed)status.Text="Other devices signed out: "+(int)data["revoked"]+".";
                    }catch{if(!f.IsDisposed)status.Text="Could not sign out other devices. Check your connection and try again.";}
                    finally{if(!f.IsDisposed)action.Enabled=true;}
                });
            }
            box.Controls.Add(status);
            f.ShowDialog(owner);
        }
    }
    static void UpdateDialog(Form owner){
        using(var f=ServiceForm("Updates   /   v"+Installed.ToString(3),424,150)){
            f.FormBorderStyle=FormBorderStyle.FixedDialog;f.MaximizeBox=false;
            var actions=new TableLayoutPanel{Dock=DockStyle.Top,Height=70,ColumnCount=2,RowCount=1,
                Padding=new Padding(16,16,16,6)};
            actions.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));
            actions.ColumnStyles.Add(new ColumnStyle(SizeType.Percent,50));
            var status=new Label{Dock=DockStyle.Fill,Padding=new Padding(18,0,18,8),
                TextAlign=ContentAlignment.MiddleCenter,ForeColor=Color.Gainsboro};
            f.Controls.Add(status);f.Controls.Add(actions);
            ServiceButton(actions,"Check Now",async(s,e)=>{
                if(!actions.Enabled)return;
                actions.Enabled=false;status.Text="Checking…";
                try{
                    string result=await Task.Run(()=>TryCheck(true));
                    if(!f.IsDisposed)status.Text=result;
                }finally{if(!f.IsDisposed)actions.Enabled=true;}
            }).Dock=DockStyle.Fill;
            ServiceButton(actions,"Install Update",(s,e)=>{
                if(!Regular(Receipt)){status.Text="No verified update ready. Select Check Now.";return;}
                if(OfferUpdate(true)){UpdateStarted=true;f.Close();}
            }).Dock=DockStyle.Fill;
            if(owner==null)Application.Run(f);
            else{f.ShowDialog(owner);if(UpdateStarted&&!owner.IsDisposed)owner.Close();}
        }
    }
    // Load only the embedded SDK files. No device credentials enter the WebView.
    static void Board(Form owner){
        using(var f=ServiceForm("Community Hub",1120,700)){
            f.MinimumSize=new Size(650,420);
            var tools=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(6)};
            ServiceButton(tools,HubName==""?"Account":"Account  /  "+HubName,(s,e)=>AccountDialog(f,false));
            ServiceButton(tools,"Updates",(s,e)=>UpdateDialog(f));
            ServiceButton(tools,"Open in browser",(s,e)=>Process.Start(new ProcessStartInfo(HubSite){UseShellExecute=true}));
            f.Controls.Add(tools);
            f.Shown+=(s,e)=>LoadBoard(f);
            if(owner==null)Application.Run(f);
            else{f.ShowDialog(owner);if(UpdateStarted&&!owner.IsDisposed)owner.Close();}
        }
    }
    static bool sdkLoaded;
    static void LoadBoard(Form f){
        try{
            byte[] binary;
            if(!sdkLoaded)foreach(string name in new[]{"Microsoft.Web.WebView2.Core.dll","Microsoft.Web.WebView2.WinForms.dll"}){
                using(var stream=Resource(name))using(var dst=new MemoryStream()){stream.CopyTo(dst);binary=dst.ToArray();}
                var assembly=Assembly.Load(binary);
                AppDomain.CurrentDomain.AssemblyResolve+=(s,e)=>e.Name==assembly.FullName?assembly:null;
            }
            sdkLoaded=true;LoadWeb(f);
        }catch(Exception){Fallback(f);}
    }
    static void Fallback(Form f){
        if(!f.IsDisposed){
            var message=new Label{Dock=DockStyle.Fill,TextAlign=ContentAlignment.MiddleCenter,
                Text="Install the Microsoft Edge WebView2 Runtime or select Open in browser."};
            f.Controls.Add(message);message.BringToFront();
        }
    }
    static bool loaderSet;
    static async void LoadWeb(Form f){
        try{
            string folder=Path.Combine(Root,"WebView2-"+Installed);
            Directory.CreateDirectory(folder);
            string loader=Path.Combine(folder,"WebView2Loader.dll");
            if(!File.Exists(loader))CopyResource("WebView2Loader.dll",loader);
            if(!Regular(loader))throw new IOException();
            var view=new WebView2{Dock=DockStyle.Fill,DefaultBackgroundColor=Ink};
            f.Controls.Add(view);view.BringToFront();
            using(var held=File.OpenRead(loader)){
                if(Hash(loader)!="@LOADER_SHA256@")throw new InvalidDataException();
                if(!loaderSet){CoreWebView2Environment.SetLoaderDllFolderPath(folder);loaderSet=true;}
                var env=await CoreWebView2Environment.CreateAsync(null,Path.Combine(Root,"BoardCache"),null);
                if(f.IsDisposed)return;
                await view.EnsureCoreWebView2Async(env);
            }
            var core=view.CoreWebView2;
            core.Settings.AreHostObjectsAllowed=false;core.Settings.IsWebMessageEnabled=false;
            core.NewWindowRequested+=(s,e)=>e.Handled=true;
            core.NavigationStarting+=(s,e)=>e.Cancel=!e.Uri.StartsWith(HubSite+"/",StringComparison.Ordinal);
            core.DownloadStarting+=(s,e)=>e.Cancel=true;
            core.Navigate(HubSite+"/hub");
        }catch(Exception){Fallback(f);}
    }
}
