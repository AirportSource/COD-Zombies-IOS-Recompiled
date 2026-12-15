package org.codex.codz.nativearm32;

import android.app.Activity;
import android.content.Context;
import android.content.Intent;
import android.text.InputType;
import android.view.View;
import android.widget.*;

/** The launcher's Account tab. Signed out: name, password, Sign in and Create
 *  account (with the one sharing question). Signed in: the name, read-only
 *  sharing, Sign out, Create another account and Community Hub. The game's own
 *  Online profile is driven in the isolated game process by AccountFlow. */
final class AccountPanel {
    static final String SHARE="Share my data publicly (leaderboards, scores, matches, achievements)";
    static final int LIMIT=30000;
    private final Activity owner;
    private final LinearLayout page;
    private final Runnable hub;
    private String notice="";
    private boolean another,busy;
    private TextView status;
    private Button[] actions={};
    private Runnable guard;

    AccountPanel(Activity owner,LinearLayout page,Runnable hub){
        this.owner=owner;this.page=page;this.hub=hub;refresh();
    }
    static String summary(Context c){
        String[] now=AccountClient.current(c.getNoBackupFilesDir());
        if(now==null)return "Not signed in.";
        return "Signed in as "+now[0]+"  ·  Sharing "+(Boolean.parseBoolean(now[1])?"on":"off");
    }
    /** Result of a request that ran in the game process, or a sign-out. */
    void notice(String text){
        notice=text==null?"":text;busy=false;another=false;
        if(guard!=null)page.removeCallbacks(guard);
        refresh();
    }
    /** Back from the game process without a result (Back or Cancel). */
    void resume(){if(busy)notice(notice);}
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
        if(now!=null&&!another)signedIn(now[0],Boolean.parseBoolean(now[1]));
        else form(now!=null);
        status=line(notice,15,NightTheme.EMBER);
        if(notice.isEmpty())status.setVisibility(View.GONE);
    }
    private void signedIn(String name,boolean share){
        line("Signed in as "+name,19,NightTheme.PAPER);
        line(share?"Sharing on: your name, leaderboards, scores, matches and achievements are public on the Community Hub.":
                   "Sharing off: your games are not published on the Community Hub.",15,NightTheme.MUTED);
        line("Chosen when the account was created. It is permanent for this account.",13,NightTheme.MUTED);
        LinearLayout r=row();
        Button out=CommunityPanel.button(owner,r,"Sign out",()->signOut(name));
        Button more=CommunityPanel.button(owner,r,"Create another account",()->{another=true;notice="";refresh();});
        Button site=CommunityPanel.button(owner,r,"Community Hub",hub);
        actions=new Button[]{out,more,site};
        out.requestFocus();
    }
    private void form(boolean signedIn){
        line(signedIn?"Create another account":"Sign in or create an account",19,NightTheme.PAPER);
        line("One name and password for the game's Online service and the Community Hub. Use a password you do not use anywhere else.",14,NightTheme.MUTED);
        EditText name=field("Name",false),password=field("Password",true);
        CheckBox share=new CheckBox(owner);share.setTextColor(NightTheme.PAPER);share.setTypeface(NightTheme.body);
        share.setButtonTintList(NightTheme.colors());share.setText(SHARE);share.setChecked(true);
        LinearLayout r=row();
        Button login=null;
        if(!signedIn)login=CommunityPanel.button(owner,r,"Sign in",()->submit(1,name,password,false));
        Button create=CommunityPanel.button(owner,r,"Create account",()->submit(4,name,password,share.isChecked()));
        NightTheme.button(create,signedIn);
        if(signedIn){
            Button cancel=CommunityPanel.button(owner,r,"Cancel",()->{another=false;notice="";refresh();});
            actions=new Button[]{create,cancel};
        }else actions=new Button[]{login,create};
        page.addView(share);
        line("New accounts only: permanent for this account, and asked only here.",13,NightTheme.MUTED);
        name.requestFocus();
    }
    private void working(String text){
        busy=true;
        for(Button b:actions)b.setEnabled(false);
        status.setText(text);status.setVisibility(View.VISIBLE);
        if(guard!=null)page.removeCallbacks(guard);
        guard=()->{if(busy)notice("The game's Online service did not open in 30 seconds. Try again.");};
        page.postDelayed(guard,LIMIT);
    }
    private void submit(int op,EditText nameField,EditText passwordField,boolean share){
        if(busy)return;
        String name=nameField.getText().toString().trim(),password=passwordField.getText().toString();
        String bad=AccountClient.check(name,password,op==4);
        if(bad!=null){status.setText(bad);status.setVisibility(View.VISIBLE);return;}
        passwordField.setText("");
        working(op==4?"Creating "+name+"…":"Signing in as "+name+"…");
        // The password goes only to the app's own non-exported game activity,
        // which removes it from its intent as soon as it starts.
        owner.startActivity(new Intent(owner,ChallengeActivity.class).putExtra("challenge",4)
                .putExtra("account_op",op).putExtra("account_name",name)
                .putExtra("account_password",password).putExtra("account_share",share));
    }
    private void signOut(String name){
        if(busy)return;
        working("Signing out…");
        Context app=owner.getApplicationContext();
        new Thread(()->{
            HubReporter.signOut(app,name);
            owner.runOnUiThread(()->{if(!owner.isFinishing()&&!owner.isDestroyed())notice("Signed out of "+name+" on this device.");});
        },"Hub sign-out").start();
    }
}
