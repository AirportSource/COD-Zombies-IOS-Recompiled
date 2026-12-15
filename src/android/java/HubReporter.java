package org.codex.codz.nativearm32;

import android.app.Activity;
import android.widget.Toast;
import java.io.*;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.HashMap;
import java.util.Map;
import java.util.UUID;
import java.util.concurrent.*;
import javax.net.ssl.HttpsURLConnection;
import org.json.JSONObject;

/** The active Online profile selects its own private, no-backup Hub credential. */
final class HubReporter {
    private static native String identity();
    private static native String poll(int epoch,boolean enabled,boolean guests,boolean solo,boolean achievements,String session);
    private static native void reply(int epoch,int status,String body);
    private static final class Rejected extends IOException {
        final int status;
        Rejected(int status){this.status=status;}
    }
    private final ScheduledExecutorService worker=Executors.newSingleThreadScheduledExecutor();
    private final Activity owner;
    private final boolean report;
    private final File root;
    private File file;
    private volatile String name="",snapshot="",status="Sign in from the Account tab";
    private String secret="";
    private int epoch;
    private long retryAt;
    private volatile boolean guests,linked,listed,solo,achievements,supportsAchievements;
    HubReporter(Activity activity){
        owner=activity;report=activity instanceof NativeGameActivity;
        root=activity.getNoBackupFilesDir();
        worker.execute(()->HubVault.upgrade(root));
        if(report)worker.scheduleWithFixedDelay(this::next,0,300,TimeUnit.MILLISECONDS);
    }
    boolean paired(){return linked;}
    boolean visible(){return listed;}
    String label(){return status;}
    String name(){return name;}
    String account(){return snapshot;}
    private boolean current(String expected){
        return report&&!name.isEmpty()&&expected.equals(snapshot)&&expected.equals(identity());
    }
    private void select(String id)throws Exception{
        int split=id.indexOf(':');
        epoch=Integer.parseInt(id.substring(0,split));retryAt=0;
        poll(epoch,false,false,false,false,"");
        linked=guests=listed=solo=achievements=supportsAchievements=false;secret="";name="";snapshot=id;
        status="Sign in from the Account tab";
        String alias=id.substring(split+1);
        if(!alias.matches("[A-Za-z0-9_-]{2,30}"))return;
        String[] active=AccountClient.current(root);
        if(AccountClient.mismatch(active,alias)){
            status="Game profile differs from "+active[0]+". Reconnect in Account.";
            if(Boolean.parseBoolean(active[2])){
                AccountClient.remember(root,active[0],Boolean.parseBoolean(active[1]),false);
                message(status);
            }
            return;
        }
        name=alias;
        file=new File(root,"hub-"+name+".json");
        status="Not connected";
        File legacy=new File(root,"community.json");
        boolean migrate=!file.exists()&&legacy.exists();
        if(file.exists()||migrate){
            try{
                JSONObject obj=HubVault.open(migrate?legacy:file);
                String key=obj.getString("key");
                if(!CommunityPanel.SITE.equals(obj.getString("origin"))||!key.matches("[A-Za-z0-9_-]{43}"))throw new IOException();
                if(migrate){
                    JSONObject me=post(CommunityPanel.SITE,"/api/me",new JSONObject(),key);
                    if(name.equals(me.getString("name"))&&current(id)){
                        save(key,obj.optBoolean("guests",false),me.getBoolean("listed"),false);
                        legacy.delete();return;
                    }
                }else if(name.equals(obj.getString("name"))){
                    secret=key;guests=obj.optBoolean("guests",false);solo=obj.optBoolean("solo",false);listed=obj.optBoolean("listed",false);
                    status="Checking link...";
                    try{
                        JSONObject info=post(CommunityPanel.SITE,"/api/me",new JSONObject(),key);
                        if(!name.equals(info.getString("name")))throw new SecurityException();
                        supportsAchievements=info.has("achievements");
                        achievements=info.optBoolean("achievements",obj.optBoolean("achievements",false));
                        listed=info.getBoolean("listed");
                        if(!current(id))return;
                        String[] now=AccountClient.current(root);
                        if(AccountClient.mismatch(now,name))return;
                        if(now!=null&&!Boolean.parseBoolean(now[2]))
                            AccountClient.remember(root,name,Boolean.parseBoolean(now[1]),true);
                        linked=true;status="Connected";
                    }catch(SecurityException denied){
                        linked=false;secret="";poll(epoch,false,false,false,false,"");file.delete();status="Sign in again from the Account tab";
                    }catch(Exception offline){secret="";status="Link check unavailable. Retrying...";retryAt=android.os.SystemClock.elapsedRealtime()+15000;return;}
                    if(linked)return;
                }
            }catch(Exception ignored){status="Could not restore this link. Check your connection.";}
        }
    }
    private void message(String text){
        status=text;
        owner.runOnUiThread(()->{
            if(!owner.isFinishing()&&!owner.isDestroyed())Toast.makeText(owner,text,Toast.LENGTH_LONG).show();
        });
    }
    private JSONObject read(InputStream input)throws Exception{
        ByteArrayOutputStream data=new ByteArrayOutputStream();
        byte[] piece=new byte[512];int length;
        while((length=input.read(piece))!=-1){
            if(data.size()+length>4096)throw new IOException();
            data.write(piece,0,length);
        }
        return new JSONObject(data.toString("UTF-8"));
    }
    private JSONObject post(String base,String path,JSONObject body,String token)throws Exception{
        HttpsURLConnection conn=(HttpsURLConnection)new URL(base+path).openConnection();
        try{
            conn.setInstanceFollowRedirects(false);
            conn.setConnectTimeout(3500);conn.setReadTimeout(3500);
            conn.setRequestMethod("POST");conn.setDoOutput(true);
            conn.setRequestProperty("Content-Type","application/json");
            if(!token.isEmpty())conn.setRequestProperty("Authorization","Bearer "+token);
            try(OutputStream out=conn.getOutputStream()){out.write(body.toString().getBytes(StandardCharsets.UTF_8));}
            int http=conn.getResponseCode();
            if(http==401)throw new SecurityException();
            if(http!=200)throw new Rejected(http);
            try(InputStream in=conn.getInputStream()){return read(in);}
        }finally{conn.disconnect();}
    }
    boolean sharesAchievements(){return linked&&achievements;}
    boolean supportsAchievements(){return supportsAchievements;}
    boolean soloSharing(){return linked&&solo;}
    boolean guestSharing(){return guests;}
    private void save(String key,boolean share,boolean expose,boolean single)throws Exception{
        if(!key.matches("[A-Za-z0-9_-]{43}"))throw new IOException();
        HubVault.write(file,new JSONObject().put("origin",CommunityPanel.SITE).put("key",key)
                .put("name",name).put("guests",share).put("solo",single).put("listed",expose));
        secret=key;guests=share;solo=single;listed=expose;status="Connected";linked=true;
    }
    /** The Account tab's Hub client: same site, TLS and timeouts as reporting. */
    static AccountClient accounts(android.content.Context context){
        File dir=context.getNoBackupFilesDir();
        return new AccountClient((path,body,token)->{
            HttpsURLConnection conn=(HttpsURLConnection)new URL(CommunityPanel.SITE+path).openConnection();
            try{
                conn.setInstanceFollowRedirects(false);
                conn.setConnectTimeout(3500);conn.setReadTimeout(3500);
                conn.setRequestMethod("POST");conn.setDoOutput(true);
                conn.setRequestProperty("Content-Type","application/json");
                if(!token.isEmpty())conn.setRequestProperty("Authorization","Bearer "+token);
                try(OutputStream out=conn.getOutputStream()){out.write(body.getBytes(StandardCharsets.UTF_8));}
                int http=conn.getResponseCode();
                InputStream in=http<400?conn.getInputStream():conn.getErrorStream();
                if(in==null)return new AccountClient.Reply(http,"");
                try(InputStream body2=in){return new AccountClient.Reply(http,text(body2));}
            }finally{conn.disconnect();}
        },new AccountClient.Vault(){
            public void write(String name,Map<String,Object> record)throws Exception{
                HubVault.prepare();
                HubVault.write(new File(dir,"hub-"+name+".json"),new JSONObject(record));
            }
            public Map<String,Object> read(String name)throws Exception{
                File f=new File(dir,"hub-"+name+".json");
                if(!name.matches(AccountClient.ANY_NAME)||!f.isFile())return null;
                JSONObject o=HubVault.open(f);
                Map<String,Object> m=new HashMap<>();
                m.put("origin",o.optString("origin"));m.put("key",o.optString("key"));m.put("name",o.optString("name"));
                return m;
            }
        },CommunityPanel.SITE,android.os.Process.is64Bit()?"arm64":"arm32");
    }
    private static String text(InputStream input)throws IOException{
        ByteArrayOutputStream data=new ByteArrayOutputStream();
        byte[] piece=new byte[512];int length;
        while((length=input.read(piece))!=-1){
            if(data.size()+length>4096)throw new IOException();
            data.write(piece,0,length);
        }
        return data.toString("UTF-8");
    }
    /** Signs out on this device. Revokes the token when the Hub answers (best
     *  effort, one short request) and always forgets it locally. Never on the UI thread. */
    static void signOut(android.content.Context context,String name){
        File dir=context.getNoBackupFilesDir();
        File f=new File(dir,"hub-"+name+".json");
        if(name.matches(AccountClient.ANY_NAME)&&f.isFile()){
            try{
                String key=HubVault.open(f).getString("key");
                if(key.matches(AccountClient.TOKEN)){
                    HttpsURLConnection conn=(HttpsURLConnection)new URL(CommunityPanel.SITE+"/api/unlink").openConnection();
                    try{
                        conn.setInstanceFollowRedirects(false);
                        conn.setConnectTimeout(3500);conn.setReadTimeout(3500);
                        conn.setRequestMethod("POST");conn.setDoOutput(true);
                        conn.setRequestProperty("Content-Type","application/json");
                        conn.setRequestProperty("Authorization","Bearer "+key);
                        try(OutputStream out=conn.getOutputStream()){out.write("{}".getBytes(StandardCharsets.UTF_8));}
                        conn.getResponseCode();
                    }finally{conn.disconnect();}
                }
            }catch(Exception offline){/* The local copy is removed below either way. */}
            f.delete();
        }
        AccountClient.forget(dir);
    }
    private void next(){
        try{
            String latest=identity();
            if(latest==null||((NativeGameActivity)owner).editingProfile())return;
            if(!latest.equals(snapshot)||(retryAt>0&&android.os.SystemClock.elapsedRealtime()>=retryAt))select(latest);
            if(!linked||!current(latest))return;
            String job=poll(epoch,true,guests,solo,achievements,UUID.randomUUID().toString());
            if(job==null)return;
            int split=job.indexOf('\n');
            String path=job.substring(0,split);
            JSONObject data=new JSONObject(job.substring(split+1));
            boolean result=path.equals("/api/result");
            long started=android.os.SystemClock.elapsedRealtime();
            for(int i=0;i<(result?12:3)&&android.os.SystemClock.elapsedRealtime()-started<28000;i++){
                try{
                    if(!current(latest))return;
                    JSONObject answer=post(CommunityPanel.SITE,path,data,secret);
                    reply(epoch,200,answer.toString());
                    status="Connected";
                    return;
                }catch(Rejected e){
                    reply(epoch,e.status,"");
                    if(e.status<500&&e.status!=429&&!(result&&e.status==403)){
                        if(e.status==403&&path.equals("/api/participant"))return;
                        throw e;
                    }
                }catch(IOException e){/* Reuse the same event sequence on retry. */}
                Thread.sleep(result?1000:500L<<i);
            }
            status="Report delayed. Check your connection.";
        }catch(SecurityException e){
            secret="";guests=linked=listed=solo=achievements=supportsAchievements=false;file.delete();poll(epoch,false,false,false,false,"");
            message("Hub session expired. Sign in again from the Account tab.");
        }catch(Exception e){status="Update failed. Check your connection.";}
    }
    void close(){worker.shutdownNow();}
}
