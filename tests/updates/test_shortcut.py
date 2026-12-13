"""Exercise the Windows setup shortcut in a disposable folder, never on the desktop."""
from pathlib import Path
import os, subprocess as sp, tempfile

src = Path(__file__).resolve().parents[2] / 'packaging/windows/Setup.cs'
text = src.read_text(encoding='utf-8')
shortcut = text[text.index('    static void Shortcut('):text.index('    static bool ActivatePlayer(')]
assert 'Shortcut(Environment.GetFolderPath(Environment.SpecialFolder.DesktopDirectory),false)' in text
harness = r"""
using System;
using System.Diagnostics;
using System.IO;
using System.Reflection;
using System.Windows.Forms;
using System.Security.Cryptography;
[assembly:AssemblyProduct("COD Zombies Recompiled")]
[assembly:AssemblyVersion("0.3.11.0")]
class Test {
    const string AssetName="COD-Zombies-Recompiled-Windows-x64.exe";
    static readonly string Root=Environment.CurrentDirectory;
    static readonly string Target=Path.Combine(Root,"game");
    static string Cache=Path.Combine(Root,"updates");
    static Version Installed=Assembly.GetExecutingAssembly().GetName().Version;
    static bool Regular(string p){return File.Exists(p)&&(File.GetAttributes(p)&FileAttributes.ReparsePoint)==0;}
    static string Hash(string p){using(var sha=SHA256.Create())return BitConverter.ToString(sha.ComputeHash(File.ReadAllBytes(p)));}
    static void Require(bool ok,string message){if(!ok)throw new Exception(message);}
    @METHOD@
    [STAThread] static void Main(){
        string path=Path.Combine(Root,"COD Zombies Recompiled.lnk");
        string stable=Path.Combine(Root,"launcher",AssetName);
        var shell=Activator.CreateInstance(Type.GetTypeFromProgID("WScript.Shell"));
        Func<dynamic> get=()=>((dynamic)shell).CreateShortcut(path);
        Shortcut(Root,false);
        Require(!File.Exists(path),"unexpected shortcut");
        Shortcut(Root,true);
        Require(get().TargetPath==stable && Hash(stable)==Hash(Application.ExecutablePath),"first install");
        var link=get();
        link.TargetPath=Path.Combine(Root,"old",AssetName);
        link.Arguments="--setup";link.Save();
        Shortcut(Root,false);
        Require(get().Arguments=="--setup"&&get().TargetPath!=stable,"custom shortcut changed");
        link.Arguments="";link.Save();
        Shortcut(Root,false);
        Require(get().TargetPath==stable,"broken link left behind");
        Cache=Path.GetDirectoryName(Application.ExecutablePath);
        Installed=new Version("0.3.10.0");
        Shortcut(Root,false);
        Require(get().TargetPath==stable,"downgrade");
        Installed=new Version("0.3.12.0");
        Shortcut(Root,false);
        Require(get().TargetPath==Application.ExecutablePath,"cache upgrade");
        Require(get().WorkingDirectory==Cache,"working directory");
        Console.WriteLine("Shortcut opt-in, repair, custom link, downgrade and upgrade tests passed.");
    }
}
"""
with tempfile.TemporaryDirectory() as d:
    work = Path(d)
    (work/'Test.cs').write_text(harness.replace('@METHOD@', shortcut), encoding='utf-8')
    csc = Path(os.environ['SystemRoot'])/'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
    sp.run([csc,'/nologo','/out:Test.exe','Test.cs'],cwd=d,check=True)
    sp.run([work/'Test.exe'],cwd=d,check=True)
