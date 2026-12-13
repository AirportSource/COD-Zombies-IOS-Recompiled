package org.codex.codz.nativearm32;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import android.provider.Settings;
import android.security.keystore.*;
import android.util.Base64;
import android.widget.*;
import java.io.*;
import java.net.*;
import java.nio.charset.StandardCharsets;
import java.security.*;
import java.util.*;
import java.util.concurrent.*;
import javax.crypto.*;
import javax.crypto.spec.GCMParameterSpec;
import javax.net.ssl.HttpsURLConnection;
import org.json.*;

/** One channel per package, with no shared GitHub credentials. */
public final class ReleaseUpdates extends BroadcastReceiver {
    static final String API="https://api.github.com/repos/AirportSource/COD-Zombies-IOS-Recompiled/releases/";
    static final String KEY="codz.update-reader";
    static final ExecutorService queue=Executors.newSingleThreadExecutor();
    static final int MAX=64*1024*1024;
    private static volatile String status="Check for stable releases";
    private static volatile boolean ready;
    private static SharedPreferences prefs(Context c){return c.getSharedPreferences("release-updates",0);}
    private static File file(Context c){return new File(c.getCacheDir(),"update.apk");}
    private static String reader(Context c,String replacement)throws Exception{
        if(replacement!=null&&replacement.isEmpty()){prefs(c).edit().remove("reader").commit();return "";}
        String value=prefs(c).getString("reader","");
        if(value.isEmpty()&&replacement==null)return "";
        KeyStore ks=KeyStore.getInstance("AndroidKeyStore");ks.load(null);
        if(!ks.containsAlias(KEY)){
            KeyGenerator gen=KeyGenerator.getInstance("AES","AndroidKeyStore");
            gen.init(new KeyGenParameterSpec.Builder(KEY,KeyProperties.PURPOSE_ENCRYPT|KeyProperties.PURPOSE_DECRYPT)
                .setBlockModes("GCM").setEncryptionPaddings("NoPadding").build());gen.generateKey();
        }
        Key key=ks.getKey(KEY,null);
        Cipher cipher=Cipher.getInstance("AES/GCM/NoPadding");
        if(replacement!=null){
            if(!replacement.matches("github_pat_[A-Za-z0-9_]{20,250}"))throw new IOException();
            cipher.init(Cipher.ENCRYPT_MODE,key);
            String data=Base64.encodeToString(cipher.getIV(),2)+"."+Base64.encodeToString(cipher.doFinal(replacement.getBytes("UTF-8")),2);
            if(!prefs(c).edit().putString("reader",data).commit())throw new IOException();
            return replacement;
        }
        String[] parts=value.split("\\.");
        cipher.init(Cipher.DECRYPT_MODE,key,new GCMParameterSpec(128,Base64.decode(parts[0],2)));
        return new String(cipher.doFinal(Base64.decode(parts[1],2)),"UTF-8");
    }
    private static class Access extends IOException {
        final int code;
        final boolean limited;
        Access(int code,boolean limited){this.code=code;this.limited=limited;}
    }
    private static void fetch(String route,String token,OutputStream out,int limit)throws IOException{
        URL url=new URL(API+route);
        for(int hop=0;hop<4;hop++){
            String h=url.getHost().toLowerCase(Locale.ROOT);
            if(!"https".equals(url.getProtocol())||url.getUserInfo()!=null||url.getPort()!=-1||
                !(h.equals("api.github.com")||h.endsWith(".githubusercontent.com")))throw new IOException();
            HttpsURLConnection http=(HttpsURLConnection)url.openConnection();
            try{
                http.setInstanceFollowRedirects(false);http.setConnectTimeout(6000);http.setReadTimeout(18000);
                http.setRequestProperty("User-Agent","ZombiesRecompiled-Android");
                http.setRequestProperty("Accept",route.equals("latest")?"application/vnd.github+json":"application/octet-stream");
                if(hop==0&&!token.isEmpty())http.setRequestProperty("Authorization","Bearer "+token);
                int code=http.getResponseCode();
                if(code==302||code==307){url=new URL(url,http.getHeaderField("Location"));continue;}
                if(code==401||code==403||code==404||code==429)
                    throw new Access(code,code==429||"0".equals(http.getHeaderField("X-RateLimit-Remaining")));
                if(code!=200||http.getContentLengthLong()>limit)throw new IOException();
                try(InputStream in=http.getInputStream()){
                    byte[] buf=new byte[32768];int n;
                    while((n=in.read(buf))!=-1){if((limit-=n)<0)throw new IOException();out.write(buf,0,n);}
                }
                return;
            }finally{http.disconnect();}
        }
        throw new IOException();
    }
    static int version(String s){
        if(!s.matches("(0|[1-9][0-9]{0,2})(\\.(0|[1-9][0-9]{0,2})){2}"))throw new IllegalArgumentException();
        int n=0;for(String part:s.split("\\."))n=n*1000+Integer.parseInt(part);return n;
    }
    static boolean validate(Context c,File f,String expected,String digest,long size)throws Exception{
        if(!f.isFile()||size<=0||size>MAX||f.length()!=size||!digest.matches("sha256:[a-f0-9]{64}"))return false;
        MessageDigest sha=MessageDigest.getInstance("SHA-256");
        try(FileInputStream in=new FileInputStream(f)){
            byte[] buf=new byte[32768];int n;while((n=in.read(buf))!=-1)sha.update(buf,0,n);
        }
        if(!digest.equals(String.format(Locale.ROOT,"sha256:%064x",new java.math.BigInteger(1,sha.digest()))))return false;
        PackageManager pm=c.getPackageManager();
        PackageInfo local=pm.getPackageInfo(c.getPackageName(),PackageManager.GET_SIGNATURES);
        PackageInfo next=pm.getPackageArchiveInfo(f.getPath(),PackageManager.GET_SIGNATURES);
        return next!=null&&local.packageName.equals(next.packageName)&&expected.equals(next.versionName)&&
            version(expected)>version(local.versionName)&&next.versionCode>local.versionCode&&
            local.signatures!=null&&local.signatures.length>0&&Arrays.equals(local.signatures,next.signatures);
    }
    private static boolean cached(Context c)throws Exception{
        SharedPreferences p=prefs(c);
        return validate(c,file(c),p.getString("tag",""),p.getString("digest",""),p.getLong("size",0));
    }
    private static void check(Context c,boolean manual,String replacement)throws Exception{
        SharedPreferences p=prefs(c);
        ready=cached(c);
        if(ready)status="Ready to install "+p.getString("tag","");
        else status="No pending update";
        long now=System.currentTimeMillis(),last=p.getLong("last",0);
        if(!manual&&now>=last&&now-last<6*3600000L)return;
        // Keep explicit Save/Forget actions. A public check should not require
        // a working private token or even access to the Android Keystore.
        if(replacement!=null)reader(c,replacement);
        String token="";
        ByteArrayOutputStream data=new ByteArrayOutputStream();
        try{fetch("latest","",data,1048576);}
        catch(Access e){
            if(e.code==429||!p.contains("reader"))throw e;
            token=reader(c,null);
            if(token.isEmpty())throw e;
            data.reset();
            fetch("latest",token,data,1048576);
        }
        JSONObject release=new JSONObject(data.toString("UTF-8"));
        String tag=release.getString("tag_name");
        if(!tag.startsWith("v")||release.getBoolean("draft")||release.getBoolean("prerelease"))throw new IOException();
        String ver=tag.substring(1);
        String current=c.getPackageManager().getPackageInfo(c.getPackageName(),0).versionName;
        if(version(ver)<=version(current)){
            if(!ready){status="Up to date";file(c).delete();}
            p.edit().putLong("last",now).apply();return;
        }
        String abi=c.getPackageName().endsWith(".arm64")?"ARM64":"ARM32";
        String name="COD-Zombies-Recompiled-Android-"+abi+".apk";
        JSONArray assets=release.getJSONArray("assets");
        for(int i=0;i<assets.length();i++){
            JSONObject a=assets.getJSONObject(i);
            if(!name.equals(a.getString("name"))||!"uploaded".equals(a.getString("state")))continue;
            String hash=a.getString("digest");long len=a.getLong("size"),id=a.getLong("id");
            if(len<1||len>MAX||id<1)throw new IOException();
            if(ready&&version(ver)<=version(p.getString("tag",""))){p.edit().putLong("last",now).apply();return;}
            status="Downloading "+tag+"…";
            File tmp=new File(c.getCacheDir(),"update.tmp.apk");
            try{
                try(FileOutputStream dst=new FileOutputStream(tmp)){fetch("assets/"+id,token,dst,(int)len);}
                if(!validate(c,tmp,ver,hash,len)||!tmp.renameTo(file(c)))throw new SecurityException();
                p.edit().putString("digest",hash).putString("tag",ver).putLong("size",len).putLong("last",now).commit();
                ready=true;status="Ready to install "+tag;return;
            }finally{tmp.delete();}
        }
        status="No compatible APK in "+tag;
    }
    static void start(Activity a){run(a,false,null,null);}
    private static void run(Activity a,boolean manual,String token,TextView output){
        Context c=a.getApplicationContext();
        queue.execute(()->{
            try{check(c,manual,token);}
            catch(Access e){
                if(ready)status="A verified update is ready.";
                else if(e.limited)status="GitHub request limit reached. Try again later.";
                else if(e.code==401)status="GitHub rejected saved access. Use Forget access for public releases.";
                else status="GitHub could not provide this release (HTTP "+e.code+"). Check access or retry later.";
            }
            catch(SecurityException e){status="Update rejected. The package could not be verified.";}
            catch(Exception e){status="Check failed. You can still play offline.";}
            a.runOnUiThread(()->{
                if(a.isFinishing()||a.isDestroyed())return;
                if(output!=null)output.setText(status);
                if(ready&&!manual)Toast.makeText(a,status+" · Open Updates",Toast.LENGTH_LONG).show();
            });
        });
    }
    static void show(Activity a){
        LinearLayout form=new LinearLayout(a);form.setOrientation(LinearLayout.VERTICAL);
        ScrollView scroll=new ScrollView(a);scroll.addView(form);
        String installed="";
        try{installed=a.getPackageManager().getPackageInfo(a.getPackageName(),0).versionName;}catch(Exception ignored){}
        CommunityPanel.label(a,form,"Android "+installed+"    /    Stable releases · Checked on launch every 6 hours. Android confirms installation.");
        TextView state=CommunityPanel.label(a,form,status);
        LinearLayout actions=new LinearLayout(a);form.addView(actions);
        CommunityPanel.button(a,actions,"Check now",()->{state.setText("Checking…");run(a,true,null,state);});
        CommunityPanel.button(a,actions,"Install update",()->{
            if(!ready){state.setText("No verified update ready. Check again shortly.");return;}
            if(a instanceof NativeGameActivity){state.setText("Close the game and use Updates on the start screen.");return;}
            if(!a.getPackageManager().canRequestPackageInstalls()){
                try{a.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,Uri.parse("package:"+a.getPackageName())));}
                catch(RuntimeException e){state.setText("This device does not allow installation from this app.");}
                return;
            }
            state.setText("Verifying package…");
            queue.execute(()->install(a,state));
        });
        CommunityPanel.label(a,form,"Private testing only · Optional personal GitHub token. Restrict it to this repository with Contents read-only. Never use your game password.");
        EditText token=CommunityPanel.secret(a,form,prefs(a).contains("reader")?"Access saved":"github_pat_…");
        LinearLayout access=new LinearLayout(a);form.addView(access);
        CommunityPanel.button(a,access,"Save & check",()->{
            String value=token.getText().toString().trim();token.setText("");
            if(!value.matches("github_pat_[A-Za-z0-9_]{20,250}")){state.setText("Use a fine-grained read-only token.");return;}
            state.setText("Checking…");run(a,true,value,state);
        });
        CommunityPanel.button(a,access,"Forget access",()->{token.setText("");token.setHint("github_pat_…");run(a,true,"",state);});
        CommunityPanel.show(NightTheme.dialog(a,"Updates",scroll,"Close",null,null));
    }
    private static void install(Activity a,TextView state){
        int id=-1;PackageInstaller pi=a.getPackageManager().getPackageInstaller();
        try{
            if(!cached(a))throw new IOException();
            PackageInstaller.SessionParams params=new PackageInstaller.SessionParams(PackageInstaller.SessionParams.MODE_FULL_INSTALL);
            params.setAppPackageName(a.getPackageName());
            id=pi.createSession(params);
            try(PackageInstaller.Session session=pi.openSession(id)){
                try(FileInputStream in=new FileInputStream(file(a));OutputStream out=session.openWrite("base.apk",0,file(a).length())){
                    byte[] data=new byte[32768];int n;while((n=in.read(data))!=-1)out.write(data,0,n);session.fsync(out);
                }
                Intent result=new Intent(a,ReleaseUpdates.class);
                int flags=PendingIntent.FLAG_UPDATE_CURRENT;
                if(android.os.Build.VERSION.SDK_INT>=31)flags|=PendingIntent.FLAG_MUTABLE;
                session.commit(PendingIntent.getBroadcast(a,id,result,flags).getIntentSender());
            }
            a.runOnUiThread(()->state.setText("Confirm the update in Android."));
        }catch(Exception e){
            if(id>=0)try{pi.abandonSession(id);}catch(Exception ignored){}
            a.runOnUiThread(()->state.setText("Installation failed. Check the update and try again."));
        }
    }
    @Override public void onReceive(Context c,Intent msg){
        int result=msg.getIntExtra(PackageInstaller.EXTRA_STATUS,-2);
        if(result==PackageInstaller.STATUS_PENDING_USER_ACTION){
            Intent confirm=msg.getParcelableExtra(Intent.EXTRA_INTENT);
            if(confirm!=null)try{c.startActivity(confirm.addFlags(Intent.FLAG_ACTIVITY_NEW_TASK));return;}catch(RuntimeException ignored){}
        }
        if(result!=PackageInstaller.STATUS_SUCCESS)Toast.makeText(c,"Update not installed",Toast.LENGTH_LONG).show();
    }
}
