using System;
using System.IO;
using System.Text;
using System.Text.RegularExpressions;
using System.Reflection;
using System.Security.Cryptography;
using System.Net;
using System.Threading;
using System.Windows.Forms;
using System.Diagnostics;
using System.Web.Script.Serialization;
using System.Collections.Generic;
using System.Runtime.InteropServices;

partial class Setup {
    const string Api="https://api.github.com/repos/AirportSource/COD-Zombies-IOS-Recompiled/releases/";
    const string UpdateKey="RUNTMSAAAADKBfhdMYIe6aQcA8xbTfY+R4VombSEz1V1wI4aMfAoZSKHRqTcymXxLBJ5QvhriEBfIpkx+lwTsg8ZOhbWgZq7";
    const string AssetName="COD-Zombies-Recompiled-Windows-x64.exe";
    static readonly Version Installed=Assembly.GetExecutingAssembly().GetName().Version;
    static readonly string Cache=Path.Combine(Root,"updates");
    static readonly string Receipt=Path.Combine(Cache,"latest.txt");
    [ComImport,Guid("73db1241-1e85-4581-8e4f-a81e1d0f8c57"),InterfaceType(ComInterfaceType.InterfaceIsIUnknown)]
    interface Attachment {
        void SetClientTitle([MarshalAs(UnmanagedType.LPWStr)]string title);
        void SetClientGuid(ref Guid guid);
        void SetLocalPath([MarshalAs(UnmanagedType.LPWStr)]string path);
        void SetFileName([MarshalAs(UnmanagedType.LPWStr)]string name);
        void SetSource([MarshalAs(UnmanagedType.LPWStr)]string url);
        void SetReferrer([MarshalAs(UnmanagedType.LPWStr)]string url);
        void CheckPolicy();
        void Prompt(IntPtr parent,int type,out int action);
        void Save();
    }
    static void CheckAttachment(string file,string tag){
        // Both the startup worker and Task.Run use MTA. Create, call and
        // release the Windows attachment object in a single STA instead.
        if(Thread.CurrentThread.GetApartmentState()==ApartmentState.STA){
            SaveAttachment(file,tag);
            return;
        }
        Exception failure=null;
        var thread=new Thread(()=>{
            try{SaveAttachment(file,tag);}
            catch(Exception e){failure=e;}
        }){Name="Windows attachment verification"};
        thread.SetApartmentState(ApartmentState.STA);
        thread.Start();
        thread.Join();
        if(failure!=null)throw new IOException("Windows attachment verification failed.",failure);
    }
    static void SaveAttachment(string file,string tag){
        var attachment=(Attachment)Activator.CreateInstance(Type.GetTypeFromCLSID(new Guid("4125dd96-e03a-4103-8f70-e0597d803b9c")));
        try{
            attachment.SetLocalPath(file);
            attachment.SetSource("https://github.com/AirportSource/COD-Zombies-IOS-Recompiled/releases/download/"+tag+"/"+AssetName);
            attachment.Save();
        }finally{Marshal.FinalReleaseComObject(attachment);}
    }
    static string ProtectPath(string path,string value){
        if(value!=null){
            byte[] data=ProtectedData.Protect(Encoding.Unicode.GetBytes(value),null,DataProtectionScope.CurrentUser);
            Atomic(path,data);
        }
        if(!Regular(path))return "";
        return Encoding.Unicode.GetString(ProtectedData.Unprotect(File.ReadAllBytes(path),null,DataProtectionScope.CurrentUser));
    }
    static void Atomic(string target,byte[] data){
        string temp=target+"."+Guid.NewGuid().ToString("N")+".tmp";
        try{
            using(var f=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None))f.Write(data,0,data.Length);
            if(File.Exists(target))File.Replace(temp,target,null);else File.Move(temp,target);
        }finally{if(File.Exists(temp))File.Delete(temp);}
    }
    static bool ValidRelease(string tag,string hash,string sig){
        if(!Regex.IsMatch(tag,@"\Av(0|[1-9]\d{0,2})(\.(0|[1-9]\d{0,2})){2}\z")||
           !Regex.IsMatch(hash,@"\A[0-9a-f]{64}\z")||new Version(tag.Substring(1)+".0")<=Installed)return false;
        try{
            using(var key=CngKey.Import(Convert.FromBase64String(UpdateKey),CngKeyBlobFormat.EccPublicBlob))
            using(var ec=new ECDsaCng(key)){
                ec.HashAlgorithm=CngAlgorithm.Sha256;
                return ec.VerifyData(Encoding.ASCII.GetBytes("CODZ-Windows-x64/v1/"+tag+"/"+hash),Convert.FromBase64String(sig));
            }
        }catch(CryptographicException){return false;}catch(FormatException){return false;}
    }
    static string[] Cached(){
        if(!Regular(Receipt))return null;
        string[] fields=File.ReadAllLines(Receipt);
        if(fields.Length!=3||!ValidRelease(fields[0],fields[1],fields[2]))return null;
        string file=Path.Combine(Cache,fields[0]+".exe");
        if(!Regular(file)||Hash(file)!=fields[1])return null;
        return fields;
    }
    static bool OfferUpdate(bool manual){
        try{
            var fields=Cached();
            if(fields==null){
                if(manual)MessageBox.Show("No compatible, verified update is ready.");
                return false;
            }
            string file=Path.Combine(Cache,fields[0]+".exe");
            string accepted=Path.Combine(Cache,fields[0]+".accepted");
            if(manual||!File.Exists(accepted)){
                if(MessageBox.Show("Install "+fields[0]+" from GitHub Releases? Close any open game first. Your import and profile will be kept. Windows may ask for confirmation.",
                "Zombies Recompiled",MessageBoxButtons.YesNo,MessageBoxIcon.Information)!=DialogResult.Yes)return false;
            }
            using(var locked=new FileStream(file,FileMode.Open,FileAccess.Read,FileShare.Read)){
                if(Hash(file)!=fields[1])throw new InvalidDataException();
                var start=new ProcessStartInfo(file){UseShellExecute=true,WorkingDirectory=Cache};
                using(var child=Process.Start(start)){
                    if(child==null)return false;
                    Atomic(accepted,new byte[0]);
                    return true;
                }
            }
        }catch(Exception){if(manual)MessageBox.Show("The update could not be opened. Check Windows Security and retry.");return false;}
    }
    static void Fetch(string route,Stream dest,long limit){
        var uri=new Uri(Api+route);
        for(int hop=0;hop<4;hop++){
            if(uri.Scheme!="https"||!uri.IsDefaultPort||uri.UserInfo!=""||
                !(uri.Host=="api.github.com"||uri.Host.EndsWith(".githubusercontent.com",StringComparison.OrdinalIgnoreCase)))
                throw new InvalidDataException();
            var req=(HttpWebRequest)WebRequest.Create(uri);
            req.AllowAutoRedirect=false;req.Timeout=8000;req.ReadWriteTimeout=20000;
            req.UserAgent="ZombiesRecompiled-Windows";req.Accept=route=="latest"?"application/vnd.github+json":"application/octet-stream";
            if(route=="latest")req.CachePolicy=new System.Net.Cache.RequestCachePolicy(System.Net.Cache.RequestCacheLevel.NoCacheNoStore);
            using(var res=(HttpWebResponse)req.GetResponse()){
                if((int)res.StatusCode==302||(int)res.StatusCode==307){uri=new Uri(uri,res.Headers["Location"]);continue;}
                if((int)res.StatusCode!=200||res.ContentLength>limit)throw new InvalidDataException();
                using(var src=res.GetResponseStream()){
                    byte[] buf=new byte[65536];int n;
                    while((n=src.Read(buf,0,buf.Length))>0){if((limit-=n)<0)throw new InvalidDataException();dest.Write(buf,0,n);}
                }
                return;
            }
        }
        throw new InvalidDataException();
    }
    static string CheckUpdate(bool manual){
        Directory.CreateDirectory(Cache);
        using(var mutex=new Mutex(false,@"Local\CODZ.Recompiled.Updates")){
            try{if(!mutex.WaitOne(0))return "An update check is already running.";}catch(AbandonedMutexException){}
            try{
                // Discard the retired updater credential without touching Hub accounts.
                try{
                    string old=Path.Combine(Root,"github-reader.dat");
                    if(Regular(old))File.Delete(old);
                }catch(IOException){}catch(UnauthorizedAccessException){}
                string last=Path.Combine(Cache,"last.txt");
                if(!manual&&Regular(last)&&File.GetLastWriteTimeUtc(last)>DateTime.UtcNow.AddHours(-6))return "Checked recently";
                dynamic release=LatestStable();
                string tag=release["tag_name"];
                if(new Version(tag.Substring(1)+".0")<=Installed){
                    Atomic(last,Encoding.ASCII.GetBytes(tag));return "Up to date";
                }
                string notes=release["body"]??"";
                var m=Regex.Match(notes,@"(?m)^CODZ-Windows-v1 ([A-Za-z0-9+/]{86}==)\r?$");
                foreach(dynamic asset in release["assets"]){
                    if(asset["name"]!=AssetName||asset["state"]!="uploaded")continue;
                    string digest=asset["digest"]??"";
                    if(!m.Success||!digest.StartsWith("sha256:")||!ValidRelease(tag,digest.Substring(7),m.Groups[1].Value))
                        return "Release signature missing or invalid. Update refused.";
                    var cached=Cached();
                    if(cached!=null&&new Version(cached[0].Substring(1))>=new Version(tag.Substring(1)))return cached[0]+" is ready.";
                    long length=Convert.ToInt64(asset["size"]),id=Convert.ToInt64(asset["id"]);
                    if(length<1||length>256*1024*1024||id<=0)throw new InvalidDataException();
                    string temp=Path.Combine(Cache,Guid.NewGuid().ToString("N")+".download.exe");
                    try{
                        using(var dst=new FileStream(temp,FileMode.CreateNew,FileAccess.Write,FileShare.None))
                            Fetch("assets/"+id,dst,length);
                        if(new FileInfo(temp).Length!=length||Hash(temp)!=digest.Substring(7))
                            return "Download incomplete or damaged. Select Check Now to retry.";
                        try{CheckAttachment(temp,tag);}
                        catch(Exception e){
                            return "Windows could not verify the file (0x"+e.GetBaseException().HResult.ToString("X8")+"). Check Windows Security.";
                        }
                        if(!Regular(temp)||Hash(temp)!=digest.Substring(7))
                            return "The file changed or was removed during the Windows check. Update refused.";
                        string path=Path.Combine(Cache,tag+".exe");
                        if(File.Exists(path))File.Replace(temp,path,null);else File.Move(temp,path);
                        Atomic(Receipt,Encoding.ASCII.GetBytes(tag+"\n"+digest.Substring(7)+"\n"+m.Groups[1].Value));
                        Atomic(last,Encoding.ASCII.GetBytes(tag));
                        return tag+" ready. Install now or reopen the launcher.";
                    }finally{if(File.Exists(temp))File.Delete(temp);}
                }
                return "Windows package not available yet.";
            }finally{mutex.ReleaseMutex();}
        }
    }
    static string TryCheck(bool manual){
        try{return CheckUpdate(manual);}
        catch(WebException e){
            var r=e.Response as HttpWebResponse;
            if(r!=null){
                int code=(int)r.StatusCode;bool limited=code==429||r.Headers["X-RateLimit-Remaining"]=="0";
                r.Dispose();
                if(limited)return "GitHub request limit reached. Try again later.";
                return "Release unavailable (HTTP "+code+"). Try again later.";
            }
            return "Cannot reach GitHub. Offline play is available.";
        }catch(UnauthorizedAccessException){return "Windows denied access to the update folder.";}
        catch(InvalidDataException){return "Invalid GitHub release data. Update refused.";}
        catch(IOException e){return "Cannot save the update (0x"+e.HResult.ToString("X8")+"). Check disk space and permissions.";}
        catch(Exception e){return "Update check failed (0x"+e.GetBaseException().HResult.ToString("X8")+"). Current version kept.";}
    }
    static dynamic LatestStable(){
        using(var data=new MemoryStream()){
            Fetch("latest",data,1048576);
            dynamic release=new JavaScriptSerializer().DeserializeObject(Encoding.UTF8.GetString(data.ToArray()));
            string tag=release["tag_name"];
            if(release["prerelease"]||release["draft"]||!Regex.IsMatch(tag,@"\Av[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3}\z"))
                throw new InvalidDataException();
            return release;
        }
    }
    // The player reads the process exit code. Download and installation are
    // independent of this check, so a failed download cannot unlock co-op.
    static int MultiplayerVersionStatus(){
        try{
            string tag=LatestStable()["tag_name"];
            int order=new Version(tag.Substring(1)+".0").CompareTo(Installed);
            return order==0?0:order>0?21:22;
        }catch(Exception){return 22;}
    }
    static void BackgroundCheck(){
        new Thread(()=>{TryCheck(false);}){IsBackground=false,Name="Stable release download"}.Start();
    }
}
