"""Build the updater in an isolated test shell. No network or player profile."""
from pathlib import Path
import os,subprocess as sp,sys,tempfile
repo=Path(__file__).resolve().parents[2]
src=repo/'packaging/windows'
installer=Path(sys.argv[1]).resolve()
text=(src/'Updates.cs').read_text(encoding='utf-8')
assert 'Authorization' not in text and 'github_pat_' not in text
ui=(src/'Community.cs').read_text(encoding='utf-8').split('static void UpdateDialog(')[1].split('static void Board(')[0]
assert ui.count('ServiceButton(')==2 and '"Check Now"' in ui and '"Install Update"' in ui
assert not any(x in ui+text for x in ('Private testing only','Forget access','Save & check','Update not verified.'))
# Inject only the network boundary. Exercise parsing, crypto, caching and Windows Attachment Services.
start=text.index('    static void Fetch(')
end=text.index('    static string CheckUpdate(',start)
stub=r'''
    static string asset;
    static string signature;
    static bool bad;
    static int transfers;
    static string latestTag="v0.3.19";
    static bool unavailable;
    static void Fetch(string route,Stream dest,long limit){
        if(route=="latest"){
            if(unavailable)throw new IOException();
            var fixture=new {tag_name=latestTag,draft=false,prerelease=false,body="Stable\r\n"+signature+"\r\n",
                assets=new[]{ new {name=AssetName,state="uploaded",digest="sha256:"+Hash(asset),size=new FileInfo(asset).Length,id=10} }};
            var raw=Encoding.UTF8.GetBytes(new JavaScriptSerializer().Serialize(fixture));
            dest.Write(raw,0,raw.Length);
        }else{
            if(route!="assets/10")throw new Exception("Unexpected asset");
            transfers++;
            using(var f=File.OpenRead(asset))f.CopyTo(dest);
            if(bad){dest.Seek(0,SeekOrigin.Begin);dest.WriteByte(0);}
        }
    }
'''
harness=r'''
using System;
using System.IO;
using System.Security.Cryptography;
[assembly:System.Reflection.AssemblyVersion("0.3.18.0")]
partial class Setup {
    static readonly string Root=Environment.CurrentDirectory;
    static string Hash(string path){
        using(var sha=SHA256.Create())using(var file=File.OpenRead(path))
            return BitConverter.ToString(sha.ComputeHash(file)).Replace("-","").ToLowerInvariant();
    }
    static bool Regular(string path){return File.Exists(path)&&(File.GetAttributes(path)&FileAttributes.ReparsePoint)==0;}
    [MTAThread] static void Main(string[] args){
        // Production checks use a background worker, not the UI apartment.
        if(System.Threading.Thread.CurrentThread.GetApartmentState()!=System.Threading.ApartmentState.MTA)
            throw new Exception("Expected an MTA worker");
        string old=Path.Combine(Root,"github-reader.dat");
        File.WriteAllText(old,"obsolete");
        string hub=Path.Combine(Root,"community.dat");
        File.WriteAllText(hub,"untouched");
        asset=args[0];signature="missing";
        if(MultiplayerVersionStatus()!=21)throw new Exception("old client allowed");
        latestTag="v0.3.18";
        if(MultiplayerVersionStatus()!=0)throw new Exception("current client blocked");
        unavailable=true;
        if(MultiplayerVersionStatus()!=22)throw new Exception("unverified client allowed");
        unavailable=false;
        latestTag="v0.3.19";
        if(transfers!=0)throw new Exception("startup check downloaded a package");
        if(!CheckUpdate(true).Contains("refused")||transfers!=0)throw new Exception("unsigned");
        if(File.Exists(old)||File.ReadAllText(hub)!="untouched")throw new Exception("legacy cleanup");
        signature=File.ReadAllText("receipt").Trim();
        if(ValidRelease("v0.3.20",Hash(asset),signature.Split(' ')[1]))throw new Exception("version binding");
        if(ValidRelease("v0.3.18",Hash(asset),signature.Split(' ')[1]))throw new Exception("rollback");
        bad=true;
        if(!CheckUpdate(true).Contains("damaged"))throw new Exception("tamper");
        bad=false;
        if(Cached()!=null)throw new Exception("tamper cached");
        Console.WriteLine(CheckUpdate(true));
        if(Cached()==null||transfers!=2)throw new Exception("cache");
        if(!CheckUpdate(true).Contains("ready")||transfers!=2)throw new Exception("redownload");
        File.AppendAllText(Path.Combine(Cache,"v0.3.19.exe"),"changed");
        if(Cached()!=null)throw new Exception("cache tamper");
        Console.WriteLine("Receipt, version binding, tamper rejection and cache reuse passed.");
    }
}
'''
with tempfile.TemporaryDirectory() as d:
    work=Path(d)
    if len(sys.argv)>2:
        (work/'receipt').write_bytes(Path(sys.argv[2]).read_bytes())
    else:
        args=['pwsh.exe','-NoProfile','-File',src/'SignRelease.ps1','-Installer',installer,'-Version','0.3.19']
        (work/'receipt').write_bytes(sp.check_output(args))
    (work/'Updates.cs').write_text(text[:start]+stub+text[end:],encoding='utf-8')
    (work/'Test.cs').write_text(harness,encoding='utf-8')
    sp.run([Path(os.environ['SystemRoot'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe',
        '/nologo','/reference:System.Web.Extensions.dll','/reference:System.Security.dll','/out:Test.exe','Test.cs','Updates.cs'],cwd=d,check=True)
    sp.run([work/'Test.exe',installer],cwd=d,check=True)
