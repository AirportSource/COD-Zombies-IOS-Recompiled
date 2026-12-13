package org.codex.codz.nativearm32;

import android.app.Activity;
import android.widget.Toast;
import java.io.*;
import java.net.URL;
import java.nio.charset.StandardCharsets;
import java.util.UUID;
import java.util.concurrent.*;
import javax.net.ssl.HttpsURLConnection;
import org.json.JSONObject;

/** Explicitly paired, private to this app install. No game credentials. */
final class HubReporter {
    private static native String poll(boolean enabled,boolean guests,String session);
    private static native void reply(int status,String body);
    private static final class Rejected extends IOException {
        final int status;
        Rejected(int status){this.status=status;}
    }
    private final ScheduledExecutorService worker=Executors.newSingleThreadScheduledExecutor();
    private final Activity owner;
    private final boolean report;
    private final File file;
    private volatile String site="",status="Not linked";
    private String secret="";
    private volatile boolean guests;
    HubReporter(Activity activity){
        owner=activity;report=activity instanceof NativeGameActivity;
        file=new File(activity.getNoBackupFilesDir(),"community.json");
        worker.execute(()->{
            if(!file.exists())return;
            try(FileInputStream in=new FileInputStream(file)){
                JSONObject obj=read(in);
                String url=origin(obj.getString("origin")),key=obj.getString("key");
                if(!key.matches("[A-Za-z0-9_-]{43}"))throw new IOException();
                guests=obj.optBoolean("guests",false);
                secret=key;site=url;status="Linked to "+site;
            }catch(Exception e){status="Pair again to enable reporting";}
        });
        if(report)worker.scheduleWithFixedDelay(this::next,0,350,TimeUnit.MILLISECONDS);
    }
    boolean paired(){return !site.isEmpty();}
    String label(){return status;}
    private String origin(String raw)throws Exception{
        URL u=new URL(raw.trim());
        if(!"https".equals(u.getProtocol())||u.getHost().isEmpty()||u.getUserInfo()!=null||
            u.getQuery()!=null||u.getRef()!=null||!(u.getPath().isEmpty()||u.getPath().equals("/")))throw new IOException();
        return "https://"+u.getAuthority();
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
    boolean guestSharing(){return guests;}
    private void save(String url,String key,boolean share)throws Exception{
        File tmp=new File(file.getParentFile(),"community.tmp");
        try(FileOutputStream out=new FileOutputStream(tmp)){
            out.write(new JSONObject().put("origin",url).put("key",key).put("guests",share)
                .toString().getBytes(StandardCharsets.UTF_8));
        }
        if(!tmp.renameTo(file))throw new IOException();
        guests=share;
    }
    void setGuestSharing(boolean share){
        worker.execute(()->{
            if(!paired())return;
            try{save(site,secret,share);message("Sharing settings saved");}
            catch(Exception e){message("Could not save sharing settings");}
        });
    }
    void pair(String address,String code,boolean listed,boolean share){
        worker.execute(()->{
            if(paired())return;
            try{
                String url=origin(address);
                JSONObject data=new JSONObject().put("code",code.trim()).put("listed",listed)
                    .put("platform",android.os.Process.is64Bit()?"arm64":"arm32");
                String key=post(url,"/api/link",data,"").getString("token");
                if(!key.matches("[A-Za-z0-9_-]{43}"))throw new IOException();
                save(url,key,share);
                secret=key;site=url;message("Linked to "+site);
            }catch(Exception e){message("Could not link. Check the HTTPS address and device code.");}
        });
    }
    void unlink(){
        worker.execute(()->{
            if(!paired())return;
            if(report)poll(false,false,"");
            String url=site,key=secret;site=secret="";guests=false;
            if(!file.delete()&&file.exists()){message("Local unlink failed. Revoke the device on the server.");return;}
            try{post(url,"/api/unlink",new JSONObject(),key);message("Device unlinked");}
            catch(SecurityException e){message("Device unlinked");}
            catch(Exception e){message("Local sharing off. Request server revocation.");}
        });
    }
    private void next(){
        if(!paired())return;
        try{
            String job=poll(true,guests,UUID.randomUUID().toString());
            if(job==null)return;
            int split=job.indexOf('\n');
            String path=job.substring(0,split);
            JSONObject data=new JSONObject(job.substring(split+1));
            boolean result=path.equals("/api/result");
            long started=android.os.SystemClock.elapsedRealtime();
            for(int i=0;i<(result?12:3)&&android.os.SystemClock.elapsedRealtime()-started<28000;i++){
                try{
                    JSONObject answer=post(site,path,data,secret);
                    reply(200,answer.toString());
                    status="Linked to "+site;
                    return;
                }catch(Rejected e){
                    reply(e.status,"");
                    if(e.status<500&&e.status!=429&&!(result&&e.status==403)){
                        if(e.status==403&&path.equals("/api/participant"))return;
                        throw e;
                    }
                }catch(IOException e){/* Reuse the same event sequence on retry. */}
                Thread.sleep(result?1000:500L<<i);
            }
            status="Report delayed. Check your connection.";
        }catch(SecurityException e){
            site=secret="";guests=false;file.delete();poll(false,false,"");
            message("Device link expired. Pair again to resume.");
        }catch(Exception e){status="Update failed. Check your connection.";}
    }
    void close(){worker.shutdownNow();}
}
