package org.codex.codz.nativearm32;

import android.app.*;
import android.content.Intent;
import android.graphics.Color;
import android.net.Uri;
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
    /** Read-only summary. Signing in, creating accounts and signing out live in
     *  the launcher's Account tab, so there is one place for the account. */
    static void account(Activity a,HubReporter reporter){
        LinearLayout form=new LinearLayout(a);form.setOrientation(LinearLayout.VERTICAL);
        label(a,form,AccountPanel.summary(a));
        if(reporter!=null&&!reporter.name().isEmpty()&&!(a instanceof SetupActivity))
            label(a,form,"Hub link for "+reporter.name()+": "+reporter.label());
        label(a,form,"Sign in, sign out or create another account in the launcher's Account tab.");
        show(NightTheme.dialog(a,"Account",form,"Close",null,null));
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
