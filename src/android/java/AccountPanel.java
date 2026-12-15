package org.codex.codz.nativearm32;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.text.InputType;
import android.view.View;
import android.widget.*;
import java.io.File;
import java.io.IOException;
import java.util.ArrayList;
import java.util.List;

/** The launcher's Account tab. Signed out: name, password, Sign in and Create
 *  account (with the one sharing question). Signed in: the name, read-only
 *  sharing, the game profile state, Sign out, Switch account and
 *  Community Hub.
 *  The Hub and the game are decoupled: the Hub request runs here and its
 *  account is saved as soon as the Hub accepts it. Only then is the game's own
 *  Online profile connected, in the isolated game process (AccountFlow). If
 *  that fails the account stays signed in, marked "game profile not connected",
 *  with Connect game profile to try again. */
final class AccountPanel {
    static final String SHARE="Share my data publicly (leaderboards, scores, matches, achievements)";
    static final int LIMIT=30000;
    // Matches the Hub with account-achievements.sql applied: achievements are
    // kept for the account, only this device's progress summary is removed.
    static final String SIGN_OUT_NOTE="Your achievements stay on your Community Hub account and come back when you sign in on any device. Signing out removes this device's progress summary from your profile. Your matches and scores stay. Your game save on this device is not changed.";
    static final String ASIDE_WARNING="Warning: the game will start with no progress, no unlocked achievements and no Online profile. Achievements already shared with the Community Hub stay on the Hub, but everything else exists only in this save. The save stays on this device: select Restore game save to put it back.";
    private final Activity owner;
    private final LinearLayout page;
    private final Runnable hub;
    private String notice="";
    private boolean another,busy,connecting;
    private TextView status;
    private Button[] actions={};
    private Runnable guard;

    AccountPanel(Activity owner,LinearLayout page,Runnable hub){
        this.owner=owner;this.page=page;this.hub=hub;refresh();
    }
    static String summary(Context c){
        String[] now=AccountClient.current(c.getNoBackupFilesDir());
        if(now==null)return "Not signed in.";
        return "Signed in as "+now[0]+"  ·  Sharing "+(Boolean.parseBoolean(now[1])?"on":"off")+
               (Boolean.parseBoolean(now[2])?"":"  ·  Game profile not connected");
    }
    /** Result of a request that ran in the game process, or a sign-out. */
    void notice(String text){
        notice=text==null?"":text;busy=false;another=false;connecting=false;
        if(guard!=null)page.removeCallbacks(guard);
        refresh();
    }
    /** Back from the game process without a result (Back or Cancel). */
    void resume(){
        if(busy)notice(notice);
        else if(!another&&!connecting&&AccountClient.current(owner.getNoBackupFilesDir())!=null)refresh();
    }
    /** The game process has its own 30 second limits while it is in front. */
    void paused(){if(guard!=null)page.removeCallbacks(guard);}

    private TextView line(String s,float size,int color){
        TextView t=CommunityPanel.label(owner,page,s);t.setTextSize(size);t.setTextColor(color);return t;
    }
    private EditText field(String hint,boolean secret){
        EditText e=new EditText(owner);NightTheme.entry(e);e.setHint(hint);e.setContentDescription(hint);
        e.setSaveEnabled(false);
        e.setInputType(InputType.TYPE_CLASS_TEXT|(secret?InputType.TYPE_TEXT_VARIATION_PASSWORD:
                InputType.TYPE_TEXT_VARIATION_VISIBLE_PASSWORD|InputType.TYPE_TEXT_FLAG_NO_SUGGESTIONS));
        e.setAutofillHints(secret?View.AUTOFILL_HINT_PASSWORD:View.AUTOFILL_HINT_USERNAME);
        e.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(32)});
        page.addView(e,new LinearLayout.LayoutParams(-1,-2));
        return e;
    }
    private LinearLayout row(){
        LinearLayout r=new LinearLayout(owner);
        page.addView(r,new LinearLayout.LayoutParams(-1,NightTheme.dp(owner,51)));
        return r;
    }
    void refresh(){
        page.removeAllViews();actions=new Button[0];
        String[] now=AccountClient.current(owner.getNoBackupFilesDir());
        if(now!=null&&!another)signedIn(now[0],Boolean.parseBoolean(now[1]),Boolean.parseBoolean(now[2]));
        else form(now!=null);
        device();
        status=line(notice,15,NightTheme.EMBER);
        if(notice.isEmpty())status.setVisibility(View.GONE);
    }
    private void signedIn(String name,boolean share,boolean game){
        line("Signed in as "+name,19,NightTheme.PAPER);
        line(share?"Sharing on: your name, leaderboards, scores, matches and achievements are public on the Community Hub.":
                   "Sharing off: your games are not published on the Community Hub.",15,NightTheme.MUTED);
        line("Chosen when the account was created. It is permanent for this account.",13,NightTheme.MUTED);
        line(game?"Game Online profile: connected.":
                  "Game Online profile: not connected. Online play and achievement sync need it.",15,game?NightTheme.MUTED:NightTheme.EMBER);
        if(!game&&connecting){
            EditText password=field("Password for "+name,true);
            LinearLayout c=row();
            Button go=CommunityPanel.button(owner,c,"Connect",()->{
                String secret=password.getText().toString();password.setText("");
                submit(1,name,secret,false);
            });
            Button back=CommunityPanel.button(owner,c,"Cancel",()->{connecting=false;notice="";refresh();});
            LinearLayout r=row();
            Button site=CommunityPanel.button(owner,r,"Community Hub",hub);
            actions=new Button[]{go,back,site};
            password.requestFocus();
            return;
        }
        Button connect=null;
        if(!game){
            LinearLayout c=row();
            connect=CommunityPanel.button(owner,c,"Connect game profile",()->{connecting=true;notice="";refresh();});
        }
        LinearLayout r=row();
        Button out=CommunityPanel.button(owner,r,"Sign out",()->confirmSignOut(name,share));
        Button more=CommunityPanel.button(owner,r,"Switch account",()->{another=true;notice="";refresh();});
        Button site=CommunityPanel.button(owner,r,"Community Hub",hub);
        actions=connect==null?new Button[]{out,more,site}:new Button[]{connect,out,more,site};
        (connect==null?out:connect).requestFocus();
    }
    private void form(boolean signedIn){
        line(signedIn?"Switch account":"Sign in or create an account",19,NightTheme.PAPER);
        line("One name and password for the game's Online service and the Community Hub. Use a password you do not use anywhere else.",14,NightTheme.MUTED);
        EditText name=field("Name",false),password=field("Password",true);
        CheckBox share=new CheckBox(owner);share.setTextColor(NightTheme.PAPER);share.setTypeface(NightTheme.body);
        share.setButtonTintList(NightTheme.colors());share.setText(SHARE);share.setChecked(true);
        LinearLayout r=row();
        Button login=CommunityPanel.button(owner,r,"Sign in",()->submit(1,name,password,false));
        Button create=CommunityPanel.button(owner,r,"Create account",()->submit(4,name,password,share.isChecked()));
        NightTheme.button(create,signedIn);
        if(signedIn){
            Button cancel=CommunityPanel.button(owner,row(),"Cancel",()->{another=false;notice="";refresh();});
            actions=new Button[]{login,create,cancel};
        }else actions=new Button[]{login,create};
        page.addView(share);
        line("New accounts only: permanent for this account, and asked only here.",13,NightTheme.MUTED);
        name.requestFocus();
    }
    private void working(String text){working(text,"The game's Online service did not open in 30 seconds. Try again.");}
    private void working(String text,String late){
        busy=true;
        for(Button b:actions)b.setEnabled(false);
        status.setText(text);status.setVisibility(View.VISIBLE);
        if(guard!=null)page.removeCallbacks(guard);
        guard=()->{if(busy)notice(late);};
        page.postDelayed(guard,LIMIT);
    }
    private void submit(int op,EditText nameField,EditText passwordField,boolean share){
        if(busy)return;
        String name=nameField.getText().toString().trim(),password=passwordField.getText().toString();
        passwordField.setText("");
        submit(op,name,password,share);
    }
    /** 1. The Hub, here: its answer alone decides whether the account is signed in. */
    private void submit(int op,String name,String password,boolean share){
        if(busy)return;
        String bad=AccountClient.check(name,password,op==4);
        if(bad!=null){status.setText(bad);status.setVisibility(View.VISIBLE);return;}
        working(op==4?"Creating "+name+" on the Community Hub…":"Signing in to the Community Hub as "+name+"…",
                "The Community Hub did not answer in 30 seconds. Check your connection and try again.");
        Context app=owner.getApplicationContext();
        new Thread(()->{
            AccountClient client=HubReporter.accounts(app);
            AccountClient.Result r=op==4?client.create(name,password,share):client.login(name,password);
            boolean saved=false;
            if(r.ok()){
                try{AccountClient.remember(app.getNoBackupFilesDir(),name,r.share,false);saved=true;}
                catch(java.io.IOException e){/* reported below */}
            }
            final boolean stored=saved;
            owner.runOnUiThread(()->hubDone(op,name,password,r,stored));
        },"Hub account").start();
    }
    private void hubDone(int op,String name,String password,AccountClient.Result r,boolean stored){
        if(owner.isFinishing()||owner.isDestroyed())return;
        boolean waiting=busy;
        if(r.ok()&&!stored){notice("Signed in, but this device could not save the account. Check free storage.");return;}
        if(r.ok()){
            if(!waiting){notice("Signed in as "+name+" on the Community Hub. The game's Online profile is not connected yet.");return;}
            game(op,name,password,r.share,AccountFlow.HUB_LINKED);
            return;
        }
        if(!waiting)return;
        // Unknown to the Hub: maybe a game Online account that was never on the
        // Hub. The game checks the password; the Hub account is created only then.
        if(op==1&&r.code==AccountClient.WRONG){game(op,name,password,false,AccountFlow.HUB_UNKNOWN);return;}
        notice(r.message);
    }
    /** 2. The game's own Online profile, in the isolated game process. */
    private void game(int op,String name,String password,boolean share,int hubState){
        another=false;
        if(hubState==AccountFlow.HUB_LINKED){
            // Shown if the game process closes without a result.
            notice="Signed in as "+name+" on the Community Hub. The game's Online profile is not connected yet.";
            refresh();
        }
        working(hubState==AccountFlow.HUB_LINKED?"Signed in to the Community Hub. Connecting the game's Online profile…":
                "Checking this name with the game's Online service…");
        // The password goes only to the app's own non-exported game activity,
        // which removes it from its intent as soon as it starts.
        owner.startActivity(new Intent(owner,ChallengeActivity.class).putExtra("challenge",4)
                .putExtra("account_op",op).putExtra("account_name",name).putExtra("account_hub",hubState)
                .putExtra("account_password",password).putExtra("account_share",share));
    }
    private void confirmSignOut(String name,boolean share){
        if(busy)return;
        LinearLayout form=dialogForm();
        CommunityPanel.label(owner,form,"Sign out of "+name+" on this device?");
        if(share)CommunityPanel.label(owner,form,SIGN_OUT_NOTE);
        else CommunityPanel.label(owner,form,"Your game save on this device is not changed.");
        CommunityPanel.show(NightTheme.dialog(owner,"Sign out",scroll(form),"Cancel","Sign out",()->signOut(name)));
    }
    private void signOut(String name){
        if(busy)return;
        working("Signing out…","Sign-out did not finish. Try again.");
        Context app=owner.getApplicationContext();
        new Thread(()->{
            HubReporter.signOut(app,name);
            owner.runOnUiThread(()->{if(!owner.isFinishing()&&!owner.isDestroyed())notice("Signed out of "+name+" on this device.");});
        },"Hub sign-out").start();
    }

    /* "On this device": what stays on the phone after the game is closed, and
     * a way to remove it. Account sign-ins and the game save are separate. */
    private void device(){
        File dir=owner.getNoBackupFilesDir(),files=owner.getFilesDir();
        List<String> names=AccountClient.savedSignIns(dir);
        boolean any=AccountClient.anySignIn(dir),save=AccountClient.gameSave(files),aside=AccountClient.saveAside(files);
        line("On this device",17,NightTheme.PAPER);
        line(!any?"No account sign-in is saved on this device.":
             names.isEmpty()?"An account sign-in is saved on this device.":
             "Account sign-in saved for "+String.join(", ",names)+".",14,NightTheme.MUTED);
        line(save?"Game save: present. It holds your progress, unlocked achievements and the game's Online profile.":
                  "Game save: none yet.",14,NightTheme.MUTED);
        if(aside)line("A game save is set aside on this device.",14,NightTheme.MUTED);
        if(!any&&!save&&!aside)return;
        LinearLayout r=row();
        List<Button> all=new ArrayList<>(java.util.Arrays.asList(actions));
        if(any||save)all.add(CommunityPanel.button(owner,r,"Remove from this device",()->confirmRemove(names,any,save,aside)));
        if(aside)all.add(CommunityPanel.button(owner,r,"Restore game save",this::confirmRestore));
        actions=all.toArray(new Button[0]);
    }
    private LinearLayout dialogForm(){
        LinearLayout form=new LinearLayout(owner);form.setOrientation(LinearLayout.VERTICAL);
        int gap=NightTheme.dp(owner,8);form.setPadding(gap,gap,gap,gap);
        return form;
    }
    private ScrollView scroll(LinearLayout form){ScrollView v=new ScrollView(owner);v.addView(form);return v;}
    private void confirmRemove(List<String> names,boolean any,boolean save,boolean aside){
        if(busy)return;
        LinearLayout form=dialogForm();
        if(any)CommunityPanel.label(owner,form,"Removes the account sign-in saved on this device"+
            (names.isEmpty()?".":" ("+String.join(", ",names)+").")+
            " Your accounts, matches, scores and achievements on the Community Hub are not changed. Sign in again at any time with your name and password.");
        CommunityPanel.label(owner,form,"Your game save, with your progress and achievements, is kept unless you also select the option below. The game closes if it is open.");
        CheckBox box=null;
        if(save){
            box=new CheckBox(owner);box.setTextColor(NightTheme.PAPER);box.setTypeface(NightTheme.body);
            box.setButtonTintList(NightTheme.colors());box.setChecked(false);
            box.setText("Also set aside the game save (progress, achievements and the game's Online profile)");
            form.addView(box);
            TextView warn=CommunityPanel.label(owner,form,ASIDE_WARNING);warn.setTextColor(NightTheme.EMBER);
            warn.setVisibility(View.GONE);
            box.setOnCheckedChangeListener((b,on)->warn.setVisibility(on?View.VISIBLE:View.GONE));
            if(aside){
                box.setEnabled(false);
                CommunityPanel.label(owner,form,"A game save is already set aside. Restore it first to set this one aside.");
            }
        }
        final CheckBox choice=box;
        CommunityPanel.show(NightTheme.dialog(owner,"Remove from this device",scroll(form),"Cancel","Remove",
            ()->remove(choice!=null&&choice.isChecked())));
    }
    private void remove(boolean setAside){
        if(busy)return;
        working("Removing from this device…","Removal did not finish. Close the game and try again.");
        Context app=owner.getApplicationContext();
        new Thread(()->{
            String result;
            stopGame(app);
            try{
                List<String> names=AccountClient.forgetDevice(app.getNoBackupFilesDir());
                HubVault.forgetKey();
                result=names.isEmpty()?"Account sign-in removed from this device.":"Removed from this device: "+String.join(", ",names)+".";
                if(setAside){
                    AccountClient.setAside(app.getFilesDir());
                    result+=" The game save is set aside: the game starts fresh. Select Restore game save to put it back.";
                }else result+=" Your game save is unchanged.";
            }catch(IOException e){result="Could not remove everything from this device. Close the game and try again.";}
            final String text=result;
            owner.runOnUiThread(()->{if(!owner.isFinishing()&&!owner.isDestroyed())notice(text);});
        },"Device account").start();
    }
    private void confirmRestore(){
        if(busy)return;
        LinearLayout form=dialogForm();
        CommunityPanel.label(owner,form,"Put the set-aside game save back? A save made since then is set aside in its place, so neither is lost. The game closes if it is open.");
        CommunityPanel.show(NightTheme.dialog(owner,"Restore game save",scroll(form),"Cancel","Restore",()->{
            if(busy)return;
            working("Restoring the game save…","Restore did not finish. Close the game and try again.");
            Context app=owner.getApplicationContext();
            new Thread(()->{
                String result;
                stopGame(app);
                try{AccountClient.restoreAside(app.getFilesDir());result="Game save restored.";}
                catch(IOException e){result="Could not restore the game save. Close the game and try again.";}
                final String text=result;
                owner.runOnUiThread(()->{if(!owner.isFinishing()&&!owner.isDestroyed())notice(text);});
            },"Device save").start();
        }));
    }
    /** The game runs in its own processes (:base, :challenge) and writes its
     *  save when it closes: stop them before touching sign-ins or the save. */
    private static void stopGame(Context app){
        android.app.ActivityManager am=(android.app.ActivityManager)app.getSystemService(Context.ACTIVITY_SERVICE);
        List<android.app.ActivityManager.RunningAppProcessInfo> running=am==null?null:am.getRunningAppProcesses();
        if(running==null)return;
        boolean stopped=false;
        for(android.app.ActivityManager.RunningAppProcessInfo p:running){
            if(p.uid!=android.os.Process.myUid()||p.pid==android.os.Process.myPid()||p.processName==null)continue;
            if(p.processName.endsWith(":base")||p.processName.endsWith(":challenge")){
                android.os.Process.killProcess(p.pid);stopped=true;
            }
        }
        if(stopped)try{Thread.sleep(400);}catch(InterruptedException e){Thread.currentThread().interrupt();}
    }
}
