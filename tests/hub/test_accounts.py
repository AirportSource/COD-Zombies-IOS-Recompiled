"""Exercise the production Windows account store against a disposable loopback Hub."""
from pathlib import Path
import os, subprocess as sp, tempfile, socket, time, urllib.request
repo=Path(__file__).resolve().parents[2]
compiler=Path(os.environ['SystemRoot'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
community=(repo/'packaging/windows/Community.cs').read_text(encoding='utf8')
updates=(repo/'packaging/windows/Updates.cs').read_text(encoding='utf8')
source=community[:community.index('    static readonly Color Ink=')]
source='\n'.join(line for line in source.splitlines() if 'Microsoft.Web.WebView2' not in line)
source+='\n'+community[community.index('    static dynamic HubRequest'):community.index('    static void AccountDialog')]
for sign in ('static string ProtectPath','static void Atomic'):
    pos=updates.index(sign)
    source+='\n'+updates[pos:updates.index('\n    }',pos)+6]
source+=r'''
    static readonly string Root=Environment.CurrentDirectory;
    static bool Regular(string path){return File.Exists(path);}
    static void Check(bool ok){if(!ok)throw new Exception("account test failed");}
    static void Main(){
        string one="FirstAccount",two="SecondAccount";
        dynamic data=HubRequest("enroll",new {name=one,consent=true,platform="windows",listed=true},null);
        string token=(string)data["token"];
        ProtectPath(Path.Combine(Root,"community.dat"),HubSite+"\n"+token);
        File.WriteAllText(Path.Combine(Root,"community-guests.opt"),"enabled");
        Check(!MigrateAccount(two)&&AccountKey(two)==null);
        Check(MigrateAccount(one)&&AccountKey(one)==token);
        Check(Regular(AccountBase(one)+".guests")&&!Regular(AccountBase(one)+".solo"));
        SaveAccount(one,token,true,true,true);
        Check(Regular(AccountBase(one)+".achievements")&&!Regular(AccountBase(two)+".achievements"));
        Check(Regular(AccountBase(one)+".solo")&&!Regular(AccountBase(two)+".solo"));
        SaveAccount(one,token,true,false);
        Check(!Regular(AccountBase(one)+".achievements"));
        Check(!Regular(AccountBase(one)+".solo")&&Regular(AccountBase(one)+".guests"));
        Check(!Regular(Path.Combine(Root,"community.dat")));
        dynamic alt=HubRequest("enroll",new {name=two,consent=true,platform="windows",listed=false},null);
        SaveAccount(two,(string)alt["token"],false);
        Check(!Regular(AccountBase(two)+".guests")&&AccountKey(one)!=AccountKey(two));
        Check(AccountKey(one.ToLowerInvariant())==null);
        dynamic transfer=HubRequest("transfer",new {format=2},AccountKey(one));
        Check(TransferProof("not-a-code")==null&&TransferProof(new string('A',43))==null);
        Check(TransferProof("HUB-0000-0000-0000-0000-0000-0000")==null);
        string proof=TransferProof((string)transfer["code"]);
        Check(proof!=null);
        dynamic mobile=HubRequest("enroll",new {name=one,proof,platform="arm32",consent=true},null);
        Check((string)mobile["name"]==one&&(string)mobile["token"]!=token);
        Check((string)HubRequest("me",new {},AccountKey(two))["name"]==two);
        Check((string)HubRequest("me",new {},AccountKey(one))["name"]==one);
        File.Copy(AccountBase(two)+".dat",AccountBase(one)+".dat",true);
        Check(AccountKey(one)==null);
        Console.WriteLine("PASS Windows DPAPI isolation, exact legacy migration, guest preferences, code transfer and mismatched files");
    }
}
'''
with tempfile.TemporaryDirectory() as tmp:
    with socket.socket() as s:
        s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    url='http://127.0.0.1:'+str(port)
    test=Path(tmp)/'check.cs'
    test.write_text('using System.Security.Cryptography;\n'+source.replace('https://codzrecompiled.win',url),encoding='utf8')
    sp.run([compiler,'/nologo','/r:System.Web.Extensions.dll','/r:System.Security.dll',test],cwd=tmp,check=True)
    env={k:v for k,v in os.environ.items() if not k.startswith('HUB_')}
    proc=sp.Popen(['node','server.mjs'],cwd=repo/'browser',env=dict(env,HUB_MODE='local',HUB_LOCAL_DIR='memory://',PORT=str(port)),stdout=sp.DEVNULL)
    try:
        for _ in range(100):
            try:
                with urllib.request.urlopen(url+'/healthz',timeout=1) as r:
                    if r.status==200:break
            except OSError:time.sleep(.15)
        else:raise RuntimeError("test server unavailable")
        sp.run([test.with_suffix('.exe')],cwd=tmp,timeout=35,check=True)
    finally:
        proc.terminate()
        proc.wait(timeout=10)
