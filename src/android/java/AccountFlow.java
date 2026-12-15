package org.codex.codz.nativearm32;

import android.content.Intent;
import android.os.Handler;
import android.os.Looper;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.TextView;
import java.io.IOException;

/** Runs one Account tab request in the isolated game process. The Hub goes
 *  first (it claims the name), then the game's own Online profile with the same
 *  name and password, which are fed to the game's text prompts instead of being
 *  asked again. Every wait ends within 30 seconds with a clear message. */
final class AccountFlow {
    static final int LIMIT=30000;
    /* Native requests (nativeCoop 32): 1 sign in, 4 create, 5 abort. */
    static final int SIGN_IN=1,CREATE=4,ABORT=5;
    private final NativeGameActivity game;
    private final TextView state;
    private final Handler ui=new Handler(Looper.getMainLooper());
    private final int op;
    private final String name;
    private volatile String password;
    private boolean share,hubReady,gameReady,presented,sent,retried,hubMissing;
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
        if(done)return;
        if(!sent){gameReady=true;go();return;}
        disarm();feeding=false;
        boolean verified=flags!=0&&!code.isEmpty();
        if("Profile validated".equals(text)&&verified&&name.equals(code)){success();return;}
        if(!retried&&op==CREATE&&text.startsWith("Registration not verified")){
            // The service can confirm a new account late: sign in with it once.
            retried=true;send(SIGN_IN,"Account created. Signing in…");return;
        }
        if(!retried&&op==SIGN_IN&&!hubMissing&&text.startsWith("Sign-in failed")){
            // The Hub accepted this name and password, so set up the game's
            // Online profile for it (for example after an earlier failed creation).
            retried=true;send(CREATE,"Setting up the game's Online profile…");return;
        }
        if("Profile validated".equals(text)&&verified)
            finish("The game signed in as "+code+" instead of "+name+". Try again.");
        else if(hubMissing)finish(AccountClient.message(AccountClient.WRONG));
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
        send(op,op==CREATE?"Creating the game's Online profile…":"Signing in to the game's Online service…");
    }
    private void send(int action,String label){
        sent=true;feeding=true;
        state.setText(label);
        arm("The game's Online service did not answer in 30 seconds. Try again.");
        game.accountCommand(action);
    }
    private void success(){
        if(hubMissing){askShare();return;}
        remember();
    }
    private void remember(){
        try{AccountClient.remember(game.getNoBackupFilesDir(),name,share);}
        catch(IOException e){finish("Signed in, but this device could not save the account. Check free storage.");return;}
        finish("Signed in as "+name+".");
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
        done=true;feeding=false;password=null;disarm();
        game.leaveAccount(message);
    }
}
