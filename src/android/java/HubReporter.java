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
    private static native long poll(boolean enabled);
    private final ScheduledExecutorService worker=Executors.newSingleThreadScheduledExecutor();
    private final Activity owner;
    private final boolean report;
    private final File file;
    private volatile String site="",status="Not linked";
    private String secret="",session="";
    private long generation;
    private int sequence;
    HubReporter(Activity activity){
        owner=activity;report=activity instanceof NativeGameActivity;
        file=new File(activity.getNoBackupFilesDir(),"community.json");
        worker.execute(()->{
            if(!file.exists())return;
            try(FileInputStream in=new FileInputStream(file)){
                JSONObject obj=read(in);
                String url=origin(obj.getString("origin")),key=obj.getString("key");
                if(!key.matches("[A-Za-z0-9_-]{43}"))throw new IOException();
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
            if(http==401||http==403)throw new SecurityException();
            if(http==409&&path.equals("/api/report")){
                generation=0;throw new IllegalStateException("Refresh session");
            }
            if(http!=200)throw new IOException();
            try(InputStream in=conn.getInputStream()){return read(in);}
        }finally{conn.disconnect();}
    }
    void pair(String address,String code,boolean listed){
        worker.execute(()->{
            if(paired())return;
            try{
                String url=origin(address);
                JSONObject data=new JSONObject().put("code",code.trim()).put("listed",listed)
                    .put("platform",android.os.Process.is64Bit()?"arm64":"arm32");
                String key=post(url,"/api/link",data,"").getString("token");
                if(!key.matches("[A-Za-z0-9_-]{43}"))throw new IOException();
                try(FileOutputStream out=new FileOutputStream(file)){
                    out.write(new JSONObject().put("origin",url).put("key",key).toString().getBytes(StandardCharsets.UTF_8));
                }
                secret=key;site=url;generation=0;message("Linked to "+site);
            }catch(Exception e){message("Could not link. Check the HTTPS address and device code.");}
        });
    }
    void unlink(){
        worker.execute(()->{
            if(!paired())return;
            if(report)poll(false);
            String url=site,key=secret;site=secret="";
            if(!file.delete()&&file.exists()){message("Local unlink failed. Revoke the device on the server.");return;}
            try{post(url,"/api/unlink",new JSONObject(),key);message("Device unlinked");}
            catch(SecurityException e){message("Device unlinked");}
            catch(Exception e){message("Local sharing off. Request server revocation.");}
        });
    }
    private void next(){
        if(!paired())return;
        try{
            long event=poll(true);
            if(event==0)return;
            long number=event>>>16;
            int state=(int)((event>>>8)&255);
            if(number!=generation){sequence=0;generation=number;session=UUID.randomUUID().toString();}
            if(sequence==0&&state>=3)return;
            String[] states={"","waiting","playing","finished","abandoned"};
            JSONObject data=new JSONObject().put("session",session).put("seq",++sequence)
                .put("state",states[state]).put("mode","coop").put("capacity",4)
                .put("players",event&15).put("map",(event>>>4)&15)
                .put("visibility","public").put("assisted",false);
            if(state==1)data.put("round",0);
            for(int i=0;i<3;i++){
                try{post(site,"/api/report",data,secret);status="Linked to "+site;return;}
                catch(IOException e){if(i==2)throw e;Thread.sleep(500L<<i);}
            }
        }catch(SecurityException e){
            site=secret="";file.delete();poll(false);
            message("Device link expired. Pair again to resume.");
        }catch(Exception e){status="Update failed. Check your connection.";}
    }
    void close(){worker.shutdownNow();}
}
