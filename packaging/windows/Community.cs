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
    static string HubHash(string value){
        using(var sha=System.Security.Cryptography.SHA256.Create())
            return BitConverter.ToString(sha.ComputeHash(Encoding.ASCII.GetBytes(value))).Replace("-","").ToLowerInvariant();
    }
    static string TransferProof(string raw){
        string code=raw.Trim().ToUpperInvariant();
        if(!Regex.IsMatch(code,@"\AHUB-(?:[A-F0-9]{4}-){5}[A-F0-9]{4}\z"))return null;
        string hex=code.Substring(4).Replace("-","");
        string payload=hex.Substring(0,20);
        if(HubHash("CODZ/check/2/"+payload).Substring(0,4)!=hex.Substring(20).ToLowerInvariant())return null;
        return HubHash("CODZ/proof/2/"+payload);
    }
    // Called after the launcher has obtained consent, verified the exact new
    // Online alias and persisted its save. Only the alias crosses processes.
    static void RegisterPublicProfile(string name){
        string path=AccountBase(name);
        using(var gate=new System.Threading.Mutex(false,@"Local\CODZ.Hub."+name)){
            try{if(!gate.WaitOne(0))return;}catch(System.Threading.AbandonedMutexException){}
            try{
                if(Regular(path+".dat")||Regular(path+".skip")||MigrateAccount(name))return;
                dynamic data=HubRequest("enroll",new {name,platform="windows",consent=true,listed=true},null);
                if((string)data["name"]!=name||!(bool)data["listed"])throw new InvalidDataException();
                SaveAccount(name,(string)data["token"],true,true);
            }catch(Exception){
                MessageBox.Show("Online account saved. Hub setup did not finish. Open Community Hub > My account to retry or use a transfer code for an existing profile.","Community Hub");
            }finally{gate.ReleaseMutex();}
        }
    }
    static void AccountDialog(Form owner,bool automatic){
        string name=HubName;
        if(name==""){
            MessageBox.Show("Sign in to Online in the game, then open Community Hub and select My account.","Hub account");return;
        }
        string path=AccountBase(name);
        using(var gate=new System.Threading.Mutex(false,@"Local\CODZ.Hub."+name)){
        try{if(!gate.WaitOne(0))return;}catch(System.Threading.AbandonedMutexException){}
        try{
        if(automatic&&(Regular(path+".dat")||Regular(path+".skip")))return;
        try{if(MigrateAccount(name)&&automatic)return;}catch(WebException){/* Offer a retry without replacing the legacy link. */}
        string key=AccountKey(name);
        bool linked=key!=null;
        using(var f=ServiceForm("Hub account   /   "+name,558,linked?590:526)){
            var box=Options(f,"Online profile   /   "+name+"\n\n"+
                (linked?"This Online account has its own Hub history. You can also use it on another device.":
                "Agree to publish your name, rooms, match history and scores on codzrecompiled.win. Transfer codes keep the existing profile visibility. Your game password stays out of the Hub."));
            var guests=new CheckBox{Text="Share my results as a public co-op guest",AutoSize=true,Checked=Regular(path+".guests")};
            var status=new Label{AutoSize=true,MaximumSize=new Size(490,0),Margin=new Padding(4,10,4,8)};
            var listed=new CheckBox{Text="Show my profile and scores in public leaderboards",AutoSize=true};
            var solo=new CheckBox{Text="Share live solo games and scores with the Hub",AutoSize=true,Checked=linked&&Regular(path+".solo")};
            if(linked)box.Controls.Add(listed);
            else {listed.Checked=true;guests.Checked=true;solo.Checked=true;}
            box.Controls.Add(guests);box.Controls.Add(solo);
            var action=new FlowLayoutPanel{AutoSize=true,MaximumSize=new Size(500,0)};
            if(!linked){
                box.Controls.Add(new Label{AutoSize=true,Text="HUB- code only. Leave blank to register. Never enter a password.",Margin=new Padding(3,12,3,4)});
                var code=Secret(box);code.MaxLength=64;
                code.TextChanged+=(s,e)=>{listed.Enabled=code.Text.Trim()=="";status.Text=listed.Enabled?"":"Your existing profile visibility will be preserved.";};
                box.Controls.Add(action);
                ServiceButton(action,"Agree and connect",async (s,e)=>{
                    bool share=guests.Checked,expose=listed.Checked,single=solo.Checked,create=code.Text.Length==0;
                    string proof=create?null:TransferProof(code.Text);
                    code.Clear();
                    if(!create&&proof==null){
                        status.Text="Invalid HUB- code. Nothing was sent. Generate a new code with v0.3.10 or later.";return;
                    }
                    action.Enabled=false;status.Text="Connecting...";
                    try{
                        string token=await Task.Run(()=>{
                            object body;
                            if(create)body=new {name,platform="windows",consent=true,listed=expose};
                            else body=new {name,platform="windows",consent=true,proof};
                            dynamic data=HubRequest("enroll",body,null);
                            if((string)data["name"]!=name)throw new InvalidDataException();
                            return (string)data["token"];
                        });
                        SaveAccount(name,token,share,single);
                        if(!f.IsDisposed){code.Clear();MessageBox.Show(f,"Connected as "+name+". Sharing starts automatically for public co-op.","Community Hub");f.Close();}
                    }catch(Exception ex){
                        var err=ex as WebException;
                        var res=err==null?null:err.Response as HttpWebResponse;
                        if(!f.IsDisposed){action.Enabled=true;status.Text=res!=null&&res.StatusCode==HttpStatusCode.Conflict?
                            "This name already exists. Generate a transfer code on the linked device. If unavailable, contact the Hub operator.":
                            "Could not connect. Check your code, account and Internet connection.";}
                    }
                });
                ServiceButton(action,"Keep this account offline",(s,e)=>{Atomic(path+".skip",new byte[]{1});f.Close();});
            }else{
                var awards=new CheckBox{Text="Import and sync achievements from this save",Enabled=false,AutoSize=true};
                box.Controls.Add(awards);
                box.Controls.Add(new Label{AutoSize=true,MaximumSize=new Size(490,0),ForeColor=Color.Silver,
                    Text="Only enable this if the local save belongs to "+name+". A shared save may include other players’ unlocks. Listed profiles show them publicly. Turn off and save to remove this device’s contribution."});
                box.Controls.Add(action);action.Enabled=listed.Enabled=false;
                f.Shown+=async(s,e)=>{
                    try{
                        dynamic info=await Task.Run(()=>HubRequest("me",new {},key));
                        if(f.IsDisposed)return;
                        if((string)info["name"]!=name)throw new InvalidDataException();
                        awards.Enabled=info.ContainsKey("achievements");
                        awards.Checked=awards.Enabled&&(bool)info["achievements"];
                        listed.Checked=(bool)info["listed"];listed.Enabled=action.Enabled=true;
                    }catch{if(!f.IsDisposed)status.Text="Could not check the account. Reopen after connecting to Online.";}
                };
                ServiceButton(action,"Save settings",async (s,e)=>{
                    bool share=guests.Checked,expose=listed.Checked,single=solo.Checked,track=awards.Checked;
                    action.Enabled=false;
                    object options=awards.Enabled?(object)new {listed=expose,achievements=track}:new {listed=expose};
                    try{await Task.Run(()=>HubRequest("profile",options,key));
                        SaveAccount(name,key,share,single,track);if(!f.IsDisposed)status.Text="Settings saved for "+name+".";}
                    catch{if(!f.IsDisposed)status.Text="Could not save settings.";}
                    finally{if(!f.IsDisposed)action.Enabled=true;}
                });
                ServiceButton(action,"Transfer code",async(s,e)=>{
                    action.Enabled=false;
                    try{dynamic info=await Task.Run(()=>HubRequest("transfer",new {format=2},key));
                        if(!f.IsDisposed){
                            string value=(string)info["code"];
                            if(TransferProof(value)==null)throw new InvalidDataException();
                            status.Text="Private code for "+name+" only. Expires in 10 minutes.\n"+value;
                            var clear=new System.Windows.Forms.Timer{Interval=600000};
                            clear.Tick+=(a,b)=>{clear.Dispose();if(!f.IsDisposed&&status.Text.EndsWith(value))status.Text="Code expired.";};
                            f.FormClosed+=(a,b)=>clear.Dispose();clear.Start();
                        }}
                    catch{if(!f.IsDisposed)status.Text="Could not generate a transfer code.";}
                    finally{if(!f.IsDisposed)action.Enabled=true;}
                });
                ServiceButton(action,"Sign out others",async(s,e)=>{
                    if(MessageBox.Show(f,"Sign out other installations for "+name+" and cancel pending transfer codes? This PC will stay linked.","Hub security",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
                    action.Enabled=false;
                    try{
                        dynamic data=await Task.Run(()=>HubRequest("unlink-others",new {confirm=true},key));
                        if(!f.IsDisposed)status.Text="Other sessions revoked: "+(int)data["revoked"]+". Outstanding codes cancelled.";
                    }catch{if(!f.IsDisposed)status.Text="Could not revoke sessions. Check your connection.";}
                    finally{if(!f.IsDisposed)action.Enabled=true;}
                });
                ServiceButton(action,"Unlink here",async(s,e)=>{
                    if(MessageBox.Show(f,"Keep your history but stop sharing on this PC for "+name+"?","Unlink",MessageBoxButtons.YesNo)!=DialogResult.Yes)return;
                    action.Enabled=false;
                    try{await Task.Run(()=>HubRequest("unlink",new {},key));
                        Atomic(path+".skip",new byte[]{1});File.Delete(path+".dat");File.Delete(path+".guests");File.Delete(path+".solo");File.Delete(path+".achievements");if(!f.IsDisposed)f.Close();}
                    catch{if(!f.IsDisposed){action.Enabled=true;status.Text="Could not unlink. Check your connection.";}}
                });
            }
            box.Controls.Add(status);
            f.ShowDialog(owner);
        }
        }finally{gate.ReleaseMutex();}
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
            ServiceButton(tools,HubName==""?"My account":"Account  /  "+HubName,(s,e)=>AccountDialog(f,false));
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
