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
    private File file,skip;
    private volatile String name="",snapshot="",status="Sign in to Online in the game first";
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
        status="Sign in to Online in the game first";
        String alias=id.substring(split+1);
        if(!alias.matches("[A-Za-z0-9_-]{2,30}"))return;
        name=alias;
        file=new File(root,"hub-"+name+".json");
        skip=new File(root,"hub-"+name+".skip");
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
                        achievements=info.optBoolean("achievements",false);
                        listed=info.getBoolean("listed");linked=true;status="Connected";
                    }catch(SecurityException denied){
                        linked=false;secret="";poll(epoch,false,false,false,false,"");file.delete();status="Reconnect this account";
                    }catch(Exception offline){secret="";status="Link check unavailable. Retrying...";retryAt=android.os.SystemClock.elapsedRealtime()+15000;return;}
                    if(linked)return;
                }
            }catch(Exception ignored){status="Could not restore this link. Check your connection.";}
        }
        if(!skip.exists()&&!((NativeGameActivity)owner).editingProfile())owner.runOnUiThread(()->{
            if(!owner.isFinishing()&&!owner.isDestroyed()&&current(id)&&!linked)CommunityPanel.account(owner,this);
        });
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
        skip.delete();secret=key;guests=share;solo=single;listed=expose;status="Connected";linked=true;
    }
    void decline(String id){
        worker.execute(()->{
            if(!current(id)||linked)return;
            try{skip.createNewFile();message("Sharing off for "+name);}
            catch(IOException e){message("Could not save this preference");}
        });
    }
    void settings(String id,boolean share,boolean expose,boolean single,boolean track){
        worker.execute(()->{
            if(!current(id)||!linked)return;
            try{
                if(expose!=listed||track!=achievements){
                    JSONObject prefs=new JSONObject().put("listed",expose);
                    if(supportsAchievements)prefs.put("achievements",track);
                    post(CommunityPanel.SITE,"/api/profile",prefs,secret);
                    achievements=supportsAchievements&&track;
                }
                save(secret,share,expose,single);message("Settings saved for "+name);
            }catch(Exception e){message("Could not update sharing");}
        });
    }
    void transfer(String id){
        worker.execute(()->{
            if(!current(id)||!linked)return;
            try{
                JSONObject data=post(CommunityPanel.SITE,"/api/transfer",new JSONObject().put("format",2),secret);
                String code=data.getString("code");
                if(HubCode.proof(code)==null)throw new IOException();
                owner.runOnUiThread(()->{
                    if(!owner.isFinishing()&&!owner.isDestroyed()&&current(id))
                        CommunityPanel.showCode(owner,name,code);
                });
            }catch(Exception e){message("Could not create a transfer code");}
        });
    }
    void showVerifiedSettings(String verified){
        worker.execute(()->{
            try{
                String id=identity();
                if(id==null||!id.endsWith(":"+verified))throw new IOException();
                if(!id.equals(snapshot))select(id);
                owner.runOnUiThread(()->{
                    if(!owner.isFinishing()&&!owner.isDestroyed()&&current(id))CommunityPanel.account(owner,this);
                });
            }catch(Exception e){message("Open Online Profile and reconnect first.");}
        });
    }
    void registerVerified(String verified){
        if(!report||!verified.matches("[A-Za-z0-9_-]{6,12}"))return;
        worker.execute(()->{
            try{
                String id=identity();
                if(id==null||!id.endsWith(":"+verified))throw new IOException();
                if(!id.equals(snapshot))select(id);
                if(!current(id)||!name.equals(verified))throw new IOException();
                if(!linked&&!file.exists()&&!skip.exists())pair(id,null,true,true,true);
            }catch(Exception e){message("Online account saved. Open Community Hub > My account to finish setup.");}
        });
    }
    void pair(String id,String proof,boolean expose,boolean share,boolean single){
        if(proof!=null&&!proof.matches("[a-f0-9]{64}"))return;
        worker.execute(()->{
            if(!current(id)||linked)return;
            try{
                HubVault.prepare();
                JSONObject data=new JSONObject().put("name",name)
                    .put("platform",android.os.Process.is64Bit()?"arm64":"arm32");
                data.put("consent",true);
                if(proof==null)data.put("listed",expose);else data.put("proof",proof);
                JSONObject reply=post(CommunityPanel.SITE,"/api/enroll",data,"");
                if(!name.equals(reply.getString("name")))throw new IOException();
                save(reply.getString("token"),share,reply.getBoolean("listed"),single);
                retryAt=android.os.SystemClock.elapsedRealtime()+1;
                message("Connected as "+name);
            }catch(Rejected e){
                message(e.status==409?"Profile already exists. Use a transfer code from your linked device.":"Could not connect. Check the code or try later.");
            }catch(SecurityException e){message("Invalid, expired or mismatched transfer code");}
            catch(Exception e){message("Could not connect this profile. Check your connection.");}
        });
    }
    void signOutOthers(String id){
        worker.execute(()->{
            if(!current(id)||!linked)return;
            try{
                post(CommunityPanel.SITE,"/api/unlink-others",new JSONObject().put("confirm",true),secret);
                message("Other sessions signed out and pending codes cancelled");
            }catch(Exception e){message("Could not sign out other sessions");}
        });
    }
    void unlink(String id){
        worker.execute(()->{
            if(!current(id)||!linked)return;
            try{
                try{post(CommunityPanel.SITE,"/api/unlink",new JSONObject(),secret);}
                catch(SecurityException expired){/* already revoked */}
                poll(epoch,false,false,false,false,"");skip.createNewFile();
                secret="";linked=guests=listed=solo=achievements=supportsAchievements=false;
                if(!file.delete()&&file.exists())throw new IOException();
                message("Unlinked "+name+" on this device");
            }catch(Exception e){message("Could not unlink. Check your connection.");}
        });
    }
    private void next(){
        try{
            String latest=identity();
            if(latest==null)return;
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
            message("Hub session expired. Reconnect this account.");
        }catch(Exception e){status="Update failed. Check your connection.";}
    }
    void close(){worker.shutdownNow();}
}
