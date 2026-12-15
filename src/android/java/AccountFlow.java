package org.codex.codz.nativearm32;

import android.content.Intent;
import android.os.Handler;
import android.os.Looper;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.IOException;

/** Connects the game's own Online profile in the isolated game process, with
 *  the name and password fed to the game's text prompts. The Account tab has
 *  already signed in to the Hub and saved the account (account_hub=1): a
 *  failure here only leaves the game profile "not connected", never signs the
 *  account out. account_hub=2: the Hub does not know this name, so the game
 *  checks the password and the Hub account is created only if it accepts it.
 *  Every wait ends within 30 seconds with a clear message. */
final class AccountFlow {
    static final int LIMIT=30000;
    /* Native requests (nativeCoop 32): 1 sign in, 4 create, 5 abort. */
    static final int SIGN_IN=1,CREATE=4,ABORT=5;
    /* account_hub extra: 1 signed in to the Hub already, 2 name unknown to the Hub. */
    static final int HUB_LINKED=1,HUB_UNKNOWN=2;
    private final NativeGameActivity game;
    private final TextView state;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final int op;
    private final String name;
    private volatile String password;
    static final String NO_ANSWER="The game's Online service did not confirm the sign-in. Check your connection and try again.";
    private boolean share,hubReady,gameReady,presented,sent,retried,hubMissing,hubLinked,connected;
    /** The game's own Online profile when it reached its main menu (from its save). */
    private String savedName="";
    private boolean savedVerified;
    private long[] beforeSave;
    private boolean saving;
    // ChallengeActivity owns the Arsenal save directory. A successful Online
    // response precedes the asynchronous save. Leaving destroys this process.
    private long[] saveStamp(){
        java.io.File dir=new java.io.File(game.getFilesDir(),"arsenal");
        long[] stamp=new long[AccountClient.SAVES.length*2];
        int i=0;
        for(String path:AccountClient.SAVES){
            java.io.File file=new java.io.File(dir,path);
            stamp[i++]=file.lastModified();stamp[i++]=file.length();
        }
        return stamp;
    }
    private void awaitSave(long deadline,long[] last){
        if(done||game.isFinishing()||game.isDestroyed())return;
        long[] now=saveStamp();
        if(AccountClient.savedChange(beforeSave,now)&&java.util.Arrays.equals(last,now)){
            success();return;
        }
        if(android.os.SystemClock.elapsedRealtime()>=deadline){
            finish("The game did not save this Online profile. Reconnect from Account.");return;
        }
        ui.postDelayed(()->awaitSave(deadline,now),250);
    }
    private volatile boolean feeding,done;
    private Runnable timer;

    AccountFlow(NativeGameActivity game,Intent intent,TextView state){
        this.game=game;this.state=state;
        op=intent.getIntExtra("account_op",0);
        name=intent.getStringExtra("account_name");
        password=intent.getStringExtra("account_password");
        share=intent.getBooleanExtra("account_share",true);
        intent.removeExtra("account_password");
        if((op!=SIGN_IN&&op!=CREATE)||AccountClient.check(name,password,op==CREATE)!=null){
            password=null;
            ui.post(()->finish("Open the Account tab to sign in or create an account."));
            return;
        }
        int hub=intent.getIntExtra("account_hub",0);
        if(hub==HUB_LINKED||(hub==HUB_UNKNOWN&&op==SIGN_IN)){
            hubLinked=hub==HUB_LINKED;hubMissing=!hubLinked;
            ui.post(this::afterHub);
            return;
        }
        state.setText(op==CREATE?"Creating your account on the Hub…":"Signing in to the Hub…");
        new Thread(this::hub,"Hub account").start();
    }
    String summary(){
        if(name==null)return "";
        return op==CREATE?"New account: "+name:"Account: "+name;
    }
    private void hub(){
        AccountClient client=HubReporter.accounts(game);
        String secret=password;
        if(secret==null)return;
        AccountClient.Result r=op==CREATE?client.create(name,secret,share):client.login(name,secret);
        ui.post(()->hubDone(r));
    }
    private void hubDone(AccountClient.Result r){
        if(done)return;
        if(r.ok())share=r.share;
        // Possibly a game Online account that was never on the Hub: sign in to
        // the game, and create the Hub account only if the game accepts it.
        else if(op==SIGN_IN&&r.code==AccountClient.WRONG)hubMissing=true;
        else{finish(r.message);return;}
        afterHub();
    }
    private void afterHub(){
        if(done)return;
        hubReady=true;
        if(!gameReady){
            state.setText("Opening the game's Online menu…");
            if(presented)arm("The game's Online menu did not open in 30 seconds. Try again.");
        }
        go();
    }
    /** First frame on screen: the game is running, so its menu wait starts now. */
    void presented(){
        ui.post(()->{
            presented=true;
            if(hubReady&&!gameReady&&!done)arm("The game's Online menu did not open in 30 seconds. Try again.");
        });
    }
    /** Status 37 from the native profile flow: first "ready", then each result. */
    void profile(String text,String code,int flags){
        if(done||saving)return;
        if(!sent){
            savedName=code==null?"":code;savedVerified=flags!=0&&!savedName.isEmpty();
            gameReady=true;go();return;
        }
        disarm();feeding=false;
        boolean verified=flags!=0&&!code.isEmpty();
        if("Profile validated".equals(text)&&verified&&name.equals(code)){
            saving=true;state.setText("Saving Online profile…");
            awaitSave(android.os.SystemClock.elapsedRealtime()+6000,null);return;
        }
        if(text.startsWith("Menu not found")){finish("The game's Online menu did not respond. Try again.");return;}
        // The game names the reason when it signs in with its own calls.
        boolean wrongPassword=text.endsWith(": wrong password"),taken=text.endsWith(": name taken"),
                refused=text.endsWith(": name refused");
        boolean silent=text.startsWith("No answer");
        if(!retried&&op==CREATE&&!refused&&(silent||text.startsWith("Registration not verified"))){
            // The service can confirm a new account late: sign in with it once.
            retried=true;send(SIGN_IN,"Account created. Signing in…");return;
        }
        if(!retried&&op==SIGN_IN&&!hubMissing&&!wrongPassword&&(silent||text.startsWith("Sign-in failed"))){
            // The Hub accepted this name and password, so set up the game's
            // Online profile for it (for example after an earlier failed creation).
            retried=true;send(CREATE,"Setting up the game's Online profile…");return;
        }
        if("Profile validated".equals(text)&&verified)
            finish("The game signed in as "+code+" instead of "+name+". Try again.");
        else if(silent)finish(NO_ANSWER);
        else if(refused)finish(hubLinked?"the game's Online service refused this name. Choose another name.":
                               "The game's Online service refused this name. Choose another name.");
        else if(wrongPassword&&!hubMissing)finish(hubLinked?"the game's Online service has "+name+" with a different password.":
                               "The game's Online service has "+name+" with a different password.");
        else if(hubMissing)finish(AccountClient.message(AccountClient.WRONG));
        else if(hubLinked)finish(op==CREATE||taken?"the game's Online service did not accept this name. It may already be used there.":
                                 "the game's Online service did not accept this name and password.");
        else if(op==CREATE)finish("Your Hub account "+name+" is ready, but the game's Online service did not accept it. Sign in with the same name and password to try again, or choose another name.");
        else finish("The game's Online service did not accept this name and password.");
    }
    /** The game asks for its profile fields; answer from the Account tab. */
    String answer(int flags){
        if(!feeding||done)return null;
        return flags==1?password:name;
    }
    void closed(String reason){finish(reason==null||reason.isEmpty()?"Cancelled.":reason);}
    private void go(){
        if(done||sent||!hubReady||!gameReady)return;
        disarm();
        // The game save already holds this exact profile, verified by the game's
        // Online service, and the Hub has just checked the password: nothing to
        // drive in the game. Driving its sign-in again with the same profile
        // could leave it waiting with no answer.
        if(!hubMissing&&savedVerified&&name.equals(savedName)){sent=true;feeding=false;success();return;}
        send(op,op==CREATE?"Creating the game's Online profile…":"Signing in to the game's Online service…");
    }
    private void send(int action,String label){
        beforeSave=saveStamp();sent=true;feeding=true;
        state.setText(label);
        arm("The game's Online service did not answer in 30 seconds. Try again.");
        game.accountCommand(action);
    }
    private void success(){
        if(hubMissing){askShare();return;}
        remember();
    }
    private void remember(){
        try{AccountClient.remember(game.getNoBackupFilesDir(),name,share,true);}
        catch(IOException e){finish("this device could not save it. Check free storage.");return;}
        connected=true;
        finish("Signed in as "+name+". The game's Online profile is connected.");
    }
    /** The one sharing question, for a game account that is new to the Hub. */
    private void askShare(){
        LinearLayout form=new LinearLayout(game);form.setOrientation(LinearLayout.VERTICAL);
        CommunityPanel.label(game,form,"Signed in to the game as "+name+". Create its Community Hub account with the same name and password.");
        CheckBox box=new CheckBox(game);box.setTextColor(NightTheme.PAPER);box.setButtonTintList(NightTheme.colors());
        box.setText(AccountPanel.SHARE);box.setChecked(true);form.addView(box);
        CommunityPanel.label(game,form,"Permanent for this account. You are asked only now.");
        final boolean[] chosen={false};
        android.app.Dialog d=NightTheme.dialog(game,"Community Hub",form,"Not now","Create",()->{chosen[0]=true;createHub(box.isChecked());});
        d.setOnDismissListener(x->{if(!chosen[0])finish("Signed in to the game only. Sign in again later to create the Hub account.");});
        CommunityPanel.show(d);
    }
    private void createHub(boolean choice){
        state.setText("Creating your Hub account…");
        String secret=password;
        new Thread(()->{
            AccountClient.Result r=HubReporter.accounts(game).create(name,secret,choice);
            ui.post(()->{
                if(done)return;
                if(r.ok()){share=r.share;hubMissing=false;remember();}
                else finish(r.code==AccountClient.TAKEN?AccountClient.message(AccountClient.WRONG):r.message);
            });
        },"Hub account").start();
    }
    private void arm(String message){
        disarm();
        timer=()->{if(!done){game.accountCommand(ABORT);finish(message);}};
        ui.postDelayed(timer,LIMIT);
    }
    private void disarm(){if(timer!=null)ui.removeCallbacks(timer);timer=null;}
    private void finish(String message){
        if(done)return;
        // The Hub sign-in is already saved: only the game profile failed.
        if(hubLinked&&!connected)message="Signed in as "+name+" on the Community Hub. The game's Online profile is not connected: "+
            Character.toLowerCase(message.charAt(0))+message.substring(1)+" Select Connect game profile to try again.";
        done=true;feeding=false;password=null;disarm();
        game.leaveAccount(message);
    }
}
