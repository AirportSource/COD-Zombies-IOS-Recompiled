package org.codex.codz.nativearm32;

import android.app.*;
import android.content.*;
import android.content.pm.*;
import android.net.Uri;
import android.provider.Settings;
import android.widget.*;
import java.io.*;
import java.net.*;
import java.security.*;
import java.util.*;
import java.util.concurrent.*;
import javax.net.ssl.HttpsURLConnection;
import org.json.*;

/** Public stable releases, one channel per Android package. */
public final class ReleaseUpdates extends BroadcastReceiver {
    static final String API="https://api.github.com/repos/AirportSource/COD-Zombies-IOS-Recompiled/releases/";
    static final ExecutorService queue=Executors.newSingleThreadExecutor();
    static final int MAX=64*1024*1024;
    private static volatile String status="";
    private static volatile boolean ready;
    private static volatile int multiplayerStatus;
    private static volatile java.util.function.Consumer<Boolean> multiplayerListener=allowed->{};
    private static SharedPreferences prefs(Context c){return c.getSharedPreferences("release-updates",0);}
    private static File file(Context c){return new File(c.getCacheDir(),"update.apk");}
    // Retire only the old updater credential. Hub accounts have separate keys.
    private static void retireLegacyAccess(SharedPreferences p){
        if(!p.contains("reader"))return;
        p.edit().remove("reader").apply();
        try{
            KeyStore keys=KeyStore.getInstance("AndroidKeyStore");
            keys.load(null);
            keys.deleteEntry("codz.update-reader");
        }catch(Exception ignored){} // Public downloads do not require the keystore.
    }
    private static class Access extends IOException {
        final int code;
        final boolean limited;
        Access(int code,boolean limited){this.code=code;this.limited=limited;}
    }
    private static void fetch(String route,OutputStream out,int limit)throws IOException{
        URL url=new URL(API+route);
        for(int hop=0;hop<4;hop++){
            String h=url.getHost().toLowerCase(Locale.ROOT);
            if(!"https".equals(url.getProtocol())||url.getUserInfo()!=null||url.getPort()!=-1||
                !(h.equals("api.github.com")||h.endsWith(".githubusercontent.com")))throw new IOException();
            HttpsURLConnection http=(HttpsURLConnection)url.openConnection();
            try{
                http.setInstanceFollowRedirects(false);http.setConnectTimeout(6000);http.setReadTimeout(18000);
                if(route.equals("latest")){
                    http.setUseCaches(false);
                    http.setRequestProperty("Cache-Control","no-cache");
                }
                http.setRequestProperty("User-Agent","ZombiesRecompiled-Android");
                http.setRequestProperty("Accept",route.equals("latest")?"application/vnd.github+json":"application/octet-stream");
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
    private static void check(Context c,boolean manual)throws Exception{
        SharedPreferences p=prefs(c);
        retireLegacyAccess(p);
        ready=cached(c);
        if(ready)status="Ready to install "+p.getString("tag","");
        else status="";
        long now=System.currentTimeMillis(),last=p.getLong("last",0);
        if(!manual&&now>=last&&now-last<6*3600000L)return;
        JSONObject release=latestStable();
        String tag=release.getString("tag_name");
        String ver=tag.substring(1);
        String current=c.getPackageManager().getPackageInfo(c.getPackageName(),0).versionName;
        recordVersion(ver,current);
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
                try(FileOutputStream dst=new FileOutputStream(tmp)){fetch("assets/"+id,dst,(int)len);}
                if(!validate(c,tmp,ver,hash,len)||!tmp.renameTo(file(c)))throw new SecurityException();
                p.edit().putString("digest",hash).putString("tag",ver).putLong("size",len).putLong("last",now).commit();
                ready=true;status="Ready to install "+tag;return;
            }finally{tmp.delete();}
        }
        status="No compatible APK in "+tag;
    }
    static String installedLabel(Context c){
        try{return "    /    v"+c.getPackageManager().getPackageInfo(c.getPackageName(),0).versionName;}
        catch(PackageManager.NameNotFoundException ignored){return "";}
    }
    private static JSONObject latestStable()throws Exception{
        ByteArrayOutputStream data=new ByteArrayOutputStream();
        fetch("latest",data,1048576);
        JSONObject release=new JSONObject(data.toString("UTF-8"));
        String tag=release.getString("tag_name");
        if(!tag.startsWith("v")||release.getBoolean("draft")||release.getBoolean("prerelease"))throw new IOException();
        version(tag.substring(1));
        return release;
    }

    static void start(Activity a){
        start(a,allowed->{});
        run(a,false,null,null);
    }
    static Future<Boolean> start(Activity a, java.util.function.Consumer<Boolean> result){
        Context c=a.getApplicationContext();
        multiplayerListener=result;
        multiplayerStatus=0;
        result.accept(false);
        return queue.submit(()->{
            try{
                String latest=latestStable().getString("tag_name").substring(1);
                String current=c.getPackageManager().getPackageInfo(c.getPackageName(),0).versionName;
                recordVersion(latest,current);
                status=multiplayerStatus==1?"Up to date":multiplayerMessage();
            }catch(Exception e){
                multiplayerStatus=3;
                status=multiplayerMessage();
            }
            return multiplayerStatus==1;
        });
    }
    private static void recordVersion(String latest,String current){
        int order=Integer.compare(version(latest),version(current));
        multiplayerStatus=order==0?1:order>0?2:3;
        multiplayerListener.accept(multiplayerStatus==1);
    }
    static String multiplayerMessage(){
        if(multiplayerStatus==0)return "Checking for updates. Try multiplayer again in a moment.";
        if(multiplayerStatus==2)return "Install the latest version to play multiplayer. Solo is available.";
        return "Could not verify the installed version. Solo is available.";
    }
    static boolean multiplayerMode(int mode){return mode>=2&&mode<=8||mode==12;}
    static boolean requireMultiplayer(Activity a){
        if(multiplayerStatus==1)return true;
        new AlertDialog.Builder(a).setTitle("Multiplayer").setMessage(multiplayerMessage())
            .setNegativeButton("Close",null)
            .setPositiveButton("Updates",(d,w)->show(a)).show();
        return false;
    }
    private static void run(Activity a,boolean manual,LinearLayout actions,TextView output){
        Context c=a.getApplicationContext();
        queue.execute(()->{
            try{check(c,manual);}
            catch(Access e){
                if(ready)status="A verified update is ready.";
                else if(e.limited)status="GitHub request limit reached. Try again later.";
                else status="Release unavailable (HTTP "+e.code+"). Try again later.";
            }
            catch(SecurityException e){status="Update rejected. The package could not be verified.";}
            catch(Exception e){status="Check failed. You can still play offline.";}
            a.runOnUiThread(()->{
                if(a.isFinishing()||a.isDestroyed())return;
                if(output!=null){
                    output.setText(status);
                    for(int i=0;i<actions.getChildCount();i++)actions.getChildAt(i).setEnabled(true);
                }
                if(ready&&!manual)Toast.makeText(a,status+" · Open Updates",Toast.LENGTH_LONG).show();
            });
        });
    }
    static void show(Activity a){
        LinearLayout form=new LinearLayout(a);form.setOrientation(LinearLayout.VERTICAL);
        int gap=NightTheme.dp(a,8);
        form.setPadding(gap,gap,gap,gap);
        ScrollView scroll=new ScrollView(a);scroll.addView(form);
        LinearLayout actions=new LinearLayout(a);form.addView(actions);
        TextView state=CommunityPanel.label(a,form,status);
        state.setGravity(android.view.Gravity.CENTER);
        state.setAccessibilityLiveRegion(android.view.View.ACCESSIBILITY_LIVE_REGION_POLITE);
        Button check=CommunityPanel.button(a,actions,"Check Now",()->{
            for(int i=0;i<actions.getChildCount();i++)actions.getChildAt(i).setEnabled(false);
            state.setText("Checking…");
            run(a,true,actions,state);
        });
        ((LinearLayout.LayoutParams)check.getLayoutParams()).setMarginEnd(gap);
        CommunityPanel.button(a,actions,"Install Update",()->{
            if(!ready){state.setText("No verified update ready. Select Check Now.");return;}
            if(a instanceof NativeGameActivity){state.setText("Close the game and use Updates on the start screen.");return;}
            if(!a.getPackageManager().canRequestPackageInstalls()){
                try{a.startActivity(new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES,Uri.parse("package:"+a.getPackageName())));}
                catch(RuntimeException e){state.setText("This device does not allow installation from this app.");}
                return;
            }
            state.setText("Verifying package…");
            queue.execute(()->install(a,state));
        });
        CommunityPanel.show(NightTheme.dialog(a,"Updates",scroll,null,null,null));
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
