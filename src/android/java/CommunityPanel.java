package org.codex.codz.nativearm32;

import android.app.*;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
import android.text.InputType;
import android.view.View;
import android.webkit.*;
import android.widget.*;

/** The board is public. Device pairing is separate and never runs in web content. */
final class CommunityPanel {
    static final String SITE="https://codzrecompiled.win";
    static Button button(Activity a,LinearLayout row,String label,Runnable click){
        Button b=new Button(a);NightTheme.button(b,false);b.setText(label);
        b.setTextSize(15);b.setOnClickListener(v->click.run());
        row.addView(b,new LinearLayout.LayoutParams(0,-2,1));
        return b;
    }
    static void show(Dialog d){d.show();d.getWindow().setLayout(-1,-1);}
    static TextView label(Activity a,LinearLayout box,String s){
        TextView t=new TextView(a);t.setText(s);t.setTextColor(Color.WHITE);
        t.setTextSize(16);t.setTypeface(NightTheme.body);t.setPadding(12,10,12,10);
        box.addView(t);return t;
    }
    static EditText secret(Activity a,LinearLayout box,String hint){
        EditText t=new EditText(a);NightTheme.entry(t);t.setHint(hint);
        t.setSingleLine(true);t.setSaveEnabled(false);
        t.setImeOptions(android.view.inputmethod.EditorInfo.IME_FLAG_NO_PERSONALIZED_LEARNING);
        t.setImportantForAutofill(View.IMPORTANT_FOR_AUTOFILL_NO);
        t.setInputType(InputType.TYPE_CLASS_TEXT|InputType.TYPE_TEXT_VARIATION_PASSWORD);
        box.addView(t,new LinearLayout.LayoutParams(-1,-2));return t;
    }
    static void showCode(Activity a,String name,String code){
        LinearLayout form=new LinearLayout(a);form.setOrientation(LinearLayout.VERTICAL);
        label(a,form,"Sign in as "+name+" on the other device. Enter this code once within 10 minutes. Keep it private.");
        label(a,form,code).setTextSize(22);
        Dialog d=NightTheme.dialog(a,"Transfer code",form,"Close",null,null);
        d.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_SECURE);
        show(d);
        form.postDelayed(()->{if(d.isShowing())d.dismiss();},600000);
    }
    static void account(Activity a,HubReporter reporter){
        if(a instanceof SetupActivity){
            // Only the isolated game process can verify a saved profile.
            a.startActivity(new android.content.Intent(a,ChallengeActivity.class)
                    .putExtra("challenge",4).putExtra("hub_settings",true));
            return;
        }
        String id=reporter.account(),name=reporter.name();
        if(name.isEmpty()){
            Toast.makeText(a,"Sign in to Online in the game, then reopen Community Hub and select My account.",Toast.LENGTH_LONG).show();
            return;
        }
        LinearLayout form=new LinearLayout(a);form.setOrientation(LinearLayout.VERTICAL);
        ScrollView scroll=new ScrollView(a);scroll.addView(form);
        boolean linked=reporter.paired();
        label(a,form,name+"    /    "+reporter.label());
        label(a,form,linked?"These settings apply only to this Online account.":
            "Agree to publish your name, rooms, match history and scores on codzrecompiled.win. A transfer keeps your profile visibility. Your game password stays out of the Hub.");
        CheckBox listed=new CheckBox(a);listed.setTextColor(Color.WHITE);
        listed.setText("Show my profile and scores in public leaderboards");listed.setChecked(reporter.visible());
        if(linked)form.addView(listed);else listed.setChecked(true);
        CheckBox guests=new CheckBox(a);guests.setTextColor(Color.WHITE);
        guests.setText("Share my results as a public co-op guest");
        guests.setChecked(!linked||reporter.guestSharing());form.addView(guests);
        CheckBox solo=new CheckBox(a);solo.setTextColor(Color.WHITE);
        solo.setText("Share live solo games and scores with the Hub");
        solo.setChecked(!linked||reporter.soloSharing());form.addView(solo);
        LinearLayout row=new LinearLayout(a);
        if(linked){
            CheckBox awards=new CheckBox(a);awards.setTextColor(Color.WHITE);
            awards.setText("Import and sync achievements from this save");
            awards.setEnabled(reporter.supportsAchievements());
            awards.setChecked(reporter.sharesAchievements());form.addView(awards);
            label(a,form,"Only enable this if the local save belongs to "+name+". A shared save may include other players’ unlocks. Listed profiles show them publicly. Turn off and save to remove this device’s contribution.");
            form.addView(row);
            button(a,row,"Transfer code",()->reporter.transfer(id));
            button(a,row,"Sign out others",()->{
                TextView warning=new TextView(a);warning.setTextColor(Color.WHITE);
                warning.setText("Sign out all other installations for "+name+" and cancel pending transfer codes? This installation will remain linked.");
                show(NightTheme.dialog(a,"Hub security",warning,"Cancel","Confirm",()->reporter.signOutOthers(id)));
            });
            button(a,row,"Unlink here",()->{
                TextView info=new TextView(a);info.setTextColor(Color.WHITE);
                info.setText("Stop sharing on this device for "+name+"? Your Hub history will be kept.");
                show(NightTheme.dialog(a,"Unlink account",info,"Cancel","Unlink",()->reporter.unlink(id)));
            });
            show(NightTheme.dialog(a,"Hub account",scroll,"Back","Save",()->
                reporter.settings(id,guests.isChecked(),listed.isChecked(),solo.isChecked(),awards.isChecked())));
            return;
        }
        label(a,form,"Leave the code blank for a new profile. A transfer from another device preserves your existing visibility. Never enter a game password.");
        EditText code=secret(a,form,"HUB- code only (optional)");
        code.setFilters(new android.text.InputFilter[]{new android.text.InputFilter.LengthFilter(64)});
        code.addTextChangedListener(new android.text.TextWatcher(){
            public void beforeTextChanged(CharSequence s,int start,int count,int after){}
            public void onTextChanged(CharSequence s,int start,int before,int count){listed.setEnabled(s.length()==0);}
            public void afterTextChanged(android.text.Editable e){}
        });
        Dialog dialog=NightTheme.dialog(a,"Hub account",scroll,"Later","Agree and connect",()->{
            boolean create=code.length()==0;
            String proof=create?null:HubCode.proof(code.getText().toString());
            code.setText("");
            if(!create&&proof==null){
                Toast.makeText(a,"Invalid HUB- code. Nothing was sent. Generate a code with v0.3.10 or later.",Toast.LENGTH_LONG).show();
                return;
            }
            reporter.pair(id,proof,listed.isChecked(),guests.isChecked(),solo.isChecked());
        });
        form.addView(row);
        button(a,row,"Keep this account offline",()->{reporter.decline(id);dialog.dismiss();});
        dialog.getWindow().addFlags(android.view.WindowManager.LayoutParams.FLAG_SECURE);
        dialog.setOnDismissListener(v->code.setText(""));
        show(dialog);
    }
    static void open(Activity a,HubReporter reporter){
        WebView web;
        try{web=new WebView(a);}
        catch(RuntimeException missing){
            try{a.startActivity(new Intent(Intent.ACTION_VIEW,Uri.parse(SITE)));}
            catch(RuntimeException e){Toast.makeText(a,SITE,Toast.LENGTH_LONG).show();}
            account(a,reporter);return;
        }
        WebSettings settings=web.getSettings();
        settings.setAllowFileAccess(false);settings.setAllowContentAccess(false);
        settings.setMixedContentMode(WebSettings.MIXED_CONTENT_NEVER_ALLOW);
        settings.setJavaScriptEnabled(true); // No native interface or tokens.
        web.setBackgroundColor(0xff121315);
        web.setWebViewClient(new WebViewClient(){
            public boolean shouldOverrideUrlLoading(WebView w,WebResourceRequest r){
                return !r.getUrl().toString().startsWith(SITE+"/");
            }
            public void onReceivedError(WebView w,WebResourceRequest r,WebResourceError e){
                if(r.isForMainFrame())Toast.makeText(a,"Hub unavailable. You can still play offline.",Toast.LENGTH_LONG).show();
            }
        });
        Dialog d=new Dialog(a,android.R.style.Theme_Material_NoActionBar_Fullscreen);
        NightTheme.edgeToEdge(d.getWindow());
        LinearLayout shell=new LinearLayout(a);shell.setOrientation(LinearLayout.VERTICAL);
        shell.setBackgroundColor(0xff121315);
        shell.setOnApplyWindowInsetsListener((v,insets)->{
            if(android.os.Build.VERSION.SDK_INT>=28&&insets.getDisplayCutout()!=null){
                android.view.DisplayCutout cut=insets.getDisplayCutout();
                v.setPadding(cut.getSafeInsetLeft(),cut.getSafeInsetTop(),cut.getSafeInsetRight(),cut.getSafeInsetBottom());
            }
            return insets;
        });
        shell.addView(web,new LinearLayout.LayoutParams(-1,0,1));
        LinearLayout actions=new LinearLayout(a);shell.addView(actions);
        button(a,actions,"Close",d::dismiss);
        button(a,actions,"Refresh",web::reload);
        button(a,actions,"My account",()->account(a,reporter));
        d.setContentView(shell);
        d.setOnDismissListener(x->{web.stopLoading();shell.removeView(web);web.destroy();});
        show(d);web.loadUrl(SITE+"/hub");
    }
}
