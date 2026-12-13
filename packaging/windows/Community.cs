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
    static readonly string Pairing=Path.Combine(Root,"community.dat");
    static readonly string GuestOpt=Path.Combine(Root,"community-guests.opt");
    static void SetGuestOpt(bool enabled){
        if(enabled)File.WriteAllText(GuestOpt,"public-coop");
        else File.Delete(GuestOpt);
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
    static void DeviceDialog(Form owner){
        using(var f=ServiceForm("Device link",570,380)){
            bool linked=Regular(Pairing);
            var box=Options(f,(linked?"Your device is linked. ":"Enter a one-time Hub code, never your game password. ")+
                "Public hosts share the map, round and their own match stats. Private and solo games stay off the Hub.");
            TextBox code=Secret(box);code.Visible=!linked;
            var listed=new CheckBox{Text="Make my Hub name and history public",AutoSize=true,Visible=!linked};
            box.Controls.Add(listed);
            var guests=new CheckBox{Text="Share my results when I join a public co-op game",AutoSize=true,Checked=linked&&Regular(GuestOpt)};
            box.Controls.Add(guests);
            var status=new Label{AutoSize=true,MaximumSize=new Size(490,0),Text="Changes apply when you next launch the game."};box.Controls.Add(status);
            if(linked)guests.CheckedChanged+=(s,e)=>{
                try{SetGuestOpt(guests.Checked);status.Text="Sharing settings saved. Restart the game to apply changes.";}
                catch{status.Text="Could not save your sharing settings.";guests.Enabled=false;}
            };
            ServiceButton(box,linked?"Unlink device":"Link device",async (s,e)=>{
                string value=code.Text.Trim();code.Clear();bool expose=listed.Checked,share=guests.Checked;
                if(!linked&&!Regex.IsMatch(value,@"\A[\w-]{43}\z")){status.Text="Invalid code.";return;}
                guests.Enabled=false;
                ((Button)s).Enabled=false;status.Text="Connecting…";
                try{
                    string result=await Task.Run(()=>{
                        if(linked){
                            bool confirmed=false;
                            try{
                                var parts=ProtectPath(Pairing,null).Split('\n');
                                if(parts.Length==2&&parts[0]==HubSite){
                                    HubRequest("unlink",new {},parts[1]);confirmed=true;
                                }
                            }catch(Exception){}
                            File.Delete(Pairing);
                            SetGuestOpt(false);
                            return confirmed?"Unlinked.":"Local link removed. Ask the Hub operator to revoke the device.";
                        }
                        dynamic data=HubRequest("link",new {code=value,platform="windows",listed=expose},null);
                        string key=data["token"];
                        if(!Regex.IsMatch(key,@"\A[A-Za-z0-9_-]{43}\z"))throw new InvalidDataException();
                        ProtectPath(Pairing,HubSite+"\n"+key);
                        SetGuestOpt(share);
                        return "Linked to "+(string)data["name"]+". Restart the game to begin reporting.";
                    });
                    if(!f.IsDisposed)status.Text=result;
                }catch(Exception){if(!f.IsDisposed){status.Text="Link failed. Check your code and connection.";guests.Enabled=true;((Button)s).Enabled=true;}}
            });
            f.ShowDialog(owner);
        }
    }
    static void UpdateDialog(Form owner){
        using(var f=ServiceForm("Updates",590,385)){
            var box=Options(f,"Windows "+Installed.ToString(3)+"  /  Stable releases\nChecks automatically on launch every six hours. Verified downloads are offered when you next start the launcher.");
            var status=new Label{AutoSize=true,MaximumSize=new Size(510,0),Text="Ready to check"};box.Controls.Add(status);
            var actions=new FlowLayoutPanel{AutoSize=true};box.Controls.Add(actions);
            Action<string> check=async replacement=>{
                if(!box.Enabled)return;
                box.Enabled=false;status.Text="Checking GitHub Releases…";
                try{
                    var result=await Task.Run(()=>{
                        if(replacement==""){if(Regular(Reader))File.Delete(Reader);}
                        else if(replacement!=null)ProtectPath(Reader,replacement);
                        return TryCheck(true);
                    });
                    if(!f.IsDisposed)status.Text=result;
                }catch(Exception){if(!f.IsDisposed)status.Text="Could not save your access settings.";}
                finally{if(!f.IsDisposed)box.Enabled=true;}
            };
            ServiceButton(actions,"Check now",(s,e)=>check(null));
            ServiceButton(actions,"Install update",(s,e)=>{
                if(!Regular(Receipt)){status.Text="No verified download yet.";return;}
                if(OfferUpdate(true))f.Close();
            });
            box.Controls.Add(new Label{Text="Private testing only · Optional GitHub fine-grained token with Contents read-only for this repository. Leave blank for public releases.",
                MaximumSize=new Size(510,0),AutoSize=true,Margin=new Padding(3,15,3,3)});
            var input=Secret(box);
            var controls=new FlowLayoutPanel{AutoSize=true};box.Controls.Add(controls);
            ServiceButton(controls,"Save and check",(s,e)=>{
                string value=input.Text.Trim();input.Clear();
                if(!Regex.IsMatch(value,@"\Agithub_pat_[A-Za-z0-9_]{20,250}\z")){status.Text="Use a fine-grained GitHub token.";return;}
                check(value);
            });
            ServiceButton(controls,"Forget access",(s,e)=>{input.Clear();check("");});
            if(owner==null)Application.Run(f);else f.ShowDialog(owner);
        }
    }
    // Load only the embedded SDK files. No device credentials enter the WebView.
    static void Board(Form owner){
        using(var f=ServiceForm("Community Hub",1120,700)){
            f.MinimumSize=new Size(650,420);
            var tools=new FlowLayoutPanel{Dock=DockStyle.Top,AutoSize=true,Padding=new Padding(6)};
            ServiceButton(tools,"Device link",(s,e)=>DeviceDialog(f));
            ServiceButton(tools,"Updates",(s,e)=>UpdateDialog(f));
            ServiceButton(tools,"Open in browser",(s,e)=>Process.Start(new ProcessStartInfo(HubSite){UseShellExecute=true}));
            f.Controls.Add(tools);
            f.Shown+=(s,e)=>LoadBoard(f);
            if(owner==null)Application.Run(f);else f.ShowDialog(owner);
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
            core.Navigate(HubSite+"/");
        }catch(Exception){Fallback(f);}
    }
}
