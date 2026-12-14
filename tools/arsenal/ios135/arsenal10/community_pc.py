from base10 import *
pack=pc.parent.parent/'packaging/windows'
code=read(pack/'Community.cs').split('    static void UpdateDialog')[0]
code=code.replace('using Microsoft.Web.WebView2.Core;','using System.Security.Cryptography;').replace('using Microsoft.Web.WebView2.WinForms;','')
updates=read(pack/'Updates.cs')
code+=updates[updates.index('    static string ProtectPath'):updates.index('    static bool ValidRelease')]
code+='''
    static readonly string Root=Path.Combine(Environment.GetFolderPath(Environment.SpecialFolder.LocalApplicationData),"COD-Zombies-Recompiled");
    static bool Regular(string path){
        return File.Exists(path)&&(File.GetAttributes(path)&FileAttributes.ReparsePoint)==0;
    }
    [STAThread] static int Main(string[] args){
        Application.EnableVisualStyles();
        Application.SetCompatibleTextRenderingDefault(false);
        ServicePointManager.SecurityProtocol=SecurityProtocolType.Tls12;
        try{
            if(args.Length<1||args.Length>2)return 2;
            if(args.Length==2){AccountBase(args[1]);HubName=args[1];}
            if(args[0]=="--hub-welcome"&&HubName!=""){AccountDialog(null,true);return 0;}
            if(args[0]!="--hub")return 2;
            using(var f=ServiceForm("Community Hub",500,236)){
                var content=Options(f,HubName==""?"Open Online Profile and confirm your sign-in to manage sharing.":"Online profile    /    "+HubName);
                ServiceButton(content,"Live rooms and leaderboards", (s,e)=>Process.Start(new ProcessStartInfo(HubSite){UseShellExecute=true}));
                if(HubName!="")ServiceButton(content,"My account", (s,e)=>AccountDialog(f,false));
                f.ShowDialog();
            }
            return 0;
        }catch(Exception){MessageBox.Show("Could not open this account. Sign in again from Online Profile.","Community Hub");return 1;}
    }
}
'''
save(x/'Community.cs',code)
sp.run([r'C:\Windows\Microsoft.NET\Framework64\v4.0.30319\csc.exe','/nologo','/target:winexe','/optimize+','/r:System.Security.dll','/r:System.Web.Extensions.dll','/r:Microsoft.CSharp.dll','/out:'+str(dest/'Community.exe'),str(x/'Community.cs')],check=True)
